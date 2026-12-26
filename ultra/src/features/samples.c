// The game reads all 12 MB of sebring.samp at the logos and every time it returns to the menu, only to load a few MB
// of sound groups from it. Instead the groups are read from the disc as in a match load (sort_samples.py keeps each
// group together) and IsEntireSampleFileInMem says yes. At the logos the front of the file is read ahead.

bool PlatAudio__LoadSoundGroup(void *file_data, unsigned long group, unsigned long stack, bool from_disc);
bool PlatAudio__ReadEntireSampleFileIntoMemSync(const char *file);
bool PlatAudio__ReadEntireSampleFileIntoMem(const char *file);
bool PlatAudio__IsEntireSampleFileInMem(void);
void PlatAudio__PurgeSampleFileBuffer(void);
unsigned long long glResourceMark(void);
void *glResourceAlloc(unsigned long size, int memory);
void glResourceRelease(unsigned long long mark);

#define SAMPLES_CHUNK 0x20000           // what the callback reads at a time
#define SAMPLES_FRONT (40 * SAMPLES_CHUNK)
#define SAMPLES_ROOM 0x400              // what the game's own read leaves free
#define SAMPLES_GL_MEMORY 4             // the eGLMemory the game's own read takes

static bool samples_asked STATE;
static bool samples_reading STATE;
static char *samples_front STATE;       // the front read ahead and its size; null outside the logos
static unsigned samples_front_size STATE;
static unsigned long long samples_mark STATE;
static unsigned samples_at STATE;

ENTRY_HOOK(0x801C5B4C, 0x9421FFC0, PlatAudio__LoadSoundGroup, samples_load_group)
bool samples_load_group(void *file_data, unsigned long group, unsigned long stack, bool from_disc)
{
    (void)from_disc;
    return PlatAudio__LoadSoundGroup(file_data, group, stack, 1);
}

// AudioLoader::LoadFE on the way back from a match: bl LoadSoundGroup for the Nintendo and Next Level Games voices,
// which only the logos play
CALL_HOOK(0x80145F58, PlatAudio__LoadSoundGroup, samples_no_logo_voices)
CALL_HOOK(0x80145FCC, PlatAudio__LoadSoundGroup, samples_no_logo_voices)
bool samples_no_logo_voices(void *file_data, unsigned long group, unsigned long stack, bool from_disc)
{
    (void)file_data;
    (void)group;
    (void)stack;
    (void)from_disc;
    return 1;
}

ENTRY_HOOK(0x801C621C, 0x9421FFE0, PlatAudio__ReadEntireSampleFileIntoMemSync, samples_read_sync)
bool samples_read_sync(const char *file)
{
    (void)file;
    samples_asked = 1;
    return 1;
}

static void samples_front_read(void *file, void *to, unsigned size, unsigned long parameter)
{
    (void)to;
    (void)size;
    samples_front = (char *)parameter;
    samples_reading = 0;
    nlClose(file);
}

// AudioLoader::ReadEntireSampleFileIntoMem at the first logo
ENTRY_HOOK(0x801C6340, 0x9421FFE0, PlatAudio__ReadEntireSampleFileIntoMem, samples_read)
bool samples_read(const char *name)
{
    samples_asked = 1;
    // glResourceAlloc doesn't fail but stops the game, so never more than what's free
    unsigned long free = glx_GetFreeMemory();
    unsigned room = free > SAMPLES_ROOM ? free - SAMPLES_ROOM : 0;
    unsigned size = (room < SAMPLES_FRONT ? room : SAMPLES_FRONT) & ~(SAMPLES_CHUNK - 1);
    // On the retail disc the file isn't sorted, and its front has none of the groups the logos load
    void *file = size && packed_disc() ? nlOpen(name) : 0;
    if (file)
    {
        samples_mark = glResourceMark();
        char *to = glResourceAlloc(size, SAMPLES_GL_MEMORY);
        samples_front_size = size;
        samples_reading = 1;
        nlReadAsync(file, to, size, samples_front_read, (unsigned long)to);
    }
    return 1;
}

ENTRY_HOOK(0x801C6208, 0x806DB188, PlatAudio__IsEntireSampleFileInMem, samples_in_memory)
bool samples_in_memory(void)
{
    return samples_asked && !samples_reading;
}

// ARAMTransferHelper::sndPushGroupCallback: bl nlSeek and bl nlRead. Integers only, mid sound load
CALL_HOOK(0x801C66B4, nlSeek, samples_seek)
void samples_seek(void *file, unsigned at, unsigned long origin)
{
    samples_at = at;
    nlSeek(file, at, origin);
}

CALL_HOOK(0x801C66DC, nlRead, samples_read_chunk)
void samples_read_chunk(void *file, void *to, unsigned size)
{
    if (!samples_front || samples_at + size > samples_front_size)
    {
        ULTRA_EVENT("samples from disc", samples_at);
        nlRead(file, to, size);
        return;
    }
    ULTRA_EVENT("samples from memory", samples_at);
#ifdef GECKOKIT_DEBUG
    nlRead(file, to, size);
    for (unsigned i = 0; i < size / 4; i++)
    {
        ULTRA_ASSERT(((unsigned *)to)[i] == ((unsigned *)(samples_front + samples_at))[i]);
    }
#endif
    memcpy(to, samples_front + samples_at, size);
}

ENTRY_HOOK(0x801C6194, 0x9421FFF0, PlatAudio__PurgeSampleFileBuffer, samples_purge)
void samples_purge(void)
{
    samples_asked = 0;
    if (samples_front)
    {
        samples_front = 0;
        glResourceRelease(samples_mark);
    }
    PlatAudio__PurgeSampleFileBuffer();
}
