// Match rules: sidekick Super Strikes, goal limit, match length, underdog, power-ups, Bowser and the electric fence.
// Each value is computed from the stock one every time, so changes never stack.

typedef struct
{
    union
    {
        FIELD(0x08, nlVector3, point);          // contactPoint
        FIELD(0x14, nlVector3, normal);         // wallNormal
    };
} CollisionPlayerWallData;

bool cFielder__CanDoCaptainShootToScore(cFielder *fielder);
int GameInfoManager__GetCustomPowerups(GameInfoManager *info);
void Bowser__ActionReset(Bowser *bowser);
void cTeam__Update(cTeam *team, float dt);
bool cTeam__IncrementPowerupMeter(cTeam *team, float amount);
void cTeam__SetCurrentPowerUp(cTeam *team, int type, int count);
void cPlayer__CollideWithWallCallback(cPlayer *player, const CollisionPlayerWallData *contact);
void cFielder__ShootBallDueToContact(cFielder *fielder, const nlVector3 *incoming);
float cNet__GetNetWidth(void);
float cNet__GetNetHeight(void);
nlVector3 *cCharacter__GetJointPosition(cCharacter *character, int joint);
void cFielder__InitActionElectrocution(cFielder *fielder, const nlVector3 *position, const nlVector3 *normal);
bool cPlayer__IsCaptain(cPlayer *player);
void Goalie__InitActionSTS(Goalie *goalie);
void Goalie__InitActionMove(Goalie *goalie, bool move_now);
void cFielder__DoRegularShooting(cFielder *fielder);
void cFielder__DoCalcShootToScoreResult(cFielder *fielder, float perfect_jump, float perfect_release, float jump,
                                        float release, float green);
void ParticleUpdateTask__SetTimeScale(float scale);
extern float FixedUpdateTask__mTimeScale;
extern cFielder *g_pCurrentlyUpdatingCharacter;

// CheatSettings::CustomPowerups
enum { RULES_CP_EXPLOSIVE = 1, RULES_CP_FREEZING = 2, RULES_CP_SHELLS = 3, RULES_CP_GIANT = 4,
       RULES_CP_ENHANCEMENT = 5 };

enum { RULES_RATE_DOUBLE = 1, RULES_RATE_FAST = 2, RULES_RATE_NEVER = 3, RULES_RATE_FAIR = 4 };
enum { RULES_BOWSER_NONSTOP = 2, RULES_BOWSER_NEVER = 3 };
enum { RULES_FENCE_STRONG = 1, RULES_FENCE_HIGH = 2, RULES_FENCE_OFF = 3 };

#define RULES_FAIR_SECONDS 15.0f

// 0 is the game's own option
static const float rules_times[] = {0, 30, 60, 420, 1200, 1800, 3600};
static const int rules_goals[] = {0, 3, 5, 7, 10, 15};
static const int rules_only[] = {-1, POWER_UP_GREEN_SHELL, POWER_UP_RED_SHELL, POWER_UP_BANANA, POWER_UP_BOBOMB,
                                 POWER_UP_STAR};
SAME_COUNT(match_times, rules_times);
SAME_COUNT(goal_limits, rules_goals);
SAME_COUNT(powerup_types, rules_only);

// For FAIR, the play left until both teams get the next power-up
static float rules_fair_left STATE;

static bool rules_active(void)
{
    return g_pGame && ultra_match();
}

static int rules_behind(cTeam *team)
{
    cTeam *other = g_pTeams[team == g_pTeams[0]];
    return other->score - team->score;
}

// Strikes only (modes.c) always turns it on, since every player needs a way to score there
static bool rules_sidekick_strike(void)
{
    return (ultra_value[S_SIDEKICK_STRIKE] || modes_strikes_match()) && rules_active()
        && GameInfoManager__GetGameplayOptions(g_pGameInfoManager)->shoot2score;
}

// ShotMeter::Update: bl cFielder::CanDoCaptainShootToScore. No Super Strikes in a penalty shootout
CALL_HOOK(0x800628B4, cFielder__CanDoCaptainShootToScore, rules_can_super_strike)
bool rules_can_super_strike(cFielder *fielder)
{
    if (penalties_on)
    {
        return 0;
    }
    return cFielder__CanDoCaptainShootToScore(fielder) || rules_sidekick_strike();
}

