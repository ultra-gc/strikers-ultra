// Red cards: a foul (the game's kind, which gives the fouled side an item) books the fouler, and a red sends him off
// for 15 seconds of match time. A player who is off is frozen as in a Super Strike, has no collisions, isn't drawn and
// stands behind his own goal. The penalties and last man standing use the same bench. The hooks run mid-function, so
// they use integers only.

typedef struct
{
    union
    {
        FIELD(0x04, cFielder *, fouler);        // pFouler
        FIELD(0x08, cFielder *, foulee);        // pFoulee
        FIELD(0x0C, float, worth);              // fPenaltyWorth, IncrementPowerupMeter's argument
    };
} PenaltyData;
typedef struct
{
    union
    {
        FIELD(0x8C, cCharacter *, character);   // m_pAICharacter
    };
} PhysicsCharacter;
typedef struct
{
    union
    {
        FIELD(0x00, bool, visible);             // mVisible, which Grab sets every frame
    };
} DrawableCharacter;

bool PhysicsCharacter__SetContactInfo(PhysicsCharacter *physics, void *contact, void *other, bool first);
void DrawableCharacter__Grab(DrawableCharacter *drawable, cCharacter *character);
void EmitUnFreeze(cPlayer *player);
void cFielder__CleanUpAction(cFielder *fielder);
void cFielder__InitActionPostWhistle(cFielder *fielder);
void cCharacter__ResetEffects(cCharacter *character);
void cCharacter__EndBlur(cCharacter *character);
void cFielder__EndDesire(cFielder *fielder, bool check_timer);

enum { CARDS_TWO_YELLOWS = 1, CARDS_STRAIGHT_RED = 2 };
enum { CARDS_NONE, CARDS_SENDING, CARDS_OFF };

// In milliseconds of the match clock
#define CARDS_SEND_MS 1000
#define CARDS_OFF_MS 15000
#define CARDS_DAZE_MS 2000

static char cards_fouled[8] STATE;
static char cards_yellow[8] STATE;
static char cards_phase[8] STATE;
static int cards_left[8] STATE;
static int cards_daze[8] STATE;
static int cards_off_count STATE;
static int cards_last_ms STATE;
// Benched by the penalties or last man standing
static bool cards_benched[8] STATE;
static int cards_bench_count STATE;
// Behind his own goal, outside the end wall (x 20.6) and out of reach of item blasts
static nlVector3 cards_park[8] STATE;

// Four per side, in the order of g_pTeams
static cFielder *cards_fielder(int i)
{
    ULTRA_ASSERT(i >= 0 && i < 8);
    return (cFielder *)g_pCharacters[i];
}

static int cards_index(const void *fielder)
{
    for (int i = 0; i < 8; i++)
    {
        if (fielder && g_pCharacters[i] == fielder)
        {
            return i;
        }
    }
    return -1;
}

static int cards_away_index(const void *fielder)
{
    if (!cards_off_count && !cards_bench_count)
    {
        return -1;
    }
    int i = cards_index(fielder);
    return i >= 0 && (cards_phase[i] == CARDS_OFF || cards_benched[i]) ? i : -1;
}

static bool cards_is_away(const void *fielder)
{
    return cards_away_index(fielder) >= 0;
}

// Sent off, being sent off or benched; other features leave these players alone
bool cards_held(const void *fielder)
{
    int i = cards_index(fielder);
    return i >= 0 && (cards_phase[i] != CARDS_NONE || cards_benched[i]);
}

static bool cards_active(void)
{
    int mode = ultra_value[S_RED_CARDS];
    return (mode == CARDS_TWO_YELLOWS || mode == CARDS_STRAIGHT_RED) && g_pGame && ultra_match();
}

static bool cards_in_play(void)
{
    int state = g_pGame->state;
    return (state == GS_GAMEPLAY || state == GS_OVERTIME) && !penalties_on;
}

// The match clock stops at a goal, a kickoff and the pause
static int cards_clock_ms(void)
{
    Clock *clock = g_pGame->clock;
    return clock ? (int)(clock->timer * 1000.0f) : 0;
}

// Not inlined, or GCC keeps 1.0 or 0.0 in f31 for the next use
__attribute__((noinline)) static void cards_freeze(cFielder *fielder)
{
    cFielder__SetFrozen(fielder, 1.0f);
}

__attribute__((noinline)) static void cards_thaw(cFielder *fielder)
{
    cFielder__SetFrozen(fielder, 0.0f);
}

static float cards_net_x(cFielder *fielder)
{
    return fielder->player.team->net->location.x;
}

