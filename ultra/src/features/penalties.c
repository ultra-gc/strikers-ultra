// A penalty shootout in place of sudden death, played during the game's overtime. Everyone but the kicker is benched
// through cards.c. The keeping side picks a corner: a wrong pick sets Goalie::mbShouldMiss, a right one leaves the save
// to the game's own roll. The winner gets the goal that ends the match.

void cFielder__CalcRegularShot(cFielder *fielder, nlVector3 *velocity, nlVector3 *target);
void Goalie__InitActionSaveSetup(Goalie *goalie, bool can_reposition);
void *GoalieSave__FindBestSave(char *blend, const void *at, float time, bool near, unsigned type, bool takeoff);
void Goalie__FindDesiredGoaliePosition(Goalie *goalie, void *spot, void *direction, void *focus, unsigned short *angle,
                                       const void *threat);
bool Goalie__IsOpponentBallCarrierInRange(Goalie *goalie);
void cPlayer__SetNoPickUpTime(cPlayer *player, float seconds);
void Goalie__InitActionPostWhistle(Goalie *goalie);
void cCharacter__SetPosition(cCharacter *character, const nlVector3 *at);
void cPlayer__PickupBall(cPlayer *player, cBall *ball);
void cFielder__InitActionRunningWB(cFielder *fielder, bool wait);
void ShotMeter__ShotReleased(ShotMeter *meter, cFielder *fielder);
void cFielder__InitActionShot(cFielder *fielder, bool chip);
void cBall__ClearShotInProgress(cBall *ball);
void cBall__ClearBallEffects(cBall *ball);
void cGame__ResetPowerups(cGame *game, bool clear);
void Bowser__ActionHide(Bowser *bowser);
typedef struct
{
    union
    {
        BaseSceneHandler handler;
        FIELD(0x78, TLInstance *, sudden_death[2]);  // mSuddenDeath
    };
} HUDOverlay;

enum { PENALTIES_SETUP, PENALTIES_AIM, PENALTIES_FLIGHT, PENALTIES_RESULT, PENALTIES_OVER };

// The spot is 8 m out from the goal line (x 20.6); the goalies stand on PENALTIES_LINE
#define PENALTIES_SPOT 12.6f
#define PENALTIES_RUN_UP 4.0f
#define PENALTIES_WIDE 4.0f
#define PENALTIES_LINE 20.1f
// A CPU kicker shoots after 1 to 2 seconds, a human gets 8
#define PENALTIES_CPU_WAIT 1.0f
#define PENALTIES_HUMAN_WAIT 8.0f
// A kick that isn't in after 2.5 s is a miss; the next kick comes 1.6 s after the result
#define PENALTIES_FLIGHT_TIME 2.5f
#define PENALTIES_PAUSE 1.6f
#define PENALTIES_NO_TOUCH 2.0f
// A wrong guess dives at least 0.8 m to the side (float bits)
#define PENALTIES_DIVE 0x3F4CCCCD

bool penalties_on STATE;
signed char penalties_end STATE;
static int penalties_phase STATE;
static float penalties_time STATE;
static float penalties_last_clock STATE;
static float penalties_wait STATE;
static int penalties_side STATE;
static int penalties_kicks[2] STATE;
static int penalties_goals[2] STATE;
static cFielder *penalties_shooter STATE;
static Goalie *penalties_keeper STATE;
static bool penalties_scored STATE;
// The keeper picked the wrong corner, so he dives to the other side
static bool penalties_mirror STATE;
static nlVector3 penalties_spot STATE;
// Float bits
static unsigned penalties_line[2] STATE;
static nlVector3 penalties_was[8] STATE;
static unsigned short penalties_facing[8] STATE;
// Already off when the shootout began (sent off or out in last man standing)
static bool penalties_gone[8] STATE;
static unsigned short penalties_text[32] STATE;
static bool penalties_shown STATE;

static float penalties_net_x(int side)
{
    return g_pTeams[side]->net->location.x;
}

static bool penalties_wanted(void)
{
    return ultra_value[S_PENALTIES] && ultra_match();
}

// Waits for a Super Strike's cut scene or a goal to finish
static bool penalties_busy(void)
{
    return g_pGame->captain_strike || g_pGame->ball_in_net;
}

// Not inlined, like play_sound in match.c, so the float is loaded right before the call
__attribute__((noinline)) static void penalties_no_pickup(Goalie *goalie, float seconds)
{
    cPlayer__SetNoPickUpTime(&goalie->player, seconds);
}

