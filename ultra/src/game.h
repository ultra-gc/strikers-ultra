#ifndef ULTRA_GAME_H
#define ULTRA_GAME_H

// The game (USA G4QE01) as more than one file uses it; addresses are in game.ld. Names follow the decompilation, with
// a method as Class__method and the decompilation's member name in the comment of each field.

#include "geckokit.h"
#include "dvd.h"                // the SDK's DVDCommandBlock

// ButtonComponent::ButtonState
#define BS_B_ONLY 2

// SceneList and ScreenMovement
#define SCENE_MAIN_MENU 3
#define SCENE_CHOOSE_CAPTAINS 8
#define SCENE_QUICK_GAMEPLAY_OPTIONS 49
#define SCENE_OPTIONS 38
#define SCENE_CREDITS 54
#define OVERLAY_HUD 67
#define OVERLAY_GOAL 72
#define SCREEN_NOTHING 0
#define SCREEN_FORWARD 1

// FEInput's directions (stick or D-pad); its buttons are the PADStatus masks
#define FE_ALL_PADS 8
#define FE_LEFT 0xB
#define FE_RIGHT 0xC
#define FE_UP 0xD
#define FE_DOWN 0xE

typedef struct
{
    float x, y, z;
} nlVector3;
// nlTimer counts 1/1024 s
typedef unsigned int Timer;

// The match
typedef struct cPlayer cPlayer;
typedef struct cFielder cFielder;
typedef struct cTeam cTeam;

typedef struct
{
    union
    {
        FIELD(0x08, float, timer);              // m_fTimer, the seconds on the clock
    };
} Clock;

// GameTweaks.ini, read anew for every match
typedef struct
{
    union
    {
        FIELD(0x024, float, duration);          // fGameDuration
        FIELD(0x0B8, int, red_shell_chance);    // nChanceForRedShell
        FIELD(0x0BC, int, green_shell_chance);  // nChanceForGreenShell
        FIELD(0x0C0, int, spiny_shell_chance);  // nChanceForSpinyShell
        FIELD(0x0C4, int, freeze_shell_chance); // nChanceForFreezeShell
        FIELD(0x0C8, int, mushroom_chance);     // nChanceForMushroom
        FIELD(0x0CC, int, banana_chance);       // nChanceForBanana
        FIELD(0x0D0, int, star_chance);         // nChanceForStar
        FIELD(0x0D4, int, bobomb_chance);       // nChanceForBoBomb
        FIELD(0x108, float, shell_five_chance); // fShellFiveChance
        FIELD(0x10C, float, shell_three_chance);  // fShellThreeChance
        FIELD(0x120, float, banana_medium_chance);  // fBananaMediumChance
        FIELD(0x124, float, banana_big_chance); // fBananaBigChance
        FIELD(0x128, float, banana_five_chance);  // fBananaFiveChance
        FIELD(0x12C, float, banana_three_chance);  // fBananaThreeChance
        FIELD(0x130, float, banana_explode_chance);  // fBananaExplodeChance
        FIELD(0x148, float, bobomb_five_chance);  // fBobombFiveChance
        FIELD(0x14C, float, bobomb_three_chance);  // fBobombThreeChance
        FIELD(0x150, float, bobomb_mine_chance);  // fBobombMineChance
        FIELD(0x2D0, float, windup_time);       // fShotWindupTime, a shot wound up all the way
        FIELD(0x294, float, strike_first_button);  // fShootToScorePerfectFirstButtonTime
        FIELD(0x298, float, strike_second_button);  // fShootToScorePerfectSecondButtonTime
        FIELD(0x308, float, bowser_chance);     // fBowserChance
        FIELD(0x30C, float, bowser_start);      // fBowserStartTime
        FIELD(0x310, float, bowser_end);        // fBowserEndTime
    };
} GameTweaks;

// eGameState
enum { GS_PRE_GAME = 0, GS_KICKOFF = 1, GS_POST_GOAL = 2, GS_END_GAME = 3, GS_GAMEPLAY = 4, GS_OVERTIME = 5 };

