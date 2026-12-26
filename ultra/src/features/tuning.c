// Tunes player speed, shot power, the ball's bounce and slide, and super tackles. Speeds scale each fielder's
// FielderTweaks, the ball settings change PhysicsBall.cpp's globals, and shots and tackles are hooks.

// g_BallBounce, then g_BallBounceGround and g_BallBounceWall
extern float g_BallBounce[3];
extern float g_BallFriction;
extern float g_BallFrictionWall;
extern float g_BallRollingResistance;

bool cFielder__InitActionHitReact(cFielder *self, cPlayer *attacker, unsigned short direction, bool frame_lock);
void cFielder__InitActionSlideAttackReact(cFielder *self, cPlayer *attacker, bool skip_event);
void nlSinCos(float *sin, float *cos, unsigned short angle);

// The values of S_PLAYER_SPEED and S_SHOT_POWER
static const float tuning_speeds[] = {1.0f, 1.25f, 1.5f, 2.0f, 0.75f, 0.5f};
static const float tuning_shots[] = {1.0f, 1.5f, 2.0f, 3.0f, 0.75f, 0.5f};
SAME_COUNT(player_speeds, tuning_speeds);
SAME_COUNT(shot_powers, tuning_shots);

// ODE restitution off players and posts, the ground and the walls (the game has 0.25, 0.375 and 0.45)
static const float tuning_bounces[][3] = {{0}, {0.45f, 0.6f, 0.7f}, {0.65f, 0.85f, 0.9f}, {0.05f, 0.05f, 0.1f}};
SAME_COUNT(ball_bounces, tuning_bounces);
// Factors on the rolling resistance (5.0) and contact friction (3.0). Passes are aimed as if the ball kept its speed,
// so the stickiest value stays mild
static const float tuning_slides[][2] = {{1.0f, 1.0f}, {0.4f, 0.5f}, {0.1f, 0.1f}, {2.0f, 1.5f}};
SAME_COUNT(ball_grips, tuning_slides);

// Speeds and accelerations both scale, so a faster player gets up to speed and stops in the same time
typedef struct
{
    union
    {
        FIELD(0x24, float, jog);                // fJoggingSpeed
        FIELD(0x28, float, run);                // fRunningSpeed
        FIELD(0x4C, float, run_accel);          // fRunningAccel
        FIELD(0x50, float, run_decel);          // fRunningDecel
        FIELD(0x54, float, run_stop);           // fRunningStopDecel
        FIELD(0x60, float, strafe);             // fRunningStrafeSpeed
        FIELD(0x64, float, backwards);          // fRunningBackwardsSpeed
        FIELD(0x68, float, strafe_accel);       // fRunningStrafeAccel
        FIELD(0x6C, float, strafe_decel);       // fRunningStrafeDecel
        FIELD(0x78, float, turbo);              // fRunningTurboSpeed
        FIELD(0x7C, float, turbo_accel);        // fRunningTurboAccel
        FIELD(0x80, float, turbo_decel);        // fRunningTurboDecel
        FIELD(0x8C, float, ball);               // fRunningWBSpeed
        FIELD(0x90, float, ball_accel);         // fRunningWBAccel
        FIELD(0x94, float, ball_decel);         // fRunningWBDecel
        FIELD(0x98, float, ball_stop);          // fRunningWBStopDecel
        FIELD(0xA4, float, ball_turbo[3]);      // fRunningWBTurboSpeedLevel1 to 3
        FIELD(0xB0, float, ball_turbo_accel);   // fRunningWBTurboAccel
        FIELD(0xB4, float, ball_turbo_decel);   // fRunningWBTurboDecel
        FIELD(0xB8, float, ball_turbo_turn);    // fRunningWBTurboTurnSpeed
        FIELD(0xBC, float, ball_turbo_turn_accel);  // fRunningWBTurboTurnAccel
        FIELD(0xC0, float, ball_turbo_turn_decel);  // fRunningWBTurboTurnDecel
        FIELD(0xDC, float, windup_decel);       // fShotWindupDecel
    };
} FielderTweaks;
#define TWEAK(field) offsetof(FielderTweaks, field)
static const short tuning_speed_fields[] = {
    TWEAK(jog), TWEAK(run), TWEAK(strafe), TWEAK(backwards), TWEAK(turbo), TWEAK(ball), TWEAK(ball_turbo[0]),
    TWEAK(ball_turbo[1]), TWEAK(ball_turbo[2]), TWEAK(ball_turbo_turn), TWEAK(run_accel), TWEAK(run_decel),
    TWEAK(run_stop), TWEAK(strafe_accel), TWEAK(strafe_decel), TWEAK(turbo_accel), TWEAK(turbo_decel),
    TWEAK(ball_accel), TWEAK(ball_decel), TWEAK(ball_stop), TWEAK(ball_turbo_accel), TWEAK(ball_turbo_decel),
    TWEAK(ball_turbo_turn_accel), TWEAK(ball_turbo_turn_decel), TWEAK(windup_decel)};

static float *tuning_field(FielderTweaks *tweaks, int f)
{
    return (float *)((char *)tweaks + tuning_speed_fields[f]);
}

static FielderTweaks *tuning_tweaks[8] STATE;
static float tuning_stock[8][COUNT(tuning_speed_fields)] STATE;
static float tuning_factor[8] STATE;

static float tuning_ball_stock[6] STATE;
static bool tuning_ball_saved STATE;
static bool tuning_ball_changed STATE;

// The demo and Strikers 101 stay stock
static int tuning_level(int setting)
{
    return ultra_match() ? ultra_value[setting] : 0;
}

