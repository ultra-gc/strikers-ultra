// Captain powers. A team's passes, shots, steals and hits fill a charge; when it is full the D-pad fires the captain's
// power. Powers go through the game's own guarded calls (the items' collide callbacks, the delayed bob-omb blast), only
// in play and never during a Super Strike. Random numbers come from nlRandom and time from the match clock.

bool cFielder__CollideWithFreezeCallback(cFielder *fielder);
bool cFielder__CollideWithShellCallback(cFielder *fielder, int size, bool loud, const nlVector3 *at,
                                        const nlVector3 *velocity);
bool cFielder__CollideWithBananaCallback(cFielder *fielder, const nlVector3 *at);
void cFielder__ThrowPowerup(cFielder *fielder);
void Timer__SetSeconds(Timer *timer, float seconds);
void *EmitGeneric(cCharacter *character, const char *name, const char *character_name);
void cCharacter__KillEffect(cCharacter *character, void *group);
void cCharacter__EndEffect(cCharacter *character, void *group);
bool cCharacter__IsPlayingEffect(cCharacter *character, void *group);
void EmitElectrocutionExplosion(cCharacter *character);
int cCharacter__Play3DSFX(cCharacter *character, int sound, int method, float volume);
void cCharacter__PlayRandomCharDialogue(cCharacter *character, unsigned long type, int method, float volume,
                                        float delay);
unsigned long PowerupBase__PlayPowerupSound(int type, int sound, void *physics, float volume);
void BeginRumbleAction(int preset, cGlobalPad *pad);
const char *GetTeamName(int team);
void NetMesh__JoltNet(void *net, float amount);
bool GameInfoManager__IsTiltingFieldOn(GameInfoManager *info);
void cGame__BlowUpPowerups(cGame *game, const nlVector3 *at, float radius);
void cBall__ShootRelease(cBall *ball, const nlVector3 *velocity, int spin);
float nlSqrt(float x, bool fast);
void StatsTracker__TrackStat(void *tracker, int stat, int side, int player, int a, int b, int c, int d);
// State 2 while a match runs, 1 paused
typedef struct
{
    union
    {
        FIELD(0x08, unsigned, state);           // m_CurrState
    };
} nlTaskManager;
extern nlTaskManager *nlTaskManager__m_pInstance;
extern void *NetMesh__spPositiveXNetMesh[2];

// PowerupBase::PowerupSound
enum { POWERS_SOUND_ACQUIRE = 0, POWERS_SOUND_HIT = 3 };
enum { POWERS_FAST = 2 };

#define POWERS_FULL_POINTS 30
// ePlayerStats
enum { STATS_SHOTS_ON_GOAL = 0, STATS_PASSES_RECEIVED = 13, STATS_STEALS = 17, STATS_HITS_MADE = 19 };

// By eTeamID
enum { POWERS_DAISY, POWERS_DK, POWERS_LUIGI, POWERS_MARIO, POWERS_PEACH, POWERS_WALUIGI, POWERS_WARIO, POWERS_YOSHI,
       POWERS_SUPER };

// The captain's Super Strike aura, named as cFielder does
static const char *powers_aura(int team)
{
    static char name[32] STATE;
    sprintf(name, "%s_captain_sts_effect", GetTeamName(team));
    return name;
}

// The ready glow, an effect the game doesn't use; it lasts until it is killed
#define POWERS_GLOW "captain_sts_button"
#define POWERS_TORNADO "Tornado"
#define POWERS_BOLT "captain_sts_powerup"

#define POWERS_STAR_TIME 4.0f
#define POWERS_DASH_TIME 4.0f
#define POWERS_CYCLONE_TIME 4.0f
#define POWERS_CYCLONE_RANGE 2.2f
#define POWERS_FREEZE_RANGE 5.0f
#define POWERS_FREEZE_TIME 2.5f
#define POWERS_POUND_RANGE 7.0f
#define POWERS_WAFT_RANGE 6.0f
#define POWERS_REVERSED_TIME 4.0f
#define POWERS_TONGUE_RANGE 8.0f
#define POWERS_TILT_ANGLE 3.0f

static float powers_charge[2] STATE;
static int powers_points[2] STATE;
static bool powers_ready[2] STATE;
// The power a full charge fires; the Super Team rolls a random one per charge
static int powers_loaded[2] STATE;
// Below 0 while a CPU side isn't about to fire
static float powers_cpu_wait[2] STATE;
static float powers_glow_check STATE;
static int powers_score[2] STATE;
static unsigned short powers_prev[4] STATE;
static int powers_last_state STATE;
static float powers_last_clock STATE;