typedef struct
{
    union
    {
        FIELD(0x04, GameTweaks *, tweaks);      // m_pGameTweaks
        FIELD(0x0C, Clock *, clock);            // m_pGameClock
        FIELD(0x10, bool, ball_in_net);         // m_bBallInNet
        FIELD(0x1C, float, duration);           // m_fGameDuration
        FIELD(0x24, int, state);                // m_eGameState
        FIELD(0x2C, cPlayer *, scorer);         // m_pScorer
        FIELD(0x40, bool, captain_strike);      // mbCaptainShotToScoreOn
        FIELD(0x41, bool, pure);                // mIsPure
        FIELD(0x44, Timer, bowser_timer);       // mBowserTimer
        SIZE(0x5C);
    };
} cGame;

typedef struct
{
    union
    {
        FIELD(0x0C, Timer, no_pickup);          // m_tNoPickupTimer
        FIELD(0x1C, void *, blur);              // m_pBlurHandler
        FIELD(0x20, void *, drawable);          // m_pDrawableBall
        FIELD(0x24, cPlayer *, owner);          // m_pOwner
        FIELD(0x2C, cPlayer *, last_touch);     // m_pLastTouch
        FIELD(0x30, cPlayer *, pass_target);    // m_pPassTarget
        FIELD(0x38, struct PhysicsAIBall *, physics);  // m_pPhysicsBall
        FIELD(0x40, nlVector3, position);       // m_v3Position
        FIELD(0x58, nlVector3, velocity);       // m_v3Velocity
        FIELD(0x98, unsigned, goal_type);       // m_uGoalType
    };
} cBall;

typedef struct PhysicsAIBall
{
    union
    {
        FIELD(0x58, bool, inside_net);          // mbIsInsideNet
    };
} PhysicsAIBall;

typedef struct
{
    union
    {
        FIELD(0x08, nlVector3, location);       // m_v3NetLocation
    };
} cNet;

// ePowerUpType, and a team's power-up slot
enum { POWER_UP_GREEN_SHELL, POWER_UP_RED_SHELL, POWER_UP_SPINY_SHELL, POWER_UP_FREEZE_SHELL, POWER_UP_BANANA,
       POWER_UP_BOBOMB, POWER_UP_CHAIN_CHOMP, POWER_UP_MUSHROOM, POWER_UP_STAR };
typedef struct
{
    int type;                                   // eType (ePowerUpType), -1 for an empty slot
    int count;                                  // nnumOfPowerups
    unsigned char is_new;                       // bIsNew
} PowerUpTeamType;

// Captain first, goalie last. g_pTeams has home 0 and away 1.
typedef struct cTeam
{
    union
    {
        FIELD(0x00, int, side);                 // m_nSide
        FIELD(0x04, cPlayer *, players[5]);     // m_pPlayers
        FIELD(0x28, cFielder *, intercepters[4]);  // m_pBallInterceptOrderedFielders
        FIELD(0x38, cNet *, net);               // m_pNet
        FIELD(0x3C, int, score);                // m_nScore
        FIELD(0x44, PowerUpTeamType, powerups[2]);  // m_ePowerupList
    };
} cTeam;
extern cTeam *g_pTeams[2];

// The pads per port
typedef struct
{
    union
    {
        FIELD(0x04, int, index);                // m_padIndex, the port
        FIELD(0x08, unsigned short, angle);     // m_polarAnalogLeft.angle, the +y half is below 0x8000
        FIELD(0x0C, float, magnitude);          // m_polarAnalogLeft.magnitude
    };
} cGlobalPad;
typedef struct
{
    union
    {
        FIELD(0x00, cGlobalPad *, global);      // m_pGlobalPad
    };
} cAIPad;
extern cGlobalPad *cPadManager__m_aPads[4];
extern cAIPad AIPadManager__mAIPads[4];
extern volatile unsigned short cCameraManager__m_aJoystickRemap;
extern PADStatus *PadStatus__s_Current;

