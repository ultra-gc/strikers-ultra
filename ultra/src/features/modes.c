// Game modes: short fuse (solo and team), golden ball, last man standing and strikes only, or one of them at random
// per match. The fuse blast is a medium bob-omb's, on the carrier only (SetBombImpactTime). Last man standing benches
// sidekicks the way the penalties do (cards.c). The ball's colour shows the fuse and the golden streak (ball_colour.c).

float cField__GetGoalLineX(unsigned side);
extern float cNet__m_fNetWidth;

#define MODES_SOLO_FUSE 1
#define MODES_TEAM_FUSE 2
#define MODES_GOLDEN_BALL 3
#define MODES_LAST_MAN 4
#define MODES_STRIKES_ONLY 5    // last of RANDOM's draws, so it can be left out without the Super Strike option
#define MODES_RANDOM 6
_Static_assert(COUNT(game_modes) == MODES_RANDOM + 1, "RANDOM is the last of S_GAME_MODE");

#define MODES_SOLO_SECONDS 4.0f
#define MODES_TEAM_SECONDS 10.0f
#define MODES_GOLD_PASSES 4
#define LASTMAN_GOALS 4      // to win; every goal before that takes a sidekick
#define LASTMAN_SIDEKICKS 3
#define LASTMAN_BEAT 0.3f    // how much the number beside the score grows when a side is a goal from winning
#define LASTMAN_LAST_COLOUR "FFD040"
#define LASTMAN_NUMBER_SIZE 24

// 0 is the stock game
static int modes_active STATE;
static int modes_last_state STATE;
static float modes_last_clock STATE;

static int modes_team_side STATE;
static float modes_hot_left STATE;
static cPlayer *modes_solo_player STATE;
static cPlayer *modes_solo_owner STATE;

static int modes_gold_side STATE;
static cPlayer *modes_gold_toucher STATE;
static int modes_gold_passes STATE;
static bool modes_gold_kickoff STATE;    // the first pass since the kickoff is the kickoff itself
static cPlayer *modes_gold_last_owner STATE;

// Benched sidekicks, in the order of g_pTeams
static cFielder *lastman_out[2][LASTMAN_SIDEKICKS] STATE;
static int lastman_count[2] STATE;
static TLTextInstance lastman_numbers[2][2] __attribute__((aligned(8))) STATE;
static unsigned short lastman_number_text[2][2][LASTMAN_NUMBER_SIZE] STATE;
static unsigned short lastman_number_digit[2][2] STATE;  // 0 for none yet

static const unsigned char modes_heat[4][3] = {{200, 200, 200}, {255, 235, 70}, {255, 140, 30}, {255, 40, 20}};
static const unsigned char modes_flash[3] = {255, 245, 200};
static const unsigned char modes_gold[3] = {255, 195, 50};
static const unsigned char modes_gold_shine[3] = {255, 240, 150};

static int modes_class(cPlayer *player)
{
    return player->character.class_type;
}

static void modes_reset(void)
{
    modes_team_side = -1;
    modes_hot_left = modes_active == MODES_SOLO_FUSE ? MODES_SOLO_SECONDS : MODES_TEAM_SECONDS;
    modes_solo_player = 0;
    modes_solo_owner = 0;
    modes_gold_side = -1;
    modes_gold_toucher = 0;
    modes_gold_passes = 0;
    modes_gold_kickoff = 1;
    modes_gold_last_owner = 0;
    ball_colour_phase = 0.0f;
}

static bool modes_strikes_allowed(void)
{
    return g_pGameInfoManager && GameInfoManager__GetGameplayOptions(g_pGameInfoManager)->shoot2score;
}

// For a new match (back 0) only our count is cleared, since the last match's fielders may be gone
static void lastman_clear(bool back)
{
    for (int t = 0; t < 2; t++)
    {
        for (int i = 0; back && i < lastman_count[t]; i++)
        {
            cards_unbench_on_own_half(lastman_out[t][i]);
        }
        lastman_count[t] = 0;
    }
}