// The SUDDEN DEATH text in one of the HUD's two sudden death components
static TLTextInstance *penalties_hud_text(int k)
{
    HUDOverlay *hud = (HUDOverlay *)match_hud();
    TLInstance *component = hud ? hud->sudden_death[k] : 0;
    TLSlide *slide = component ? TLComponentInstance__GetActiveSlide(component) : 0;
    if (!slide)
    {
        return 0;
    }
    TLTextInstance *text = instance_named(slide, "SUDDEN DEATH");
    TLInstance *layer = text ? 0 : instance_named(slide, "Layer");
    return layer ? child_named(layer, "SUDDEN DEATH") : text;
}

// Shows our tally or restores the game's text; false when the HUD has no such text
static bool penalties_show(bool ours)
{
    bool shown = 0;
    for (int k = 0; k < 2; k++)
    {
        TLTextInstance *text = penalties_hud_text(k);
        if (!text)
        {
            continue;
        }
        if (ours)
        {
            TLTextInstance__SetString(text, penalties_text);
        }
        else
        {
            text_restore(text);
        }
        shown = 1;
    }
    return shown;
}

static void penalties_tally(void)
{
    unsigned short text[32];
    int at = text_put(text, 0, COUNT(text), "PENALTIES  ");
    at = text_put_number(text, at, COUNT(text), penalties_goals[0]);
    at = text_put(text, at, COUNT(text), " - ");
    text_put_number(text, at, COUNT(text), penalties_goals[1]);
    bool changed = 0;
    for (int i = 0; i < COUNT(text); i++)
    {
        if (text[i] != penalties_text[i])
        {
            penalties_text[i] = text[i];
            changed = 1;
        }
        if (!text[i])
        {
            break;
        }
    }
    if (changed || !penalties_shown)
    {
        penalties_shown = penalties_show(1);
    }
}

// The side's humans take turns kicking. A teammate holding that pad gets the kicker's pad in exchange.
static void penalties_give_pad(int side, int kick)
{
    int pads[4];
    int count = 0;
    for (int pad = 0; pad < 4; pad++)
    {
        if (GameInfoManager__GetPlayingSide(g_pGameInfoManager, pad) == side)
        {
            pads[count++] = pad;
        }
    }
    if (!count)
    {
        return;
    }
    cAIPad *pad = &AIPadManager__mAIPads[pads[kick % count]];
    cAIPad *mine = penalties_shooter->player.pad;
    if (mine == pad)
    {
        return;
    }
    for (int i = 0; i < 4; i++)
    {
        cPlayer *mate = side_player(side, i);
        if (mate && mate != &penalties_shooter->player && mate->pad == pad)
        {
            cPlayer__SetAIPad(mate, mine);
        }
    }
    cPlayer__SetAIPad(&penalties_shooter->player, pad);
}

static void penalties_setup(void)
{
    int side = penalties_side;
    int kick = penalties_kicks[side];
    float net = penalties_net_x(!side);
    unsigned short facing = net < 0.0f ? 0x8000 : 0;
    penalties_end = net < 0.0f ? -1 : 1;
    penalties_spot.x = net < 0.0f ? -PENALTIES_SPOT : PENALTIES_SPOT;
    penalties_spot.y = 0.0f;
    penalties_spot.z = 0.0f;
    penalties_shooter = (cFielder *)side_player(side, kick % 4);
    penalties_keeper = (Goalie *)side_player(!side, 4);
    // cPlayer::ReleaseBall reads the ball without checking it
    cPlayer *owner = g_pBall->owner;
    if (owner && owner->ball)
    {
        cPlayer__ReleaseBall(owner);
    }
    for (int s = 0; s < 2; s++)
    {
        Goalie *goalie = (Goalie *)side_player(s, 4);
        nlVector3 at = {penalties_net_x(s) < 0.0f ? -PENALTIES_LINE : PENALTIES_LINE, 0.0f, 0.0f};
        unsigned short out = at.x < 0.0f ? 0 : 0x8000;
        Goalie__InitActionPostWhistle(goalie);
        penalties_no_pickup(goalie, 0.0f);
        cCharacter__SetPosition(&goalie->player.character, &at);
        cCharacter__SetVelocity(&goalie->player.character, &vector_zero);
        cCharacter__SetFacingDirection(&goalie->player.character, out);
        cPlayer__ResetDesiredDirections(&goalie->player, out);
    }
    for (int s = 0; s < 2; s++)
    {
        for (int i = 0; i < 4; i++)
        {
            cards_bench(side_player(s, i));
        }
    }
    cards_unbench(penalties_shooter, &penalties_spot, facing);
    // As cGame::ResetBall and the kickoff do
    if (g_pBall->pass_target)
    {
        cBall__ClearPassTarget(g_pBall);
    }
    cBall__WarpTo(g_pBall, &penalties_spot);
    cBall__SetVelocity(g_pBall, &vector_zero, 0, 0);
    cBall__ClearShotInProgress(g_pBall);
    cBall__ClearBallEffects(g_pBall);
    cBall__HandleBuzzerBeater(g_pBall, -1.0f);
    g_pBall->no_pickup = 0;
    cPlayer__PickupBall(&penalties_shooter->player, g_pBall);
    cFielder__InitActionRunningWB(penalties_shooter, 0);
    penalties_give_pad(side, kick);
    penalties_scored = 0;
    penalties_mirror = 0;
    penalties_wait = PENALTIES_CPU_WAIT + 0.01f * (float)nlRandom(100, &nlDefaultSeed);
    penalties_time = 0.0f;
    penalties_phase = PENALTIES_AIM;
    play_sound("WORLDSFX_HUD_WHISTLE_PLAY_START");
}

