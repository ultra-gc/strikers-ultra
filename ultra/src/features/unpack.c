// The big files a match reads are deflated on the disc (ultra/pack.py) and inflated here while the next chunk is read,
// so the read is shorter and the inflating happens while the CPU would wait anyway. Only the four readers hooked here
// unpack; any other reader would get the packed bytes, so pack.py only packs files that nothing else reads.

#include "inflate.h"
#include "packed.h"

void *nlLoadEntireFileToVirtualMemory(const char *path, int *size, unsigned transfer, void *target, int alloc_type);
void *fxLoadEntireFileHigh(const char *path, unsigned long *size);
unsigned nlFileSize(void *file, unsigned *size);
void *nlVirtualAlloc(unsigned long size, bool at_end);
unsigned nlVirtualLargestBlock(void);
bool GameCubeReadAsync(void *file, void *done, void *to, unsigned long size, unsigned long parameter);

#define UNPACK_CHUNK 0x8000             // two of them: one is read while the other inflates
#define UNPACK_BACK 32                  // room before each chunk for the tail of the previous one
#define ALLOCATE_END 1                  // eAllocType

typedef struct
{
    Inflate inflate;                    // first, since unpack_more casts it back to Unpack
    void *file;
    unsigned at, end;                   // the next chunk in the file, and the file's end
    unsigned size;                      // unpacked size
    int reading;                        // the chunk being read into
    unsigned char *chunks[2];
} Unpack;

#define UNPACK_WORK (((sizeof(Unpack) + 31) & ~31) + 2 * (UNPACK_BACK + UNPACK_CHUNK))

// nlStringLowerHash, continued from the hash of the folder
static unsigned unpack_hash(unsigned hash, const char *text)
{
    for (; *text; text++)
    {
        hash = hash * 33 + (*text >= 'A' && *text <= 'Z' ? *text + ('a' - 'A') : *text);
    }
    return hash;
}

// Index of a path's hash in PACKED_FILES, or -1
static int unpack_index(unsigned hash)
{
    int low = 0, high = COUNT(PACKED_FILES) - 1;
    while (low <= high)
    {
        int middle = (low + high) / 2;
        if (PACKED_FILES[middle] == hash)
        {
            return middle;
        }
        if (PACKED_FILES[middle] < hash)
        {
            low = middle + 1;
        }
        else
        {
            high = middle - 1;
        }
    }
    return -1;
}

#define DISC_MAKER (*(const unsigned short *)0x80000004)    // in the disc's ID, which the SDK keeps at 0x80000000

// Our ISO rather than the retail disc boot.dol starts, which has none of the files pack.py and sort_samples.py write
bool packed_disc(void)
{
    return DISC_MAKER == (OUR_MAKER[0] << 8 | OUR_MAKER[1]);
}

static bool unpack_packed(const char *path)
{
    return packed_disc() && unpack_index(unpack_hash(0xFFFFFFFF, path)) >= 0;
}

#ifdef GECKOKIT_DEBUG
typedef struct
{
    unsigned name;                      // its top byte is set for a folder
    unsigned offset;
    unsigned size;                      // for a folder, the entry after its last
} FstEntry;
typedef struct
{
    union
    {
        FIELD(0x3C, unsigned, start);   // m_fileInfo.startAddr
    };
} DolphinFile;
#define OS_FST (*(const FstEntry **)0x80000038)

static unsigned unpack_starts[COUNT(PACKED_FILES)] STATE;       // where the packed files are on the disc
static bool unpack_found STATE;
static bool unpack_ours STATE;          // set while unpack_read reads

// Finds the packed files in the disc's file table, so the guard doesn't depend on how the game spells a path
static void unpack_find(void)
{
    const FstEntry *fst = OS_FST;
    const char *names = (const char *)(fst + fst->size);
    unsigned hashes[16], ends[16];
    int depth = 0;
    hashes[0] = 0xFFFFFFFF;
    ends[0] = fst->size;
    for (unsigned entry = 1; entry < fst->size; entry++)
    {
        while (entry >= ends[depth])
        {
            depth--;
        }
        unsigned hash = unpack_hash(hashes[depth], names + (fst[entry].name & 0xFFFFFF));
        if (fst[entry].name >> 24)
        {
            depth++;
            hashes[depth] = unpack_hash(hash, "/");
            ends[depth] = fst[entry].size;
        }
        else if (unpack_index(hash) >= 0)
        {
            unpack_starts[unpack_index(hash)] = fst[entry].offset;
        }
    }
    unpack_found = 1;
}
#endif