static cFielder *powers_cyclone[2] STATE;
static float powers_cyclone_left[2] STATE;
static cFielder *powers_bolt[2] STATE;
static float powers_bolt_left[2] STATE;

// Pads caught in Wario's gas; powers_stick_dir reads the mask
static float powers_reversed[4] STATE;
static cFielder *powers_dazed[4] STATE;
static int powers_reversed_mask STATE;

// DK's tilt. If the pitch tilt differs from what we last set, Bowser, the cheat or the kickoff has taken it over
static bool powers_tilting STATE;
static float powers_tilt_time STATE;
static float powers_tilt_goal STATE;
static float powers_tilt_set STATE;

// The captain first, then the sidekicks
static cFielder *powers_fielder(int side, int i)
{
    return (cFielder *)side_player(side, i);
}

static cFielder *powers_owner(void)
{
    return (cFielder *)g_pBall->owner;
}

static nlVector3 *powers_at(cFielder *fielder)
{
    ULTRA_ASSERT(fielder);
    return &fielder->player.character.position;
}

static float powers_dist2(const nlVector3 *a, const nlVector3 *b)
{
    float x = a->x - b->x;
    float y = a->y - b->y;
    return x * x + y * y;
}

static bool powers_is_fielder(cFielder *character)
{
    return character && character->player.character.class_type == CLASS_FIELDER;
}

static bool powers_frozen(cFielder *fielder)
{
    return fielder->frozen != 0;
}

// -1 for a sidekick
static int powers_power_of(cFielder *fielder)
{
    static const signed char powers[NUM_FIELDER_CLASSES] = {
        -1, POWERS_DAISY, POWERS_DK, -1, -1, POWERS_LUIGI, POWERS_MARIO, POWERS_PEACH, -1, POWERS_WALUIGI, POWERS_WARIO,
        POWERS_YOSHI, POWERS_SUPER};
    int class = fielder ? fielder->player.character.character_class : -1;
    return class >= 0 && class < COUNT(powers) ? powers[class] : -1;
}

// The same checks as the game's own blast, but skips a player sent off with a red card, since a blast would wake him
static bool powers_target(cFielder *fielder)
{
    if (!powers_is_fielder(fielder) || cards_held(fielder) || cFielder__IsInvincible(fielder)
        || !cFielder__CanBeBlownUp(fielder))
    {
        return 0;
    }
    int action = fielder->action;
    return action != ACTION_POST_WHISTLE && action != ACTION_SHOOT_TO_SCORE && !fielder->strike_unbreakable;
}

static bool powers_able(cFielder *fielder)
{
    if (!powers_is_fielder(fielder) || cards_held(fielder) || powers_frozen(fielder)
        || cFielder__IsFallenDown(fielder, 0.0f))
    {
        return 0;
    }
    int action = fielder->action;
    if (action >= ACTION_SLIDE_ATTACK_REACT && action <= ACTION_SLIDE_FAIL_REACT)
    {
        return 0;
    }
    return action != ACTION_ELECTROCUTION && action != ACTION_HIT_REACT && action != ACTION_POST_WHISTLE
        && action != ACTION_SHOOT_TO_SCORE;
}

// True during the cut scene, while a strike is kicked, or while the carrier's shot meter is in its Super Strike states
static bool powers_busy(void)
{
    if (g_pGame->captain_strike)
    {
        return 1;
    }
    for (int side = 0; side < 2; side++)
    {
        for (int i = 0; i < 4; i++)
        {
            cFielder *fielder = powers_fielder(side, i);
            if (fielder && fielder->action == ACTION_SHOOT_TO_SCORE)
            {
                return 1;
            }
        }
    }
    cFielder *owner = powers_owner();
    if (powers_is_fielder(owner))
    {
        ShotMeter *meter = owner->shot_meter;
        int state = meter ? meter->state : 0;
        return state >= 3 && state <= 5;
    }
    return 0;
}

static int powers_count(int side, const nlVector3 *at, float range, bool thawed)
{
    int count = 0;
    for (int i = 0; i < 4; i++)
    {
        cFielder *fielder = powers_fielder(!side, i);
        if (powers_target(fielder) && powers_dist2(powers_at(fielder), at) < range * range
            && !(thawed && powers_frozen(fielder)))
        {
            count++;
        }
    }
    return count;
}

// -1 for a CPU one
static int powers_pad_of(cFielder *player)
{
    cAIPad *pad = player->player.pad;
    for (int i = 0; i < 4; i++)
    {
        if (pad && pad == &AIPadManager__mAIPads[i])
        {
            return i;
        }
    }
    return -1;
}

