// The Ultra menu's settings: their values, help lines and pages. menu.c shows them.

#define ROWS 6

char ultra_value[S_COUNT] STATE;

#define VALUES(name, ...) static const unsigned short *const name[] = {__VA_ARGS__}

// {clr:RRGGBB} colours the text up to {clr:p}
VALUES(off_on, TEXT("{clr:909090}OFF{clr:p}"), TEXT("{clr:50E050}ON{clr:p}"));
VALUES(on_off, TEXT("{clr:50E050}ON{clr:p}"), TEXT("{clr:909090}OFF{clr:p}"));
VALUES(random_picks, TEXT("{clr:909090}OFF{clr:p}"), TEXT("STADIUM"), TEXT("TEAMS"), TEXT("ALL"));
VALUES(bowser_attacks, TEXT("RANDOM"), TEXT("ROLL"), TEXT("JUMP"), TEXT("SHELLS AND JUMPS"), TEXT("STOMP"));
VALUES(game_modes, TEXT("NORMAL"), TEXT("SHORT FUSE (SOLO)"), TEXT("SHORT FUSE (TEAM)"), TEXT("GOLDEN BALL"),
       TEXT("LAST MAN STANDING"), TEXT("STRIKES ONLY"), TEXT("RANDOM"));
VALUES(match_times, TEXT("AS SET"), TEXT("0:30"), TEXT("1:00"), TEXT("7:00"), TEXT("20:00"), TEXT("30:00"),
       TEXT("60:00"));
VALUES(goal_limits, TEXT("{clr:909090}OFF{clr:p}"), TEXT("3 GOALS"), TEXT("5 GOALS"), TEXT("7 GOALS"), TEXT("10 GOALS"),
       TEXT("15 GOALS"));
VALUES(player_speeds, TEXT("100%"), TEXT("125%"), TEXT("150%"), TEXT("200%"), TEXT("75%"), TEXT("50%"));
VALUES(shot_powers, TEXT("100%"), TEXT("150%"), TEXT("200%"), TEXT("300%"), TEXT("75%"), TEXT("50%"));
VALUES(ball_bounces, TEXT("NORMAL"), TEXT("BOUNCY"), TEXT("SUPER BOUNCY"), TEXT("DEAD"));
VALUES(ball_grips, TEXT("NORMAL"), TEXT("SLIPPERY"), TEXT("ICY"), TEXT("STICKY"));
VALUES(powerup_rates, TEXT("NORMAL"), TEXT("2X"), TEXT("FAST"), TEXT("NEVER"), TEXT("FAIR"));
VALUES(powerup_types, TEXT("ALL"), TEXT("GREEN SHELLS"), TEXT("RED SHELLS"), TEXT("BANANAS"), TEXT("BOB-OMBS"),
       TEXT("STARS"));
VALUES(bowsers, TEXT("AS SET"), TEXT("EVERY MATCH"), TEXT("NONSTOP"), TEXT("NEVER"));
VALUES(fences, TEXT("NORMAL"), TEXT("SUPER STRONG"), TEXT("HIGH VOLTAGE"), TEXT("{clr:909090}OFF{clr:p}"));
VALUES(cards, TEXT("{clr:909090}OFF{clr:p}"), TEXT("{clr:50E050}ON{clr:p}"), TEXT("STRAIGHT RED"));
VALUES(series, TEXT("{clr:909090}OFF{clr:p}"), TEXT("BEST OF 3"), TEXT("BEST OF 5"), TEXT("BEST OF 7"));
VALUES(powers, TEXT("{clr:909090}OFF{clr:p}"), TEXT("{clr:50E050}ON{clr:p}"), TEXT("FAST"));
VALUES(mirror_looks, TEXT("SHADOW"), TEXT("METAL"), TEXT("GOLD"));
VALUES(menu_musics, TEXT("NORMAL"), TEXT("DARK"));

