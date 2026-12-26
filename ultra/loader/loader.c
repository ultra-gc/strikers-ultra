// boot.dol's program. It boots the disc in the drive and patches in our payload, which sits at the end of this DOL, so
// the mod ships as one file next to an unmodified disc. geckokit's loader helpers do the work: the drive, the
// apploader, cards, Wii mode, video and pads. It can also boot an image of the game from an SD card over SPI, the
// Wii's SD slot or a USB drive (the game then reads it through features/image.c), or from a GC Loader's card, which the
// drive serves as the disc. With no disc or the wrong one it shows a page that waits for the disc, and with B, X, Y or
// Z held at the start a page before the game. The pages are drawn like the Ultra menu. Built by ultra/boot_dol.py.

#include "base.c"
#include "screen.h"                     // from boot_dol.py: game ID, folder, name, version, letters and colors
#include "drive.c"
#include "storage.c"
#include "dol.c"
#include "fat.c"
#include "wii.c"
#include "boot.c"
#include "pad.c"
#include "video.c"
#include "canvas.c"
#include "menu.c"

#define PAD_MENU (PAD_B | PAD_X | PAD_Y | PAD_Z)  // held, they open the menu; not A or START, which start the DOL
// Laid out like the Ultra menu: dark bands above and below a lit panel
#define BAND_BOTTOM 100                 // the top band, with the mod's name
#define PANEL_BOTTOM 378                // the panel with the page's title and its rows, then the bottom band
#define PANEL_MIDDLE_Y 239
#define PANEL_REACH_X 360               // where the light has faded to the edge's color, from the middle
#define PANEL_REACH_Y 220
#define NAME_MIDDLE 52
#define HEADING_TOP 128
#define ROWS_TOP 196
#define ROW_PITCH 44
#define BAR_HEIGHT 40                   // the chosen row's dark bar, from the left edge to past its text
#define BAR_PAST 48
#define BAR_LEAN 20                     // its right end leans this far over its height
#define LINE_LEFT 48
#define LINE_TOP 386                    // the lines in the bottom band
#define LINE_PITCH 19
#define HINT_TOP 452
#define HINT_BUTTON 4                   // the button above the text
#define HINT_TEXT 28                    // right of the button
#define VERSION_TOP 458

enum
{
    NO_DISC,
    WRONG_DISC,
    CHANGED_GAME,
    NO_ACCESS,
    READY,
};

// What the pages call each of STORAGES
static const char* const STORAGE_NAMES[] = {"the Wii's SD card",     "the USB drive",         "the SD card in SP2",
                                            "the SD card in slot B", "the SD card in slot A", "the SD card in SP1",
                                            "the GC Loader's SD card"};
_Static_assert(sizeof(STORAGE_NAMES) / sizeof(STORAGE_NAMES[0]) == STORAGE_COUNT, "a name for each storage");

static const Size TITLE = {TITLE_LETTERS, TITLE_PIXELS, TITLE_CELL, TITLE_CAP_TOP, TITLE_CAP_HEIGHT, SCREEN_OUTLINE};
static const Size ROW = {ROW_LETTERS, ROW_PIXELS, ROW_CELL, ROW_CAP_TOP, ROW_CAP_HEIGHT, SCREEN_OUTLINE};
static const Size TEXT = {TEXT_LETTERS, TEXT_PIXELS, TEXT_CELL, TEXT_CAP_TOP, TEXT_CAP_HEIGHT, SCREEN_OUTLINE};
static const Size SMALL = {SMALL_LETTERS, SMALL_PIXELS, SMALL_CELL, SMALL_CAP_TOP, SMALL_CAP_HEIGHT, SCREEN_OUTLINE};

// The bands, the panel lit from its middle, the mod's name and the page's title
static void backdrop(const char* const title)
{
    fill(0, 0, XFB_WIDTH, BAND_BOTTOM, SCREEN_BAND);
    fill(0, PANEL_BOTTOM, XFB_WIDTH, XFB_HEIGHT, SCREEN_BAND);
    for (int y = BAND_BOTTOM; y < PANEL_BOTTOM; ++y)
    {
        const int dy = y - PANEL_MIDDLE_Y;
        for (int x = 0; x < XFB_WIDTH; ++x)
        {
            const int dx = x - XFB_WIDTH / 2;
            const int far =
                dx * dx * 255 / (PANEL_REACH_X * PANEL_REACH_X) + dy * dy * 255 / (PANEL_REACH_Y * PANEL_REACH_Y);
            CANVAS[y * XFB_WIDTH + x] = mix(SCREEN_PANEL_EDGE, SCREEN_PANEL_MIDDLE, far < 255 ? 255 - far : 0);
        }
    }
    words_middle(&TITLE, NAME, NAME_MIDDLE - TITLE.cap_height / 2, SCREEN_GOLD, SCREEN_GOLD);
    words_middle(&ROW, title, HEADING_TOP, SCREEN_WHITE, SCREEN_WHITE);
}