// Sidekicks use the game's unused sidekick strike (isCaptainSts 0). The captain's strike can't work for them: a
// sidekick's captain_shoot_to_score is 50 frames long and the captain kicks at frame 106
static bool rules_sidekick_sts(cFielder *fielder)
{
    return rules_sidekick_strike() && !fielder->strike_captain;
}

// cFielder::ActionShootToScore: bl DoRegularShooting. The sidekick strike kicks at frame 27 but judges the meter a
// frame later, so the goalie would get a stale result or none and crash. Judge it here, right before the kick
CALL_HOOK(0x800295D8, cFielder__DoRegularShooting, rules_sts_kick)
void rules_sts_kick(cFielder *fielder)
{
    ULTRA_EVENT("super strike", fielder->strike_captain);
    if (rules_sidekick_sts(fielder))
    {
        GameTweaks *tweaks = g_pGame->tweaks;
        cFielder__DoCalcShootToScoreResult(fielder, tweaks->strike_first_button, tweaks->strike_second_button,
                                           fielder->strike_button1, fielder->strike_button2, fielder->strike_green);
    }
    cFielder__DoRegularShooting(fielder);
}

// cFielder::ActionShootToScore: bl DoCalcShootToScoreResult. Skipped after rules_sts_kick judged a sidekick strike
CALL_HOOK(0x8002897C, cFielder__DoCalcShootToScoreResult, rules_sts_judge)
void rules_sts_judge(cFielder *fielder, float perfect_jump, float perfect_release, float jump, float release,
                     float green)
{
    if (rules_sidekick_sts(fielder) && !fielder->player.ball)
    {
        return;
    }
    cFielder__DoCalcShootToScoreResult(fielder, perfect_jump, perfect_release, jump, release, green);
}

// cFielder::ActionShootToScore: bl ParticleUpdateTask::SetTimeScale. The slow motion lasts until the judging that
// rules_sts_judge skips, so lift it once the ball is gone
CALL_HOOK(0x800284F0, ParticleUpdateTask__SetTimeScale, rules_sts_slow_motion)
void rules_sts_slow_motion(float scale)
{
    cFielder *fielder = g_pCurrentlyUpdatingCharacter;
    if (fielder && rules_sidekick_sts(fielder) && !fielder->player.ball)
    {
        scale = 1.0f;
        FixedUpdateTask__mTimeScale = scale;
    }
    ParticleUpdateTask__SetTimeScale(scale);
}

// cFielder::ActionShootToScore: bl cFielder::SetFrozen in the inlined UnFreezeEveryoneButCaptain. A sidekick strike
// froze nobody, and SetFrozen here would stop everyone and end freeze shell freezes
CALL_HOOK(0x80029654, cFielder__SetFrozen, rules_sts_unfreeze)
void rules_sts_unfreeze(cFielder *fielder, float seconds)
{
    cFielder *shooter = g_pCurrentlyUpdatingCharacter;
    if (shooter && rules_sidekick_sts(shooter))
    {
        return;
    }
    cFielder__SetFrozen(fielder, seconds);
}

// cFielder::DoRegularShooting: bl cPlayer::IsCaptain, so a sidekick's Super Strike counts two goals like a captain's
CALL_HOOK(0x800201D8, cPlayer__IsCaptain, rules_sts_goal)
bool rules_sts_goal(cPlayer *player)
{
    return cPlayer__IsCaptain(player) || rules_sidekick_strike();
}

// bl Goalie::InitActionSTS in Goalie::InitActionSTSSetup and ActionSTSSetup. InitActionSTS uses the save data
// unchecked, which is empty when FindBestSave found nothing; then the goalie gives up as on an offplay
CALL_HOOK(0x80045A34, Goalie__InitActionSTS, rules_goalie_sts)
CALL_HOOK(0x80050158, Goalie__InitActionSTS, rules_goalie_sts)
void rules_goalie_sts(Goalie *goalie)
{
    if (rules_sidekick_strike() && !goalie->shooter && !goalie->save_data)
    {
        Goalie__InitActionMove(goalie, 1);
        return;
    }
    Goalie__InitActionSTS(goalie);
}