// Attach effects to the pelvis, head, neck, hands or feet only: a joint a fielder lacks is read past his pose
static void powers_attach(cFielder *character, const char *name)
{
    if (character && fxGetGroup(name))
    {
        EmitGeneric(&character->player.character, name, 0);
    }
}

static void powers_detach(cFielder *character, const char *name, bool fade)
{
    void *group = fxGetGroup(name);
    if (character && group)
    {
        if (fade)
        {
            cCharacter__EndEffect(&character->player.character, group);
        }
        else
        {
            cCharacter__KillEffect(&character->player.character, group);
        }
    }
}

// SetBombImpactTime waits distance / 25 seconds, and a distance of 0 is no blast at all
static void powers_blast(cFielder *fielder, const nlVector3 *from, float radius)
{
    nlVector3 *at = powers_at(fielder);
    nlVector3 point = {from->x, from->y, 0.0f};
    if (powers_dist2(at, &point) < 0.0625f)
    {
        point.x = at->x + 0.25f;
        point.y = at->y;
    }
    cFielder__SetBombImpactTime(fielder, &point, radius);
}

// Gives the fielder his own power-up (not the team's), as ActionDeke does for its turbo. Not during a throw animation
static bool powers_give(cFielder *fielder, int type, float seconds)
{
    if (!powers_able(fielder) || cFielder__IsInvincible(fielder) || fielder->powerup_anim >= 0)
    {
        return 0;
    }
    cFielder__CleanUpPowerupEffect(fielder);
    fielder->powerup = type;
    fielder->powerups = 1;
    fielder->powerup_target = 0;
    cFielder__ThrowPowerup(fielder);
    Timer__SetSeconds(&fielder->powerup_effect, seconds);
    return 1;
}

static bool powers_mario(int side, cFielder *mario)
{
    (void)side;
    return powers_give(mario, POWER_UP_STAR, POWERS_STAR_TIME);
}

static bool powers_daisy(int side, cFielder *daisy)
{
    (void)daisy;
    bool any = 0;
    for (int i = 0; i < 4; i++)
    {
        if (powers_give(powers_fielder(side, i), POWER_UP_MUSHROOM, POWERS_DASH_TIME))
        {
            any = 1;
        }
    }
    return any;
}

static bool powers_luigi(int side, cFielder *luigi)
{
    if (powers_cyclone[side])
    {
        return 0;
    }
    powers_attach(luigi, POWERS_TORNADO);
    powers_cyclone[side] = luigi;
    powers_cyclone_left[side] = POWERS_CYCLONE_TIME;
    return 1;
}

// Flings whoever comes close as a shell would. Ends early when Luigi is knocked over or frozen
static void powers_cyclone_tick(int side, float dt)
{
    cFielder *luigi = powers_cyclone[side];
    if (!luigi)
    {
        return;
    }
    powers_cyclone_left[side] -= dt;
    if (powers_cyclone_left[side] <= 0.0f || !powers_able(luigi))
    {
        powers_detach(luigi, POWERS_TORNADO, 1);
        powers_cyclone[side] = 0;
        return;
    }
    nlVector3 *at = powers_at(luigi);
    for (int i = 0; i < 4; i++)
    {
        cFielder *fielder = powers_fielder(!side, i);
        if (!powers_target(fielder) || powers_frozen(fielder))
        {
            continue;
        }
        nlVector3 *them = powers_at(fielder);
        if (powers_dist2(them, at) < POWERS_CYCLONE_RANGE * POWERS_CYCLONE_RANGE)
        {
            nlVector3 away = {them->x - at->x, them->y - at->y, 1.0f};
            if (away.x * away.x + away.y * away.y < 0.01f)
            {
                away.x = 0.4f;
            }
            away.x *= 4.0f;
            away.y *= 4.0f;
            cFielder__CollideWithShellCallback(fielder, 0, 0, at, &away);
        }
    }
}

static bool powers_peach(int side, cFielder *peach)
{
    nlVector3 *at = powers_at(peach);
    if (!powers_count(side, at, POWERS_FREEZE_RANGE, 1))
    {
        return 0;
    }
    play_effect("freeze_shell_explode_big", at);
    PowerupBase__PlayPowerupSound(POWER_UP_FREEZE_SHELL, POWERS_SOUND_HIT, peach->player.character.physics, 100.0f);
    for (int i = 0; i < 4; i++)
    {
        cFielder *fielder = powers_fielder(!side, i);
        if (powers_target(fielder) && powers_dist2(powers_at(fielder), at) < POWERS_FREEZE_RANGE * POWERS_FREEZE_RANGE
            && cFielder__CollideWithFreezeCallback(fielder))
        {
            cFielder__SetFrozen(fielder, POWERS_FREEZE_TIME);
        }
    }
    return 1;
}