// Turns off power-ups, Bowser and the tilt
static void penalties_start(void)
{
    penalties_on = 1;
    penalties_side = 0;
    for (int side = 0; side < 2; side++)
    {
        float line = penalties_net_x(side) < 0.0f ? -PENALTIES_LINE : PENALTIES_LINE;
        penalties_line[side] = *float_word(&line);
        penalties_kicks[side] = 0;
        penalties_goals[side] = 0;
        for (int i = 0; i < 4; i++)
        {
            cPlayer *fielder = side_player(side, i);
            ULTRA_ASSERT(fielder);
            penalties_gone[4 * side + i] = cards_held(fielder);
            penalties_was[4 * side + i] = fielder->character.position;
            penalties_facing[4 * side + i] = fielder->character.facing;
        }
    }
    cGame__ResetPowerups(g_pGame, 1);
    g_pGame->bowser_timer = 0;
    NPCManager *npcs = pBasicStadiumInstance ? pBasicStadiumInstance->npcs : 0;
    Bowser *bowser = npcs ? npcs->bowser : 0;
    if (bowser)
    {
        Bowser__ActionHide(bowser);
    }
    Bowser__SetTiltParameters(0.0f);
    penalties_text[0] = 0;
    penalties_phase = PENALTIES_SETUP;
}

static void penalties_return(void)
{
    for (int side = 0; side < 2; side++)
    {
        for (int i = 0; i < 4; i++)
        {
            if (penalties_gone[4 * side + i])
            {
                cards_unbench_on_own_half((cFielder *)side_player(side, i));
            }
            else
            {
                cards_unbench(side_player(side, i), &penalties_was[4 * side + i], penalties_facing[4 * side + i]);
            }
        }
    }
}

// With the clock past full time and the scores apart, the next cGame::Update ends the match
static void penalties_win(int side)
{
    ULTRA_EVENT("penalties won", side);
    penalties_return();
    cBall__HandleBuzzerBeater(g_pBall, -1.0f);
    g_pTeams[side]->score += 1;
    penalties_phase = PENALTIES_OVER;
}

static void penalties_result(bool scored)
{
    penalties_kicks[penalties_side]++;
    ULTRA_EVENT("penalty", scored);
    if (scored)
    {
        penalties_goals[penalties_side]++;
        play_sound("STADSFX_GEN_HORN_GOAL");
        play_sound("CROWDSFX_EVENT_YEAH_BIG");
    }
    else
    {
        play_sound("CROWDSFX_EVENT_OH_BIG1");
    }
    penalties_time = 0.0f;
    penalties_phase = PENALTIES_RESULT;
}

static void penalties_next(void)
{
    if (penalties_kicks[0] == penalties_kicks[1] && penalties_goals[0] != penalties_goals[1])
    {
        penalties_win(penalties_goals[1] > penalties_goals[0]);
        return;
    }
    penalties_side = !penalties_side;
    penalties_setup();
}

