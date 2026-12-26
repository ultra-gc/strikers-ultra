// The Lost Palace: the unused Peach_Toad_Stadium as an eighth stadium in a friendly. It plays in The Palace's slot with
// only the world swapped, so the flyby, lighting and sounds are The Palace's. Its .glt is converted as it loads and its
// picture is The Palace's with our view painted in (lost_stadium.py), so it needs no changed files on the disc.
// The stadium select carousel holds seven pictures; the eighth is kept in stadium_spare.

#include "inflate.h"
#include "lost_stadium.h"

typedef struct
{
    union
    {
        FIELD(0x0C, void *, buffer);            // m_loadBuffer
        FIELD(0x14, unsigned long, size);       // mTextureSize
    };
} AsyncImage;
typedef struct
{
    union
    {
        BaseSceneHandler handler;
        FIELD(0x1C, AsyncImage *, images[7]);   // mImages
        FIELD(0x38, void *, temp);              // mTempTextureBuffer
        FIELD(0x3C, unsigned long, temp_size);  // mTempTextureBufferSize
        FIELD(0x44, int, index);                // mStadiumIndex
    };
} StadiumSelectSceneV2;
typedef struct
{
    union
    {
        FIELD(0x0C, unsigned long, string_count);  // LOCHeader::StringCount
    };
} LOCHeader;
typedef struct
{
    union
    {
        FIELD(0x00, LOCHeader *, file);         // m_pFile
        FIELD(0x04, void *, table);             // m_LookupTable
        FIELD(0x08, unsigned short *, first_string);  // m_FirstString
    };
} nlLocalization;
extern nlLocalization *g_pLocalization;

bool WorldManager__LoadWorld(const char *name, bool fe);
extern const char *g_szStadiumName[7];
// The crowd bundles are crowd/<name>_idle.glt and _happy.glt
extern char CrowdManager__instance[];
void CrowdManager__SetStadium(void *crowd, const char *name);
void glx_SetFog(int fog);
void StadiumSelectSceneV2__SceneCreated(StadiumSelectSceneV2 *scene);
void *StadiumSelectSceneV2__dt(StadiumSelectSceneV2 *scene, int flags);
void StadiumSelectSceneV2__ResetFromLeft(StadiumSelectSceneV2 *scene);
void StadiumSelectSceneV2__ResetFromRight(StadiumSelectSceneV2 *scene);
unsigned long GetStadiumStringID(int stadium);
void FEScrollText__SetDisplayMessage(void *ticker, unsigned long text);
void GameInfoManager__SetStadium(GameInfoManager *info, int stadium);
void AsyncImage__QueueLoad(AsyncImage *image, const char *path, bool blocking);
void AsyncImage__CopyFrom(AsyncImage *image, AsyncImage *from);
void AsyncImage__CopyFromBuffer(AsyncImage *image, void *buffer, int size);

// The fog the constructor gives a name with "palace" in it
#define STADIUM_PALACE_FOG 1
#define STADIUM_LOST 7
#define PALACE_PICTURE "fe/mainv2/targas/stadium_peach"
#define PICTURE_SIDE 256                // a CI8 picture in tiles of 8x4 after its header, then 256 RGB5A3 colors
#define PICTURE_HEADER 0x20
#define OPAQUE 0x8000                   // an RGB5A3 color without alpha
// Peach_Toad_Stadium.glt is in an older layout than glplatLoadTextureBundle reads, with headers of 0x10 bytes for
// the file and 0x18 for each texture where retail has 0x20 for both
#define OLD_BUNDLE_HEADER 0x10
#define OLD_TEXTURE_HEADER 0x18
#define TEXTURE_HEADER 0x20
#define BUNDLE_MAGIC 0x50544C47         // "PTLG"
// "LST1" and "LST2", in no .loc of the game
#define STADIUM_NAME_TEXT 0x4C535431
#define STADIUM_INFO_TEXT 0x4C535432

static const unsigned short stadium_name[] = u"THE LOST PALACE";
static const unsigned short stadium_info[] =
    u"LOCATION: MUSHROOM KINGDOM    FIELD TYPE: GRASS    THE FIRST PEACH STADIUM, LEFT UNUSED ON THE DISC";