// cCharacter is the base of cPlayer, and that of cFielder and Goalie. Fielder classes are Birdo 0 to the Super Team 12.
#define CLASS_FIELDER 2
#define CLASS_GOALIE 3
#define NUM_FIELDER_CLASSES 13
typedef struct
{
    union
    {
        FIELD(0x04, int, character_class);      // m_eCharacterClass
        FIELD(0x14, void *, physics);           // m_pPhysicsCharacter
        FIELD(0x18, nlVector3, position);       // m_v3Position
        FIELD(0x42, unsigned short, facing);    // m_aActualFacingDirection
        FIELD(0x74, nlVector3, anim_move);      // m_v3AnimMoveAdjust
        FIELD(0xA4, int, bip_joint);            // m_nBip01JointIndex_0xA4
        FIELD(0xB4, int, class_type);           // m_eClassType
        FIELD(0xC4, unsigned, normal_texture);  // m_uNormalTextureID, what the model uses
        FIELD(0xC8, unsigned, swap_texture);    // m_uSwapTextureID, what is drawn instead
        FIELD(0x118, struct Blinker *, blinker);  // m_pBlinker
    };
} cCharacter;

typedef struct cPlayer
{
    union
    {
        cCharacter character;
        FIELD(0x1C0, cAIPad *, pad);            // m_pController, null for the AI
        FIELD(0x1C4, void *, tweaks);           // m_pTweaks, the FielderTweaks of a fielder (tuning.c)
        FIELD(0x1C8, cBall *, ball);            // m_pBall
        FIELD(0x1CC, cTeam *, team);            // m_pTeam
        SIZE(0x1D4);
    };
} cPlayer;

typedef struct
{
    union
    {
        FIELD(0x00, int, state);                // m_eShotMeterState
        FIELD(0x04, float, time);               // m_fTime
        FIELD(0x14, float, aim);                // mfSShotAimValue
    };
} ShotMeter;

// eFielderActionState, where the reacts to a hit are 20 to 26
enum { ACTION_ELECTROCUTION = 1, ACTION_HIT = 2, ACTION_HIT_REACT = 3, ACTION_POST_WHISTLE = 11, ACTION_RUNNING = 13,
       ACTION_RUNNING_WB = 14, ACTION_RUNNING_WB_TURBO = 15, ACTION_RUNNING_WB_TURBO_TURN = 16, ACTION_SHOT = 17,
       ACTION_SHOOT_TO_SCORE = 18, ACTION_SLIDE_ATTACK = 19, ACTION_SLIDE_ATTACK_REACT = 20, ACTION_SHELL_REACT = 22,
       ACTION_BANANA_REACT = 23, ACTION_SLIDE_FAIL_REACT = 26 };

typedef struct cFielder
{
    union
    {
        cPlayer player;
        FIELD(0x1D8, int, action);              // m_eActionState (eFielderActionState)
        FIELD(0x1E0, Timer, frozen);            // m_tFrozenTimer
        FIELD(0x3D0, int, strike_result);       // meS2SResult (eShootToScoreResult)
        FIELD(0x224, float, strike_button2);    // mActionShootToScoreVars.fFrameButtonDownTime2
        FIELD(0x228, float, strike_button1);    // .fFrameButtonDownTime1
        FIELD(0x22C, float, strike_green);      // .fGreenRegionWidth
        FIELD(0x245, bool, strike_captain);     // .isCaptainSts
        FIELD(0x247, bool, strike_unbreakable); // .isInUnbreakablePart
        FIELD(0x36C, Timer, powerup_effect);    // m_tPowerupEffectTime
        FIELD(0x370, int, powerup);             // m_ePowerup (ePowerUpType)
        FIELD(0x374, int, powerups);            // mnNumPowerups
        FIELD(0x378, cFielder *, powerup_target);  // m_pPowerupTarget
        FIELD(0x37C, int, powerup_anim);        // m_nPowerupAnimID
        FIELD(0x380, Timer, bomb_impact);       // mtBombImpactTime
        FIELD(0x3CC, ShotMeter *, shot_meter);  // m_pShotMeter
    };
} cFielder;

typedef struct
{
    union
    {
        cPlayer player;
        FIELD(0x1E4, cFielder *, shooter);      // mpShooter
        FIELD(0x1F8, void *, save_data);        // mpSaveData
        FIELD(0x1FC, char, blend_info[1]);      // mBlendInfo
        FIELD(0x299, bool, should_miss);        // mbShouldMiss
    };
} Goalie;