static void powers_jolt_nets(float amount)
{
    for (int i = 0; i < 2; i++)
    {
        if (NetMesh__spPositiveXNetMesh[i])
        {
            NetMesh__JoltNet(NetMesh__spPositiveXNetMesh[i], amount);
        }
    }
}

static void powers_tilt_start(int side)
{
    NPCManager *npcs = pBasicStadiumInstance ? pBasicStadiumInstance->npcs : 0;
    Bowser *bowser = npcs ? npcs->bowser : 0;
    cTeam *team = g_pTeams[!side];
    cNet *net = team ? team->net : 0;
    if (powers_tilting || !net || GameInfoManager__IsTiltingFieldOn(g_pGameInfoManager) || (bowser && bowser->alive)
        || __builtin_fabsf(Bowser__mfYAxisTilt) > 0.01f)
    {
        return;
    }
    // The ball is pushed at minus the tilt along x
    powers_tilt_goal = net->location.x > 0.0f ? -POWERS_TILT_ANGLE : POWERS_TILT_ANGLE;
    powers_tilt_time = 0.0f;
    powers_tilt_set = Bowser__mfYAxisTilt;
    powers_tilting = 1;
}

// Half a second to lean, six to stay, one and a half back
static void powers_tilt_tick(float dt)
{
    if (!powers_tilting)
    {
        return;
    }
    if (Bowser__mfYAxisTilt != powers_tilt_set)
    {
        powers_tilting = 0;
        return;
    }
    powers_tilt_time += dt;
    float t = powers_tilt_time;
    float k = 0.0f;
    if (t < 0.5f)
    {
        k = t / 0.5f;
    }
    else if (t < 6.5f)
    {
        k = 1.0f;
    }
    else if (t < 8.0f)
    {
        k = (8.0f - t) / 1.5f;
    }
    Bowser__SetTiltParameters(powers_tilt_goal * k);
    powers_tilt_set = Bowser__mfYAxisTilt;
    if (t >= 8.0f)
    {
        powers_tilting = 0;
    }
}

static bool powers_dk(int side, cFielder *dk)
{
    nlVector3 *at = powers_at(dk);
    if (!powers_count(side, at, POWERS_POUND_RANGE, 0))
    {
        return 0;
    }
    powers_attach(dk, "bowser_land");
    powers_attach(dk, "bomb_landing");
    powers_attach(dk, "dk_slam");
    cWorldSFX__Play(Audio__gStadGenSFX, STAD_SFX_BOBOMB, 70.0f, -1.0f, 1, 100.0f);
    FireCameraRumbleFilter(0.0f, 0.4f);
    powers_jolt_nets(0.04f);
    for (int i = 0; i < 4; i++)
    {
        cFielder *fielder = powers_fielder(!side, i);
        if (powers_target(fielder) && powers_dist2(powers_at(fielder), at) < POWERS_POUND_RANGE * POWERS_POUND_RANGE)
        {
            powers_blast(fielder, at, 3.0f);
        }
    }
    nlVector3 ground = {at->x, at->y, 0.0f};
    cGame__BlowUpPowerups(g_pGame, &ground, 4.0f);
    powers_tilt_start(side);
    return 1;
}

static void powers_confuse(cFielder *fielder)
{
    int pad = powers_pad_of(fielder);
    if (pad < 0)
    {
        return;
    }
    if (powers_dazed[pad] != fielder)
    {
        if (powers_dazed[pad])
        {
            KillDaze(&powers_dazed[pad]->player);
        }
        EmitDaze(&fielder->player);
        powers_dazed[pad] = fielder;
    }
    powers_reversed[pad] = POWERS_REVERSED_TIME;
}

static bool powers_wario(int side, cFielder *wario)
{
    nlVector3 *at = powers_at(wario);
    if (!powers_count(side, at, POWERS_WAFT_RANGE, 0))
    {
        return 0;
    }
    nlVector3 ground = {at->x, at->y, 0.0f};
    nlVector3 high = {at->x, at->y, 0.5f};
    play_effect("bobomb_explode_big", &high);
    play_effect("bobomb_explode_ground_big", &ground);
    play_effect("bobomb_smoke", &high);
    cWorldSFX__Play(Audio__gStadGenSFX, STAD_SFX_BOBOMB, 100.0f, -1.0f, 1, 100.0f);
    FireCameraRumbleFilter(0.0f, 0.3f);
    for (int i = 0; i < 4; i++)
    {
        cFielder *fielder = powers_fielder(!side, i);
        if (powers_target(fielder) && powers_dist2(powers_at(fielder), at) < POWERS_WAFT_RANGE * POWERS_WAFT_RANGE)
        {
            powers_blast(fielder, at, 2.0f);
            powers_confuse(fielder);
        }
    }
    cGame__BlowUpPowerups(g_pGame, &ground, POWERS_WAFT_RANGE);
    return 1;
}