// RANDOM shows what it drew through the kickoff and this long into play
#define MODES_NOTE_SECONDS 4.0f
static float modes_note_left STATE;

static const CaptionNote modes_notes[] = {
    [MODES_SOLO_FUSE] = {TEXT("SHORT FUSE (SOLO)"), TEXT("HOLD IT 4 SECONDS AND IT BLOWS UP")},
    [MODES_TEAM_FUSE] = {TEXT("SHORT FUSE (TEAM)"), TEXT("HOLD IT 10 SECONDS AND IT BLOWS UP")},
    [MODES_GOLDEN_BALL] = {TEXT("GOLDEN BALL"), TEXT("4 PASSES AND A GOAL IS WORTH ONE MORE")},
    [MODES_LAST_MAN] = {TEXT("LAST MAN STANDING"), TEXT("EVERY GOAL COSTS A SIDEKICK")},
    [MODES_STRIKES_ONLY] = {TEXT("STRIKES ONLY"), TEXT("ONLY A SUPER STRIKE SCORES")},
};

const CaptionNote *modes_drawn_note(void)
{
    if (!g_pGame || modes_note_left <= 0.0f || penalties_on)
    {
        return 0;
    }
    int state = g_pGame->state;
    return state == GS_KICKOFF || state == GS_GAMEPLAY ? &modes_notes[modes_active] : 0;
}

static void modes_pick(void)
{
    modes_active = ultra_match() ? ultra_value[S_GAME_MODE] : 0;
    modes_note_left = modes_active == MODES_RANDOM ? MODES_NOTE_SECONDS : 0.0f;
    if (modes_active == MODES_RANDOM)
    {
        int modes = modes_strikes_allowed() ? MODES_STRIKES_ONLY : MODES_STRIKES_ONLY - 1;
        modes_active = 1 + (time_base() >> 4) % modes;
    }
    else if (modes_active == MODES_STRIKES_ONLY && !modes_strikes_allowed())
    {
        modes_active = 0;
    }
    ULTRA_EVENT("mode", modes_active);
    modes_reset();
}

// A sidekick no human controls if there is one, then the one furthest from the ball
static cFielder *lastman_pick(cTeam *team)
{
    cFielder *pick = 0;
    float furthest = -1.0f;
    bool pick_free = 0;
    for (int i = 1; i <= LASTMAN_SIDEKICKS; i++)
    {
        cFielder *fielder = (cFielder *)team->players[i];
        if (!fielder || cards_benched_now(fielder))
        {
            continue;
        }
        nlVector3 *at = &fielder->player.character.position;
        float dx = at->x - g_pBall->position.x;
        float dy = at->y - g_pBall->position.y;
        float distance = dx * dx + dy * dy;
        bool free = !fielder->player.pad;
        if ((free && !pick_free) || (free == pick_free && distance > furthest))
        {
            pick = fielder;
            furthest = distance;
            pick_free = free;
        }
    }
    return pick;
}

// At least the captain and one for every human
static int lastman_left(cTeam *team)
{
    int left = LASTMAN_SIDEKICKS + 1 - team->score;
    int least = humans_on_side(team->side);
    if (least < 1)
    {
        least = 1;
    }
    return left > least ? left : least;
}