// Fielders 0 to 7 (home 0 to 3, away 4 to 7, captain first), goalies 8 and 9
extern cPlayer *g_pCharacters[10];

// The stadium, its NPCs and Bowser's tilt of the pitch
typedef struct
{
    union
    {
        FIELD(0x119, bool, alive);              // mbAlive
    };
} Bowser;
typedef struct
{
    union
    {
        FIELD(0x1C, Bowser *, bowser);          // mpBowser
    };
} NPCManager;
typedef struct
{
    union
    {
        FIELD(0x188, NPCManager *, npcs);       // mpNPCManager
    };
} BasicStadium;
extern BasicStadium *pBasicStadiumInstance;
void Bowser__SetTiltParameters(float tilt);
extern volatile float Bowser__mfYAxisTilt;
extern char Audio__gStadGenSFX[];
#define STAD_SFX_BOBOMB 0xCE

// A model's packets are 0x4A bytes apart, which a struct with a word at 0x28 can't be, hence glModel__packet
typedef struct
{
    union
    {
        FIELD(0x28, unsigned, texture);         // state.texture[0]
    };
} glModelPacket;
typedef struct
{
    union
    {
        FIELD(0x00, unsigned, packet_count);    // numPackets
        FIELD(0x0C, glModelPacket *, packets);  // packets
    };
} glModel;
#define GL_PACKET_SIZE 0x4A
static inline glModelPacket *glModel__packet(glModel *model, unsigned i)
{
    return (glModelPacket *)((char *)model->packets + i * GL_PACKET_SIZE);
}

unsigned nlRandom(unsigned range, unsigned *seed);
extern unsigned nlDefaultSeed;
void *nlMalloc(unsigned long size, unsigned alignment, bool at_end);
void nlFree(void *data);
void *nlOpen(const char *name);
void nlClose(void *file);
void nlSeek(void *file, unsigned at, unsigned long origin);
void nlRead(void *file, void *to, unsigned size);
void nlReadAsync(void *file, void *to, unsigned size, void (*done)(void *, void *, unsigned, unsigned long),
                 unsigned long parameter);
void *nlLoadEntireFile(const char *name, unsigned long *size, unsigned alignment, int alloc_type);
int sprintf(char *out, const char *format, ...);
void DCStoreRange(void *start, unsigned size);
extern bool g_e3_Build;

// The match-up of a mode. eTeamID has the Super Team last.
enum { TEAM_MYSTERY = 8, NUM_TEAMS = 9 };
typedef struct
{
    union
    {
        FIELD(0x00, int, teams[2]);             // mTeamIndex (eTeamID)
        FIELD(0x08, int, sidekicks[2]);         // mSidekickIndex (eSidekickID)
        FIELD(0x10, int, stadium);              // mStadiumIndex (eStadiumID)
        FIELD(0x14, short, pad_sides[4]);       // mPadSides: 0 home, 1 away, -1 a pad that doesn't play
    };
} BasicGameInfo;

typedef struct
{
    union
    {
        FIELD(0x00, int, team);                 // mUserSelectedTeam (eTeamID)
    };
} BaseCup;

// A cup record in the save, whose padding holds our settings (persist.c)
typedef struct Spoil
{
    union
    {
        FIELD(0x209, unsigned char, padding_a); // after mNumRecords
        FIELD(0x215, unsigned char, padding_b[3]);  // after mIsCPUChamp
        SIZE(0x218);
    };
} Spoil;

// The VISUAL options. Our camera setting is in the padding after mIsAutoZoomCamera (camera.c), so the game saves it.
typedef struct
{
    union
    {
        FIELD(0x00, bool, auto_zoom);           // mIsAutoZoomCamera
        FIELD(0x01, unsigned char, camera);
    };
} VisualSettings;

typedef struct
{
    int skill;                                  // SkillLevel (eSkillLevel)
    int time;                                   // GameTime
    bool powerups;                              // PowerUps
    bool shoot2score;                           // Shoot2Score
    bool bowser;                                // BowserAttackEnabled
    bool rumble;                                // RumbleEnabled
} GameplaySettings;