// Every read of the game comes through here. A debug build stops when anything but unpack_read reads a packed file.
ENTRY_HOOK(0x801CFD38, 0x9421FFD0, GameCubeReadAsync, unpack_guard)
bool unpack_guard(void *file, void *done, void *to, unsigned long size, unsigned long parameter)
{
#ifdef GECKOKIT_DEBUG
    if (!unpack_found)
    {
        unpack_find();
    }
    for (int i = 0; packed_disc() && i < COUNT(PACKED_FILES); i++)
    {
        ULTRA_ASSERT(unpack_ours || !size || unpack_starts[i] != ((DolphinFile *)file)->start);
    }
#endif
    return GameCubeReadAsync(file, done, to, size, parameter);
}

static void unpack_read(Unpack *unpack)
{
    unsigned left = unpack->end - unpack->at;
    nlSeek(unpack->file, unpack->at, 0);
#ifdef GECKOKIT_DEBUG
    unpack_ours = 1;
#endif
    nlReadAsync(unpack->file, unpack->chunks[unpack->reading], left < UNPACK_CHUNK ? left : UNPACK_CHUNK, 0, 0);
#ifdef GECKOKIT_DEBUG
    unpack_ours = 0;
#endif
}

// Hands inflate the chunk that was being read and starts reading the next one into the other buffer
static bool unpack_more(Inflate *inflate)
{
    Unpack *unpack = (Unpack *)inflate;
    if (unpack->at >= unpack->end)
    {
        return 0;
    }
    // A read of nothing waits for the reads before it, as the game's own blocking read does
    nlRead(unpack->file, 0, 0);
    unsigned char *chunk = unpack->chunks[unpack->reading];
    unsigned left = unpack->end - unpack->at;
    // unpack_next steps back over what inflate read ahead, which can reach into the previous chunk
    memcpy(chunk - UNPACK_BACK, unpack->chunks[unpack->reading ^ 1] + UNPACK_CHUNK - UNPACK_BACK, UNPACK_BACK);
    inflate->in = chunk;
    inflate->in_end = chunk + (left < UNPACK_CHUNK ? left : UNPACK_CHUNK);
    unpack->at += UNPACK_CHUNK;
    unpack->reading ^= 1;
    if (unpack->at < unpack->end)
    {
        unpack_read(unpack);
    }
    return 1;
}

// Opens a packed file and starts reading it, with the buffers from the given end of the heap
static Unpack *unpack_open(const char *path, bool at_end)
{
    Unpack *unpack = nlMalloc(UNPACK_WORK, 0x20, at_end);
    unpack->file = nlOpen(path);
    nlFileSize(unpack->file, &unpack->end);
    unpack->at = 0;
    unpack->reading = 0;
    unpack->chunks[0] = (unsigned char *)unpack + ((sizeof(Unpack) + 31) & ~31) + UNPACK_BACK;
    unpack->chunks[1] = unpack->chunks[0] + UNPACK_CHUNK + UNPACK_BACK;
    unpack->inflate.more = unpack_more;
    unpack_read(unpack);
    unpack_more(&unpack->inflate);
    const unsigned *header = (const unsigned *)unpack->inflate.in;
    ULTRA_ASSERT(header[0] == PACKED_MAGIC && !(unpack->end & 31));
    unpack->size = header[1];
    unpack->inflate.in += 8;
    return unpack;
}

// Inflates the file's next stream
static void unpack_next(Unpack *unpack, void *to, unsigned size)
{
    bool whole = inflate(&unpack->inflate, to, size);
    ULTRA_ASSERT(whole);
    // The next stream starts at the next byte, so give back the bytes inflate read ahead
    unpack->inflate.in -= unpack->inflate.count / 8;
}

static void unpack_close(Unpack *unpack)
{
    ULTRA_ASSERT(unpack->at >= unpack->end);
    // Nothing is being read once every stream is out, but a damaged file can end early
    nlRead(unpack->file, 0, 0);
    nlClose(unpack->file);
    nlFree(unpack);
}