// A row in the middle, on the dark bar with its words in orange when chosen
static void row_draw(const char* const text, const int top, const bool chosen)
{
    const int width = words_width(&ROW, text), left = (XFB_WIDTH - width) / 2;
    if (chosen)
    {
        const int bar_top = top + ROW.cap_height / 2 - BAR_HEIGHT / 2;
        for (int y = 0; y < BAR_HEIGHT; ++y)
        {
            fill(0, bar_top + y, left + width + BAR_PAST + BAR_LEAN * (BAR_HEIGHT - y) / BAR_HEIGHT, bar_top + y + 1,
                 SCREEN_BAR);
        }
    }
    const u32 color = chosen ? SCREEN_ORANGE : SCREEN_WHITE;
    words(&ROW, text, left, top, color, color);
}

// A page: its title, its rows with the cursor on row, and in the bottom band its lines and the hint, or status in the
// hint's place
static void page_draw(const char* const title, const char* const* const lines, const int count,
                      const char* const* const rows, const int row_count, const int row, const char* const status)
{
    backdrop(title);
    for (int i = 0; i < row_count; ++i)
    {
        row_draw(rows[i], ROWS_TOP + i * ROW_PITCH, i == row);
    }
    for (int i = 0; i < count; ++i)
    {
        words(&TEXT, lines[i], LINE_LEFT, LINE_TOP + i * LINE_PITCH, SCREEN_WHITE, SCREEN_WHITE);
    }
    if (status)
    {
        words_middle(&TEXT, status, HINT_TOP, SCREEN_GOLD, SCREEN_GOLD);
    }
    else
    {
        static const char PICK[] = "Pick";
        const int x = (XFB_WIDTH - HINT_TEXT - words_width(&TEXT, PICK)) / 2;
        picture(WHOLE(BUTTON_A), x, HINT_TOP - HINT_BUTTON);
        words(&TEXT, PICK, x + HINT_TEXT, HINT_TOP, SCREEN_WHITE, SCREEN_WHITE);
    }
    words(&SMALL, VERSION, XFB_WIDTH - LINE_LEFT - words_width(&SMALL, VERSION), VERSION_TOP, SCREEN_VERSION,
          SCREEN_VERSION);
    present();
}

// The page's rows: the first starts the game or looks again, the last goes back; without access only the way back
static int page_rows(const int page, const char* rows[2])
{
    int count = 0;
    if (page != NO_ACCESS)
    {
        rows[count++] = page == READY ? "Start!" : "Try again";
    }
    rows[count++] = !stub_there() ? "Restart" : s_wii ? "Back to the Homebrew Channel" : "Back to Swiss";
    return count;
}

// The page with the cursor on row, and status in place of the hint if there is one
static void screen_draw(const int page, const int row, const char* const status)
{
    static const char* const TITLES[] = {"NO DISC", "WRONG DISC", "CHANGED GAME", "NO ACCESS", "READY!"};
    static char found[] = "The drive has ??????.";
    static char other[] = "The card has ??????.";
    static char ready[64];
    // No disc: the text depends on why no image on a card was used (fat.c)
    static const char* const NO_IMAGE[][2] = {
        {"The disc couldn't be read.", "Put the disc in, or the game on an SD card."},
        {"The game's image is compressed.", "Ultra needs it uncompressed."},
        {other, 0},
        {"The game's image was changed by another mod.", "Ultra needs a clean copy."},
        {"The game's image is cut off: files are missing.", "Copy it again."},
        {"The game's image is in too many pieces.", "Copy it to an emptier card."},
    };
    static const char* LINES[][2] = {
        {0, 0},
        {found, 0},
        {"The game on this disc has been changed.", 0},
        {"The Homebrew Channel kept the drive closed.", "Put meta.xml next to boot.dol."},
        {0, 0},
    };
    for (int i = 0; i < ID_SIZE; ++i)
    {
        const u8 letter = DISC_ID[i], image = s_image_other[i];
        found[14 + i] = letter >= ' ' && letter <= '~' ? letter : '?';
        other[sizeof(other) - 8 + i] = image >= ' ' && image <= '~' ? image : '?';
    }
    LINES[NO_DISC][0] = NO_IMAGE[s_image_problem][0];
    LINES[NO_DISC][1] = NO_IMAGE[s_image_problem][1];
    const char* const place = s_storage ? STORAGE_NAMES[s_storage - STORAGES] : 0;
    put(place ? put(put(ready, "Found the game on "), place) : put(ready, "Found the game disc"), "!");
    LINES[READY][0] = ready;
    const char* lines[3] = {LINES[page][0], LINES[page][1]};
    int count = LINES[page][1] ? 2 : 1;
    if (page != READY && page != NO_ACCESS)
    {
        lines[count++] = NEEDED;
    }
    const char* rows[2];
    page_draw(TITLES[page], lines, count, rows, page_rows(page, rows), row, status);
}

