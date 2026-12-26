// The crash screen draws straight into both XFBs, since the graphics chip may be what crashed. It shows a page with
// the cats and after six seconds the details; no button moves it on, since reading the pads needs interrupts.
// crash_art.h comes from crash_art.py. Dolphin shows it only with the MMU on and XFB copies to RAM.

#include "crash_art.h"
#define CRASH_WIDTH 640
#define CRASH_HEIGHT 480                // the game shows 448; fill all 480 so nothing is left below
#define CRASH_LETTER 8                  // Spleen 8x16
#define CRASH_LETTER_HEIGHT 16
#define CRASH_LEFT 32                   // inside the TV safe area, 72 letters wide
#define CRASH_TOP 24
#define CRASH_CELL 24                   // letters per setting, three on a line
#define CRASH_SETTING_ROWS 7
#define CRASH_SECONDS 6                 // how long the kitties page shows
#define CRASH_TICKS 40500000u           // OSGetTick ticks per second
#define CRASH_BAND_TOP 12
#define CRASH_BAND_BOTTOM 62
#define MEM1_START 0x80000000u
#define MEM1_END 0x81800000u

typedef struct
{
    union
    {
        FIELD(0x00, unsigned, gpr[32]);
        FIELD(0x80, unsigned, cr);
        FIELD(0x84, unsigned, lr);
        FIELD(0x88, unsigned, ctr);
        FIELD(0x198, unsigned, srr0);
        FIELD(0x19C, unsigned, srr1);
    };
} OSContext;
typedef void (*OSErrorHandler)(unsigned short error, OSContext *context, unsigned dsisr, unsigned dar);
OSErrorHandler OSSetErrorHandler(unsigned short error, OSErrorHandler handler);
void main_Initialize(void);
void AIStopDMA(void);
int PADControlMotor(int pad, unsigned command);
extern unsigned short *glx_FrameBuffer[2];

static unsigned short *crash_xfb STATE;

// Each XFB pixel has its Y and, by turns, the Cb or Cr of its pair
static void crash_pixel(int x, int y, unsigned color)
{
    if (x >= 0 && y >= 0 && x < CRASH_WIDTH && y < CRASH_HEIGHT)
    {
        crash_xfb[y * CRASH_WIDTH + x] = (color >> 8 & 0xFF00) | ((x & 1 ? color : color >> 8) & 0xFF);
    }
}

static void crash_fill(int top, int bottom, unsigned color)
{
    for (int y = top; y < bottom; y++)
    {
        for (int x = 0; x < CRASH_WIDTH; x++)
        {
            crash_pixel(x, y, color);
        }
    }
}

static void crash_text(int x, int y, const char *text, unsigned color)
{
    for (; *text; text++, x += CRASH_LETTER)
    {
        if (*text <= ' ' || *text > '~')
        {
            continue;
        }
        const unsigned char *rows = CRASH_FONT[*text - ' '];
        for (int row = 0; row < CRASH_LETTER_HEIGHT; row++)
        {
            for (int column = 0; column < CRASH_LETTER; column++)
            {
                if (rows[row] & 0x80 >> column)
                {
                    crash_pixel(x + column, y + row, color);
                }
            }
        }
    }
}

static void crash_line(int row, int column, const char *text, unsigned color)
{
    crash_text(CRASH_LEFT + column * CRASH_LETTER, CRASH_TOP + row * CRASH_LETTER_HEIGHT, text, color);
}

// Scaled up, so the two XFB pixels sharing a Cb and Cr have the same color
static void crash_picture(int x, int y, const unsigned char *pixels, int width, int height, int scale)
{
    for (int row = 0; row < scale * height; row++)
    {
        for (int column = 0; column < scale * width; column++)
        {
            int color = pixels[row / scale * width + column / scale];
            if (color)
            {
                crash_pixel(x + column, y + row, CRASH_COLORS[color]);
            }
        }
    }
}

static const char *const crash_page_text[] = {"The game crashed. If all went right you can see a picture of my",
                                              "kitties, and you can help improve the game with a crash report!"};
static const char *const crash_page_bottom[] = {"The details come in a few seconds. Please take a photo of them",
                                                "and send it to us, so we know what to fix."};