// A goal's sidekick leaves at the next kickoff, so he's still in the replay and the celebration. Rotating teams can
// give a side one more human than it has fielders left; then a sidekick comes back for him
static void lastman_frame(int state)
{
    for (int t = 0; t < 2 && !penalties_on; t++)
    {
        cTeam *team = g_pTeams[t];
        if (!team)
        {
            continue;
        }
        int out = LASTMAN_SIDEKICKS + 1 - lastman_left(team);
        while (state == GS_KICKOFF && lastman_count[t] < out)
        {
            cFielder *fielder = lastman_pick(team);
            ULTRA_ASSERT(fielder);
            if (!fielder)
            {
                break;
            }
            play_effect("explosion_smoke", &fielder->player.character.position);
            cards_bench(fielder);
            lastman_out[t][lastman_count[t]++] = fielder;
            ULTRA_EVENT("last man out", t);
        }
        while (state == GS_KICKOFF && lastman_count[t] > out)
        {
            cFielder *fielder = lastman_out[t][--lastman_count[t]];
            cards_unbench_on_own_half(fielder);
            play_effect("explosion_smoke", &fielder->player.character.position);
            ULTRA_EVENT("last man back", t);
        }
        ULTRA_ASSERT(state != GS_KICKOFF || lastman_count[t] == out);
        for (int i = 0; i < lastman_count[t]; i++)
        {
            cards_keep_off(lastman_out[t][i]);
            ULTRA_ASSERT(!lastman_out[t][i]->player.pad);
        }
    }
    bool won = g_pTeams[0] && g_pTeams[1] && g_pTeams[0]->score != g_pTeams[1]->score
            && (g_pTeams[0]->score >= LASTMAN_GOALS || g_pTeams[1]->score >= LASTMAN_GOALS);
    if (state == GS_POST_GOAL && won && match_end_at_goal())
    {
        ULTRA_EVENT("last man won", g_pTeams[0]->score < g_pTeams[1]->score);
    }
}

// As PowerupBase::Destroy for a medium bob-omb, for the carrier only. From a little above the ball, since
// SetBombImpactTime waits distance / 25 seconds and 0 would be no blast at all
static void modes_explode(cFielder *carrier)
{
    nlVector3 *ball = &g_pBall->position;
    play_effect("bobomb_explode_med", ball);
    play_effect("bobomb_explode_ground_med", ball);
    cWorldSFX__Play(Audio__gStadGenSFX, STAD_SFX_BOBOMB, 100.0f, -1.0f, 1, 100.0f);
    FireCameraRumbleFilter(0.0f, 0.2f);
    nlVector3 at = {ball->x, ball->y, ball->z + 0.25f};
    cFielder__SetBombImpactTime(carrier, &at, 2.0f);
    ULTRA_EVENT("fuse blast", modes_active);
}

static bool modes_can_blow(cPlayer *owner)
{
    return owner && modes_class(owner) == CLASS_FIELDER && !g_pGame->captain_strike
        && !cFielder__IsInvincible((cFielder *)owner) && cFielder__CanBeBlownUp((cFielder *)owner);
}

// The last touch is the owner, or whoever the loose ball last hit
static void modes_team_frame(float dt)
{
    cPlayer *touch = g_pBall->last_touch;
    if (!touch)
    {
        return;
    }
    if (touch->team->side != modes_team_side)
    {
        modes_team_side = touch->team->side;
        modes_hot_left = MODES_TEAM_SECONDS;
    }
    // The clock stands still while a goalie holds the ball
    cPlayer *owner = g_pBall->owner;
    if (owner && modes_class(owner) == CLASS_GOALIE)
    {
        return;
    }
    modes_hot_left -= dt;
    if (modes_hot_left < 0.0f)
    {
        modes_hot_left = 0.0f;
    }
    // At 0 a loose ball waits for the next of that team to get it
    if (modes_hot_left == 0.0f && modes_can_blow(owner))
    {
        modes_explode((cFielder *)owner);
        modes_hot_left = MODES_TEAM_SECONDS;
    }
}

// The fuse belongs to the last toucher and stops while a goalie has the ball. Getting his own rebound back gives a
// player at least a second
static void modes_solo_frame(float dt)
{
    cPlayer *touch = g_pBall->last_touch;
    if (!touch)
    {
        return;
    }
    if (touch != modes_solo_player)
    {
        modes_solo_player = touch;
        modes_hot_left = MODES_SOLO_SECONDS;
    }
    if (modes_class(touch) != CLASS_FIELDER)
    {
        return;
    }
    modes_hot_left -= dt;
    if (modes_hot_left < 0.0f)
    {
        modes_hot_left = 0.0f;
    }
    cPlayer *owner = g_pBall->owner;
    if (owner == touch && owner != modes_solo_owner && modes_hot_left < 1.0f)
    {
        modes_hot_left = 1.0f;
    }
    modes_solo_owner = owner;
    if (modes_hot_left == 0.0f && owner == touch && modes_can_blow(owner))
    {
        modes_explode((cFielder *)owner);
        modes_hot_left = MODES_SOLO_SECONDS;
    }
}

