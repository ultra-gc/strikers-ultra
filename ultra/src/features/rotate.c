// Rotating teams: with three or four humans in a friendly, the human sides change at the kickoff after every goal, and
// each goal gives a point to every human on the scoring side. The kickoff assigns the pads from
// BasicGameInfo::mPadSides, so we write those right before it.

void GameInfoManager__OnPreGameState(GameInfoManager *info);
void cGame__ResetForKickOff(cGame *game);
extern const unsigned char PAD_COLOURS[4][3];   // feHelpFuncs.cpp: each pad's red, green and blue

static bool rotate_on STATE;
// The pads that play, lowest first
static int rotate_count STATE;
static int rotate_pads[4] STATE;
static int rotate_step STATE;
// A goal or the end of a match since the last kickoff
static bool rotate_due STATE;
// Each side's score as already counted into rotate_points
static int rotate_score[2] STATE;
static int rotate_points[4] STATE;
#define ROTATE_NAME_SIZE 72
static unsigned short rotate_names[2][ROTATE_NAME_SIZE] STATE;
static unsigned short rotate_ranking[200] STATE;
static bool rotate_named STATE;

// 0 home, 1 away, -1 a pad that doesn't play
static short *rotate_sides(void)
{
    GameInfoManager *info = g_pGameInfoManager;
    ULTRA_ASSERT(!info || (info->mode >= 0 && info->mode < COUNT(info->infos)));
    BasicGameInfo *game_info = info ? info->infos[info->mode] : 0;
    return game_info ? game_info->pad_sides : 0;
}

// The home pads of a step as a bit mask. Steps 3 to 5 are steps 0 to 2 with the sides swapped.
static int rotate_group(int step)
{
    int group = rotate_count == 4 ? 1 << rotate_pads[0] | 1 << rotate_pads[1 + step % 3] : 1 << rotate_pads[step % 3];
    if (step >= 3)
    {
        int all = 0;
        for (int i = 0; i < rotate_count; i++)
        {
            all |= 1 << rotate_pads[i];
        }
        group = all & ~group;
    }
    return group;
}

static void rotate_write(short *sides)
{
    int group = rotate_group(rotate_step);
    for (int i = 0; i < rotate_count; i++)
    {
        int pad = rotate_pads[i];
        sides[pad] = (group >> pad & 1) ? 0 : 1;
    }
}

// Keeps sides that already match a step, otherwise starts at step 0
static bool rotate_setup(short *sides)
{
    int home = 0;
    rotate_count = 0;
    for (int pad = 0; pad < 4; pad++)
    {
        if (sides[pad] == 0 || sides[pad] == 1)
        {
            rotate_pads[rotate_count++] = pad;
            if (sides[pad] == 0)
            {
                home |= 1 << pad;
            }
        }
    }
    if (rotate_count < 3)
    {
        return 0;
    }
    for (rotate_step = 0; rotate_step < 6; rotate_step++)
    {
        if (home == rotate_group(rotate_step))
        {
            return 1;
        }
    }
    rotate_step = 0;
    rotate_write(sides);
    return 1;
}

// The pause menu can change the sides. A pad that joined or left restarts the rotation; if a side has no human left,
// the sides stay as the players set them.
static void rotate_next(short *sides)
{
    int all = 0;
    int home = 0;
    int away = 0;
    for (int pad = 0; pad < 4; pad++)
    {
        if (sides[pad] == 0)
        {
            home |= 1 << pad;
        }
        else if (sides[pad] == 1)
        {
            away |= 1 << pad;
        }
    }
    for (int i = 0; i < rotate_count; i++)
    {
        all |= 1 << rotate_pads[i];
    }
    if (!home || !away)
    {
        return;
    }
    if ((home | away) != all)
    {
        rotate_on = rotate_setup(sides);
        return;
    }
    rotate_step = (rotate_step + 1) % 6;
    ULTRA_EVENT("rotated", rotate_step);
    rotate_write(sides);
}

// Adds new goals to the points of the humans on the scoring side. A score that went down is a rematch.
static void rotate_tally(short *sides)
{
    for (int t = 0; t < 2; t++)
    {
        cTeam *team = g_pTeams[t];
        int side = team->side;
        int score = team->score;
        if (side < 0 || side > 1)
        {
            continue;
        }
        if (score > rotate_score[side])
        {
            for (int i = 0; i < rotate_count; i++)
            {
                if (sides[rotate_pads[i]] == side)
                {
                    rotate_points[rotate_pads[i]] += score - rotate_score[side];
                }
            }
            rotate_due = 1;
        }
        rotate_score[side] = score;
    }
}

static bool rotate_ready(void)
{
    return rotate_on && g_pGame && g_pTeams[0] && g_pTeams[1] && rotate_sides();
}

// Writes "P3" in the colour of the pad's player markers
static int rotate_put_pad(unsigned short *to, int at, int size, int pad)
{
    const unsigned char *rgb = PAD_COLOURS[pad];
    char tag[3] = {'P', (char)('1' + pad), 0}, colour[7];
    sprintf(colour, "%02X%02X%02X", rgb[0], rgb[1], rgb[2]);
    at = text_put(to, at, size, "{clr:");
    at = text_put(to, at, size, colour);
    at = text_put(to, at, size, "}");
    at = text_put(to, at, size, tag);
    return text_put(to, at, size, "{clr:p}");
}

static bool rotate_same(const unsigned short *a, const unsigned short *b)
{
    while (*a && *a == *b)
    {
        a++;
        b++;
    }
    return *a == *b;
}