// Only an opposing carrier; without one the charge is kept
static cFielder *powers_storm_target(int side)
{
    cFielder *owner = powers_owner();
    if (powers_is_fielder(owner) && owner->player.team->side != side && powers_target(owner))
    {
        return owner;
    }
    return 0;
}

// An unused lightning effect, the fence's sounds and a blast at the carrier's feet
static bool powers_waluigi(int side, cFielder *waluigi)
{
    (void)waluigi;
    cFielder *target = powers_storm_target(side);
    if (!target)
    {
        return 0;
    }
    if (powers_bolt[side])
    {
        powers_detach(powers_bolt[side], POWERS_BOLT, 0);
    }
    powers_attach(target, POWERS_BOLT);
    powers_attach(target, "electrocution");
    EmitElectrocutionExplosion(&target->player.character);
    cCharacter__Play3DSFX(&target->player.character, 0x46, 2, 100.0f);
    cCharacter__PlayRandomCharDialogue(&target->player.character, 4, 2, 100.0f, -1.0f);
    powers_blast(target, powers_at(target), 1.0f);
    FireCameraRumbleFilter(0.0f, 0.2f);
    powers_bolt[side] = target;
    powers_bolt_left[side] = 1.5f;
    return 1;
}

// The carrier slips as on a banana and the ball flies to Yoshi
static bool powers_yoshi(int side, cFielder *yoshi)
{
    nlVector3 *at = powers_at(yoshi);
    nlVector3 *ball = &g_pBall->position;
    cFielder *owner = powers_owner();
    float range = POWERS_TONGUE_RANGE * POWERS_TONGUE_RANGE;
    if (g_pGame->ball_in_net)
    {
        return 0;
    }
    if (owner)
    {
        if (!powers_is_fielder(owner) || owner->player.team->side == side || !powers_target(owner)
            || powers_frozen(owner) || powers_dist2(powers_at(owner), at) > range)
        {
            return 0;
        }
        if (!cFielder__CollideWithBananaCallback(owner, powers_at(owner)))
        {
            return 0;
        }
    }
    else if (powers_dist2(ball, at) > range)
    {
        return 0;
    }
    if (g_pBall->owner)
    {
        return 1;
    }
    if (g_pBall->pass_target)
    {
        cBall__ClearPassTarget(g_pBall);
    }
    float dx = at->x - ball->x;
    float dy = at->y - ball->y;
    float d = nlSqrt(dx * dx + dy * dy, 1);
    // Too close and the direction is NaN, which breaks the ball's physics
    if (d > 0.5f)
    {
        float speed = (6.0f + 1.6f * d) / d;
        nlVector3 velocity = {dx * speed, dy * speed, 2.5f};
        cBall__ShootRelease(g_pBall, &velocity, 0);
        cBall__InitiateBallBlur(g_pBall, BALL_EFFECT_PERFECT_PASS, 0);
    }
    return 1;
}

// Returns 0 with nobody in reach, so the charge is kept
static bool powers_use(int power, int side, cFielder *source)
{
    switch (power)
    {
    case POWERS_DAISY:
        return powers_daisy(side, source);
    case POWERS_DK:
        return powers_dk(side, source);
    case POWERS_LUIGI:
        return powers_luigi(side, source);
    case POWERS_MARIO:
        return powers_mario(side, source);
    case POWERS_PEACH:
        return powers_peach(side, source);
    case POWERS_WALUIGI:
        return powers_waluigi(side, source);
    case POWERS_WARIO:
        return powers_wario(side, source);
    case POWERS_YOSHI:
        return powers_yoshi(side, source);
    default:
        return 0;
    }
}

static bool powers_cpu_wants(int power, int side, cFielder *source)
{
    nlVector3 *at = powers_at(source);
    cFielder *owner = powers_owner();
    bool theirs = powers_is_fielder(owner) && owner->player.team->side != side;
    bool ours = powers_is_fielder(owner) && owner->player.team->side == side;
    float carrier = theirs ? powers_dist2(powers_at(owner), at) : 10000.0f;
    cTeam *team = g_pTeams[!side];
    cNet *net = team ? team->net : 0;
    switch (power)
    {
    case POWERS_MARIO:
    case POWERS_LUIGI:
        return owner == source || carrier < 36.0f;
    case POWERS_PEACH:
        return carrier < 25.0f || powers_count(side, at, 5.0f, 1) >= 2;
    case POWERS_DAISY:
        // With the ball in the other half
        return ours && net && g_pBall->position.x * net->location.x > 0.0f;
    case POWERS_DK:
        return carrier < 16.0f || powers_count(side, at, 5.0f, 0) >= 2;
    case POWERS_WARIO:
        return carrier < 12.25f || powers_count(side, at, 4.0f, 0) >= 2;
    case POWERS_WALUIGI:
        return theirs;
    case POWERS_YOSHI:
        return carrier < 64.0f;
    default:
        return 0;
    }
}

