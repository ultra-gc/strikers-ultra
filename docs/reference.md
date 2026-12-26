# Game reference

Content and switches the menus don't reach, and where the gameplay numbers are kept. Addresses are USA (G4QE01), from
the decompilation's `config/G4QE01/symbols.txt`.

## IDs and lists

- `eTeamID`: Daisy 0, DK 1, Luigi 2, Mario 3, Peach 4, Waluigi 5, Wario 6, Yoshi 7, Super Team 8 (`TEAM_MYSTERY`). No
  hidden captains. `eSidekickID`: Toad 0, Koopa 1, Hammer Bros 2, Birdo 3, `SK_MYSTERY` -2 for the Super Team.
- `eStadiumID`: 0 Mario_Stadium (Pipeline Central), 1 The_Palace, 2 DK_Daisy (Konga Coliseum), 3 Wario_Stadium (The
  Underground), 4 Yoshi_Stadium (Crater Field), 5 Super_Stadium (Bowser Stadium), 6 Forbidden_Dome (The Battle Dome).
  Slot 1 is still `STAD_PEACH_TOAD_STADIUM` in the enum.
- `eCharacterClass`: the 12 characters and `MYSTERY`, then 9 goalie classes that are one model with 9 textures.
- `ePowerUpType`: green shell 0, red 1, spiny 2, freeze 3, banana 4, bob-omb 5, Chain Chomp 6, mushroom 7, star 8.
- CPU files: Braindead (every chance 0), `Difficulty0..3`, Human, and `DifficultySuperhuman.ini` (every chance 1.0,
  perfect Super Strikes), which `DifficultyMap$1449` 0x802A01A4 never picks.
- `art/fe/bob.loc` has the key name of every string and `longest.loc` the longest translation of each.

## Unused on the disc

About 40 % of the 615 MiB is never loaded:

| Where | Unused |
|---|---|
| root | `MarioSoccerP.elf` (a bigger build with the Tweaker and DWARF), `MarioSoccerR.elf` (release with 22 MB of DWARF), link maps `MarioSoccerD/P/R/Z.MAP`, `mariosoccerz.dol` (a copy of `main.dol`), `glx.ini`, `DefaultGameplayOptions.ini` |
| `art/characters` | `MarioGreen/Orange/Purple`, `YoshiRed/Brown` (old `.glt` layout, other UVs), sidekick test models, `LuigiGoalie.glg`, 21 `*_rigid.glg` |
| `art/Environment` | `Training_Stadium`, `Peach_Toad_Stadium` (The Lost Palace), `FEStadium`, `Koopadome`, `Peach_Palace`, `Start_Screen`, every `.phy` |
| `art/fe` | 49 `.fen`: older versions, tests, screens that never shipped (`gazette`, `stats_central_menu`, `igcameramenu`, `versus_screen`, `trophy_room*`, `cup_cheater`) |
| other `art` | test balls, `veterancup` and `snipercup` models, killer cameras per captain, an angry crowd `crowd/mad.glt`, the animated props of the old Peach_Palace, 7 `.lua` scripts (nothing runs Lua) |
| `movies` | `nlglogo.thp`, `lesson6jpn.thp` |
| `audio` | see below; also MusyX `.song` files (nothing plays sequences), chants, hecklers, announcer lines for the sidekicks and Bowser |

Of the link maps `Z` is the retail build; `D` and `P` list removed tools (`AnimViewer`, `DebugCam`, the Tweaker,
`TrainingMode`). `ultra/iso.py` leaves the developers' files off the Ultra disc (88 MB); everything else stays.

### How we know a file is never opened

The DOL has no `DVDOpen` and no folder functions. `DVDConvertPathToEntrynum` and `DVDFastOpen` are only called from
`nlOpen` 0x801D0740 and `nlLoadEntireFileToVirtualMemory` 0x801CF04C, so every open needs the full path. A file is used
when the DOL or a used file names it, or a format of the DOL can build its name:

- `characters/%s/%s_%s.glt`, `crowd/...`, `jumbotron/%s.glt`, `transitions/%s`, `{0}_shoottoscorecamera.cam`,
  `%s-GameplayInvisibleModels.bin`, `movies/lesson%d.thp`, `art/nis/...`, the font and `.loc` formats;
- streams: `QueueStream` builds `audio/data/streams/` plus a value of `StreamNames.txt`, with `%%%` filled in, and
  `CrowdMood.ini` names the `RandomChant` and `RandomHeckle` paths;