// A goalie only counts when he holds the ball. His team's chain then goes on and a save by the other side ends it; a
// parry does nothing. The kickoff pass doesn't count
static void modes_gold_touch(void)
{
    cPlayer *touch = g_pBall->last_touch;
    if (!touch || touch == modes_gold_toucher)
    {
        return;
    }
    bool fielder = modes_class(touch) == CLASS_FIELDER;
    if (!fielder && touch != g_pBall->owner)
    {
        return;
    }
    if (touch->team->side != modes_gold_side)
    {
        if (modes_gold_side >= 0)
        {
            modes_gold_kickoff = 0;
        }
        modes_gold_side = touch->team->side;
        modes_gold_passes = 0;
        modes_gold_toucher = fielder ? touch : 0;
    }
    else if (fielder)
    {
        if (modes_gold_toucher && !modes_gold_kickoff)
        {
            modes_gold_passes++;
            if (modes_gold_passes == MODES_GOLD_PASSES)
            {
                ULTRA_EVENT("golden ball", modes_gold_side);
            }
        }
        modes_gold_kickoff = 0;
        modes_gold_toucher = touch;
    }
}

static void modes_gold_frame(void)
{
    modes_gold_touch();
    // The streak of a perfect pass, unless the kick has its own
    cPlayer *owner = g_pBall->owner;
    if (modes_gold_passes >= MODES_GOLD_PASSES && !owner && modes_gold_last_owner && !g_pBall->blur)
    {
        cBall__InitiateBallBlur(g_pBall, BALL_EFFECT_PERFECT_PASS, 0);
    }
    modes_gold_last_owner = owner;
}

// cGame::CheckForGoal adds r29 to the score and the goal event, so the extra goal there reaches the HUD and the stats.
// Hooked where both ways of setting r29 meet; the stub redoes lwz r0,8(r1)
BRANCH_HOOK(0x8003D58C, 0x80010008, modes_goal_stub)
__asm__(".pushsection .text\n"
        ".globl modes_goal_stub\n"
        "modes_goal_stub:\n"
        "mr 3,29\n"
        "lwz 4,0x8(1)\n"
        "bl modes_goal_value\n"
        "mr 29,3\n"
        "lwz 0,0x8(1)\n"
        "b modes_goal_stub_return\n"
        ".popsection\n");
int modes_goal_value(int goals, int side)
{
    if (modes_active != MODES_GOLDEN_BALL)
    {
        return goals;
    }
    modes_gold_touch();
    if (modes_gold_passes >= MODES_GOLD_PASSES && side == modes_gold_side)
    {
        ULTRA_EVENT("golden goal", side);
        return goals + 1;
    }
    return goals;
}

// A Super Strike (goal type 6, or 2 for the game's sidekick strike) that nobody but the shooter or a goalie touched
// last. Integers only, since it runs in the middle of PhysicsAIBall::Contact
static bool modes_strike_counts(void)
{
    int type = g_pBall->goal_type;
    cPlayer *last = g_pBall->last_touch;
    if (type != 6 && type != 2)
    {
        return 0;
    }
    return !last || last == g_pGame->scorer || modes_class(last) == CLASS_GOALIE;
}

bool modes_strikes_match(void)
{
    return modes_active == MODES_STRIKES_ONLY;
}

// Regular play only: in sudden death any goal wins
static bool modes_strikes_only(void)
{
    int state = g_pGame ? g_pGame->state : -1;
    return modes_active == MODES_STRIKES_ONLY && g_pBall && state == GS_GAMEPLAY;
}

// Strikes only closes the goal mouth to anything but a Super Strike, with the wall's own bounce and flash
bool modes_mouth_closed(void)
{
    return modes_strikes_only() && !g_pBall->owner && !modes_strike_counts();
}