static cFielder *powers_human_source(int side, int pad)
{
    for (int i = 0; i < 4; i++)
    {
        cFielder *fielder = powers_fielder(side, i);
        if (fielder && fielder->player.pad == &AIPadManager__mAIPads[pad] && powers_power_of(fielder) >= 0)
        {
            return fielder;
        }
    }
    return powers_fielder(side, 0);
}

static cFielder *powers_cpu_source(int side)
{
    nlVector3 *ball = &g_pBall->position;
    cFielder *best = 0;
    float nearest = 0.0f;
    for (int i = 0; i < 4; i++)
    {
        cFielder *fielder = powers_fielder(side, i);
        if (powers_power_of(fielder) >= 0 && powers_able(fielder))
        {
            float d = powers_dist2(powers_at(fielder), ball);
            if (!best || d < nearest)
            {
                best = fielder;
                nearest = d;
            }
        }
    }
    return best;
}

// The kickoff and the Super Strike cut scene remove all effects, so emit the glow again when it is gone
static void powers_glow(int side)
{
    void *group = fxGetGroup(POWERS_GLOW);
    for (int i = 0; i < 4 && group; i++)
    {
        cFielder *fielder = powers_fielder(side, i);
        if (powers_power_of(fielder) >= 0 && !cCharacter__IsPlayingEffect(&fielder->player.character, group))
        {
            EmitGeneric(&fielder->player.character, POWERS_GLOW, 0);
        }
    }
}

static void powers_unglow(int side)
{
    for (int i = 0; i < 4; i++)
    {
        cFielder *fielder = powers_fielder(side, i);
        if (powers_power_of(fielder) >= 0)
        {
            powers_detach(fielder, POWERS_GLOW, 0);
        }
    }
}

// The Super Team shows the aura of the power it loaded, except DK's, which needs his fingers
static void powers_announce(int side)
{
    cFielder *captain = powers_fielder(side, 0);
    int own = powers_power_of(captain);
    int aura = own == POWERS_SUPER && powers_loaded[side] != POWERS_DK ? powers_loaded[side] : own;
    powers_attach(captain, powers_aura(aura));
    powers_glow(side);
    PowerupBase__PlayPowerupSound(POWER_UP_STAR, POWERS_SOUND_ACQUIRE, captain->player.character.physics, 100.0f);
    // CHAR_DIALOGUE_WAVE, his shout to the crowd
    cCharacter__PlayRandomCharDialogue(&captain->player.character, 5, 2, 100.0f, -1.0f);
    for (int pad = 0; pad < 4; pad++)
    {
        if (GameInfoManager__GetPlayingSide(g_pGameInfoManager, pad) == side)
        {
            BeginRumbleAction(0, cPadManager__m_aPads[pad]);
        }
    }
}

static bool powers_fire(int side, cFielder *source)
{
    if (!powers_ready[side] || !powers_able(source) || !powers_use(powers_loaded[side], side, source))
    {
        return 0;
    }
    ULTRA_EVENT("captain power", powers_loaded[side]);
    powers_charge[side] = 0.0f;
    powers_ready[side] = 0;
    powers_cpu_wait[side] = -1.0f;
    powers_unglow(side);
    int own = powers_power_of(powers_fielder(side, 0));
    if (own >= 0)
    {
        powers_attach(source, powers_aura(own));
    }
    cCharacter__PlayRandomCharDialogue(&source->player.character, 0, 2, 100.0f, -1.0f);
    return 1;
}

// A CPU side waits 0.5 to 2 seconds before it fires, so it doesn't fire the moment it can
static void powers_cpu(int side, float dt)
{
    cFielder *source = powers_cpu_source(side);
    if (!source || !powers_cpu_wants(powers_loaded[side], side, source))
    {
        powers_cpu_wait[side] = -1.0f;
        return;
    }
    if (powers_cpu_wait[side] < 0.0f)
    {
        powers_cpu_wait[side] = 0.5f + 0.01f * (float)nlRandom(150, &nlDefaultSeed);
        return;
    }
    powers_cpu_wait[side] -= dt;
    if (powers_cpu_wait[side] <= 0.0f)
    {
        powers_fire(side, source);
    }
}