typedef struct
{
    union
    {
        FIELD(0x04, GameplaySettings, options); // mCurGameGameplayOptions
        FIELD(0x10, BasicGameInfo *, infos[11]);  // mGameInfo
        FIELD(0x2EF8, VisualSettings, visual);  // mUserInfo.mVisualOptions
        FIELD(0x2F20, unsigned char, trophies[2]);  // mUserInfo.mTrophies
        FIELD(0x2F24, struct Spoil, spoils[8]); // mUserInfo.mSpoils
        FIELD(0x4954, int, mode);               // mCurrentMode (eGameModes)
        FIELD(0x4959, bool, strikers_101);      // mIsInStrikers101Mode
        FIELD(0x4960, BaseCup *, cup);          // mCurrentCup
    };
} GameInfoManager;
// GameInfoManager::eGameModes
enum { GM_FRIENDLY = 0, GM_BOWSER_CUP = 4, GM_DEMO = 10 };

// The front end. A scene has the presentation of its .fen, made of slides, layers and nodes in rings
typedef struct FEPresentation FEPresentation;
typedef struct
{
    union
    {
        FIELD(0x08, bool, valid);               // m_bValid
    };
} FEScene;

typedef struct
{
    union
    {
        FIELD(0x08, bool, visible);             // m_bVisible
        FIELD(0x14, FEPresentation *, presentation);  // m_pFEPresentation
        FIELD(0x18, FEScene *, scene);          // m_pFEScene
    };
} BaseSceneHandler;
typedef struct
{
    union
    {
        BaseSceneHandler handler;
        FIELD(0x1C, int, type);                 // mType
        FIELD(0x20, int, held);                 // mElapsedTime, which the game never reads
        FIELD(0x24, bool, swapped);             // mAlreadySwappedTextures: the portraits have loaded
    };
} SuperLoadingScene;
// SuperLoadingScene::TransitionType: into a match or out of it
enum { TT_IN = 0, TT_OUT = 1 };

typedef struct BaseGameSceneManager BaseGameSceneManager;
typedef struct
{
    void *slots[3];
    BaseSceneHandler *(*push)(BaseGameSceneManager *manager, int scene, int movement, int);  // PushScene
} BaseGameSceneManagerVtable;
typedef struct BaseGameSceneManager
{
    union
    {
        FIELD(0x00, const BaseGameSceneManagerVtable *, vtable);
        FIELD(0x04, unsigned, depth);           // mCurrentStackDepth
        FIELD(0x08, int, ids[32]);              // m_sceneStack (SceneList)
        FIELD(0x88, BaseSceneHandler *, handlers[32]);  // mBaseSceneHandlerStack
    };
} BaseGameSceneManager;
extern BaseGameSceneManager *GameSceneManager__s_pInstance;  // the menus
extern BaseGameSceneManager *OverlayManager__s_pInstance;   // a match's HUD and overlays

// A node shows a library object (FELibObject, 0x68 bytes and then what the kind adds), which holds a resource
typedef struct
{
    union
    {
        FIELD(0x10, bool, valid);               // m_bValid
        FIELD(0x14, unsigned, texture);         // m_glTextureHandle
        SIZE(0x20);
    };
} FETextureResource;
typedef struct
{
    union
    {
        FIELD(0x14, void *, font);              // m_pFontReference
    };
} FEFontResource;
typedef struct
{
    union
    {
        FIELD(0x68, FETextureResource *, texture);  // m_pFeTextureResource
        SIZE(0x6C);
    };
} FEImage;
typedef struct
{
    union
    {
        FIELD(0x68, const FEFontResource *, font);  // m_pFeFontResource
    };
} FEText;
typedef struct TLSlide TLSlide;
typedef struct
{
    union
    {
        FIELD(0x68, TLSlide *, slides);         // pChildren, a ring
    };
} TLComponent;
typedef struct TLSlide
{
    union
    {
        FIELD(0x00, TLSlide *, next);           // m_next
        FIELD(0x08, struct TLInstance *, instances);  // m_instances, a ring: the pointer is the last node
        FIELD(0x10, float, start);              // m_start
        FIELD(0x14, float, duration);           // m_duration
        FIELD(0x20, char, name[32]);            // m_szName
        FIELD(0x40, unsigned long, hash);       // m_hash
    };
} TLSlide;
typedef struct FEPresentation
{
    union
    {
        FIELD(0x00, TLSlide *, slides);         // m_slides
        FIELD(0x04, TLSlide *, current);        // m_currentSlide
        FIELD(0x08, float, time);               // m_fadeDuration, the current slide's time
    };
} FEPresentation;
typedef struct
{
    nlVector3 position;                         // v3Position
    nlVector3 rotation;                         // v3Rotation
    nlVector3 scale;                            // v3Scale
    nlVector3 pivot;                            // v3Pivot
    bool visible;                               // bVisible
    unsigned char colour[4];                    // colour (nlColour)
} FELibObjectAttributes;