// cGame::BeginGame: bl Bowser::ActionReset. Right after this the game rolls Bowser from the match length and the
// Bowser tweaks. The HUD counts down from the tweaks' duration and the rest of the game from cGame's, so set both
CALL_HOOK(0x8003D97C, Bowser__ActionReset, rules_begin_game)
void rules_begin_game(Bowser *bowser)
{
    Bowser__ActionReset(bowser);
    rules_fair_left = RULES_FAIR_SECONDS;
    if (!rules_active())
    {
        return;
    }
    GameTweaks *tweaks = g_pGame->tweaks;
    int time = ultra_value[S_MATCH_TIME];
    // Training runs three hours on cGame only; leave it
    if (time > 0 && time < COUNT(rules_times) && g_pGame->duration == tweaks->duration)
    {
        g_pGame->duration = rules_times[time];
        tweaks->duration = rules_times[time];
    }
    int bowser_rate = ultra_value[S_BOWSER];
    if (bowser_rate && bowser_rate != RULES_BOWSER_NEVER)
    {
        // 0.5 on the disc
        tweaks->bowser_chance = 1.0f;
    }
    if (bowser_rate == RULES_BOWSER_NONSTOP)
    {
        // Start Time 20 on the disc; an End Time below 0 rolls again after every attack
        tweaks->bowser_start = 15.0f;
        tweaks->bowser_end = -1.0f;
    }
}

// Replaces GameInfoManager::IsBowserAttackEnabled. Never during penalties, even if something armed his timer again
BRANCH_HOOK(0x801757F0, 0x880DAD9A, rules_bowser_enabled)
bool rules_bowser_enabled(GameInfoManager *info)
{
    if (g_e3_Build || info->strikers_101 || penalties_on)
    {
        return 0;
    }
    if (ultra_value[S_BOWSER] && rules_active())
    {
        return ultra_value[S_BOWSER] != RULES_BOWSER_NEVER;
    }
    return info->options.bowser;
}

// The power-up meter rate in quarters. Underdog adds half the base rate per goal behind, up to three times the base
static int rules_meter_quarters(cTeam *team)
{
    if (penalties_on)
    {
        return 0;
    }
    if (!rules_active())
    {
        return 4;
    }
    if (ultra_value[S_POWERUP_RATE] == RULES_RATE_FAIR)
    {
        return 0;
    }
    int quarters = ultra_value[S_POWERUP_RATE] == RULES_RATE_DOUBLE ? 8 : 4;
    int behind = rules_behind(team);
    if (ultra_value[S_UNDERDOG] && behind > 0)
    {
        quarters = quarters * (behind < 4 ? 2 + behind : 6) / 2;
    }
    return quarters;
}

// cCharacter's event handler: bl cTeam::IncrementPowerupMeter for a foul (0x3D) and a power shot (0x3E). The hook runs
// mid-handler, so the amount is kept in memory across the calls instead of in f31
CALL_HOOK(0x80011A34, cTeam__IncrementPowerupMeter, rules_meter)
CALL_HOOK(0x80011AEC, cTeam__IncrementPowerupMeter, rules_meter)
bool rules_meter(cTeam *team, float amount)
{
    volatile float kept = amount;
    int quarters = rules_meter_quarters(team);
    if (!quarters)
    {
        return 0;
    }
    return cTeam__IncrementPowerupMeter(team, kept * (float)quarters * 0.25f);
}

// The power-up switches in the game's menu set a chance to 0. No Chain Chomp: in the stock game both teams can't hold
// it at once
#define CHANCE(field) offsetof(GameTweaks, field)
static const struct
{
    char type;
    short chance;
} rules_fair_kinds[] = {
    {POWER_UP_GREEN_SHELL, CHANCE(green_shell_chance)}, {POWER_UP_RED_SHELL, CHANCE(red_shell_chance)},
    {POWER_UP_SPINY_SHELL, CHANCE(spiny_shell_chance)}, {POWER_UP_FREEZE_SHELL, CHANCE(freeze_shell_chance)},
    {POWER_UP_BANANA, CHANCE(banana_chance)},           {POWER_UP_BOBOMB, CHANCE(bobomb_chance)},
    {POWER_UP_MUSHROOM, CHANCE(mushroom_chance)},       {POWER_UP_STAR, CHANCE(star_chance)}};