// The kicker may step back and aside, not toward the goal
static void penalties_hold_spot(void)
{
    cFielder *shooter = penalties_shooter;
    nlVector3 *at = &shooter->player.character.position;
    float dir = penalties_spot.x < 0.0f ? -1.0f : 1.0f;
    nlVector3 to = *at;
    if (at->x * dir > PENALTIES_SPOT)
    {
        to.x = penalties_spot.x;
    }
    else if (at->x * dir < PENALTIES_SPOT - PENALTIES_RUN_UP)
    {
        to.x = dir * (PENALTIES_SPOT - PENALTIES_RUN_UP);
    }
    if (to.y > PENALTIES_WIDE)
    {
        to.y = PENALTIES_WIDE;
    }
    else if (to.y < -PENALTIES_WIDE)
    {
        to.y = -PENALTIES_WIDE;
    }
    if (to.x != at->x || to.y != at->y)
    {
        cFielder__SetPosition(shooter, &to);
        cCharacter__SetVelocity(&shooter->player.character, &vector_zero);
    }
}

// Shoots as the AI does in DesireShoot, with a full windup
static void penalties_shoot(void)
{
    cFielder *shooter = penalties_shooter;
    ShotMeter *meter = shooter->shot_meter;
    if (!meter || meter->state || shooter->player.ball != g_pBall || shooter->action == ACTION_SHOT)
    {
        return;
    }
    meter->time = g_pGame->tweaks->windup_time;
    ShotMeter__ShotReleased(meter, shooter);
    cFielder__InitActionShot(shooter, 0);
}

static void penalties_reset(void)
{
    penalties_on = 0;
    penalties_end = 0;
    penalties_phase = PENALTIES_SETUP;
    penalties_shooter = 0;
    penalties_keeper = 0;
    penalties_mirror = 0;
}

// block.c shows the corner prompt to a human keeper
bool penalties_keeper_picks(void)
{
    return penalties_on && penalties_phase == PENALTIES_AIM && human_sides() >> penalties_keeper->player.team->side & 1;
}

// Reads the stick as for a shot's aim, turned with the camera. 1 is +y, -1 is no pick.
static int penalties_guess(int side)
{
    int corner = humans_corner(side, (unsigned short)(cCameraManager__m_aJoystickRemap - 0x4000));
    return corner == CORNER_NO_HUMAN ? (int)nlRandom(2, &nlDefaultSeed) : corner;
}

// cFielder::DoRegularShooting: bl CalcRegularShot, which picks the corner and rolls whether the goalie misses. A CPU
// kicker would aim away from the goalie, so he gets a random corner. Integers only, mid-function.
CALL_HOOK(0x80020228, cFielder__CalcRegularShot, penalties_shot)
void penalties_shot(cFielder *fielder, nlVector3 *velocity, nlVector3 *target)
{
    bool kick = penalties_on && fielder == penalties_shooter && penalties_phase == PENALTIES_AIM;
    if (kick && !fielder->player.pad)
    {
        *float_word(&fielder->shot_meter->aim) = nlRandom(2, &nlDefaultSeed) ? 0x3F800000 : 0xBF800000;
    }
    cFielder__CalcRegularShot(fielder, velocity, target);
    if (!kick)
    {
        return;
    }
    Goalie *keeper = penalties_keeper;
    int corner = !(*float_word(&target->y) >> 31);
    int guess = penalties_guess(keeper->player.team->side);
    if (guess != corner)
    {
        keeper->should_miss = 1;
        penalties_mirror = guess >= 0;
    }
}

// cBall::Shoot: bl Goalie::InitActionSaveSetup(true). SetNoPickUpTime keeps a keeper who must miss out of the ball's
// sweep test and contacts.
CALL_HOOK(0x8000AA94, Goalie__InitActionSaveSetup, penalties_save_setup)
void penalties_save_setup(Goalie *goalie, bool can_reposition)
{
    bool kick = penalties_on && goalie == penalties_keeper;
    Goalie__InitActionSaveSetup(goalie, kick ? 0 : can_reposition);
    if (kick && goalie->should_miss)
    {
        penalties_no_pickup(goalie, PENALTIES_NO_TOUCH);
    }
}

// Goalie::InitActionSaveSetup: bl GoalieSave::FindBestSave for a miss, and its second try. After a wrong pick he
// dives to the other corner. Integers only, so f1 passes through untouched.
CALL_HOOK(0x800460C4, GoalieSave__FindBestSave, penalties_find_save)
CALL_HOOK(0x800461A4, GoalieSave__FindBestSave, penalties_find_save)
void *penalties_find_save(char *blend, const unsigned *at, float time, bool near, unsigned type, bool takeoff)
{
    if (!penalties_mirror || blend != penalties_keeper->blend_info)
    {
        return GoalieSave__FindBestSave(blend, at, time, near, type, takeoff);
    }
    unsigned other[3] = {at[0], at[1] ^ 0x80000000, at[2]};
    if ((other[1] & 0x7FFFFFFF) < PENALTIES_DIVE)
    {
        other[1] = (other[1] & 0x80000000) | PENALTIES_DIVE;
    }
    return GoalieSave__FindBestSave(blend, other, time, near, type, takeoff);
}