// The names beside the score in the HUD's IN and OUT slides. SetString replaces the captain's name (a loc id), and
// text_restore brings it back.
static void rotate_scoreboard(bool ours)
{
    BaseSceneHandler *hud = match_hud();
    if (!hud || ours == rotate_named)
    {
        return;
    }
    for (int s = 0; s < 2; s++)
    {
        TLInstance *layer = hud_layer(hud, s);
        for (int side = 0; side < 2; side++)
        {
            TLTextInstance *name = layer ? hud_name(layer, side) : 0;
            if (!name)
            {
                continue;
            }
            if (ours)
            {
                TLTextInstance__SetString(name, rotate_names[side]);
            }
            else
            {
                text_restore(name);
            }
        }
    }
    rotate_named = ours;
}

// Shows each side's pads and the game mode's note (modes.c) beside the score
static void rotate_show_sides(short *sides)
{
    unsigned short text[2][ROTATE_NAME_SIZE];
    for (int side = 0; side < 2; side++)
    {
        int at = 0;
        text[side][0] = 0;
        for (int pad = 0; sides && pad < 4; pad++)
        {
            if (sides[pad] == side)
            {
                if (at)
                {
                    // A + is a button in the game's fonts
                    at = text_put(text[side], at, ROTATE_NAME_SIZE, " ");
                }
                at = rotate_put_pad(text[side], at, ROTATE_NAME_SIZE, pad);
            }
        }
        at = modes_put_note(text[side], at, ROTATE_NAME_SIZE, side);
        ULTRA_ASSERT(at < ROTATE_NAME_SIZE - 1);
    }
    if (!rotate_same(text[0], rotate_names[0]) || !rotate_same(text[1], rotate_names[1]))
    {
        for (int side = 0; side < 2; side++)
        {
            for (int i = 0; i < ROTATE_NAME_SIZE; i++)
            {
                rotate_names[side][i] = text[side][i];
            }
        }
        rotate_named = 0;
    }
    rotate_scoreboard(1);
}

// "1.  P3   5", most points first
static void rotate_make_ranking(void)
{
    int order[4];
    int count = 0;
    for (int i = 0; i < rotate_count; i++)
    {
        int pad = rotate_pads[i];
        int at = count++;
        while (at > 0 && rotate_points[order[at - 1]] < rotate_points[pad])
        {
            order[at] = order[at - 1];
            at--;
        }
        order[at] = pad;
    }
    int size = COUNT(rotate_ranking);
    int at = 0;
    rotate_ranking[0] = 0;
    for (int i = 0; i < count; i++)
    {
        char number[8] = {(char)('1' + i), '.', ' ', ' ', 0};
        if (i)
        {
            at = text_put(rotate_ranking, at, size, "{p}");
        }
        at = text_put(rotate_ranking, at, size, number);
        at = rotate_put_pad(rotate_ranking, at, size, order[i]);
        at = text_put(rotate_ranking, at, size, "   ");
        at = text_put_number(rotate_ranking, at, size, rotate_points[order[i]]);
    }
}

// After a friendly the menu shows STANDINGS: the ranking goes in MESSAGE 1, moved up over the hidden series columns
void rotate_post_game(BaseSceneHandler *scene)
{
    if (!rotate_on)
    {
        return;
    }
    TLTextInstance *title = slide1_node(scene, "Title");
    TLTextInstance *message = slide1_node(scene, "MESSAGE 1");
    TLInstance *left = slide1_node(scene, "numeric_column_sm1");
    TLInstance *right = slide1_node(scene, "numeric_column_sm2");
    if (!title || !message || !left || !right)
    {
        return;
    }
    rotate_make_ranking();
    ULTRA_EVENT("standings", rotate_count);
    TLTextInstance__SetString(title, TEXT("STANDINGS"));
    left->visible = 0;
    right->visible = 0;
    TLInstance__SetAssetPosition(&message->instance, 0.0f, 115.0f, 0.0f);
    TLTextInstance__SetString(message, rotate_ranking);
}

// TransitionTask::InitializeGameState: bl GameInfoManager::OnPreGameState, before ApplyDifficultySettings reads the
// sides
CALL_HOOK(0x80171F18, GameInfoManager__OnPreGameState, rotate_pre_game)
void rotate_pre_game(GameInfoManager *info)
{
    GameInfoManager__OnPreGameState(info);
    rotate_on = 0;
    rotate_due = 0;
    rotate_named = 0;
    for (int i = 0; i < 4; i++)
    {
        rotate_points[i] = 0;
    }
    rotate_score[0] = rotate_score[1] = 0;
    short *sides = rotate_sides();
    if (ultra_value[S_ROTATE] && friendly_match() && sides)
    {
        rotate_on = rotate_setup(sides);
    }
}

// cGame::InitGameState: bl cGame::ResetForKickOff, which assigns the pads from the new sides
CALL_HOOK(0x8003C964, cGame__ResetForKickOff, rotate_kickoff)
void rotate_kickoff(cGame *game)
{
    if (rotate_ready())
    {
        short *sides = rotate_sides();
        rotate_tally(sides);
        if (rotate_due)
        {
            rotate_due = 0;
            rotate_next(sides);
        }
    }
    cGame__ResetForKickOff(game);
}

// Runs after cGame::Update, so a goal counts for the pairing that scored it. A rematch starts with the next pairing.
void rotate_frame(void)
{
    bool rotating = rotate_ready();
    if (rotating)
    {
        rotate_tally(rotate_sides());
        if (g_pGame->state == GS_END_GAME)
        {
            rotate_due = 1;
        }
    }
    else if (!g_pGame || !modes_has_note())
    {
        if (g_pGame && rotate_named)
        {
            rotate_scoreboard(0);
        }
        return;
    }
    rotate_show_sides(rotating ? rotate_sides() : 0);
}