static int rules_chance(GameTweaks *tweaks, int kind)
{
    return *(int *)((char *)tweaks + rules_fair_kinds[kind].chance);
}

// The custom power-up cheats, applied as AwardPowerup does
static bool rules_fair_allowed(int type)
{
    switch (GameInfoManager__GetCustomPowerups(g_pGameInfoManager))
    {
    case RULES_CP_EXPLOSIVE:
        return type == POWER_UP_BOBOMB;
    case RULES_CP_FREEZING:
        return type == POWER_UP_FREEZE_SHELL;
    case RULES_CP_SHELLS:
        return type <= POWER_UP_FREEZE_SHELL;
    case RULES_CP_GIANT:
        return type <= POWER_UP_FREEZE_SHELL || type == POWER_UP_BOBOMB;
    case RULES_CP_ENHANCEMENT:
        return type == POWER_UP_MUSHROOM || type == POWER_UP_STAR;
    }
    return 1;
}

// The count AwardPowerup gives a captain without a multiples bonus
static int rules_fair_count(int type, GameTweaks *tweaks)
{
    float roll = nlRandom(1000, &nlDefaultSeed) / 1000.0f;
    if (GameInfoManager__GetCustomPowerups(g_pGameInfoManager) == RULES_CP_GIANT)
    {
        return 1;
    }
    if (type <= POWER_UP_FREEZE_SHELL)
    {
        return roll < tweaks->shell_five_chance + tweaks->shell_three_chance ? 3 : 1;
    }
    if (type == POWER_UP_BOBOMB)
    {
        return roll < tweaks->bobomb_five_chance + tweaks->bobomb_three_chance ? 3 : 1;
    }
    if (type == POWER_UP_BANANA)
    {
        return roll < tweaks->banana_five_chance + tweaks->banana_three_chance ? 3 : 5;
    }
    return 1;
}

// FAIR rolls once and every team with a free slot gets it
static void rules_fair_award(void)
{
    GameTweaks *tweaks = g_pGame->tweaks;
    if (!GameInfoManager__GetGameplayOptions(g_pGameInfoManager)->powerups || g_pGame->pure)
    {
        return;
    }
    int type = -1;
    if (ultra_value[S_POWERUP_TYPE])
    {
        type = rules_only[(int)ultra_value[S_POWERUP_TYPE]];
    }
    else
    {
        int total = 0;
        for (int i = 0; i < COUNT(rules_fair_kinds); i++)
        {
            int chance = rules_chance(tweaks, i);
            if (chance > 0 && rules_fair_allowed(rules_fair_kinds[i].type))
            {
                total += chance;
            }
        }
        if (total <= 0)
        {
            return;
        }
        int roll = nlRandom(total, &nlDefaultSeed);
        for (int i = 0; i < COUNT(rules_fair_kinds) && type < 0; i++)
        {
            int chance = rules_chance(tweaks, i);
            if (chance > 0 && rules_fair_allowed(rules_fair_kinds[i].type))
            {
                if (roll < chance)
                {
                    type = rules_fair_kinds[i].type;
                }
                roll -= chance;
            }
        }
    }
    if (type < 0)
    {
        return;
    }
    int count = rules_fair_count(type, tweaks);
    for (int t = 0; t < 2; t++)
    {
        cTeam *team = g_pTeams[t];
        if (team && (team->powerups[0].type == -1 || team->powerups[1].type == -1))
        {
            cTeam__SetCurrentPowerUp(team, type, count);
        }
    }
}

