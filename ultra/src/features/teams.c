// Handles random match-ups, the same captain on both sides, all captains, the unused Superhuman CPU, beta items and
// Bowser's attack.

void SuperLoadingScene__SceneCreated(SuperLoadingScene *scene);
void GameInfoManager__OnPostGameState(GameInfoManager *info);
int GameInfoManager__PickStadium(GameInfoManager *info, bool last_round, int exclude);
// ApplyDifficultySettings: [skill][0] for a side with humans, [skill][1] without
extern int DifficultyMap[5][2];
// From Difficulty<skill>.ini
typedef struct
{
    union
    {
        FIELD(0x0B4, float, goalie_deke_speed); // fGoalieDekeSpeed
        FIELD(0x124, char, file_name[32]);      // mszFileName
        SIZE(0x14C);
    };
} SkillTweaks;
extern SkillTweaks g_sSkillTweaks[2];
int FEMapMenu__GetSelectedItem(void *menu);
bool FEMapMenu__MoveDown(void *menu, bool sound);

// eSidekickID and eDifficultyID
enum { TEAMS_SK_MYSTERY = -2, TEAMS_SIDEKICKS = 4 };
enum { TEAMS_LEGEND = 4, TEAMS_SUPERHUMAN = 5 };
// The bits of RANDOM PICK
enum { TEAMS_RANDOM_STADIUM = 1, TEAMS_RANDOM_TEAMS = 2 };

static const short teams_beta_fields[4] = {offsetof(GameTweaks, bobomb_mine_chance),
                                           offsetof(GameTweaks, banana_explode_chance),
                                           offsetof(GameTweaks, banana_medium_chance),
                                           offsetof(GameTweaks, banana_big_chance)};

static float *teams_beta_field(GameTweaks *tweaks, int i)
{
    return (float *)((char *)tweaks + teams_beta_fields[i]);
}

// Both teams, both sidekicks, the stadium as the menus picked them
static int teams_picked[5] STATE;
static bool teams_picked_lost STATE;
static bool teams_saved STATE;

static bool teams_active(void)
{
    return g_pGame && ultra_match();
}

// CreateCharacters reads the allcaptains key at every match load. Left alone until we turn it on
static void teams_all_captains(bool on)
{
    static bool set STATE;
    if (on || set)
    {
        Config__Set(Config__Global(), "allcaptains", on);
        set = on;
    }
}

// The Super Team only while it is unlocked, as on the captain grid
static int teams_random_captain(int avoid)
{
    int count = GameInfoManager__IsSuperTeamUnlocked(g_pGameInfoManager) ? NUM_TEAMS : TEAM_MYSTERY;
    int pick;
    do
    {
        pick = nlRandom(count, &nlDefaultSeed);
    }
    while (pick == avoid);
    return pick;
}

// The Super Team plays without sidekicks
static int teams_random_sidekick(int team)
{
    return team == TEAM_MYSTERY ? TEAMS_SK_MYSTERY : (int)nlRandom(TEAMS_SIDEKICKS, &nlDefaultSeed);
}

// RANDOM PICK overwrites what the menus picked. The pads keep their sides
static void teams_draw(GameInfoManager *info)
{
    BasicGameInfo *game = info->infos[0];
    int pick = ultra_value[S_RANDOM];
    if (!game || !pick)
    {
        return;
    }
    if (!teams_saved)
    {
        teams_picked[0] = game->teams[0];
        teams_picked[1] = game->teams[1];
        teams_picked[2] = game->sidekicks[0];
        teams_picked[3] = game->sidekicks[1];
        teams_picked[4] = game->stadium;
        teams_picked_lost = stadium_lost;
        teams_saved = 1;
    }
    if (pick & TEAMS_RANDOM_TEAMS)
    {
        int home = teams_random_captain(-1);
        int away = teams_random_captain(home);
        game->teams[0] = home;
        game->teams[1] = away;
        game->sidekicks[0] = teams_random_sidekick(home);
        game->sidekicks[1] = teams_random_sidekick(away);
    }
    // PickStadium is the demo's pick, never a locked one
    if (pick & TEAMS_RANDOM_STADIUM)
    {
        stadium_lost = !nlRandom(8, &nlDefaultSeed);
        game->stadium = stadium_lost ? STADIUM_PALACE : GameInfoManager__PickStadium(info, 0, -1);
    }
}

// Restores what the menus picked before our draw
static void teams_restore(void)
{
    GameInfoManager *info = g_pGameInfoManager;
    BasicGameInfo *game = info ? info->infos[0] : 0;
    if (teams_saved && game)
    {
        game->teams[0] = teams_picked[0];
        game->teams[1] = teams_picked[1];
        game->sidekicks[0] = teams_picked[2];
        game->sidekicks[1] = teams_picked[3];
        game->stadium = teams_picked[4];
        stadium_lost = teams_picked_lost;
    }
    teams_saved = 0;
}