// Help per value
VALUES(help_game_mode, TEXT("Plain Strikers, no special rules."),
       TEXT("Hold the ball for 4 seconds and it blows up. Anyone else touching it resets the timer."),
       TEXT("Hold the ball for 10 seconds and it blows up. Only the other team touching it resets the timer."),
       TEXT("4 passes in a row make the ball golden, and a goal with it is worth one more."),
       TEXT("Every goal you score costs you a sidekick. Your fourth goal wins."),
       TEXT("Only Super Strikes count, and sidekicks can strike too. Needs SUPER STRIKE on."),
       TEXT("A random mode every match."));
SAME_COUNT(game_modes, help_game_mode);
VALUES(help_bounce, TEXT("The ball bounces like it always did."), TEXT("A livelier ball."),
       TEXT("The ball keeps almost all its speed when it bounces."), TEXT("A ball that barely bounces."));
SAME_COUNT(ball_bounces, help_bounce);
VALUES(help_grip, TEXT("The ball rolls like it always did."), TEXT("The ball rolls a lot further."),
       TEXT("The ball hardly slows down at all."), TEXT("The ball stops quickly, so passes arrive late."));
SAME_COUNT(ball_grips, help_grip);
VALUES(help_rate, TEXT("Power ups come at the normal rate."), TEXT("Power ups come twice as often."),
       TEXT("A power up about every second."), TEXT("No power ups at all."),
       TEXT("Every 15 seconds both teams get the same power up."));
SAME_COUNT(powerup_rates, help_rate);
VALUES(help_type, TEXT("Every kind of power up, as the game has it."),
       TEXT("Every power up you earn is a green shell."),
       TEXT("Every power up you earn is a red shell."), TEXT("Every power up you earn is a banana."),
       TEXT("Every power up you earn is a bob-omb."), TEXT("Every power up you earn is a star."));
SAME_COUNT(powerup_types, help_type);
VALUES(help_bowser, TEXT("Follows BOWSER ATTACK in GAMEPLAY OPTIONS."),
       TEXT("Bowser shows up in every match."),
       TEXT("Bowser comes after 15 seconds and again after every attack."), TEXT("Bowser stays home."));
SAME_COUNT(bowsers, help_bowser);

VALUES(help_fence, TEXT("The game's fence: it zaps players knocked into it by a hit or a blast."),
       TEXT("Players fly three times as far. A slide tackle, shell or banana into it zaps."),
       TEXT("Every touch zaps and sends you flying."),
       TEXT("No zaps and no sparks. The fence is just a wall."));
SAME_COUNT(fences, help_fence);

VALUES(help_cards, TEXT("No cards."),
       TEXT("Hit a player without the ball: yellow card. Two yellows: off for 15 seconds."),
       TEXT("Hit a player without the ball and you are off for 15 seconds."));
SAME_COUNT(cards, help_cards);
VALUES(help_powers, TEXT("No captain powers."),
       TEXT("Passes, shots, steals and hits fill the meter under your name. When it's full, press the D-pad."),
       TEXT("Passes, shots, steals and hits fill the meter twice as fast. When it's full, press the D-pad."));
SAME_COUNT(powers, help_powers);
VALUES(help_random, TEXT("Captains, sidekicks and stadium as picked."), TEXT("A random stadium every GRUDGE MATCH."),
       TEXT("Random captains and sidekicks every GRUDGE MATCH."),
       TEXT("Random captains, sidekicks and stadium every GRUDGE MATCH."));
SAME_COUNT(random_picks, help_random);
VALUES(help_bowser_attack, TEXT("Bowser picks a random attack."), TEXT("Bowser rolls over the field."),
       TEXT("Bowser jumps on the players."), TEXT("Bowser throws shells, then jumps."),
       TEXT("Bowser stomps and the field tilts."));
SAME_COUNT(bowser_attacks, help_bowser_attack);
VALUES(help_penalties, TEXT("A tie goes to sudden death: next goal wins."),
       TEXT("A tie goes to a penalty shootout."));
SAME_COUNT(off_on, help_penalties);
VALUES(help_beta_powerups, TEXT("Bob-ombs and bananas work as usual."),
       TEXT("Bob-ombs you use can turn into mines. Bananas can grow or explode."));