static void crash_page(void)
{
    crash_fill(0, CRASH_HEIGHT, CRASH_BACKGROUND);
    crash_fill(CRASH_BAND_TOP, CRASH_BAND_BOTTOM, CRASH_BAND);
    crash_fill(CRASH_BAND_TOP - 2, CRASH_BAND_TOP, CRASH_BAND_EDGE);
    crash_fill(CRASH_BAND_BOTTOM, CRASH_BAND_BOTTOM + 2, CRASH_BAND_EDGE);
    int width = COUNT(CRASH_TITLE[0]), height = COUNT(CRASH_TITLE);
    crash_picture((CRASH_WIDTH - width) / 2 & ~1, (CRASH_BAND_TOP + CRASH_BAND_BOTTOM - height) / 2, CRASH_TITLE[0],
                  width, height, 1);
    for (int i = 0; i < COUNT(crash_page_text); i++)
    {
        crash_text(48, 84 + 20 * i, crash_page_text[i], CRASH_WHITE);
    }
    crash_picture(48, 144, CRASH_KITTIES[0], COUNT(CRASH_KITTIES[0]), COUNT(CRASH_KITTIES), 2);
    for (int i = 0; i < COUNT(crash_page_bottom); i++)
    {
        crash_text(48, 268 + 20 * i, crash_page_bottom[i], CRASH_WHITE);
    }
    crash_text(48, 396, CRASH_VERSION, CRASH_DIM);
}

// Our own string helpers instead of sprintf, since the game's state after a crash is unknown
static char *crash_copy(char *to, const char *text)
{
    while (*text)
    {
        *to++ = *text++;
    }
    *to = 0;
    return to;
}

static char *crash_hex(char *to, unsigned value)
{
    for (int shift = 28; shift >= 0; shift -= 4)
    {
        *to++ = "0123456789ABCDEF"[value >> shift & 15];
    }
    *to = 0;
    return to;
}

static char *crash_number(char *to, int value)
{
    if (value < 0)
    {
        *to++ = '-';
        value = -value;
    }
    if (value >= 10)
    {
        to = crash_number(to, value / 10);
    }
    *to++ = '0' + value % 10;
    *to = 0;
    return to;
}

// A menu text without its {clr:...} codes
static char *crash_wide(char *to, const unsigned short *text, char *end)
{
    bool code = 0;
    for (; *text && to < end; text++)
    {
        if (*text == '{' || *text == '}')
        {
            code = *text == '{';
        }
        else if (!code)
        {
            *to++ = *text < 0x80 ? *text : '?';
        }
    }
    *to = 0;
    return to;
}

static bool crash_in_memory(unsigned address)
{
    return address >= MEM1_START && address < MEM1_END;
}

static void crash_state(int row)
{
    char line[72], *at = crash_copy(line, "Screen ");
    BaseGameSceneManager *manager = GameSceneManager__s_pInstance;
    at = crash_in_memory((unsigned)manager) && manager->depth > 0 && manager->depth <= 32
             ? crash_number(at, manager->ids[manager->depth - 1]) : crash_copy(at, "none");
    GameInfoManager *info = g_pGameInfoManager;
    if (crash_in_memory((unsigned)info))
    {
        at = crash_number(crash_copy(at, "  mode "), info->mode);
        BasicGameInfo *match = info->mode >= 0 && info->mode < COUNT(info->infos) ? info->infos[info->mode] : 0;
        if (crash_in_memory((unsigned)g_pGame) && crash_in_memory((unsigned)match))
        {
            at = crash_number(crash_copy(at, "  match: teams "), match->teams[0]);
            at = crash_number(crash_copy(at, " "), match->teams[1]);
            crash_number(crash_copy(at, "  stadium "), match->stadium);
        }
    }
    crash_line(row, 0, line, CRASH_WHITE);
}

static void crash_settings(int row)
{
    int shown = 0, hidden = 0;
    for (int i = 0; i < S_COUNT; i++)
    {
        int value = ultra_value[i];
        if (!value)
        {
            continue;
        }
        if (shown == 3 * CRASH_SETTING_ROWS)
        {
            hidden++;
            continue;
        }
        const struct setting *setting = &setting_table[i];
        char cell[CRASH_CELL + 1], *end = cell + CRASH_CELL - 1;
        char *at = crash_wide(cell, setting->label, end);
        at = crash_copy(at, ":");
        if (value < setting->count)
        {
            crash_wide(at, setting->values[value], end);
        }
        crash_line(row + shown / 3, shown % 3 * CRASH_CELL, cell, CRASH_WHITE);
        shown++;
    }
    if (hidden)
    {
        char line[24];
        crash_copy(crash_number(crash_copy(line, "and "), hidden), " more");
        crash_line(row + CRASH_SETTING_ROWS, 0, line, CRASH_DIM);
    }
}

#ifdef GECKOKIT_DEBUG
static const char *crash_check STATE, *crash_check_file STATE;
static int crash_check_line STATE;

void crash_assert(const char *file, int line, const char *check)
{
    crash_check_file = file;
    crash_check_line = line;
    crash_check = check;
    ULTRA_EVENT(file, line);
    __builtin_trap();
}
#endif