// SuperLoadingScene::SceneCreated in its vtable: the match-up is settled by now and nothing has loaded yet
VTABLE_HOOK(0x802AA06C, SuperLoadingScene__SceneCreated, teams_loading_created)
void teams_loading_created(SuperLoadingScene *scene)
{
    if (scene->type == TT_IN)
    {
        bool friendly = friendly_match();
        teams_all_captains(ultra_value[S_ALL_CAPTAINS] && friendly);
        if (friendly)
        {
            teams_draw(g_pGameInfoManager);
        }
    }
    SuperLoadingScene__SceneCreated(scene);
}

// The team select greys out the captain the other side took (IChooseCaptain). Making every SetItemActive true lets
// both sides take the same captain. The first call only moves the cursor off it, so the second side still starts
// on Luigi
CALL_HOOK(0x800BFB48, FEMapMenu__SetItemActive, teams_skip_taken)
WORD_HOOK(0x800C0158, 0x38A00000, 0x38A00001)  // li r5,0 -> li r5,1
WORD_HOOK(0x800C018C, 0x38A00000, 0x38A00001)  // li r5,0 -> li r5,1
WORD_HOOK(0x800C04D4, 0x38A00000, 0x38A00001)  // li r5,0 -> li r5,1
WORD_HOOK(0x800C087C, 0x38A00000, 0x38A00001)  // li r5,0 -> li r5,1
WORD_HOOK(0x800C09F0, 0x38A00000, 0x38A00001)  // li r5,0 -> li r5,1
void teams_skip_taken(void *menu, int item, bool active)
{
    (void)active;
    if (FEMapMenu__GetSelectedItem(menu) == item)
    {
        FEMapMenu__MoveDown(menu, 1);
    }
}

// TransitionTask::InitializeFEState: bl GameInfoManager::OnPostGameState, back in the menus after a match
CALL_HOOK(0x80171734, GameInfoManager__OnPostGameState, teams_post_game)
void teams_post_game(GameInfoManager *info)
{
    teams_restore();
    GameInfoManager__OnPostGameState(info);
}

// Bowser::ActionInit: bl nlRandom for his attack (eBowserAttackType). Still rolled to keep the random sequence
CALL_HOOK(0x8015BBF4, nlRandom, teams_bowser_roll)
unsigned teams_bowser_roll(unsigned range, unsigned *seed)
{
    unsigned roll = nlRandom(range, seed);
    int attack = ultra_value[S_BOWSER_ATTACK];
    return attack && teams_active() ? (unsigned)(attack - 1) : roll;
}

// Legend's CPU file becomes DifficultySuperhuman.ini (index 5 of g_sDifficultyFileNames)
static void teams_legend_plus(void)
{
    static int stock STATE;
    static bool on STATE;
    bool want = ultra_value[S_SUPERHUMAN_CPU];
    if (!stock)
    {
        stock = DifficultyMap[TEAMS_LEGEND][1];
    }
    if (want != on)
    {
        DifficultyMap[TEAMS_LEGEND][1] = want ? TEAMS_SUPERHUMAN : stock;
        on = want;
    }
}

// DifficultySuperhuman.ini lacks Goalie Deke Speed, so it defaults to 0.5 and the goalie charges at a crawl. Legend
// has 1.3
static void teams_superhuman_goalie(void)
{
    for (int side = 0; side < 2; side++)
    {
        SkillTweaks *skill = &g_sSkillTweaks[side];
        // "DifficultyS..." and the speed as Init left it
        if (skill->file_name[10] == 'S' && skill->goalie_deke_speed == 0.5f)
        {
            skill->goalie_deke_speed = 1.3f;
        }
    }
}

// GameTweaks.ini has these four at 0 (0.33 is the code's own default). Every match makes a new GameTweaks
static void teams_beta_items(void)
{
    static GameTweaks *seen STATE;
    static float stock[4] STATE;
    static bool on STATE;
    GameTweaks *tweaks = g_pGame ? g_pGame->tweaks : 0;
    if (tweaks != seen)
    {
        seen = tweaks;
        on = 0;
        for (int i = 0; tweaks && i < 4; i++)
        {
            stock[i] = *teams_beta_field(tweaks, i);
        }
    }
    bool want = tweaks && ultra_value[S_BETA_POWERUPS] && teams_active();
    if (tweaks && want != on)
    {
        for (int i = 0; i < 4; i++)
        {
            *teams_beta_field(tweaks, i) = want ? 0.33f : stock[i];
        }
        on = want;
    }
}

void teams_frame(void)
{
    teams_legend_plus();
    teams_superhuman_goalie();
    teams_beta_items();
}