SAME_COUNT(off_on, help_beta_powerups);
VALUES(help_series, TEXT("Rematches are just more matches."),
       TEXT("Rematches count: first to 2 wins."),
       TEXT("Rematches count: first to 3 wins."),
       TEXT("Rematches count: first to 4 wins."));
SAME_COUNT(series, help_series);
VALUES(help_block, TEXT("Only the goalie stops a Super Strike."),
       TEXT("Pick a corner with the stick during a Super Strike. The right one saves all but a perfect strike."));
SAME_COUNT(off_on, help_block);
VALUES(help_mirror, TEXT("Same captain on both sides: the away team plays in dark violet, with glowing eyes."),
       TEXT("Same captain on both sides: the away team plays in silver."),
       TEXT("Same captain on both sides: the away team plays in gold."));
SAME_COUNT(mirror_looks, help_mirror);
VALUES(help_music, TEXT("The game's own music in the title, menus and cups."),
       TEXT("The beta menu music the game never plays, in the title, menus and cups."));
SAME_COUNT(menu_musics, help_music);

struct setting
{
    const unsigned short *label;
    int count;
    const unsigned short *const *values;
    // One help line, or one per value
    const unsigned short *description;
    const unsigned short *const *value_help;
};

#define SETTING(label, values, help) {TEXT(label), COUNT(values), values, TEXT(help), 0}
#define SETTING_HELPS(label, values, helps) {TEXT(label), COUNT(values), values, 0, helps}

static const struct setting setting_table[S_COUNT] = {
    [S_GAME_MODE] = SETTING_HELPS("GAME MODE", game_modes, help_game_mode),
    [S_STRIKE_BLOCK] = SETTING_HELPS("STRIKE BLOCK", off_on, help_block),
    [S_SERIES] = SETTING_HELPS("SERIES", series, help_series),
    [S_CAPTAIN_POWERS] = SETTING_HELPS("CAPTAIN POWERS", powers, help_powers),
    [S_PENALTIES] = SETTING_HELPS("PENALTIES", off_on, help_penalties),
    [S_RED_CARDS] = SETTING_HELPS("RED CARDS", cards, help_cards),
    [S_ROTATE] = SETTING("ROTATING TEAMS", off_on,
                         "3 or 4 players: new teams after every goal, so everyone plays with everyone."),
    [S_SIDEKICK_STRIKE] = SETTING("SIDEKICK STRIKES", off_on,
                                  "Sidekicks can take Super Strikes too. Needs SUPER STRIKE on."),
    [S_BOWSER] = SETTING_HELPS("BOWSER", bowsers, help_bowser),
    [S_BOWSER_ATTACK] = SETTING_HELPS("BOWSER MOVE", bowser_attacks, help_bowser_attack),
    [S_POWERUP_RATE] = SETTING_HELPS("POWER UP RATE", powerup_rates, help_rate),
    [S_POWERUP_TYPE] = SETTING_HELPS("POWER UP TYPE", powerup_types, help_type),
    [S_BETA_POWERUPS] = SETTING_HELPS("BETA POWER UPS", off_on, help_beta_powerups),
    [S_FENCE] = SETTING_HELPS("ELECTRIC FENCE", fences, help_fence),
    [S_RANDOM] = SETTING_HELPS("RANDOM PICK", random_picks, help_random),
    [S_ALL_CAPTAINS] = SETTING("ALL CAPTAINS", off_on,
                               "Sidekicks become copies of their captain. Only in GRUDGE MATCH."),
    [S_SUPER_TACKLE] = SETTING("SUPER TACKLES", off_on, "Big hits and slide tackles send players flying."),
    [S_UNDERDOG] = SETTING("UNDERDOG", off_on, "The trailing team earns power ups faster and can get better ones."),
    [S_MATCH_TIME] = SETTING("MATCH TIME", match_times,
                             "Match lengths the game doesn't have. AS SET uses GAMEPLAY OPTIONS."),
    [S_GOAL_LIMIT] = SETTING("GOAL LIMIT", goal_limits, "Ends the match early when a team reaches this score."),
    [S_PLAYER_SPEED] = SETTING("PLAYER SPEED", player_speeds, "How fast players run. Goalies keep their speed."),
    [S_SHOT_POWER] = SETTING("SHOT POWER", shot_powers, "How hard normal shots fly."),
    [S_BALL_BOUNCE] = SETTING_HELPS("BALL BOUNCE", ball_bounces, help_bounce),
    [S_BALL_GRIP] = SETTING_HELPS("BALL GRIP", ball_grips, help_grip),
    [S_SUPERHUMAN_CPU] = SETTING("SUPERHUMAN CPU", off_on, "Makes LEGEND even tougher."),
    [S_DESCRIPTIONS] = SETTING("DESCRIPTIONS", on_off, "Shows help under the settings, like this line."),
    [S_MIRROR_LOOK] = SETTING_HELPS("MIRROR LOOK", mirror_looks, help_mirror),
    [S_MENU_MUSIC] = SETTING_HELPS("MENU MUSIC", menu_musics, help_music),
    [S_DBG_MEMORY] = SETTING("MEMORY INFO", off_on, "A bar with the free memory."),
    [S_DBG_CULLING] = SETTING("CULLING INFO", off_on, "Shows what the game does not draw."),
    [S_DBG_SPHERES] = SETTING("BOUNDING SPHERES", off_on, "Draws a sphere around every object."),
    [S_DBG_BOXES] = SETTING("BOUNDING BOXES", off_on, "Draws a box around every model."),
    [S_DBG_SAFE_FRAME] = SETTING("SAFE FRAME", off_on, "Draws the area every TV shows."),
    [S_DBG_SMILER] = SETTING("FRAME SMILER", off_on, "A face that frowns when the game slows down."),
};