static void crash_details(unsigned short error, OSContext *context, unsigned dsisr, unsigned dar)
{
    static const char *const names[] = {"SYSTEM RESET", "MACHINE CHECK", "DATA ACCESS", "INSTRUCTION ACCESS",
                                        "INTERRUPT", "ALIGNMENT", "PROGRAM"};
    char line[72], *at;
    crash_fill(0, CRASH_HEIGHT, CRASH_BACKGROUND);
    crash_line(0, 0, CRASH_VERSION, CRASH_DIM);
    at = crash_copy(line, error < COUNT(names) ? names[error] : "ERROR");
    at = crash_hex(crash_copy(at, " at "), context->srr0);
    crash_hex(crash_copy(at, ", address "), dar);
    crash_line(1, 0, line, CRASH_WHITE);
#ifdef GECKOKIT_DEBUG
    if (crash_check)
    {
        at = crash_number(crash_copy(crash_copy(line, crash_check_file), ":"), crash_check_line);
        crash_line(2, 0, line, CRASH_WHITE);
        crash_line(2, at - line + 1, crash_check, CRASH_WHITE);     // crash_pixel cuts it off at the edge
    }
#endif

    crash_line(3, 0, "Call stack", CRASH_DIM);
    crash_line(3, 12, "Registers", CRASH_DIM);
    unsigned frame = context->gpr[1];
    for (int i = 0; i < 9 && !(frame & 3) && crash_in_memory(frame) && crash_in_memory(frame + 4); i++)
    {
        frame = *(unsigned *)frame;
        if (!crash_in_memory(frame) || frame & 3)
        {
            break;
        }
        crash_hex(line, ((unsigned *)frame)[1]);
        crash_line(4 + i, 0, line, CRASH_WHITE);
    }
    for (int i = 0; i < 32; i++)
    {
        at = line;
        *at++ = 'r';
        *at++ = '0' + i / 10;
        *at++ = '0' + i % 10;
        *at++ = ' ';
        crash_hex(at, context->gpr[i]);
        crash_line(4 + i / 4, 12 + i % 4 * 14, line, CRASH_WHITE);
    }
    at = crash_hex(crash_copy(line, "LR "), context->lr);
    at = crash_hex(crash_copy(at, "  CR "), context->cr);
    at = crash_hex(crash_copy(at, "  SRR1 "), context->srr1);
    crash_hex(crash_copy(at, "  DSISR "), dsisr);
    crash_line(12, 12, line, CRASH_WHITE);

    crash_state(14);
    crash_line(16, 0, "Ultra menu, what isn't at its default", CRASH_DIM);
    crash_settings(17);
    crash_line(25, 0, "Please take a photo of this screen for your crash report.", CRASH_WHITE);
}

static void crash_wait(unsigned ticks)
{
    unsigned start = OSGetTick();
    while (OSGetTick() - start < ticks)
    {
    }
}

// Hangs without drawing on a second crash or before the game has its XFBs
static void crash_handler(unsigned short error, OSContext *context, unsigned dsisr, unsigned dar)
{
    static bool crashed STATE;
    if (crashed || !crash_in_memory((unsigned)glx_FrameBuffer[0]) || !crash_in_memory((unsigned)glx_FrameBuffer[1]))
    {
        for (;;)
        {
        }
    }
    crashed = 1;
    ULTRA_EVENT("crash", context->srr0);
    AIStopDMA();
    for (int i = 0; i < 2; i++)
    {
        crash_xfb = glx_FrameBuffer[i];
        crash_page();
        DCStoreRange(crash_xfb, CRASH_WIDTH * CRASH_HEIGHT * 2);
    }
    for (int pad = 0; pad < 4; pad++)
    {
        PADControlMotor(pad, 2);
    }
    crash_wait(CRASH_SECONDS * CRASH_TICKS);
    for (int i = 0; i < 2; i++)
    {
        crash_xfb = glx_FrameBuffer[i];
        crash_details(error, context, dsisr, dar);
        DCStoreRange(crash_xfb, CRASH_WIDTH * CRASH_HEIGHT * 2);
    }
    for (;;)
    {
    }
}

// main: bl Initialize, the game's first call
CALL_HOOK(0x80173534, main_Initialize, crash_install)
void crash_install(void)
{
    static const unsigned short errors[] = {1, 2, 3, 5, 6};     // machine check, data, instruction, alignment, program
    for (int i = 0; i < COUNT(errors); i++)
    {
        OSSetErrorHandler(errors[i], crash_handler);
    }
    main_Initialize();
}