// bl Goalie::FindDesiredGoaliePosition in Goalie::ActionMove and ActionPursueBallCarrier: keeps the goalies on their
// line. Integers only.
CALL_HOOK(0x800517F8, Goalie__FindDesiredGoaliePosition, penalties_goalie_spot)
CALL_HOOK(0x80051880, Goalie__FindDesiredGoaliePosition, penalties_goalie_spot)
CALL_HOOK(0x8004F5D0, Goalie__FindDesiredGoaliePosition, penalties_goalie_spot)
void penalties_goalie_spot(Goalie *goalie, unsigned *spot, void *direction, void *focus, unsigned short *angle,
                           const void *threat)
{
    Goalie__FindDesiredGoaliePosition(goalie, spot, direction, focus, angle, threat);
    if (penalties_on)
    {
        spot[0] = penalties_line[goalie->player.team != g_pTeams[0]];
        spot[1] = 0;
        spot[2] = 0;
    }
}

// bl Goalie::IsOpponentBallCarrierInRange: the goalies don't run at the kicker
CALL_HOOK(0x8004F2B4, Goalie__IsOpponentBallCarrierInRange, penalties_carrier_near)
CALL_HOOK(0x8004F550, Goalie__IsOpponentBallCarrierInRange, penalties_carrier_near)
CALL_HOOK(0x80051984, Goalie__IsOpponentBallCarrierInRange, penalties_carrier_near)
bool penalties_carrier_near(Goalie *goalie)
{
    return !penalties_on && Goalie__IsOpponentBallCarrierInRange(goalie);
}

// Called from modes_in_net in cGame::CheckForGoal. Always 0, so the game never sees a goal.
bool penalties_in_net(cBall *ball, int *side)
{
    if (cBall__GetInNet(ball, side) && penalties_phase == PENALTIES_FLIGHT)
    {
        penalties_scored = 1;
    }
    return 0;
}

void penalties_match_start(void)
{
    penalties_reset();
    penalties_shown = 0;
    penalties_last_clock = 0.0f;
}

// The game's overtime starts without a stoppage, so the shootout starts there. The tally stays in the HUD until the
// next match.
void penalties_frame(void)
{
    if (!g_pGame || !g_pBall)
    {
        penalties_reset();
        penalties_shown = 0;
        return;
    }
    int state = g_pGame->state;
    float dt = play_time(&penalties_last_clock);
    if (!penalties_on)
    {
        if (penalties_shown && state != GS_END_GAME)
        {
            penalties_show(0);
            penalties_shown = 0;
        }
        if (state != GS_OVERTIME || !penalties_wanted() || penalties_busy())
        {
            return;
        }
        penalties_start();
    }
    if (state != GS_OVERTIME)
    {
        penalties_return();
        penalties_reset();
        return;
    }
    penalties_time += dt;
    cPlayer *owner = g_pBall->owner;
    if (penalties_phase != PENALTIES_SETUP && penalties_phase != PENALTIES_OVER)
    {
        penalties_hold_spot();
    }
    switch (penalties_phase)
    {
    case PENALTIES_SETUP:
        penalties_setup();
        break;
    case PENALTIES_AIM:
        if (owner != &penalties_shooter->player)
        {
            penalties_time = 0.0f;
            penalties_phase = PENALTIES_FLIGHT;
        }
        else if (penalties_time >= (penalties_shooter->player.pad ? PENALTIES_HUMAN_WAIT : penalties_wait))
        {
            penalties_shoot();
        }
        break;
    case PENALTIES_FLIGHT:
        // A rebound back to the kicker is a miss
        if (penalties_scored)
        {
            penalties_result(1);
        }
        else if (penalties_time >= PENALTIES_FLIGHT_TIME || owner == &penalties_shooter->player
                 || (owner == &penalties_keeper->player && penalties_time >= 0.5f))
        {
            penalties_result(0);
        }
        break;
    case PENALTIES_RESULT:
        if (penalties_time >= PENALTIES_PAUSE)
        {
            penalties_next();
        }
        break;
    }
    penalties_tally();
}