typedef struct TLInstance
{
    union
    {
        FIELD(0x00, struct TLInstance *, next); // m_next
        FIELD(0x04, struct TLInstance *, prev); // m_prev
        FIELD(0x08, struct TLInstance *, children);  // pChildren, a ring
        FIELD(0x0C, void *, component);         // m_component: an FEImage, FEText or TLComponent
        FIELD(0x10, float, start_time);         // m_fStartTime
        FIELD(0x14, float, duration);           // m_fDuration
        FIELD(0x18, char, name[32]);            // m_szName
        FIELD(0x38, unsigned long, hash);       // m_hash
        FIELD(0x3C, FELibObjectAttributes, attributes);  // m_overloadedAttributes
        FIELD(0x78, int, type);                 // m_type (eTimeLineAssetType)
        FIELD(0x7E, bool, visible);             // m_bVisible
    };
} TLInstance;
#define TL_TEXT 3

// ButtonComponent reads this resource, the draw reads the FEImage's
typedef struct
{
    union
    {
        TLInstance instance;
        FIELD(0x80, FETextureResource *, texture);  // m_pTextureResource
        SIZE(0x84);
    };
} TLImageInstance;

// Overload flag 8 shows the text of its loc id instead of its own string
typedef struct
{
    union
    {
        TLInstance instance;
        FIELD(0x90, unsigned, overload_flags);  // m_OverloadFlags
        FIELD(0xEC, void *, font_string);       // m_pFontString
        FIELD(0xF4, const unsigned short *, user_string);  // m_wcUserString
        SIZE(0x104);
    };
} TLTextInstance;

typedef struct
{
    TLInstance *instance;                       // mButtonInstance
    TLImageInstance *images[3];                 // mButtonImages
    TLTextInstance *labels[3];                  // mButtonLabels
    int count;                                  // mNumButtons
    bool centred;                               // mAlreadyCentred
} ButtonComponent;

typedef struct
{
    union
    {
        FIELD(0x18, TLInstance *, instance);    // mType
        FIELD(0x1C, bool, disabled);            // mDisabled
        SIZE(0x20);
    };
} MenuItem;

typedef struct
{
    union
    {
        FIELD(0x004, MenuItem, items[16]);      // mMenuItems
        FIELD(0x204, int, current);             // mCurrentIndex
        FIELD(0x208, int, count);               // mNumItemsAdded
        SIZE(0x214);
    };
} MenuList;

// The component has a slide per value
typedef struct
{
    union
    {
        MenuList list;
        FIELD(0x218, TLInstance *, component);  // mComponentInstance
    };
} SlideMenuList;

// An options page (OptionsGameplayMenuV2, OptionsVisualMenuV2 and the others)
typedef struct
{
    union
    {
        FIELD(0x00, void *const *, vtable);
        FIELD(0x04, FEPresentation *, presentation);  // m_pres
        FIELD(0x08, TLInstance *, buttons);     // m_buttons
        FIELD(0x10, ButtonComponent, bar);      // mButtons
        FIELD(0x34, MenuList, items);           // mMenuItems
        FIELD(0x248, SlideMenuList *, lists[8]);  // mSlideMenuLists
    };
} OptionsSubMenu;