static void powers_reversed_tick(float dt)
{
    int mask = 0;
    for (int pad = 0; pad < 4; pad++)
    {
        if (powers_reversed[pad] <= 0.0f)
        {
            continue;
        }
        powers_reversed[pad] -= dt;
        if (powers_reversed[pad] > 0.0f)
        {
            mask |= 1 << pad;
        }
        else if (powers_dazed[pad])
        {
            KillDaze(&powers_dazed[pad]->player);
            powers_dazed[pad] = 0;
        }
    }
    powers_reversed_mask = mask;
}

// The lightning cloud's light doesn't end on its own, so remove it after a while
static void powers_bolt_tick(int side, float dt)
{
    if (powers_bolt[side])
    {
        powers_bolt_left[side] -= dt;
        if (powers_bolt_left[side] <= 0.0f)
        {
            powers_detach(powers_bolt[side], POWERS_BOLT, 1);
            powers_bolt[side] = 0;
        }
    }
}

// Ends the running powers; the kickoff's reset clears the rest
static void powers_stop(void)
{
    for (int side = 0; side < 2; side++)
    {
        if (powers_cyclone[side])
        {
            powers_detach(powers_cyclone[side], POWERS_TORNADO, 0);
            powers_cyclone[side] = 0;
        }
        if (powers_bolt[side])
        {
            powers_detach(powers_bolt[side], POWERS_BOLT, 0);
            powers_bolt[side] = 0;
        }
        powers_cpu_wait[side] = -1.0f;
    }
    for (int pad = 0; pad < 4; pad++)
    {
        if (powers_dazed[pad])
        {
            KillDaze(&powers_dazed[pad]->player);
            powers_dazed[pad] = 0;
        }
        powers_reversed[pad] = 0.0f;
    }
    powers_reversed_mask = 0;
    if (powers_tilting)
    {
        if (Bowser__mfYAxisTilt == powers_tilt_set)
        {
            Bowser__SetTiltParameters(0.0f);
        }
        powers_tilting = 0;
    }
}

// The match's objects may be gone, so only our state is reset
static void powers_reset(void)
{
    for (int side = 0; side < 2; side++)
    {
        powers_charge[side] = 0.0f;
        powers_points[side] = 0;
        powers_ready[side] = 0;
        powers_cpu_wait[side] = -1.0f;
        powers_cyclone[side] = 0;
        powers_meter_shown[side] = 0.0f;
        powers_meter_lit[side] = 0.0f;
        powers_meter_glowing[side] = 0.0f;
        powers_bolt[side] = 0;
        powers_score[side] = 0;
    }
    for (int pad = 0; pad < 4; pad++)
    {
        powers_reversed[pad] = 0.0f;
        powers_dazed[pad] = 0;
    }
    powers_reversed_mask = 0;
    powers_tilting = 0;
}

static void powers_goals(void)
{
    for (int side = 0; side < 2; side++)
    {
        cTeam *team = g_pTeams[side];
        int score = team ? team->score : 0;
        if (score > powers_score[side])
        {
            // Half a charge for the side that conceded
            if (powers_charge[!side] < 0.5f)
            {
                ULTRA_EVENT("power half", !side);
            }
            powers_charge[!side] += 0.5f;
        }
        powers_score[side] = score;
    }
}

// StatsTracker::TrackStat, called for every stat in a match. Integers only; powers_frame turns the points into charge
ENTRY_HOOK(0x80185450, 0x9421FFD0, StatsTracker__TrackStat, powers_track)
void powers_track(void *tracker, int stat, int side, int player, int a, int b, int c, int d)
{
    if (side == 0 || side == 1)
    {
        switch (stat)
        {
        case STATS_PASSES_RECEIVED:
            powers_points[side] += 1;
            break;
        case STATS_STEALS:
        case STATS_HITS_MADE:
            powers_points[side] += 2;
            break;
        case STATS_SHOTS_ON_GOAL:
            powers_points[side] += 3;
            break;
        }
    }
    StatsTracker__TrackStat(tracker, stat, side, player, a, b, c, d);
}

// Off during penalties
static bool powers_active(void)
{
    return ultra_value[S_CAPTAIN_POWERS] && g_pGame && g_pBall && ultra_match() && !penalties_on;
}

void powers_match_start(void)
{
    powers_reset();
    powers_last_state = -1;
    powers_last_clock = 0.0f;
}