bool stadium_lost STATE;
// The cursor on our carousel of eight
static int stadium_index STATE;
static void *stadium_spare STATE;
static bool stadium_old_bundle STATE;   // the texture bundle being loaded has the older layout

typedef struct
{
    unsigned hash, offset, size, pad;
} BundleEntry;                          // glTexBundleDict

static bool stadium_playing(void)
{
    return stadium_lost && friendly_match();
}

// WorldLoader::StartLoad: bl WorldManager::LoadWorld(g_szStadiumName[stadium], fe), its only call
CALL_HOOK(0x8019ABFC, WorldManager__LoadWorld, stadium_load_world)
bool stadium_load_world(const char *name, bool fe)
{
    bool lost = name == g_szStadiumName[STADIUM_PALACE] && stadium_playing();
    bool loaded = WorldManager__LoadWorld(lost ? "Peach_Toad_Stadium" : name, fe);
    if (lost)
    {
        ULTRA_EVENT("lost palace", loaded);
    }
    // BasicStadium picks the fog and crowd by name and has no entry for this world
    if (lost)
    {
        glx_SetFog(STADIUM_PALACE_FOG);
        CrowdManager__SetStadium(CrowdManager__instance, "the_palace");
    }
    return loaded;
}

static unsigned char *stadium_texel(unsigned char *texels, int x, int y)
{
    return texels + (y / 4 * (PICTURE_SIDE / 8) + x / 8) * 32 + y % 4 * 8 + x % 8;
}

// Whether a pixel belongs to the view: opaque, in the panel and LOST_MARGIN pixels in from the slanted frame
static bool stadium_inside(unsigned char *texels, const unsigned short *colors, int x, int y)
{
    if (x < LOST_PANEL_LEFT || x >= LOST_PANEL_RIGHT || y < LOST_PANEL_TOP || y >= LOST_PANEL_BOTTOM)
    {
        return 0;
    }
    for (int near = x - LOST_MARGIN; near <= x + LOST_MARGIN; near++)
    {
        if (near < 0 || near >= PICTURE_SIDE || !(colors[*stadium_texel(texels, near, y)] & OPAQUE))
        {
            return 0;
        }
    }
    return 1;
}

static bool stadium_no_more(Inflate *inflate)
{
    (void)inflate;
    return 0;
}

// Paints our view into The Palace's picture, using the palette entries the frame doesn't use
static void stadium_paint(unsigned char *picture)
{
    unsigned char *texels = picture + PICTURE_HEADER;
    unsigned short *colors = (unsigned short *)(texels + PICTURE_SIDE * PICTURE_SIDE);
    bool used[256] = {0};
    for (int y = 0; y < PICTURE_SIDE; y++)
    {
        for (int x = 0; x < PICTURE_SIDE; x++)
        {
            if (!stadium_inside(texels, colors, x, y))
            {
                used[*stadium_texel(texels, x, y)] = 1;
            }
        }
    }
    unsigned char free[256];
    int count = 0;
    for (int i = 0; i < 256; i++)
    {
        if (!used[i])
        {
            free[count++] = i;
        }
    }
    Inflate *stream = nlMalloc(sizeof(Inflate), 0x20, 1);
    unsigned char *pixels = nlMalloc(LOST_INSIDE, 0x20, 1);
    *stream = (Inflate){.in = lost_pixels, .in_end = lost_pixels + sizeof(lost_pixels), .more = stadium_no_more};
    bool whole = inflate(stream, pixels, LOST_INSIDE);
    ULTRA_ASSERT(whole && count >= COUNT(lost_colors));
    // If the picture isn't the one lost_stadium.py read, keep The Palace's
    if (whole && count >= COUNT(lost_colors))
    {
        for (int i = 0; i < COUNT(lost_colors); i++)
        {
            colors[free[i]] = lost_colors[i];
        }
        // No pixel's alpha changes, so stadium_inside gives the same answers: the free entries were only used inside,
        // where everything is opaque, and the view is opaque too
        int at = 0;
        for (int y = LOST_PANEL_TOP; y < LOST_PANEL_BOTTOM && at < LOST_INSIDE; y++)
        {
            for (int x = LOST_PANEL_LEFT; x < LOST_PANEL_RIGHT && at < LOST_INSIDE; x++)
            {
                if (stadium_inside(texels, colors, x, y))
                {
                    *stadium_texel(texels, x, y) = free[pixels[at++]];
                }
            }
        }
        DCStoreRange(picture, PICTURE_HEADER + PICTURE_SIDE * PICTURE_SIDE + sizeof(unsigned short) * 256);
    }
    nlFree(pixels);
    nlFree(stream);
}