// A Super Strike's cut scene freezes and unfreezes everyone, so nobody leaves or comes back during it
static bool cards_strike_on(void)
{
    cPlayer *owner = g_pBall->owner;
    return g_pGame->captain_strike
           || (owner && owner->character.class_type == CLASS_FIELDER
               && ((cFielder *)owner)->action == ACTION_SHOOT_TO_SCORE);
}

// Moves a human's pad to a free teammate, as cPlayer::SwapController does
static void cards_hand_over(cFielder *fielder)
{
    void *pad = fielder->player.pad;
    cTeam *team = fielder->player.team;
    if (!pad || !team)
    {
        return;
    }
    for (int k = 0; k < 4; k++)
    {
        cFielder *mate = team->intercepters[k];
        if (mate && mate != fielder && !mate->player.pad && !cards_is_away(mate))
        {
            cPlayer__SetAIPad(&mate->player, pad);
            cPlayer__SetAIPad(&fielder->player, 0);
            return;
        }
    }
}

// Nobody is sent off with the ball, while shooting a Super Strike or while a teammate is off
static bool cards_can_go(int i)
{
    cFielder *fielder = cards_fielder(i);
    if (fielder->player.ball || g_pBall->owner == &fielder->player || fielder->action == ACTION_SHOOT_TO_SCORE)
    {
        return 0;
    }
    int first = i & ~3;
    int on_pitch = 0;
    for (int j = first; j < first + 4; j++)
    {
        if (cards_phase[j] == CARDS_OFF)
        {
            return 0;
        }
        on_pitch += !cards_benched[j];
    }
    // In last man standing the last player stays
    return on_pitch > 1;
}

// Does to a fielder what the freeze shell and the kickoff do
static void cards_park_away(int i)
{
    cFielder *fielder = cards_fielder(i);
    if (g_pBall->pass_target == &fielder->player)
    {
        cBall__ClearPassTarget(g_pBall);
    }
    cFielder__CleanUpPowerupEffect(fielder);
    cCharacter__ResetEffects(&fielder->player.character);
    cCharacter__EndBlur(&fielder->player.character);
    cFielder__CleanUpAction(fielder);
    cFielder__InitActionPostWhistle(fielder);
    cards_freeze(fielder);
    cards_park[i].x = cards_net_x(fielder) * 1.6f;
    cards_park[i].y = 0.0f;
    cards_park[i].z = 0.0f;
    cFielder__SetPosition(fielder, &cards_park[i]);
    cCharacter__SetVelocity(&fielder->player.character, &vector_zero);
}

static void cards_send_off(int i)
{
    cFielder *fielder = cards_fielder(i);
    ULTRA_EVENT("sent off", i);
    cards_hand_over(fielder);
    play_effect("explosion_smoke", &fielder->player.character.position);
    cards_park_away(i);
    cards_daze[i] = 0;
    cards_phase[i] = CARDS_OFF;
    cards_left[i] = CARDS_OFF_MS;
    cards_off_count++;
}

static void cards_put_back(int i, const nlVector3 *spot, unsigned short facing)
{
    cFielder *fielder = cards_fielder(i);
    cFielder__SetPosition(fielder, spot);
    cCharacter__SetVelocity(&fielder->player.character, &vector_zero);
    cCharacter__SetFacingDirection(&fielder->player.character, facing);
    cPlayer__ResetDesiredDirections(&fielder->player, facing);
    cFielder__CleanUpAction(fielder);
    cards_thaw(fielder);
    cFielder__EndDesire(fielder, 0);
}

// At the halfway line on the side away from the ball
static void cards_return(int i, bool in_play)
{
    cFielder *fielder = cards_fielder(i);
    nlVector3 spot;
    cards_phase[i] = CARDS_NONE;
    cards_off_count--;
    cards_yellow[i] = 0;
    // 0x4000 faces +y
    bool ball_plus_y = g_pBall->position.y >= 0.0f;
    unsigned short facing = ball_plus_y ? 0x4000 : 0xC000;
    spot.x = cards_net_x(fielder) * 0.1f;
    spot.y = ball_plus_y ? -10.6f : 10.6f;
    spot.z = 0.0f;
    cards_put_back(i, &spot, facing);
    play_effect("explosion_smoke", &spot);
    if (in_play)
    {
        play_sound("CROWDSFX_EVENT_CLAP_SMALL");
    }
}

// Benches a player and leaves his pad with him. A player who is off moves to the bench, or cards_stop would bring
// him back.
void cards_bench(const void *fielder)
{
    int i = cards_index(fielder);
    if (i < 0 || cards_benched[i])
    {
        return;
    }
    if (cards_phase[i] == CARDS_OFF)
    {
        cards_phase[i] = CARDS_NONE;
        cards_off_count--;
        cards_yellow[i] = 0;
    }
    else
    {
        cards_park_away(i);
    }
    cards_benched[i] = 1;
    cards_bench_count++;
}