void powers_frame(void)
{
    // Read every frame, so a button held through the pause or the menus doesn't fire later
    unsigned short pressed[4];
    PADStatus *status = PadStatus__s_Current;
    for (int pad = 0; pad < 4; pad++)
    {
        unsigned short buttons = status ? status[pad].buttons & PAD_DIRECTIONS : 0;
        pressed[pad] = buttons & ~powers_prev[pad];
        powers_prev[pad] = buttons;
    }
    if (!powers_active())
    {
        if (g_pGame && g_pBall)
        {
            powers_stop();
        }
        powers_reset();
        if (ultra_value[S_CAPTAIN_POWERS])
        {
            powers_meter_draw(0, powers_charge, 0.0f);
        }
        return;
    }
    // Paused, or the frame freeze of a hit
    nlTaskManager *tasks = nlTaskManager__m_pInstance;
    if (!tasks || tasks->state != 2)
    {
        return;
    }
    float dt = play_time(&powers_last_clock);
    // A rematch starts at PRE_GAME again
    int state = g_pGame->state;
    if (state != powers_last_state)
    {
        if (state == GS_PRE_GAME)
        {
            powers_reset();
        }
        powers_last_state = state;
    }
    powers_goals();
    // FAST counts every point twice
    int points_full = ultra_value[S_CAPTAIN_POWERS] == POWERS_FAST ? POWERS_FULL_POINTS / 2 : POWERS_FULL_POINTS;
    for (int side = 0; side < 2; side++)
    {
        float was = powers_charge[side];
        powers_charge[side] += (float)powers_points[side] / (float)points_full;
        powers_points[side] = 0;
        if (was < 0.5f && powers_charge[side] >= 0.5f)
        {
            ULTRA_EVENT("power half", side);
        }
        if (powers_charge[side] > 1.0f)
        {
            powers_charge[side] = 1.0f;
        }
    }
    powers_meter_draw(1, powers_charge, dt);
    if (state != GS_GAMEPLAY && state != GS_OVERTIME)
    {
        powers_stop();
        return;
    }
    if (powers_busy())
    {
        return;
    }
    int humans = human_sides();
    powers_glow_check -= dt;
    for (int side = 0; side < 2; side++)
    {
        int power = powers_power_of(powers_fielder(side, 0));
        if (power < 0)
        {
            continue;
        }
        if (!powers_ready[side] && powers_charge[side] >= 1.0f)
        {
            ULTRA_EVENT("power ready", side);
            powers_ready[side] = 1;
            powers_loaded[side] = power == POWERS_SUPER ? (int)nlRandom(POWERS_SUPER, &nlDefaultSeed) : power;
            powers_cpu_wait[side] = -1.0f;
            powers_announce(side);
        }
        else if (powers_ready[side] && powers_glow_check <= 0.0f)
        {
            powers_glow(side);
        }
        if (powers_ready[side] && !(humans >> side & 1))
        {
            powers_cpu(side, dt);
        }
    }
    if (powers_glow_check <= 0.0f)
    {
        powers_glow_check = 0.5f;
    }
    for (int pad = 0; pad < 4; pad++)
    {
        short side = pressed[pad] ? GameInfoManager__GetPlayingSide(g_pGameInfoManager, pad) : -1;
        // With nothing in reach, play the menu's deny sound and flash the line so the press doesn't look lost
        if ((side == 0 || side == 1) && powers_ready[side] && !powers_fire(side, powers_human_source(side, pad)))
        {
            play_sound("WORLDSFX_FE_DENY");
            powers_meter_lit[side] = 1.0f;
            ULTRA_EVENT("power denied", side);
        }
    }
    for (int side = 0; side < 2; side++)
    {
        powers_cyclone_tick(side, dt);
        powers_bolt_tick(side, dt);
    }
    powers_reversed_tick(dt);
    powers_tilt_tick(dt);
}

// cAIPad::GetMovementStickDirection, clrlwi r3,r4,16: every read of a human's stick. r3 is the pad, r4 the camera's
// turn, r0 the angle; the C function returns straight to the game's caller
BRANCH_HOOK(0x8000581C, 0x5483043E, powers_stick_stub)
__asm__(".pushsection .text\n"
        ".globl powers_stick_stub\n"
        "powers_stick_stub:\n"
        "mr 5,0\n"
        "b powers_stick_dir\n"
        ".popsection\n");

// Integers only, since it runs inside every stick read
unsigned powers_stick_dir(cGlobalPad *pad, unsigned turn, unsigned angle)
{
    unsigned direction = (turn + angle) & 0xFFFF;
    int index = pad->index;
    if (index >= 0 && index < 4 && (powers_reversed_mask >> index & 1))
    {
        direction ^= 0x8000;
    }
    return direction;
}