// unpack.c calls these three for each read of glplatLoadTextureBundle. It reads a 0x20 byte header first: an old
// bundle has its first directory entry where retail has zeros.
static void stadium_bundle_header(const unsigned *header)
{
    stadium_old_bundle = header[0] == BUNDLE_MAGIC && (header[4] | header[5] | header[6] | header[7]);
}

// Then the directory, which in an old bundle starts at 0x10. Offsets are shifted so the game's seeks, which assume a
// retail header, land on the old textures, and sizes become the converted ones.
static void stadium_bundle_directory(void *file, BundleEntry *entries, unsigned size)
{
    nlSeek(file, OLD_BUNDLE_HEADER, 0);
    nlRead(file, entries, size);
    for (unsigned i = 0; i < size / sizeof(BundleEntry); i++)
    {
        entries[i].offset -= TEXTURE_HEADER - OLD_BUNDLE_HEADER;
        entries[i].size += TEXTURE_HEADER - OLD_TEXTURE_HEADER;
    }
}

// Then each texture, into the game's 0x40800 byte buffer, with its header padded to the retail size
static void stadium_bundle_texture(void *file, unsigned char *texture, unsigned size)
{
    unsigned grown = TEXTURE_HEADER - OLD_TEXTURE_HEADER;
    nlRead(file, texture, size - grown);
    memmove(texture + TEXTURE_HEADER, texture + OLD_TEXTURE_HEADER, size - TEXTURE_HEADER);
    memset(texture + OLD_TEXTURE_HEADER, 0, grown);
}

// StadiumSelectSceneV2::SceneCreated in its vtable. Behind the cursor, a carousel of eight has stadiums 4 to 7 where
// the game put 3 to 6.
VTABLE_HOOK(0x802AC104, StadiumSelectSceneV2__SceneCreated, stadium_select_created)
void stadium_select_created(StadiumSelectSceneV2 *scene)
{
    StadiumSelectSceneV2__SceneCreated(scene);
    AsyncImage **images = scene->images;
    unsigned long size = images[0]->size;
    stadium_index = 0;
    stadium_spare = nlMalloc(size, 0x20, 1);
    memcpy(stadium_spare, images[6]->buffer, size);
    AsyncImage__CopyFrom(images[6], images[3]);
    AsyncImage__CopyFrom(images[3], images[2]);
    AsyncImage__CopyFrom(images[2], images[0]);
    AsyncImage__QueueLoad(images[0], PALACE_PICTURE, 1);
    stadium_paint(images[0]->buffer);
}

VTABLE_HOOK(0x802AC0E8, StadiumSelectSceneV2__dt, stadium_select_destroyed)
void *stadium_select_destroyed(StadiumSelectSceneV2 *scene, int flags)
{
    nlFree(stadium_spare);
    stadium_spare = 0;
    return StadiumSelectSceneV2__dt(scene, flags);
}

// After the game turns its seven pictures, the spare goes in at the end and the picture that dropped off becomes the
// spare
static void stadium_turned(StadiumSelectSceneV2 *scene, int end)
{
    AsyncImage *image = scene->images[end];
    unsigned long size = scene->temp_size;
    AsyncImage__CopyFromBuffer(image, stadium_spare, size);
    memcpy(stadium_spare, scene->temp, size);
    bool on = scene->index == (stadium_index + 1) % 7;
    stadium_index = (stadium_index + (on ? 1 : 7)) % 8;
    scene->index = stadium_index;
    if (stadium_index == STADIUM_LOST)
    {
        ULTRA_EVENT("lost palace picked", stadium_index);
    }
}

