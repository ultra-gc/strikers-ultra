// A human defending a Super Strike picks a corner with the stick. The right corner saves it unless the strike was
// perfect. Left and right are the goalie's, since the cut scene has its own cameras. The goal caption bar shows the
// prompt, and also the penalty keeper's prompt and what RANDOM drew (modes.c).

void OverlayManager__RestartGoalOverlay(BaseGameSceneManager *manager);

enum { S2S_SAVED, S2S_SAVED_YELLOW, S2S_SCORE, S2S_SUPER_SHOT };    // eShootToScoreResult

// Turns stick right/left into +y/-y; up and down pick no corner
#define BLOCK_STICK_TURN 0x4000

static const CaptionNote block_pick = {TEXT("PICK A CORNER!"), TEXT("HOLD THE STICK LEFT OR RIGHT")};

static const CaptionNote *block_shown STATE;

static bool block_on(void)
{
    return ultra_value[S_STRIKE_BLOCK] && g_pGame && ultra_match() && !penalties_on;
}

static int block_keeping_side(cFielder *kicker)
{
    return g_pTeams[kicker->player.team == g_pTeams[0]]->side;
}

// cFielder::CalcShootToScoreShot: bl DoFindBestShotTarget. The target's y is the corner. Mid-kick, so integers only
CALL_HOOK(0x80022954, cFielder__DoFindBestShotTarget, block_strike_target)
void block_strike_target(cFielder *kicker, nlVector3 *target, float *speed, bool strike)
{
    cFielder__DoFindBestShotTarget(kicker, target, speed, strike);
    if (!block_on())
    {
        return;
    }
    cTeam *keeping = g_pTeams[kicker->player.team == g_pTeams[0]];
    int picked = humans_corner(keeping->side, BLOCK_STICK_TURN);
    if (picked == CORNER_NO_HUMAN)
    {
        return;
    }
    // To a goalie at the goal at -x, who faces +x, his right is -y
    if (picked != CORNER_NONE && *float_word(&keeping->net->location.x) >> 31)
    {
        picked = !picked;
    }
    if (kicker->strike_result == S2S_SUPER_SHOT)
    {
        ULTRA_EVENT("block perfect", picked);
    }
    else if (picked != !(*float_word(&target->y) >> 31))
    {
        ULTRA_EVENT("block wrong", picked);
    }
    else
    {
        kicker->strike_result = S2S_SAVED;
        ULTRA_EVENT("block saved", picked);
    }
}

// A sidekick's strike is judged right before his kick, so it always gets the prompt
static bool block_wanted(void)
{
    if (!block_on() || !g_pBall || !g_pTeams[0] || !g_pTeams[1])
    {
        return 0;
    }
    cPlayer *owner = g_pBall->owner;
    if (!owner || owner->character.class_type != CLASS_FIELDER)
    {
        return 0;
    }
    cFielder *kicker = (cFielder *)owner;
    if (kicker->action != ACTION_SHOOT_TO_SCORE || !(human_sides() >> block_keeping_side(kicker) & 1))
    {
        return 0;
    }
    return !kicker->strike_captain || (g_pGame->captain_strike && kicker->strike_result != S2S_SUPER_SHOT);
}

static void block_say(BaseSceneHandler *bar, const CaptionNote *note)
{
    TLTextInstance *name = slide1_node(bar, "Name");
    TLTextInstance *description = slide1_node(bar, "Description");
    TLTextInstance *time = slide1_node(bar, "Time");
    if (name && description && time)
    {
        TLTextInstance__SetString(name, note->name);
        TLTextInstance__SetString(description, note->text);
        time->instance.visible = 0;
        OverlayManager__RestartGoalOverlay(OverlayManager__s_pInstance);
    }
}

// The bar's name is a game text by id, which SetString replaced; put it back
static void block_done(BaseSceneHandler *bar)
{
    TLTextInstance *name = slide1_node(bar, "Name");
    if (name)
    {
        text_restore(name);
    }
}

static const CaptionNote *block_note(void)
{
    return block_wanted() || penalties_keeper_picks() ? &block_pick : modes_drawn_note();
}

void block_frame(void)
{
    const CaptionNote *note = block_note();
    if (!note && !block_shown)
    {
        return;
    }
    BaseGameSceneManager *manager = OverlayManager__s_pInstance;
    BaseSceneHandler *bar = manager ? BaseGameSceneManager__GetScene(manager, OVERLAY_GOAL) : 0;
    FEScene *scene = bar ? bar->scene : 0;
    if (!scene || !scene->valid || !bar->presentation)
    {
        block_shown = 0;
        return;
    }
    if (note && note != block_shown)
    {
        block_say(bar, note);
        if (note == &block_pick)
        {
            ULTRA_EVENT("block prompt", 0);
        }
        else
        {
            ULTRA_EVENT("mode note", 0);
        }
    }
    else if (!note)
    {
        block_done(bar);
    }
    bar->visible = note != 0;
    block_shown = note;
}