// PhysicsAIBall::Contact: li r3,0, the end wall open in the goal mouth. A closed mouth goes on at the wall's contact
BRANCH_HOOK(0x801349D0, 0x38600000, modes_mouth_stub)
__asm__(".pushsection .text\n"
        ".globl modes_mouth_stub\n"
        "modes_mouth_stub:\n"
        "bl modes_mouth_closed\n"
        "cmpwi 3,0\n"
        "bne 1f\n"
        "li 3,0\n"
        "b modes_mouth_stub_return\n"
        "1:\n"
        "b PhysicsAIBall__Contact_wall\n"
        ".popsection\n");

// A close shot passes through walls for 0.1 s, so a ball in the net that doesn't count is put back in front of the
// line. HandleBuzzerBeater(-1) as for a goal, so a match whose time ran out still ends. Not inlined, and the goal line
// is read first, so no float stays across a call in a register CheckForGoal's callers keep
__attribute__((noinline)) static void modes_bounce_out(cBall *ball)
{
    float line = cField__GetGoalLineX(1);
    nlVector3 *at = &ball->position;
    nlVector3 *velocity = &ball->velocity;
    float out = at->x < 0.0f ? 1.0f : -1.0f;
    float half = cNet__m_fNetWidth * 0.5f - 0.3f;
    nlVector3 to = {-out * (line - 0.5f), at->y, at->z > 0.2f ? at->z : 0.2f};
    if (to.y > half)
    {
        to.y = half;
    }
    else if (to.y < -half)
    {
        to.y = -half;
    }
    float back = -0.6f * velocity->x;
    if (back * out < 4.0f)
    {
        back = 4.0f * out;
    }
    nlVector3 speed = {back, velocity->y * 0.6f, velocity->z};
    nlVector3 normal = {out, 0.0f, 0.0f};
    cBall__WarpTo(ball, &to);
    cBall__SetVelocity(ball, &speed, 0, 0);
    ball->physics->inside_net = 0;
    cBall__HandleBuzzerBeater(ball, -1.0f);
    EmitElectricFenceBallEffect(&to, &normal, (unsigned long)ball, 0);
}

// cGame::CheckForGoal: bl cBall::GetInNet. A goalie that walks in with the ball keeps it
CALL_HOOK(0x8003D3F4, cBall__GetInNet, modes_in_net)
bool modes_in_net(cBall *ball, int *side)
{
    if (penalties_on)
    {
        return penalties_in_net(ball, side);
    }
    bool in = cBall__GetInNet(ball, side);
    if (!in || !modes_strikes_only() || g_pGame->ball_in_net || modes_strike_counts())
    {
        return in;
    }
    if (!ball->owner)
    {
        modes_bounce_out(ball);
        ULTRA_EVENT("no strike no goal", *side);
    }
    return 0;
}

// Through yellow and orange to red, then flashing from 2 to 6.5 times a second
static void modes_hot_colour(float dt, float fuse, float flashing)
{
    float heat = 3.0f - modes_hot_left * (3.0f / fuse);
    int step = heat < 2.0f ? (int)heat : 2;
    ball_colour_mix(modes_heat[step], modes_heat[step + 1], heat - step);
    ball_colour_glow_alpha = 100 + (int)(40.0f * heat);
    if (modes_hot_left < flashing)
    {
        float flash = ball_colour_pulse(dt, 2.0f + 4.5f * (flashing - modes_hot_left) / flashing);
        ball_colour_mix(ball_colour_rgb, modes_flash, flash);
        ball_colour_glow_alpha += (int)(35.0f * flash);
    }
    else
    {
        ball_colour_phase = 0.0f;
    }
}

// The number beside the score (rotate.c writes it) is golden ball's streak or the fielders left in last man standing
static bool modes_has_note(void)
{
    return (modes_active == MODES_LAST_MAN && g_pTeams[0] && g_pTeams[1])
        || (modes_active == MODES_GOLDEN_BALL && modes_gold_side >= 0 && modes_gold_passes > 0);
}