- the language: `Initialize` sets `g_Language` to 0 (English) for disc ID G4QE and nothing else writes it. Both
  `nlLocalization::Load` calls pass `ingameloc = 0`, so no `*_game.loc` is read, and the in-game and Strikers 101 fonts
  only load for language 5 (Japanese).

A trace of every FST entry opened, over 24 runs through all 8 stadiums, cups, Spoils and Options, matched this. The game
asks for four names that aren't on the disc: `locale.ini`, `platform.ini`, `art/cameras/mario_shoottoscorecamera.cam`
and `peach_toad_stadium-GameplayInvisibleModels.bin`.

### More of what nothing names

| Where | Unused | MB |
|---|---|---|
| `audio/data` | every `.dsp`, `.idsp` and `.song` beside `sebring.*` (the old sound banks) | 51.2 |
| `audio/data/Streams` | `Chants/`, `Gazette/`, `Hecklers/`, `Load Loop/`, `NIS/`, `Stingers/`, `Silence.idsp`, `CHANTS_CAPT_*b_16k`, `ANN_GOAL_GEN_01`, the Apes, Bull, Dog, Elephant and Lion hecklers, `Bowser.idsp`, `FE_Cup_Win_Super_*`, `FE_Custom_32k`, `FE_Spoils_32k`, `STAD_Fanfare_32k` (StreamNames points those names at other files) | 33.4 |
| `movies` | `lesson6jpn.thp`, `nlglogo.thp`: `MovieStart` is only reached through `SetMovieDetails`, for `nlgintrowide`, `nlgintrofull`, `intromovie` and `lesson%d` | 11.7 |
| `art/fe/fonts` | the other languages' fonts (3.2 MB) and 33 Arial, Cepo, Rodin and Futura fonts no format names | 9.2 |
| `art/fe`, `art/fePage` | the older scenes above, `CupLoadingScreensSidekicksUI` (the cups open `CupLoadingScreensUI.res`), `matchup_*`, `health_warning`, `languagetest`, `??_MC_Banner.tpl`, `memcardimages/`, all of `art/fePage` | 9.6 |
| stadiums | `FEStadium`, `Koopadome`, both `Peach_Palace` folders, `Training_Stadium`, the 20 animations of `art/objects/peach_palace`, `shadowvols/Peach_Palace.nlv` | 9.8 |
| `art/characters` | `DonkeykongSidekickA/B/C`, `LuigiSidekick`, `MarioSidekick(A/B/C)`, `TVtruck`, the bystanders' `*_blend.glg` (players load `x.glg` and `x_blend.glg`, bystanders `x.glg` only) | 7.8 |
| `art/fe` | `french`, `german`, `italian`, `spanish`, `japanese`, `ukenglish.loc` and every `*_game.loc` | 0.4 |
| other `art` | `*_triggers.txt` (the game loads the `.trg`), 9 cameras outside the 4 `LoadCameraAnimation` paths, the TV truck and helicopter sideline objects, `stats_gatherer` and `training_mode.byte_code`, `AnimationList`, `SharedAnimationList` | 0.7 |

Named but not seen opened with Ultra's short start: `nlgintrofull.thp` and `nlgintrowide.thp`. `intromovie.thp` (61 MB)
is opened before `intro_abort_ex` ends it. About 88 MB of streams are kept by a `%%%` wildcard (`STAD_Goal_*`,
`STAD_EoG_*`, `STAD_Home_Win_*`, `STAD_*_Intro`, `ANN_*`); some look like duplicates, such as `STAD_Goal_0..10` next to
`01..09`.

### Stadiums nothing loads

All but `art/Peach_Palace` parse with the retail rules (`research/chunks.py`, `wldnames.py`, `texrefs.py`).

| Stadium | Layout | Objects / helpers | NetMesh | What it is |
|---|---|---|---|---|
| Training_Stadium | retail | 275 / 153 | yes | Pipeline Central without crowd, billboards and pipe lift; in the Lost Palace's slot it hangs when the intro starts |
| Peach_Toad_Stadium | old `.glt` | 382 / 4 | yes | the first Peach stadium of slot 1, has its ini rows: The Lost Palace |
| FEStadium | old `.glt` | 67 / 3 | yes | a small stadium in the Mario pipe theme, no ini rows |
| Koopadome | old `.glt` | 29 / 4 | no | a bare prototype; crashes in PhysicsLoader |
| Peach_Palace (Environment) | old `.glt` | 200 / 4 | no | crashes in PhysicsLoader |
| art/Peach_Palace | older still | 32 / 0 | no | can't be loaded |