// cGame::Update: bl cTeam::Update, not called while paused. FAST fills the meter in a second. FAIR counts down on the
// home team's update only
CALL_HOOK(0x8003CC14, cTeam__Update, rules_team_update)
void rules_team_update(cTeam *team, float dt)
{
    cTeam__Update(team, dt);
    if (!rules_active() || penalties_on)
    {
        return;
    }
    int state = g_pGame->state;
    if (state != GS_GAMEPLAY && state != GS_OVERTIME)
    {
        return;
    }
    if (ultra_value[S_POWERUP_RATE] == RULES_RATE_FAST)
    {
        cTeam__IncrementPowerupMeter(team, dt);
    }
    else if (ultra_value[S_POWERUP_RATE] == RULES_RATE_FAIR && team == g_pTeams[0])
    {
        rules_fair_left -= dt;
        if (rules_fair_left <= 0.0f && !g_pGame->captain_strike)
        {
            rules_fair_award();
            rules_fair_left = RULES_FAIR_SECONDS;
        }
    }
}

// Underdog turns a power-up into a star, spiny or red shell (if enabled), with a chance of a third per goal behind
static int rules_better(cTeam *team, int type)
{
    int behind = rules_behind(team);
    if (behind <= 0 || type == POWER_UP_STAR || type == POWER_UP_SPINY_SHELL || type == POWER_UP_CHAIN_CHOMP)
    {
        return type;
    }
    if (GameInfoManager__GetCustomPowerups(g_pGameInfoManager) || (int)nlRandom(3, &nlDefaultSeed) >= behind)
    {
        return type;
    }
    GameTweaks *tweaks = g_pGame->tweaks;
    int better[3];
    int count = 0;
    if (tweaks->star_chance > 0)
    {
        better[count++] = POWER_UP_STAR;
    }
    if (tweaks->spiny_shell_chance > 0)
    {
        better[count++] = POWER_UP_SPINY_SHELL;
    }
    if (tweaks->red_shell_chance > 0)
    {
        better[count++] = POWER_UP_RED_SHELL;
    }
    return count ? better[nlRandom(count, &nlDefaultSeed)] : type;
}

// PowerupBase::AwardPowerup: bl cTeam::SetCurrentPowerUp. A replaced pick keeps the game's counts for its type
CALL_HOOK(0x8005ECCC, cTeam__SetCurrentPowerUp, rules_award)
void rules_award(cTeam *team, int type, int count)
{
    if (rules_active())
    {
        if (ultra_value[S_POWERUP_RATE] == RULES_RATE_NEVER || ultra_value[S_POWERUP_RATE] == RULES_RATE_FAIR)
        {
            return;
        }
        int picked = type;
        if (ultra_value[S_UNDERDOG])
        {
            type = rules_better(team, type);
        }
        if (ultra_value[S_POWERUP_TYPE])
        {
            type = rules_only[(int)ultra_value[S_POWERUP_TYPE]];
        }
        if (type != picked)
        {
            if (type == POWER_UP_STAR)
            {
                count = 1;
            }
            else if (type == POWER_UP_BANANA)
            {
                count = count < 3 ? 3 : count;
            }
            else
            {
                count = count > 3 ? 3 : count;
            }
        }
    }
    cTeam__SetCurrentPowerUp(team, type, count);
}

static int rules_fence(void)
{
    return rules_active() ? ultra_value[S_FENCE] : 0;
}

static bool rules_fence_strong(void)
{
    int fence = rules_fence();
    return fence == RULES_FENCE_STRONG || fence == RULES_FENCE_HIGH;
}

// HIGH VOLTAGE only zaps in play while running, tackling or sliding, so never mid-kick or in a Super Strike
static bool rules_touch_zaps(cFielder *fielder)
{
    int state = g_pGame->state;
    int action = fielder->action;
    if (rules_fence() != RULES_FENCE_HIGH || (state != GS_GAMEPLAY && state != GS_OVERTIME))
    {
        return 0;
    }
    if (action != ACTION_RUNNING && action != ACTION_RUNNING_WB && action != ACTION_RUNNING_WB_TURBO
        && action != ACTION_RUNNING_WB_TURBO_TURN && action != ACTION_HIT && action != ACTION_SLIDE_ATTACK)
    {
        return 0;
    }
    return !cFielder__IsInvincible(fielder) && !cards_benched_now(fielder);
}