// Shows the page until the player picks the first row, or a disc goes in on a page about a missing game. The last row
// and RESET leave; RESET only on a GameCube, since on a Wii it goes to IOS.
static void screen_menu(const int page)
{
    const bool drive = page == NO_DISC || page == WRONG_DISC;
    const char* rows[2];
    const int last = page_rows(page, rows) - 1;
    int row = 0;
    Menu menu;
    menu_start(&menu, drive);
    screen_draw(page, row, 0);
    for (;;)
    {
        menu_tick(&menu);
        if (menu_reset(&menu))
        {
            leave();
        }
        const int moved = menu_row(&menu, row, last);
        if (moved != row)
        {
            row = moved;
            screen_draw(page, row, 0);
        }
        if (menu.pressed & (PAD_A | PAD_START))
        {
            if (row == last)
            {
                leave();
            }
            break;
        }
        if (drive && menu_game_in(&menu, drive))
        {
            break;
        }
    }
    screen_draw(page, row, page == READY ? "Here we go!" : "Looking for the game...");
}

// Finds the game, on a card or in the drive; READY with the game's first 32 bytes at DISC_ID, or the page for what's
// wrong
static int boot_find(void)
{
    storage_close();
    s_storage = 0;
    memset(&s_runs, 0, sizeof(s_runs));
    memset(s_found, 0, sizeof(s_found));
    s_image_problem = IMAGE_NONE;
    // Try an image on a card first, like Deluxe, so the drive is left alone when there is one
    s_iso = iso_find();
    // A GC Loader serves an image on its own card as the disc
    const bool mapped = s_iso && s_storage->provider == &GC_LOADER;
    if (mapped && !gc_loader_map())
    {
        problem(IMAGE_PIECES);
        return NO_DISC;
    }
    s_iso = s_iso && !mapped;
    s_runs.count = s_iso ? s_runs.count : 0;
    if (s_iso ? !disc_read(DISC_ID, 32, 0) : !drive_start(mapped))
    {
        return NO_DISC;
    }
    // Check before running the apploader, as another game's may load over anything
    return same_id() ? READY : WRONG_DISC;
}

// Loads the game found and starts it with the payload; returns the page for what went wrong
static int boot_start(void)
{
    void* const entry = game_load();
    if (!entry)
    {
        return NO_DISC;
    }
    if (!payload_apply())
    {
        return CHANGED_GAME;
    }
    handoff_give();
    if (s_iso)
    {
        storage_close();
    }
    if (s_wii)
    {
        usb_close();
        usb_hand_over();
    }
    screen_hide();
    game_start(entry);
    return NO_DISC;
}

void boot(void)
{
    s_wii = wii_mode();
    if (s_wii && !wii_open())
    {
        s_si = SI_WII;
        screen_menu(NO_ACCESS);
    }
    if (s_wii)
    {
        wii_start();
        usb_forget();
    }
    AI_CONTROL = 0;                     // resets the DSP, which a libogc program (Swiss, the HBC) leaves half set up
    // Held at the start or while looking for the game, PAD_MENU opens the menu
    bool asked = pad_buttons() & PAD_MENU;
    for (int page = boot_find();; asked = 0)
    {
        asked = asked || pad_buttons() & PAD_MENU;
        if (asked || page != READY)
        {
            screen_menu(page);
            page = page == READY ? READY : boot_find();
        }
        if (page == READY)
        {
            page = boot_start();
        }
    }
}