Koopadome and Peach_Palace would load with `NetMesh::s_bAnimatedNetMeshEnabled` 0x80373AC8 at 0, but with no net.

### Audio

| Track | Form | Length | Note |
|---|---|---|---|
| Dark_2_Title, Dark_2_Options, Dark_2_Cup | ready `.idsp` in `streams/FE/` | 61.9, 92.9, 61.9 s | used by MENU MUSIC |
| Dark_2_Stinger_2b | `.idsp` in `Stingers/` | 3.0 s | |
| Super Mario Brothers / Super Mario World Stream test | L/R `.dsp` | 230.3 / 144.9 s | |
| Stats Mix 4, Stats Stad Pan2, Stats Load Loop2 | L/R `.dsp` | 107.2, 81.9, 25.5 s | for the stats screens that never shipped |
| Dance Intro mix 2, Gazette Neg Mix 1, Load Loop No Horn MixD, Stad_Flyby_test_edit | L/R `.dsp` | 32.3, 9.7, 13.2, 13.2 s | |
| Home Goal 1MRev32k, Gazette Intro/Positive Mix 1M, Fanfare_01aRev, HORN_Goal_01 | ready `.idsp` in `audio/data/` | 14.2, 9.1, 8.8, 2.7, 4.7 s | reachable through a `../` stream path |

The L/R stems convert to `.idsp` without re-encoding (`formats.md`). `research/dsp2wav.py` makes a WAV to listen to.

## Config keys

`Initialize` 0x80173864 loads `common.ini` and `user.ini` into `Config::Global` (`[sec]` makes `sec/key`, case
insensitive). Code can set any key with `Config::Set` before its reader runs, as `unlock_everything` does.

| Key | Effect | Read by |
|---|---|---|
| `givealltrophies` | every unlock check says yes | `CheckUnlockStatus` |
| `allcaptains` | sidekick slots take the captain's class | `CreateCharacters` 0x80012C3C |
| `team1`, `team2`, `sidekick1`, `sidekick2`, `stadium`, `soak_diff` | override every match's teams, stadium folder, skill | `OnPreGameState` 0x8017A6E4 |
| `Game Duration`, `DifficultyOverride`, `bowser_repeat` | match seconds; one CPU level for both; Bowser every match | `GameTweaks::Init` 0x80041418, `CreateGame` 0x8003E7E8 |
| `pure_game` | no items and no Bowser | `cGame` constructor 0x8003E2A4 |
| `skipfe` | boots straight into a match in The Palace | `main` 0x80173510 |
| `no_humans` | choose sides goes on with nobody on a side | `SHChooseSides2` 0x800C537C |
| `dosoak` | the idle demo becomes an endless loop of CPU matches | `TitleScene::Update` 0x800AC810 |
| `showlegal` | false skips the logos | `CrossFaderScene::SceneCreated` 0x800BC414 |
| `no_presentation`, `no_presentation_skip` | no goal cut scene, or one that can't be skipped | `Presentation::EventHandler` 0x80124D60 |
| `gimme_cup_trophy` | the cup trophy's model and cut scene in any match | `LoadTrophyModel` 0x8012602C |
| `widescreen`, `DisableMemCard`, `no_pad_rumble` | 16:9 by default, no memory card, no rumble | |
| `no_audio`, `no_stream`, `no_bgm`, `no_crowd`, `no_reverb`, `crowd_only` | audio switches | `Initialize` |
| `Frame_Smiler`, `show_region`, `lockstep`, `wait_vblank`, `Skinning` | debug drawing and timing | `BeginFrameTask::Run` 0x8016E6E0 |
| `enable_pad_monkey` | random input on all pads, odds per button | `InitPads` 0x80193418 |
| `debug_replay_in_release` | pad 1 freezes and scrubs replays, a free camera | `ReplayManager` 0x80111D70 |
| `callStackDumper`, `enableFloatingPointExceptions` | the game's crash dump, FP exceptions | `main` |
| `e3_build` | the kiosk build, below | `Initialize` |

Gameplay numbers are in their own files, see "Tuning data" below.

## The E3 build

`e3_build = true` sets `g_e3_Build` 0x80373DDA, which makes a cut down kiosk build (`choose_captains_vleeptsig.fen`)
with FRIENDLY only, four captains, The Underground and no memory card.

## Debug leftovers

