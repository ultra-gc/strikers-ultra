#ifndef ULTRA_H
#define ULTRA_H

// Included by every part of ultra.c: the game, the Ultra menu settings and what the parts use from each other

#include "game.h"

// Stops on the crash screen with the file and line, in debug builds only (GECKOKIT_DEBUG=1)
#ifdef GECKOKIT_DEBUG
void crash_assert(const char *file, int line, const char *check);
#define ULTRA_ASSERT(check) ((check) ? (void)0 : crash_assert(__FILE__, __LINE__, #check))
#else
#define ULTRA_ASSERT(check) ((void)sizeof(check))
#endif

// Debug builds keep the last events in test_events (match.c), which tests/dolphin_test.py reads
#ifdef GECKOKIT_DEBUG
void test_event(const char *event, int value);
extern char StandardAllocator;           // nlMemory, its MemoryAllocator
int MemoryAllocator__TotalFreeMemory(void *allocator);
#define ULTRA_EVENT(event, value) test_event(event, value)
#else
#define ULTRA_EVENT(event, value) ((void)sizeof(value))
#endif

// The Ultra menu settings (settings.c), one byte each in ultra_value[], 0 is the stock game. In the order of the pages.

enum
{
    // Page 1, RULES
    S_GAME_MODE,        // 0 normal, 1 short fuse (solo), 2 short fuse (team), 3 golden ball, 4 last man standing,
                        // 5 strikes only, 6 random
    S_STRIKE_BLOCK,     // 0 off, 1 a human keeping side picks a corner on a Super Strike: the right one saves all but a
                        // perfect one
    S_CAPTAIN_POWERS,   // 0 off, 1 every captain has a power on the D-pad, charged by play, 2 twice as fast
    S_PENALTIES,        // 0 sudden death, 1 a tie goes to penalties, one a side until one scores and the other doesn't
    S_RED_CARDS,        // 0 off, 1 a foul is a yellow and the second a red, 2 every foul is a red: 15 s off the pitch
    S_ROTATE,           // 0 off, 1 the human pairs change after every goal (3 or 4 players, friendlies)

    // Page 2, CHAOS
    S_BOWSER,           // 0 as the game's own option, 1 every match (once, instead of half of them), 2 nonstop, 3 never
    S_BOWSER_ATTACK,    // 0 the game picks, 1 roll, 2 jump, 3 crazy (shells then jumps), 4 stomp (tilts the pitch)
    S_POWERUP_RATE,     // 0 normal, 1 twice as often, 2 about every second, 3 never, 4 fair (same for both, every 15 s)
    S_POWERUP_TYPE,     // 0 all, 1 only green shells, 2 only red shells, 3 only bananas, 4 only bob-ombs, 5 only stars
    S_BETA_POWERUPS,    // 0 off, 1 bob-omb mines, exploding bananas and big bananas (items the game switched off)
    S_FENCE,            // electric fence: 0 normal, 1 super strong, 2 high voltage (every touch zaps), 3 off

    // Page 3, MATCH
    S_SERIES,           // 0 off, the rematches of a friendly are a series: 1 best of 3, 2 best of 5, 3 best of 7
    S_RANDOM,           // 0 off, a new draw every friendly: 1 the stadium, 2 the captains and sidekicks, 3 both
    S_ALL_CAPTAINS,     // 0 off, 1 every sidekick is a copy of its captain (the game's allcaptains switch), friendlies
    S_SUPER_TACKLE,     // 0 off, 1 tackles send players flying
    S_MATCH_TIME,       // 0 as the game's own option, then 0:30, 1:00, 7:00, 20:00, 30:00, 60:00
    S_GOAL_LIMIT,       // 0 off, 1 first to 3, 2 first to 5, 3 first to 7, 4 first to 10, 5 first to 15

    // Page 4, TUNING
    S_PLAYER_SPEED,     // 0 100%, 1 125%, 2 150%, 3 200%, 4 75%, 5 50%
    S_SHOT_POWER,       // 0 100%, 1 150%, 2 200%, 3 300%, 4 75%, 5 50%
    S_BALL_BOUNCE,      // 0 normal, 1 bouncy, 2 super bouncy, 3 dead
    S_BALL_GRIP,        // 0 normal, 1 slippery, 2 ice, 3 sticky
    S_SUPERHUMAN_CPU,   // 0 off, 1 the game's unused Superhuman CPU instead of Legend
    S_DESCRIPTIONS,     // 0 the description of the chosen setting is shown, 1 it is not

    // Page 5, EXTRAS
    S_SIDEKICK_STRIKE,  // 0 off, 1 sidekicks can take Super Strikes
    S_UNDERDOG,         // 0 off, 1 the team that is behind gets help (more and better power-ups)
    S_MIRROR_LOOK,      // 0 shadow, 1 metal, 2 gold: the away side of a friendly when both sides have the same captain
    S_MENU_MUSIC,       // 0 the game's, 1 the Dark_2 music on the disc that the game never plays (title, menus, cups)

    // Page 6, DEBUG: the game's own debug switches (the ones Ralf's debug codes turn on)
    S_DBG_MEMORY,       // the free memory bar
    S_DBG_CULLING,      // what the world culls
    S_DBG_SPHERES,      // the bounding sphere of every object
    S_DBG_BOXES,        // the bounding box of every model
    S_DBG_SAFE_FRAME,   // the safe area of the TV
    S_DBG_SMILER,       // the frame time smiley

    S_COUNT
};

extern char ultra_value[S_COUNT];

OptionsSubMenu *ultra_page_new(FEPresentation *presentation, bool credits);

// Makes the next options scene open the Ultra menu; 2 when Z was pressed on the title
extern char ultra_open_page;
int setting_values(int setting);
// Set by Z on the team select, so the next quick gameplay options show the Ultra menu
extern char ultra_quick_page;
// Set by Y in the Ultra menu
extern char ultra_open_credits;

// A penalty shootout is on (penalties.c) and other features hold off. penalties_end is 1 when kicking at the +x goal.
extern bool penalties_on;
bool penalties_keeper_picks(void);
extern signed char penalties_end;
bool penalties_in_net(cBall *ball, int *side);

// What the goal caption bar says when block.c shows it
typedef struct
{
    const unsigned short *name;
    const unsigned short *text;
} CaptionNote;
const CaptionNote *modes_drawn_note(void);

// Fielders off the pitch, sent off (cards.c) or benched for the penalties. Other features leave them alone.
bool cards_held(const void *fielder);
void cards_bench(const void *fielder);
bool cards_benched_now(const void *fielder);
void cards_keep_off(cFielder *fielder);
void cards_unbench_on_own_half(cFielder *fielder);
void cards_unbench(const void *fielder, const nlVector3 *spot, unsigned short facing);

// A game text by its id (stadium.c)
const unsigned short *loc_string(unsigned long id);

// The match is strikes only (modes.c), so sidekicks can strike
bool modes_strikes_match(void);

// The lost stadium is picked for the next friendly (stadium.c). It plays in The Palace's slot.
#define STADIUM_PALACE 1
extern bool stadium_lost;

// True on our ISO with the packed and sorted files, false on the retail disc boot.dol starts (unpack.c)
bool packed_disc(void);

// Our maker code (geckokit.disc.banner). It is in the ISO's disc ID, and persist.c gives it to the memory card so
// boot.dol uses the same save as the ISO.
#define OUR_MAKER "J8"

#endif