// More golden with every goal a side has
static const char *lastman_colour(int score)
{
    static const char *const steps[LASTMAN_GOALS] = {"FFFFFF", "FFF0A0", "FFB030", LASTMAN_LAST_COLOUR};
    return steps[score < LASTMAN_GOALS ? score : LASTMAN_GOALS - 1];
}

// A goal from winning, the number beside the score beats. It is a copy of the name's text with only the number, laid
// over it and timed on the console's clock so it doesn't freeze at full size through a goal
static void lastman_beat_number(TLInstance *layer, TLTextInstance *name, int s, int side, bool beat, float size)
{
    static const char *const nodes[2] = {"ULTRA_BEAT_L", "ULTRA_BEAT_R"};
    TLTextInstance *number = child_named(layer, nodes[side]);
    if (!number && beat)
    {
        TLInstance *last = layer->children;
        number = clone_text(&lastman_numbers[s][side], &layer->children, name, nodes[side], 0x554C4E00 + side);
        layer->children = last;
        number->instance.start_time = 0.0f;
        number->instance.duration = 100000.0f;
        lastman_number_digit[s][side] = 0;
    }
    if (!number)
    {
        return;
    }
    number->instance.visible = beat;
    if (!beat)
    {
        return;
    }
    // The note starts at the name's last colour tag that isn't {clr:p}
    const unsigned short *text = name->user_string;
    int note = -1;
    for (int i = 0; text[i]; i++)
    {
        if (text[i] == '{' && text[i + 5] != 'p')
        {
            note = i;
        }
    }
    if (note < 0)
    {
        return;
    }
    // The number comes right after the colour
    int digit_at = note;
    while (text[digit_at] && text[digit_at] != '}')
    {
        digit_at++;
    }
    if (!text[digit_at] || !text[digit_at + 1])
    {
        return;
    }
    unsigned short digit = text[++digit_at];
    unsigned short before[24], after[8];
    int in_before = 0, in_after = 0;
    for (int i = 0; i < note && in_before < 23; i++)
    {
        if (text[i] == '{')
        {
            while (text[i] != '}')
            {
                i++;
            }
        }
        else
        {
            before[in_before++] = text[i];
        }
    }
    for (int i = digit_at + 1; text[i] && text[i] != '{' && in_after < 7; i++)
    {
        after[in_after++] = text[i];
    }
    before[in_before] = after[in_after] = 0;
    unsigned short *shown = lastman_number_text[s][side];
    if (lastman_number_digit[s][side] != digit)
    {
        int at = text_put(shown, 0, LASTMAN_NUMBER_SIZE, "{clr:" LASTMAN_LAST_COLOUR "}");
        shown[at++] = digit;
        text_put(shown, at, LASTMAN_NUMBER_SIZE, "{clr:p}");
        TLTextInstance__SetString(number, shown);
        lastman_number_digit[s][side] = digit;
    }
    const nlVector3 *scale = TLInstance__GetScale(&name->instance);
    const nlVector3 *from = TLInstance__GetPosition(&name->instance);
    unsigned short one[2] = {digit, 0};
    float wide = scale->x * text_width(name, one);
    // The home side's name ends at its position and the other's starts there; the number grows from its middle
    float x = from->x + (side ? scale->x * text_width(name, before) : -scale->x * text_width(name, after));
    x += (side ? -wide : wide) * (size - 1.0f) / 2.0f;
    TLInstance__SetAssetScale(&number->instance, scale->x * size, scale->y * size, scale->z);
    TLInstance__SetAssetPosition(&number->instance, x, from->y, from->z);
}