// StadiumSelectSceneV2::Update as the carousel turns
CALL_HOOK(0x800D8964, StadiumSelectSceneV2__ResetFromLeft, stadium_reset_left)
CALL_HOOK(0x800D897C, StadiumSelectSceneV2__ResetFromLeft, stadium_reset_left)
void stadium_reset_left(StadiumSelectSceneV2 *scene)
{
    StadiumSelectSceneV2__ResetFromLeft(scene);
    stadium_turned(scene, 5);
}

CALL_HOOK(0x800D8958, StadiumSelectSceneV2__ResetFromRight, stadium_reset_right)
CALL_HOOK(0x800D8988, StadiumSelectSceneV2__ResetFromRight, stadium_reset_right)
void stadium_reset_right(StadiumSelectSceneV2 *scene)
{
    StadiumSelectSceneV2__ResetFromRight(scene);
    stadium_turned(scene, 6);
}

// The name of the stadium under the cursor
CALL_HOOK(0x800D8A94, GetStadiumStringID, stadium_select_name)
unsigned long stadium_select_name(int stadium)
{
    return stadium == STADIUM_LOST ? STADIUM_NAME_TEXT : GetStadiumStringID(stadium);
}

// The lost stadium's ticker line, since StadiumDescriptions has only seven
CALL_HOOK(0x800D8BC0, FEScrollText__SetDisplayMessage, stadium_select_ticker)
CALL_HOOK(0x800D8BD4, FEScrollText__SetDisplayMessage, stadium_select_ticker)
void stadium_select_ticker(void *ticker, unsigned long text)
{
    FEScrollText__SetDisplayMessage(ticker, stadium_index == STADIUM_LOST ? STADIUM_INFO_TEXT : text);
}

// The stadium A picks
CALL_HOOK(0x800D8C84, GameInfoManager__SetStadium, stadium_select_pick)
void stadium_select_pick(GameInfoManager *info, int stadium)
{
    stadium_lost = stadium_index == STADIUM_LOST;
    GameInfoManager__SetStadium(info, stadium_lost ? STADIUM_PALACE : stadium);
}

// SuperLoadingScene::SceneCreated: the stadium name on the loading screen
CALL_HOOK(0x800A7EF8, GetStadiumStringID, stadium_loading_name)
unsigned long stadium_loading_name(int stadium)
{
    return stadium == STADIUM_PALACE && stadium_playing() ? STADIUM_NAME_TEXT : GetStadiumStringID(stadium);
}

// nlLocalization::StringLookup: offset from m_FirstString in 16 bit units
struct stadium_string
{
    unsigned long hash;
    unsigned long offset;
};

static struct stadium_string stadium_found STATE;

// nlBSearch<nlLocalization::StringLookup>: the game's binary search, plus our two texts, at an offset from
// m_FirstString that wraps around
BRANCH_HOOK(0x8009CE3C, 0x80C30000, stadium_lookup)
struct stadium_string *stadium_lookup(const unsigned long *key, struct stadium_string *table, int count)
{
    const unsigned short *ours = *key == STADIUM_NAME_TEXT ? stadium_name
                               : *key == STADIUM_INFO_TEXT ? stadium_info : 0;
    if (ours)
    {
        stadium_found.hash = *key;
        stadium_found.offset = (unsigned long)((const char *)ours - (const char *)g_pLocalization->first_string) >> 1;
        return &stadium_found;
    }
    int high = count - 1;
    int low = -1;
    while (high - low > 1)
    {
        int middle = (high + low) / 2;
        if (table[middle].hash > *key)
        {
            high = middle;
        }
        else
        {
            low = middle;
        }
    }
    if (table[high].hash == *key)
    {
        return &table[high];
    }
    return low != -1 && table[low].hash == *key ? &table[low] : 0;
}

const unsigned short *loc_string(unsigned long id)
{
    nlLocalization *loc = g_pLocalization;
    struct stadium_string *found = loc->table ? stadium_lookup(&id, loc->table, (int)loc->file->string_count) : 0;
    return found ? loc->first_string + found->offset : 0;
}
