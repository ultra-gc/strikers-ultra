// Makes the rematches of a friendly a best of 3, 5 or 7. The game already counts the wins
// (StatsTracker::mNumGamesWon); this file adds the title, the winner and a reset for the next series.

typedef struct
{
    union
    {
        FIELD(0x4B4, int, games_won[2]);        // mNumGamesWon
    };
} StatsTracker;
extern StatsTracker *StatsTracker__s_pInstance;
int GameInfoManager__GetTeam(GameInfoManager *info, short side);
unsigned long GetLOCTeamName(int team);

static bool series_over STATE;
static unsigned short series_title[24] STATE;
static unsigned short series_winner[64] STATE;

static void series_make_winner(int side)
{
    const unsigned short *name = loc_string(GetLOCTeamName(GameInfoManager__GetTeam(g_pGameInfoManager, (short)side)));
    int at = 0;
    while (name && name[at] && at < 32)
    {
        series_winner[at] = name[at];
        at++;
    }
    text_put(series_winner, at, COUNT(series_winner), " WINS THE SERIES");
}

void series_post_game(BaseSceneHandler *scene)
{
    if (!ultra_value[S_SERIES] || !friendly_match() || rotate_on)
    {
        return;
    }
    TLTextInstance *title = slide1_node(scene, "Title");
    TLTextInstance *message = slide1_node(scene, "MESSAGE 1");
    if (!title || !message)
    {
        return;
    }
    int wanted = ultra_value[S_SERIES] + 1;
    int at = text_put(series_title, 0, COUNT(series_title), "SERIES  BEST OF ");
    text_put_number(series_title, at, COUNT(series_title), 2 * wanted - 1);
    TLTextInstance__SetString(title, series_title);
    int *won = StatsTracker__s_pInstance->games_won;
    ULTRA_EVENT("series game", 10 * won[0] + won[1]);
    if (won[0] >= wanted || won[1] >= wanted)
    {
        series_over = 1;
        series_make_winner(won[1] >= wanted);
        TLTextInstance__SetString(message, series_winner);
        ULTRA_EVENT("series won", won[1] >= wanted);
    }
}

void series_match_start(void)
{
    series_over = 0;
}

void series_frame(void)
{
    if (series_over && g_pGame && g_pGame->state == GS_PRE_GAME)
    {
        series_over = 0;
        StatsTracker__s_pInstance->games_won[0] = 0;
        StatsTracker__s_pInstance->games_won[1] = 0;
        ULTRA_EVENT("series restart", 0);
    }
}