// cFielder::CollideWithWallCallback: bl cPlayer::CollideWithWallCallback. The game zaps those a hit, bob-omb or
// Super Strike knocked into the boards; SUPER STRONG adds slide tackles, shells and bananas, HIGH VOLTAGE every touch
CALL_HOOK(0x80023A74, cPlayer__CollideWithWallCallback, rules_wall_touch)
void rules_wall_touch(cFielder *fielder, const CollisionPlayerWallData *contact)
{
    cPlayer__CollideWithWallCallback(&fielder->player, contact);
    if (!rules_fence_strong() || fielder->frozen)
    {
        return;
    }
    int action = fielder->action;
    bool touch = rules_touch_zaps(fielder);
    if (!touch && action != ACTION_SLIDE_ATTACK_REACT && action != ACTION_SHELL_REACT && action != ACTION_BANANA_REACT)
    {
        return;
    }
    cCharacter *character = &fielder->player.character;
    float y = __builtin_fabsf(contact->point.y);
    float z = __builtin_fabsf(cCharacter__GetJointPosition(character, character->bip_joint)->z);
    if (y <= cNet__GetNetWidth() * 0.5f && z <= cNet__GetNetHeight())
    {
        return;
    }
    if (touch)
    {
        cFielder__CleanUpPowerupEffect(fielder);
        if (g_pBall->pass_target == &fielder->player)
        {
            cBall__ClearPassTarget(g_pBall);
        }
        if (g_pBall->owner == &fielder->player)
        {
            cPlayer__ReleaseBall(&fielder->player);
            cFielder__ShootBallDueToContact(fielder, &contact->normal);
        }
        ULTRA_EVENT("high voltage", action);
    }
    cFielder__InitActionElectrocution(fielder, &contact->point, &contact->normal);
}

// cFielder::CollideWithWallCallback: bl cFielder::InitActionElectrocution
CALL_HOOK(0x80023B14, cFielder__InitActionElectrocution, rules_game_zap)
void rules_game_zap(cFielder *fielder, const nlVector3 *position, const nlVector3 *normal)
{
    if (rules_fence() == RULES_FENCE_OFF)
    {
        ULTRA_EVENT("fence off zap", fielder->action);
        return;
    }
    ULTRA_EVENT("fence zap", fielder->action);
    cFielder__InitActionElectrocution(fielder, position, normal);
}

// The flash of a ball or a shell on the boards. Strikes only flashes the goal mouth with its own call
CALL_HOOK(0x80010840, EmitElectricFenceBallEffect, rules_fence_flash)
CALL_HOOK(0x80010BC4, EmitElectricFenceBallEffect, rules_fence_flash)
void rules_fence_flash(const nlVector3 *at, const nlVector3 *direction, unsigned long emitter, bool no_spark)
{
    if (rules_fence() == RULES_FENCE_OFF)
    {
        ULTRA_EVENT("fence off flash", 0);
        return;
    }
    EmitElectricFenceBallEffect(at, direction, emitter, no_spark);
}

// cFielder::ActionElectrocution: bl cCharacter::SetVelocity, the throw off the fence. Goes about three times as far
CALL_HOOK(0x8002DB90, cCharacter__SetVelocity, rules_zap_launch)
void rules_zap_launch(cCharacter *fielder, const nlVector3 *velocity)
{
    if (rules_fence_strong())
    {
        nlVector3 strong = {velocity->x * 2.0f, velocity->y * 2.0f, velocity->z * 1.6f};
        cCharacter__SetVelocity(fielder, &strong);
        return;
    }
    cCharacter__SetVelocity(fielder, velocity);
}

// With a goal limit, the goal that reaches it ends the match
void rules_frame(void)
{
    int limit = rules_goals[(int)ultra_value[S_GOAL_LIMIT]];
    if (!limit || !rules_active() || g_pGame->state != GS_POST_GOAL)
    {
        return;
    }
    if (!g_pTeams[0] || !g_pTeams[1])
    {
        return;
    }
    int home = g_pTeams[0]->score;
    int away = g_pTeams[1]->score;
    if (home == away || (home < limit && away < limit))
    {
        return;
    }
    if (match_end_at_goal())
    {
        ULTRA_EVENT("goal limit", limit);
    }
}