typedef struct
{
    union
    {
        OptionsSubMenu menu;
        FIELD(0x26C, GameplaySettings *, settings);  // mSettings
        SIZE(0x27C);
    };
} OptionsGameplayMenuV2;

typedef struct
{
    union
    {
        OptionsSubMenu menu;
        FIELD(0x26C, VisualSettings *, settings);  // mSettings
    };
} OptionsVisualMenuV2;

typedef struct
{
    union
    {
        BaseSceneHandler handler;
        FIELD(0x1C, OptionsSubMenu *, submenu); // m_subMenu
        FIELD(0x20, int, state);                // m_curMenuState (eMenuState)
    };
} OptionsScene;
typedef struct
{
    union
    {
        BaseSceneHandler handler;
        FIELD(0x1C, OptionsSubMenu *, submenu); // m_pOptionsMenu
    };
} QuickGameplayOptionsScene;

// Bound by address in game.ld
extern char g_bMemoryOnScreen;

OptionsGameplayMenuV2 *OptionsGameplayMenuV2__ctor(OptionsGameplayMenuV2 *self, FEPresentation *presentation,
                                                   int buttons, GameplaySettings *settings, int skill_to_skip);
void OptionsScene__SceneCreated(OptionsScene *self);
void TLTextInstance__SetString(TLTextInstance *text, const unsigned short *utf16);
TLSlide *TLComponentInstance__GetActiveSlide(TLInstance *component);
void HealthWarningSceneV2__Update(void *self, float dt);
void ProgressiveScanScene__Update(void *self, float dt);
bool FEInput__JustPressed(void *input, int pad, int button, bool remap, int *out_pad);
bool FEInput__IsAutoPressed(void *input, int pad, int button, bool remap, int *out_pad);
extern void *g_pFEInput;
void SingleHighlite__OpenItem(TLInstance *component);
void SingleHighlite__CloseItem(TLInstance *component);
void SingleHighlite__TempDisableSound(void);
void FEAudio__PlayAnimAudioEvent(const char *name, bool loop);
void TLInstance__SetAssetColour(TLInstance *instance, const void *colour);
extern char SubMenuHighliteColour;
extern char SubMenuUnhighliteColour;
void OptionsSubMenu__Update(OptionsSubMenu *self, float dt);
void OptionsScene__ChangeMenuState(OptionsScene *self, int state);
void TitleScene__Update(BaseSceneHandler *self, float dt);
void QuickGameplayOptionsScene__SceneCreated(QuickGameplayOptionsScene *self);
void GameInfoManager__SetMemoryCardData(GameInfoManager *manager, void *data);
void __CARDSetDiskID(const void *id);
unsigned long OSGetTick(void);
// The disc and the SD card on SPI (image.c)
int DVDReadAbsAsyncPrio(DVDCommandBlock *block, void *to, int size, int offset, DVDCallback callback, int priority);
int DVDGetCommandBlockStatus(DVDCommandBlock *block);
int DVDCancelAsync(DVDCommandBlock *block, DVDCallback callback);
int DVDGetDriveStatus(void);
int DVDCheckDisk(void);
unsigned long AudioStreamBuffer___UpdateHandler(void *buffer, unsigned long samples, void *more,
                                               unsigned long more_samples, unsigned long user);
