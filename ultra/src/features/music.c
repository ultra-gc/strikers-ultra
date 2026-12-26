// The DARK menu music plays the unused Dark_2 streams in place of the title, menu and cup music. The game looks up a
// stream's path by name each time it starts one (StreamTrack::QueueStream), so swapping the path is enough.

// StreamNames.txt as loaded by the TrackManager (not in the decompilation)
typedef struct
{
    unsigned long hash;
    const char *path;
} StreamName;
typedef struct
{
    union
    {
        FIELD(0x0C, StreamName *, names);
        FIELD(0x10, unsigned long, count);
    };
} TrackManager;
extern TrackManager *g_pTrackManager;
extern unsigned long FEMusic__mCurrentFEStreamHash;
unsigned long nlStringLowerHash(const char *name);
void AudioLoader__StartFEStream(const char *name, bool loop, const char *track);

// Paths relative to audio/data/streams/
static const struct
{
    const char *name;
    const char *path;
} music_names[] = {
    // PlayFETitleMusicWithFade
    {"FE_Main_Title_With_Fade_In", "FE/Title/Dark_2_Title_32k.idsp"},
    // Main menu, options and Ultra menu (PlayFEMenuMusic)
    {"FE_Main_Options", "FE/Options/Dark_2_Options_32k.idsp"},
    // Between cup matches
    {"FE_Cup_Battle", "FE/Cup Mode/Dark_2_Cup_32k.idsp"},
    {"FE_Cup_Super", "FE/Cup Mode/Dark_2_Cup_32k.idsp"},
    {"FE_Custom", "FE/Cup Mode/Dark_2_Cup_32k.idsp"},
};

static const char *music_stock[COUNT(music_names)] STATE;

// Restarts the stream playing now with its new file; the title music changes the next time it plays
static void music_apply(bool dark)
{
    StreamName *names = g_pTrackManager->names;
    unsigned long count = g_pTrackManager->count;
    for (int i = 0; i < COUNT(music_names); i++)
    {
        unsigned long hash = nlStringLowerHash(music_names[i].name);
        for (unsigned long entry = 0; entry < count; entry++)
        {
            if (names[entry].hash != hash)
            {
                continue;
            }
            const char **path = &names[entry].path;
            if (dark && !music_stock[i])
            {
                music_stock[i] = *path;
                *path = music_names[i].path;
            }
            else if (!dark && music_stock[i])
            {
                *path = music_stock[i];
                music_stock[i] = 0;
            }
            else
            {
                break;
            }
            if (FEMusic__mCurrentFEStreamHash == hash)
            {
                AudioLoader__StartFEStream(music_names[i].name, 1, "FE");
            }
            break;
        }
    }
}

// g_pTrackManager is set up at audio init, before the save is read
void music_frame(void)
{
    static bool dark STATE;
    if (g_pTrackManager && (ultra_value[S_MENU_MUSIC] != 0) != dark)
    {
        dark = !dark;
        music_apply(dark);
    }
}