void cards_unbench(const void *fielder, const nlVector3 *spot, unsigned short facing)
{
    int i = cards_index(fielder);
    if (i < 0 || !cards_benched[i])
    {
        return;
    }
    cards_benched[i] = 0;
    cards_bench_count--;
    cards_put_back(i, spot, facing);
}

bool cards_benched_now(const void *fielder)
{
    int i = cards_index(fielder);
    return i >= 0 && cards_benched[i];
}

void cards_keep_off(cFielder *fielder)
{
    if (g_pBall->pass_target == &fielder->player)
    {
        cBall__ClearPassTarget(g_pBall);
    }
    cards_hand_over(fielder);
}

// Each player gets his own spot: two bodies in one place make a NaN in the physics that spreads to the ball
void cards_unbench_on_own_half(cFielder *fielder)
{
    nlVector3 spot = {cards_net_x(fielder) * 0.5f, 4.0f * (float)(cards_index(fielder) % 4 - 1), 0.0f};
    cards_unbench(fielder, &spot, fielder->player.character.facing);
}

static void cards_clear_bench(void)
{
    for (int i = 0; i < 8; i++)
    {
        cards_benched[i] = 0;
    }
    cards_bench_count = 0;
}

static void cards_book(int i)
{
    cFielder *fielder = cards_fielder(i);
    if (cards_phase[i] != CARDS_NONE)
    {
        return;
    }
    play_sound("WORLDSFX_HUD_WHISTLE_PLAY_START");
    if (ultra_value[S_RED_CARDS] == CARDS_TWO_YELLOWS && !cards_yellow[i])
    {
        ULTRA_EVENT("yellow", i);
        cards_yellow[i] = 1;
        if (!cards_daze[i])
        {
            EmitDaze(&fielder->player);
        }
        cards_daze[i] = CARDS_DAZE_MS;
        return;
    }
    play_sound("CROWDSFX_EVENT_BOO_BIG1");
    cards_phase[i] = CARDS_SENDING;
    cards_left[i] = CARDS_SEND_MS;
}

static void cards_stop(void)
{
    for (int i = 0; i < 8; i++)
    {
        cFielder *fielder = cards_fielder(i);
        cards_fouled[i] = 0;
        if (!fielder)
        {
            cards_phase[i] = CARDS_NONE;
            continue;
        }
        if (cards_daze[i])
        {
            cards_daze[i] = 0;
            KillDaze(&fielder->player);
        }
        if (cards_phase[i] == CARDS_OFF)
        {
            cards_return(i, 0);
        }
        cards_phase[i] = CARDS_NONE;
    }
    cards_off_count = 0;
}

// The fielders of the last match may be gone
static void cards_clear(void)
{
    for (int i = 0; i < 8; i++)
    {
        cards_fouled[i] = 0;
        cards_yellow[i] = 0;
        cards_phase[i] = CARDS_NONE;
        cards_left[i] = 0;
        cards_daze[i] = 0;
    }
    cards_off_count = 0;
}

void cards_foul(PenaltyData *penalty)
{
    if (!cards_active() || !cards_in_play())
    {
        return;
    }
    int i = cards_index(penalty->fouler);
    if (i >= 0)
    {
        cards_fouled[i] = 1;
    }
}

// AIEventHandler, a foul event (0x3C or 0x3D) worth something: lwz r3,0x1cc(r3) with the PenaltyData in r15. The stub
// restores r3 and f1 and returns to the bl that rules.c hooks with rules_meter.
BRANCH_HOOK(0x80011A30, 0x806301CC, cards_foul_stub)
__asm__(".pushsection .text\n"
        ".globl cards_foul_stub\n"
        "cards_foul_stub:\n"
        "mr 3,15\n"
        "bl cards_foul\n"
        "lwz 3,0x8(15)\n"
        "lfs 1,0xc(15)\n"
        "lwz 3,0x1cc(3)\n"
        "b cards_foul_stub_return\n"
        ".popsection\n");

// Runs before cFielder::Update every tick: keeps a player who is off frozen and in his parking spot. Integers only.
void cards_hold(cFielder *fielder)
{
    int i = cards_away_index(fielder);
    if (i < 0)
    {
        return;
    }
    if (fielder->frozen)
    {
        fielder->frozen = 1024;
    }
    else
    {
        cards_freeze(fielder);
    }
    fielder->bomb_impact = 0;
    const unsigned *park = (const unsigned *)&cards_park[i];
    const unsigned *at = (const unsigned *)&fielder->player.character.position;
    if (at[0] != park[0] || at[1] != park[1])
    {
        cFielder__SetPosition(fielder, &cards_park[i]);
        cCharacter__SetVelocity(&fielder->player.character, &vector_zero);
    }
}