int setting_values(int setting)
{
    return setting_table[setting].count;
}

// -1 ends a short page
#define PAGES 6
static const signed char pages[PAGES][ROWS] = {
    {S_GAME_MODE, S_STRIKE_BLOCK, S_CAPTAIN_POWERS, S_PENALTIES, S_RED_CARDS, S_ROTATE},
    {S_BOWSER, S_BOWSER_ATTACK, S_POWERUP_RATE, S_POWERUP_TYPE, S_BETA_POWERUPS, S_FENCE},
    {S_SERIES, S_RANDOM, S_ALL_CAPTAINS, S_SUPER_TACKLE, S_MATCH_TIME, S_GOAL_LIMIT},
    {S_PLAYER_SPEED, S_SHOT_POWER, S_BALL_BOUNCE, S_BALL_GRIP, S_SUPERHUMAN_CPU, S_DESCRIPTIONS},
    {S_SIDEKICK_STRIKE, S_UNDERDOG, S_MIRROR_LOOK, S_MENU_MUSIC, -1, -1},
    {S_DBG_MEMORY, S_DBG_CULLING, S_DBG_SPHERES, S_DBG_BOXES, S_DBG_SAFE_FRAME, S_DBG_SMILER},
};
#ifdef GECKOKIT_DEBUG
// Every setting has a row, a page and, except DEBUG, a place in the save
static void check_settings(void)
{
    for (int id = 0; id < S_COUNT; id++)
    {
        bool shown = 0, saved = id >= S_DBG_MEMORY;
        for (int page = 0; page < PAGES; page++)
        {
            for (int row = 0; row < ROWS; row++)
            {
                shown |= pages[page][row] == id;
            }
        }
        for (int i = 0; i < COUNT(saved_settings); i++)
        {
            saved |= saved_settings[i] == id;
        }
        ULTRA_ASSERT(setting_table[id].count > 0 && shown && saved);
    }
}
#endif

static const unsigned short *const page_headers[PAGES] = {
    TEXT("RULES   1 OF 6"), TEXT("CHAOS   2 OF 6"), TEXT("MATCH   3 OF 6"), TEXT("TUNING   4 OF 6"),
    TEXT("EXTRAS   5 OF 6"), TEXT("DEBUG   6 OF 6")};
