// Match helpers the features share. Included before the features.

#ifdef GECKOKIT_DEBUG
#define TEST_EVENTS 64
struct
{
    const char *event;
    int value;
} test_events[TEST_EVENTS] STATE;
unsigned test_event_count STATE;

void test_event(const char *event, int value)
{
    test_events[test_event_count % TEST_EVENTS].event = event;
    test_events[test_event_count % TEST_EVENTS].value = value;
    test_event_count++;
}

// Checks the settings table once, and logs the free memory in the game's heap when play starts (as MEMORY INFO shows
// it)
static void test_frame(void)
{
    static bool checked STATE;
    if (!checked)
    {
        check_settings();
        checked = 1;
    }
    static int last_state STATE;
    int state = g_pGame ? g_pGame->state : -1;
    if (state == GS_GAMEPLAY && last_state != GS_GAMEPLAY)
    {
        test_event("free", MemoryAllocator__TotalFreeMemory(&StandardAllocator));
    }
    last_state = state;
}
#endif

// Not the demo or Strikers 101, which stay stock
static bool ultra_match(void)
{
    GameInfoManager *info = g_pGameInfoManager;
    return info && info->mode != GM_DEMO && !info->strikers_101;
}

static bool friendly_match(void)
{
    GameInfoManager *info = g_pGameInfoManager;
    return info && info->mode == GM_FRIENDLY && !info->strikers_101 && !g_e3_Build;
}

// Seconds of play since the last call. A clock that went back or jumped (a new match) counts as no time.
static float play_time(float *last)
{
    Clock *clock = g_pGame->clock;
    float now = clock ? clock->timer : 0.0f;
    float dt = now - *last;
    *last = now;
    return dt < 0.0f || dt > 1.0f ? 0.0f : dt;
}

// A bit per side: home 1, away 2
static int human_sides(void)
{
    int sides = 0;
    for (int pad = 0; pad < 4; pad++)
    {
        int side = GameInfoManager__GetPlayingSide(g_pGameInfoManager, pad);
        if (side == 0 || side == 1)
        {
            sides |= 1 << side;
        }
    }
    return sides;
}

static const nlVector3 vector_zero = {0.0f, 0.0f, 0.0f};

// Captain first, goalie last
static cPlayer *side_player(int side, int i)
{
    cTeam *team = g_pTeams[side];
    return team ? team->players[i] : 0;
}

// For hooks in the middle of game functions, which must leave the float registers alone
static unsigned *float_word(float *f)
{
    return (unsigned *)f;
}

#define STICK_DEAD_ZONE 0x3E99999A      // 0.3 as its bits, cAIPad::GetMovementStickMagnitude

// The corner a side's humans pick with the stick, rotated by turn: 1 the +y half, 0 the other. The stick has to be
// at least 22.5 degrees off the line to the kicker.
enum { CORNER_NONE = -1, CORNER_NO_HUMAN = -2 };
static int humans_corner(int side, unsigned short turn)
{
    bool human = 0;
    for (int pad = 0; pad < 4; pad++)
    {
        if (GameInfoManager__GetPlayingSide(g_pGameInfoManager, pad) != side)
        {
            continue;
        }
        human = 1;
        cGlobalPad *global = cPadManager__m_aPads[pad];
        if (global && (int)*float_word(&global->magnitude) > STICK_DEAD_ZONE)
        {
            unsigned short direction = (unsigned short)(turn + global->angle);
            unsigned short aside = direction & 0x7FFF;
            if (aside >= 0x1000 && aside <= 0x7000)
            {
                return direction < 0x8000;
            }
        }
    }
    return human ? CORNER_NONE : CORNER_NO_HUMAN;
}

static int humans_on_side(int side)
{
    int count = 0;
    for (int pad = 0; pad < 4; pad++)
    {
        count += GameInfoManager__GetPlayingSide(g_pGameInfoManager, pad) == side;
    }
    return count;
}

// Ends the match like a goal at the final whistle. Must run before DispatchEventsTask (priority 0x14, ours 0xD) so the
// stats and the presentation see the winning goal.
static bool match_end_at_goal(void)
{
    Clock *clock = g_pGame->clock;
    float end = g_pGame->duration;
    if (clock->timer < end)
    {
        clock->timer = end;
        return 1;
    }
    return 0;
}

// Not inlined, so the floats are loaded right before the call every time
__attribute__((noinline)) static void play_sound(const char *name)
{
    Audio__PlayWorldSFXbyStr(name, 100.0f, -1.0f, 0, 1, 0, 0, 0);
}

static void play_effect(const char *name, const nlVector3 *at)
{
    void *group = fxGetGroup(name);
    void *effect = group ? EmissionManager__Create(group, 0) : 0;
    if (effect)
    {
        EmissionController__SetPosition(effect, at);
    }
}