- Flags in `.sbss` that nothing writes: `g_bMemoryOnScreen` 0x80373D8C, `g_bDrawSafeFrame` 0x80373D65, the culling flags
  0x80373E78 to 0x80373E99, `g_bDrawBoundingBoxes` 0x803739FD (the DEBUG page sets these), `sbElectricFenceDebug`
  0x80373674 (a shock at every touch of a wall), `g_eCurrentCameraType` 0x80373F24.
- `TweakerTask::Run` 0x801709D0 is empty in retail; our per-frame code hooks it.
- `TopDownCamera` (constructor 0x801A6074) has FOV 90 at `sfCameraHeight` 0x803729F0 (21.0) over the ball when
  `sbFocusOnBall` 0x80373F08 is set. RETRO uses it.
- The debug font works in a match and the front end through `glFontBegin(false)` 0x801D8978, `glFontPrintf(view, x,
  y, colour, fmt, ...)` 0x801D8398 and `glFontEnd` 0x801D8960, in text cells (pixel x = 10x + 40, y = 11y + 32). View
  0x21 draws last.
- `cFielder::DoPenaltyCardBooking` 0x800215EC still books every tackle into +0x394, which nothing reads.
- There are no button cheat codes, only the soft reset (START + X + B, `HandleSoftReset` 0x8017320C) and B at boot.

## Unlocks and cheats

`GameInfoManager` (instance pointer 0x80373DF8) keeps `UserInfo` at +0x2ED4, the first 0x113C bytes of the save:
`CheatSettings` +0x44, `mTrophies[2]` +0x4C, `mSpoils[8]` +0x50 (the cup records, 0x218 each), the Flower and Star Cup
flags +0x1110 and +0x1111, the milestone counters from +0x1112. Every check is `CheckUnlockStatus(override,
mTrophies[n], bit)`. The 14 override bytes (`isKongaUnlocked` 0x80373DE8 to `isFreezingUnlocked` 0x80373DF5) are never
written, so setting one unlocks that item for the session without touching the save.

The cheats only count in FRIENDLY and TOURNAMENT. They are Perfect Strike (every Super Strike `S2S_SUPER_SHOT`), Field
Tilt (the pitch leans 2 per goal of difference, at most 6, and no Bowser), Weak Goalies (two save types dropped, any
goal stuns the goalie), Infinite Power Ups (an item every 10 s of play), and the custom power-up sets
(`GetCustomPowerups` 0x801756A4: 1 explosive, 2 freezing, 3 shells, 4 giant, 5 enhancement).

Other free padding in `UserInfo` is 2 bytes after `mTrophies`, and `VisualSettings` +1..3 (the camera type) and +9..11.
`CupRecord`'s padding is moved by struct copies. Padding reads 0xCD until written, so data there needs a signature.

## Tuning data

Almost every gameplay number is in an ini in the disc's root, read into the heap for each match, so code can change
them after they are read.

| File | Read by | Holds |
|---|---|---|
| `GameTweaks.ini` | `GameTweaks::Init` 0x80041418 | shot windup, item weights and times, what fills the item meter, star and mushroom, Super Strike timing, slides, `Bowser *` |
| captain inis, `superteam.ini` | `FielderTweaks::Init` 0x800163E4, `PlayerTweaks::Init` 0x8001788C | speeds, pass and shot speeds, attitudes, size, item weights |
| `toad.ini` and the other sidekicks | the same | movement and size only; the captain's shot, pass and attitude values are copied onto them at a kickoff |
| `goalie.ini` | `GoalieTweaks::Init` 0x800149F0 | one file for every goalie |
| `Difficulty*.ini` | `SkillTweaks::Init` 0x800401F0 | the CPU's chances per action and item, the shot chance curve |
| `FormationSets.ini`, `FuzzyTweaks.ini`, `GoalPostDimensions.ini`, `Stadium.ini` | `LoadFormationSets`, `FuzzyTweaks::Init`, `BasicStadium` | positions, AI distances, goal size, pitch type |

Only the DOL has the ball's physics in `.sdata` (`g_BallFriction` 0x80372378 = 3.0, `g_BallBounce` 0x80372380 = 0.25,
then the ground and wall bounces, `g_BallRollingResistance` 0x8037238C = 5.0, `g_BallAirResistance` 0x80372390),
`PhysicsObject::DefaultGravity` 0x80373318 = -9.8 and the fielders' acceleration table `g_pTweaks[23]` 0x802A3688.
Literals in `.sdata2` can be shared between functions, so patch the instruction that loads one instead of the constant.
`DefaultGameplayOptions.ini` is never read; the defaults (Rookie, 300 s) are in the constructor 0x8018FE70.