// A whole packed file from the given end of the heap. The buffers go at the other end, so freeing them leaves no gap.
static void *unpack_file(const char *path, unsigned long *size, unsigned alignment, bool at_end)
{
    Unpack *unpack = unpack_open(path, !at_end);
    void *data = nlMalloc(unpack->size, alignment, at_end);
    unpack_next(unpack, data, unpack->size);
    if (size)
    {
        *size = unpack->size;
    }
    unpack_close(unpack);
    return data;
}

ENTRY_HOOK(0x801CEB90, 0x9421FFD0, nlLoadEntireFile, unpack_load_file)
void *unpack_load_file(const char *path, unsigned long *size, unsigned alignment, int alloc_type)
{
    if (!unpack_packed(path))
    {
        return nlLoadEntireFile(path, size, alignment, alloc_type);
    }
    return unpack_file(path, size, alignment, alloc_type == ALLOCATE_END);
}

ENTRY_HOOK(0x801F7B78, 0x9421FFE0, fxLoadEntireFileHigh, unpack_load_effects)
void *unpack_load_effects(const char *path, unsigned long *size)
{
    if (!unpack_packed(path))
    {
        return fxLoadEntireFileHigh(path, size);
    }
    return unpack_file(path, size, 0x20, 1);
}

// Models and animations. The game reads them through a 512 KB buffer in main memory; inflate writes straight to the
// virtual memory.
ENTRY_HOOK(0x801CF04C, 0x9421FFC0, nlLoadEntireFileToVirtualMemory, unpack_load_virtual)
void *unpack_load_virtual(const char *path, int *size, unsigned transfer, void *target, int alloc_type)
{
    if (!unpack_packed(path))
    {
        return nlLoadEntireFileToVirtualMemory(path, size, transfer, target, alloc_type);
    }
    Unpack *unpack = unpack_open(path, 1);
    void *data = target;
    // Falls back to main memory when the virtual memory is full, as the game does
    if (!data)
    {
        data = unpack->size + 0x40 <= nlVirtualLargestBlock() ? nlVirtualAlloc(unpack->size, alloc_type == ALLOCATE_END)
                                                             : nlMalloc(unpack->size, 0x20, 0);
    }
    unpack_next(unpack, data, unpack->size);
    *size = unpack->size;
    unpack_close(unpack);
    return data;
}

static Unpack *unpack_bundle STATE;     // the packed bundle glplatLoadTextureBundle is reading, if any

// glplatLoadTextureBundle: bl nlOpen, bl nlRead for the header, the directory and each texture, and bl nlClose. A
// packed bundle has a stream for each of those reads.
CALL_HOOK(0x801B7CE0, nlOpen, unpack_bundle_open)
void *unpack_bundle_open(const char *path)
{
    if (!unpack_packed(path))
    {
        return nlOpen(path);
    }
    unpack_bundle = unpack_open(path, 1);
    return unpack_bundle->file;
}

static void unpack_bundle_read(void *file, void *to, unsigned size)
{
    if (!unpack_bundle)
    {
        nlRead(file, to, size);
        return;
    }
    unpack_next(unpack_bundle, to, size);
}

// A bundle that isn't packed can be in the older layout, which stadium.c converts
CALL_HOOK(0x801B7D24, nlRead, unpack_bundle_header)
void unpack_bundle_header(void *file, void *to, unsigned size)
{
    unpack_bundle_read(file, to, size);
    stadium_bundle_header(to);
}

CALL_HOOK(0x801B7D58, nlRead, unpack_bundle_directory)
void unpack_bundle_directory(void *file, void *to, unsigned size)
{
    if (stadium_old_bundle)
    {
        stadium_bundle_directory(file, to, size);
        return;
    }
    unpack_bundle_read(file, to, size);
}

CALL_HOOK(0x801B7DBC, nlRead, unpack_bundle_texture)
void unpack_bundle_texture(void *file, void *to, unsigned size)
{
    if (stadium_old_bundle)
    {
        stadium_bundle_texture(file, to, size);
        return;
    }
    unpack_bundle_read(file, to, size);
}

CALL_HOOK(0x801B7E58, nlClose, unpack_bundle_close)
void unpack_bundle_close(void *file)
{
    if (!unpack_bundle)
    {
        nlClose(file);
        return;
    }
    unpack_close(unpack_bundle);
    unpack_bundle = 0;
}