// Fielders are made while the match loads, after match_start, so look for new ones every frame
static void tuning_speed(void)
{
    float factor = tuning_speeds[tuning_level(S_PLAYER_SPEED)];
    for (int i = 0; i < 8; i++)
    {
        cPlayer *fielder = g_pGame ? g_pCharacters[i] : 0;
        FielderTweaks *tweaks = fielder && fielder->character.class_type == CLASS_FIELDER ? fielder->tweaks : 0;
        if (tweaks != tuning_tweaks[i])
        {
            tuning_tweaks[i] = tweaks;
            tuning_factor[i] = 1.0f;
            if (tweaks)
            {
                for (int f = 0; f < COUNT(tuning_speed_fields); f++)
                {
                    tuning_stock[i][f] = *tuning_field(tweaks, f);
                }
            }
        }
        if (tweaks && factor != tuning_factor[i])
        {
            for (int f = 0; f < COUNT(tuning_speed_fields); f++)
            {
                *tuning_field(tweaks, f) = tuning_stock[i][f] * factor;
            }
            tuning_factor[i] = factor;
        }
    }
}

// Leaves the game's values alone until a setting changes the ball
static void tuning_ball(void)
{
    int bounce = tuning_level(S_BALL_BOUNCE);
    int slide = tuning_level(S_BALL_GRIP);
    if (!tuning_ball_saved)
    {
        for (int i = 0; i < 3; i++)
        {
            tuning_ball_stock[i] = g_BallBounce[i];
        }
        tuning_ball_stock[3] = g_BallRollingResistance;
        tuning_ball_stock[4] = g_BallFriction;
        tuning_ball_stock[5] = g_BallFrictionWall;
        tuning_ball_saved = 1;
    }
    if (!bounce && !slide && !tuning_ball_changed)
    {
        return;
    }
    for (int i = 0; i < 3; i++)
    {
        g_BallBounce[i] = bounce ? tuning_bounces[bounce][i] : tuning_ball_stock[i];
    }
    g_BallRollingResistance = tuning_ball_stock[3] * tuning_slides[slide][0];
    g_BallFriction = tuning_ball_stock[4] * tuning_slides[slide][1];
    g_BallFrictionWall = tuning_ball_stock[5] * tuning_slides[slide][1];
    tuning_ball_changed = bounce || slide;
}

// Every shot but the Super Strike (cFielder::CalcRegularShot). The ball is capped at 50 (PhysicsBall::PreUpdate) and
// ShootAtFast adds rise and drag on top, so above 48 a shot comes in lower than aimed
CALL_HOOK(0x80023208, cFielder__DoFindBestShotTarget, tuning_shot_target_ex)
void tuning_shot_target_ex(cFielder *self, nlVector3 *target, float *speed, bool sts)
{
    cFielder__DoFindBestShotTarget(self, target, speed, sts);
    float factor = tuning_shots[tuning_level(S_SHOT_POWER)];
    if (factor != 1.0f)
    {
        *speed *= factor;
        if (*speed > 48.0f)
        {
            *speed = 48.0f;
        }
    }
}

// The fall moves the character by m_v3AnimMoveAdjust over the animation: 6 metres the way the attacker faces
static void tuning_knockback(cPlayer *victim, cPlayer *attacker)
{
    float x, y;
    nlSinCos(&y, &x, attacker->character.facing);
    victim->character.anim_move.x = 6.0f * x;
    victim->character.anim_move.y = 6.0f * y;
    victim->character.anim_move.z = 0.0f;
}

// The body check, in cFielder::CollideWithCharacterCallback
CALL_HOOK(0x8002465C, cFielder__InitActionHitReact, tuning_hit_react_ex)
bool tuning_hit_react_ex(cFielder *self, cPlayer *attacker, unsigned short direction, bool frame_lock)
{
    bool hit = cFielder__InitActionHitReact(self, attacker, direction, frame_lock);
    if (hit && tuning_level(S_SUPER_TACKLE))
    {
        tuning_knockback(&self->player, attacker);
    }
    return hit;
}

// The slide tackles, there and in cBall::CollideWithCharacterCallback. A player already down keeps the push it has
CALL_HOOK(0x80024B10, cFielder__InitActionSlideAttackReact, tuning_slide_react_ex)
CALL_HOOK(0x80024ED8, cFielder__InitActionSlideAttackReact, tuning_slide_react_ex)
CALL_HOOK(0x800252A0, cFielder__InitActionSlideAttackReact, tuning_slide_react_ex)
CALL_HOOK(0x80025668, cFielder__InitActionSlideAttackReact, tuning_slide_react_ex)
CALL_HOOK(0x8000CC00, cFielder__InitActionSlideAttackReact, tuning_slide_react_ex)
CALL_HOOK(0x8000CC30, cFielder__InitActionSlideAttackReact, tuning_slide_react_ex)
CALL_HOOK(0x8000CC4C, cFielder__InitActionSlideAttackReact, tuning_slide_react_ex)
CALL_HOOK(0x8000CCAC, cFielder__InitActionSlideAttackReact, tuning_slide_react_ex)
CALL_HOOK(0x8000CD0C, cFielder__InitActionSlideAttackReact, tuning_slide_react_ex)
void tuning_slide_react_ex(cFielder *self, cPlayer *attacker, bool skip_event)
{
    bool falls = tuning_level(S_SUPER_TACKLE) && !cFielder__IsFallenDown(self, 0.0f);
    cFielder__InitActionSlideAttackReact(self, attacker, skip_event);
    if (falls)
    {
        tuning_knockback(&self->player, attacker);
    }
}

void tuning_frame(void)
{
    tuning_ball();
    tuning_speed();
}