// cFielder::Update in __vt__8cFielder: r3 and f1 saved around cards_hold
VTABLE_HOOK(0x802A3F9C, cFielder__Update, cards_update_stub)
__asm__(".pushsection .text\n"
        ".globl cards_update_stub\n"
        "cards_update_stub:\n"
        "stwu 1,-0x20(1)\n"
        "mflr 0\n"
        "stw 0,0x24(1)\n"
        "stw 3,0x8(1)\n"
        "stfs 1,0xc(1)\n"
        "bl cards_hold\n"
        "lwz 3,0x8(1)\n"
        "lfs 1,0xc(1)\n"
        "lwz 0,0x24(1)\n"
        "mtlr 0\n"
        "addi 1,1,0x20\n"
        "b cFielder__Update\n"
        ".popsection\n");

// PhysicsCharacter::SetContactInfo in __vt__16PhysicsCharacter, asked of both sides before any collision
VTABLE_HOOK(0x802AFA28, PhysicsCharacter__SetContactInfo, cards_contact_info)
bool cards_contact_info(PhysicsCharacter *physics, void *contact, void *other, bool first)
{
    if (cards_is_away(physics->character))
    {
        return 0;
    }
    return PhysicsCharacter__SetContactInfo(physics, contact, other, first);
}

// RenderSnapshot::Grab: bl DrawableCharacter::Grab, which sets visibility every frame
CALL_HOOK(0x80113330, DrawableCharacter__Grab, cards_grab)
void cards_grab(DrawableCharacter *drawable, cCharacter *character)
{
    DrawableCharacter__Grab(drawable, character);
    if (cards_is_away(character))
    {
        drawable->visible = 0;
    }
}

// cFielder::ActionShootToScore, inlined FreezeEveryoneButCaptain: bl EmitUnFreeze, which plays ice and a sound
CALL_HOOK(0x80028B00, EmitUnFreeze, cards_strike_unfreeze)
void cards_strike_unfreeze(cPlayer *player)
{
    if (!cards_is_away(player))
    {
        EmitUnFreeze(player);
    }
}

// ChainChomp::FindTarget: bl cFielder::IsFallenDown. The loop is inline because a call to cards_is_away could lose f1.
CALL_HOOK(0x8015E43C, cFielder__IsFallenDown, cards_chomp_fallen)
bool cards_chomp_fallen(cFielder *fielder, float threshold)
{
    for (int i = 0; i < 8; i++)
    {
        if (cards_fielder(i) == fielder && (cards_phase[i] == CARDS_OFF || cards_benched[i]))
        {
            return 1;
        }
    }
    return cFielder__IsFallenDown(fielder, threshold);
}

void cards_match_start(void)
{
    cards_clear();
    cards_clear_bench();
    cards_last_ms = 0;
}

void cards_frame(void)
{
    if (!g_pGame || !g_pBall)
    {
        cards_clear();
        cards_clear_bench();
        return;
    }
    int now = cards_clock_ms();
    int dt = now - cards_last_ms;
    cards_last_ms = now;
    if (dt < 0 || dt > 1000)
    {
        dt = 0;
    }
    if (!cards_active() || !cards_in_play())
    {
        cards_stop();
        // A rematch starts at PRE_GAME with a clean sheet
        if (!cards_active() || g_pGame->state == GS_PRE_GAME)
        {
            cards_clear();
        }
        return;
    }
    bool strike = cards_strike_on();
    for (int i = 0; i < 8; i++)
    {
        cFielder *fielder = cards_fielder(i);
        if (!fielder)
        {
            continue;
        }
        if (cards_fouled[i])
        {
            cards_fouled[i] = 0;
            cards_book(i);
        }
        if (cards_daze[i] > 0)
        {
            cards_daze[i] -= dt;
            if (cards_daze[i] <= 0)
            {
                cards_daze[i] = 0;
                KillDaze(&fielder->player);
            }
        }
        if (cards_phase[i] == CARDS_SENDING)
        {
            if (cards_left[i] > 0)
            {
                cards_left[i] -= dt;
            }
            if (cards_left[i] <= 0 && !strike && cards_can_go(i))
            {
                cards_send_off(i);
            }
        }
        else if (cards_phase[i] == CARDS_OFF)
        {
            cards_keep_off(fielder);
            cards_left[i] -= dt;
            if (cards_left[i] <= 0 && !strike)
            {
                cards_return(i, 1);
            }
        }
    }
}