static void lastman_beat(void)
{
    BaseSceneHandler *hud = match_hud();
    if (!hud)
    {
        return;
    }
    float wave = (float)((int)(time_base() & 0x1FFFFFF) >> 9) / 32768.0f;
    wave = wave < 1.0f ? wave : 2.0f - wave;
    float size = 1.0f + LASTMAN_BEAT * wave * wave * (3.0f - 2.0f * wave);
    for (int s = 0; s < 2; s++)
    {
        TLInstance *layer = hud_layer(hud, s);
        for (int side = 0; layer && side < 2; side++)
        {
            TLTextInstance *name = hud_name(layer, side);
            cTeam *team = g_pTeams[side];
            if (name)
            {
                lastman_beat_number(layer, name, s, side,
                                    team && modes_active == MODES_LAST_MAN && team->score >= LASTMAN_GOALS - 1
                                        && name->user_string, size);
            }
        }
    }
}

// Beside a rotation's player names only the number fits, without LEFT
static int modes_put_note(unsigned short *to, int at, int size, int side)
{
    bool players = at != 0;
    if (at && modes_has_note() && (modes_active == MODES_LAST_MAN || side == modes_gold_side))
    {
        // A space, since + is a button in the game's fonts
        at = text_put(to, at, size, " ");
    }
    if (modes_active == MODES_LAST_MAN)
    {
        cTeam *team = g_pTeams[side];
        at = text_put(to, at, size, "{clr:");
        at = text_put(to, at, size, lastman_colour(team->score));
        at = text_put(to, at, size, "}");
        at = text_put_number(to, at, size, lastman_left(team));
        if (!players)
        {
            at = text_put(to, at, size, " LEFT");
        }
        at = text_put(to, at, size, "{clr:p}");
    }
    else if (modes_active == MODES_GOLDEN_BALL && side == modes_gold_side && modes_gold_passes > 0)
    {
        if (modes_gold_passes < MODES_GOLD_PASSES)
        {
            at = text_put_number(to, at, size, modes_gold_passes);
            at = text_put(to, at, size, "/");
            at = text_put_number(to, at, size, MODES_GOLD_PASSES);
        }
        else
        {
            at = text_put(to, at, size, "{clr:FFC332}GOLD{clr:p}");
        }
    }
    return at;
}

static void modes_gold_colour(float dt)
{
    if (modes_gold_passes >= MODES_GOLD_PASSES)
    {
        ball_colour_mix(modes_gold, modes_gold_shine, ball_colour_pulse(dt, 0.7f));
        ball_colour_glow_alpha = 170;
    }
    else
    {
        ball_colour_mix(modes_heat[0], modes_gold, 0.12f * modes_gold_passes);
        ball_colour_glow_alpha = 100;
    }
}

void modes_match_start(void)
{
    lastman_clear(0);
    modes_pick();
    modes_last_state = g_pGame->state;
    modes_last_clock = 0.0f;
}

void modes_frame(void)
{
    if (!g_pGame || !g_pBall)
    {
        ball_colour_paint(0);
        return;
    }
    // A rematch gets a mode of its own
    int state = g_pGame->state;
    if (state != modes_last_state)
    {
        if (state == GS_PRE_GAME)
        {
            lastman_clear(1);
            modes_pick();
        }
        modes_last_state = state;
    }
    lastman_beat();
    if (!modes_active)
    {
        ball_colour_paint(0);
        return;
    }
    if (modes_active == MODES_LAST_MAN)
    {
        lastman_frame(state);
    }
    float dt = play_time(&modes_last_clock);
    if (state == GS_GAMEPLAY)
    {
        modes_note_left -= dt;
    }
    if ((state != GS_GAMEPLAY && state != GS_OVERTIME) || penalties_on)
    {
        modes_reset();
        ball_colour_paint(0);
        return;
    }
    if (modes_active == MODES_SOLO_FUSE)
    {
        modes_solo_frame(dt);
        modes_hot_colour(dt, MODES_SOLO_SECONDS, 1.0f);
    }
    else if (modes_active == MODES_TEAM_FUSE)
    {
        modes_team_frame(dt);
        modes_hot_colour(dt, MODES_TEAM_SECONDS, 3.0f);
    }
    else if (modes_active == MODES_GOLDEN_BALL)
    {
        modes_gold_frame();
        modes_gold_colour(dt);
    }
    else
    {
        ball_colour_paint(0);
        return;
    }
    ball_colour_paint(1);
}