typedef struct
{
    void *head;
    void *tail;
} OSThreadQueue;
void OSSleepThread(OSThreadQueue *queue);
void OSWakeupThread(OSThreadQueue *queue);
int OSDisableInterrupts(void);
int OSRestoreInterrupts(int enabled);
bool EXILock(int channel, int device, void *unlocked);     // false while the SDK has the channel
bool EXIUnlock(int channel);
// Wii mode (wii.c)
void DCInvalidateRange(void *address, unsigned int length);
void DCFlushRange(void *address, unsigned int length);
unsigned int ARInit(unsigned int *blocks, unsigned int count);
unsigned int ARAlloc(unsigned int size);
unsigned int ARFree(unsigned int *length);
unsigned int ARGetSize(void);
void ARStartDMA(unsigned int type, unsigned int main, unsigned int aram, unsigned int length);
void ARQInit(void);
void CARDInitCallback(void *task);
void OSResetSystem(int reset, unsigned int code, bool menu);
void *Config__Global(void);
void Config__Set(void *config, const char *name, bool value);
extern GameInfoManager *g_pGameInfoManager;
void TLInstance__SetAssetScale(TLInstance *instance, float x, float y, float z);
const nlVector3 *TLInstance__GetScale(const TLInstance *instance);
void TLInstance__SetAssetPosition(TLInstance *instance, float x, float y, float z);
const nlVector3 *TLInstance__GetPosition(const TLInstance *instance);
unsigned long nlFont__GetCharWidth(void *font, unsigned short character, unsigned short previous);
void glTextureAdd(unsigned long name, const void *data, unsigned long size);
bool glTextureLoad(unsigned long name);
void BaseGameSceneManager__PopEntireStack(BaseGameSceneManager *manager);
void FEMusic__StartStreamIfDifferent(int stream);
void FEMusic__StopStream(void);
short GameInfoManager__GetPlayingSide(GameInfoManager *info, unsigned short pad);  // 0 home, 1 away, else none
bool GameInfoManager__IsSuperTeamUnlocked(GameInfoManager *info);
bool cFielder__IsFallenDown(cFielder *self, float time);
BaseSceneHandler *BaseGameSceneManager__GetScene(BaseGameSceneManager *manager, int id);
GameplaySettings *GameInfoManager__GetGameplayOptions(GameInfoManager *info);
// eBallShotEffectType
#define BALL_EFFECT_PERFECT_PASS 3
bool cBall__GetInNet(cBall *ball, int *side);
void cBall__WarpTo(cBall *ball, const nlVector3 *at);
void cBall__SetVelocity(cBall *ball, const nlVector3 *velocity, int spin, const nlVector3 *angular);
void cBall__HandleBuzzerBeater(cBall *ball, float seconds);
void cBall__InitiateBallBlur(cBall *ball, int effect, cPlayer *player);
void cBall__ClearPassTarget(cBall *ball);
void cCharacter__SetVelocity(cCharacter *character, const nlVector3 *velocity);
void cCharacter__SetFacingDirection(cCharacter *character, unsigned short direction);
void cPlayer__SetAIPad(cPlayer *player, void *pad);
void cPlayer__ResetDesiredDirections(cPlayer *player, unsigned short direction);
void *memcpy(void *to, const void *from, unsigned size);
void *memmove(void *to, const void *from, unsigned size);
void *memset(void *to, int value, unsigned size);
void cFielder__SetPosition(cFielder *fielder, const nlVector3 *at);
void cFielder__DoFindBestShotTarget(cFielder *fielder, nlVector3 *target, float *speed, bool strike);
void cFielder__SetFrozen(cFielder *fielder, float seconds);
bool cFielder__CanBeBlownUp(cFielder *fielder);
void cFielder__SetBombImpactTime(cFielder *fielder, const nlVector3 *at, float radius);
bool cFielder__IsInvincible(cFielder *fielder);
void cPlayer__ReleaseBall(cPlayer *player);
unsigned long glx_GetFreeMemory(void);
void EmitElectricFenceBallEffect(const nlVector3 *at, const nlVector3 *direction, unsigned long emitter, bool no_spark);
void cFielder__CleanUpPowerupEffect(cFielder *fielder);
void *fxGetGroup(const char *name);
void *EmissionManager__Create(void *group, unsigned short id);
void EmissionController__SetPosition(void *controller, const nlVector3 *at);
void EmitDaze(cPlayer *player);
void KillDaze(cPlayer *player);
unsigned long Audio__PlayWorldSFXbyStr(const char *name, float volume, float delay, bool is_3d, bool keep_track,
                                       const nlVector3 *at, const nlVector3 *direction, unsigned long *type);
unsigned long cWorldSFX__Play(void *sfx, int sound, float volume, float delay, bool keep_track, float panning);
void FireCameraRumbleFilter(float x, float y);

// The match, null outside one, and the ball
extern cGame *g_pGame;
extern cBall *g_pBall;

#endif
