# How the mod works

The mod is the retail USA disc (G4QE01, built as G4QEJ8) with our C code added to its `main.dol`. Apart from the DOL,
the build changes the disc header, the banner, the order of the sound effects in `sebring.samp`, the match files that
`ultra/pack.py` packs and the order of the files on the disc (`ultra/disc_order.py`). The save format is unchanged. The
J8 maker code gives Ultra a save file of its own, also under boot.dol (`save_disc_id_ex` in `persist.c`). Developer
files the game can't open are left off the disc (see "Files left off the disc"). The lost stadium's textures and its
picture on the stadium select are converted and painted at run time, so their files stay retail.

The code is in `ultra/src/`; paths below are relative to it unless they start with `ultra/`. The images are made from
`ultra/art/` on every build. A build is skipped when nothing in `ultra/`, `strikers.sh`, `geckokit/`, the compiler or
`third-party.json` changed since the last build of the same kind (`build/ultra/built`). `geckokit/docs/disc.md`
explains how the disc is written.

## How the build works

The retail ISO is never extracted. Each step writes the files it changes to `build/ultra/disc/`, and the new ISO is
written from the retail disc plus that folder (`build_strikers` in `strikers.sh`):

1. `ultra/title_screen.py`, `title_art.py`, `buttons.py`, `crash_art.py` and `lost_stadium.py` convert our images to
   C headers in `build/ultra/art/`, and `ultra/pack.py names` writes `packed.h` there.
2. `ultra/dol_patch.py` compiles `ultra/src/` into `main.dol`. Every word a hook replaces is checked against retail,
   so a wrong address stops the build. `ultra/boot_dol.py` builds `boot.dol` from the same code plus the loader in
   `ultra/loader/`, which starts the retail disc (see "boot.dol" below).
3. `ultra/banner.py` makes the banner. `ultra/sort_samples.py`, `ultra/pack.py` and `ultra/disc_order.py` cut the
   loading times. `ultra/iso.py` then writes the ISO, leaving out the developer files the game never opens.

Each feature is one file in `ultra/src/features/`, included and called from `ultra/src/ultra.c`.

## Folders

| Path | Contents |
|---|---|
| `strikers.sh` | every command |
| `ultra/` | the build scripts (Python) |
| `ultra/src/` | the C code that goes into the game; `features/` has one file per feature |
| `ultra/loader/` | boot.dol's loader program (its pages and art), built on geckokit's loader helpers by `ultra/boot_dol.py` |
| `tests/` | Dolphin scenarios and screenshots |
| `docs/` | `ultra.md` (how the mod works), `features.md` (writing a feature), `formats.md` (the game's file formats), `loading.md` (where a match load spends its time, and memory), `reference.md` (unused content, config keys, debug leftovers, cheats, where the tuning numbers live), `ideas.md` (ideas not built yet, and what was left out on purpose) |
| `research/` | scripts that read the game's formats (chunks, textures, menus, sound) |
| `third-party.json` | files fetched by `setup`: the game's logo, the Impact font for the title lettering and FatFs for boot.dol, with their sources and SHA-256 |
| `geckokit/` | [Geckokit](https://github.com/ultra-gc/geckokit), the shared toolkit (submodule) |
| `dolphin/G4QEJ8.ini` | Dolphin settings for the disc (the game's 16:9 mode) |

## Features

| Feature | For the player | Code |
|---|---|---|
| Short start | no health screen, progressive scan question or intro movie; logos play at 2.5x speed and A or START skips one | `ultra.c` |
| Ultra menu | replaces CREDITS in the options: six pages of settings, L and R turn the page | `menu.c`, `settings.c` |
| Z hotkey | Z on the title screen or the main menu opens the Ultra menu, on the team select the quick gameplay options with the Ultra page | `hotkey`, `title_start_ex` in `ultra.c` |
| Title screen | our picture in place of the logo, ULTRA MENU on Z, the version, BY ASMGECKO | `title.c`, `ultra/title_screen.py`, `ultra/title_art.py` |
| Button images | Z on the team select bar, L and R beside the menu's page | `zbutton.c`, `menu.c`, `ui.c`, `ultra/buttons.py` |
| Credits | Y in the Ultra menu rolls the game's credits with ours first | `features/credits.c`, `open_credits` in `ultra.c` |
| Everything unlocked | all cups, stadiums, the Super Team and cheats from the start | `unlock_everything` in `ultra.c` |
| Bowser Cup story | the Super Team round after the final repeats until the cup is won | `features/cup.c` |
| Rules | sidekick Super Strikes, goal limit, match time, underdog, power-up rate and type, Bowser, the fence | `features/rules.c` |
| Game modes | short fuse (solo, team), golden ball, last man standing, strikes only, random | `features/modes.c`, `features/ball_colour.c` |
| Strike block | the defending human picks a corner during a Super Strike | `features/block.c` |
| Penalties | a shootout instead of sudden death | `features/penalties.c` |
| Red cards | a foul gives a yellow card, the second one a red: 15 seconds off | `features/cards.c` |
| Captain powers | a power per captain on the D-pad, charged by play | `features/powers.c`, `features/powers_meter.c` |
| Series | rematches of a friendly as a best of 3, 5 or 7 | `features/series.c` |
| Rotating teams | with 3 or 4 humans the pairs change after every goal, with STANDINGS | `features/rotate.c` |
| Mirror matches | both sides may pick the same captain; the away side gets SHADOW, METAL or GOLD | `features/teams.c`, `features/colours.c` |
| Teams | RANDOM PICK, ALL CAPTAINS, SUPERHUMAN CPU, BETA POWER UPS, Bowser's attack | `features/teams.c` |
| Tuning | player speed, shot power, ball bounce and grip, super tackles | `features/tuning.c` |
| Cameras | CLOSE, END TO END, DIAGONAL and RETRO in CAMERA TYPE, a wider MANUAL ZOOM | `features/camera.c` |
| The Lost Palace | an eighth stadium, the unused `Peach_Toad_Stadium` | `features/stadium.c`, `ultra/lost_stadium.py` |
| Menu music | DARK plays the unused Dark_2 music in the menus | `features/music.c` |
| DEBUG page | the game's own debug flags: memory, culling, bounds, safe frame, frame smiler | `apply_debug` in `ultra.c` |
| Shorter loads | match files in read order and the big ones packed, sound effects sorted by group and read per group, the front of the sound effects file read ahead at the logos, no logo voices after a match, the loading screen without its slides, a faster atof for the text files | `ultra/disc_order.py`, `ultra/pack.py`, `features/unpack.c`, `ultra/sort_samples.py`, `features/samples.c`, `features/loading.c` |
| Crash screen | a page asking for a photo, then the crash, the stack, the registers and the settings | `features/crash.c`, `ultra/crash_art.py` |

Things that break easily:

- In the Bowser Cup, `GetNextRoundNumber` and `OnPreCupGameState` must change together, or the Super Team round is
  skipped.
- A goal can't be undone once `cBall::GetInNet` returned true, so a goal that shouldn't count is stopped there
  (`modes_in_net`).
- A fielder can't be removed from a team (every loop is `for i < 4`), so `cards_bench` freezes him instead. Each player
  who comes back needs a spot of his own: two bodies in the same place produce a NaN that spreads to the ball.
- Captain powers pause during a Super Strike and never affect goalies or benched players. They take random numbers
  only from `nlRandom(n, &nlDefaultSeed)` and time only from the game clock, so netplay stays in sync.
- Rotating teams only write `mPadSides` before a kickoff; moving pads during play breaks charging shots and strikes.
- A goal forces the near camera zoom for 2 seconds, so the near entry of `gCameraData` must stay a real camera.
- Menu music only redirects to stream names that exist in `FEStreams.txt`; any other name plays at volume 0.
- `samples.c` allocates under the game's own `glResourceMark` at the logos, so nothing else may allocate under it
  until `PurgeSampleFileBuffer`.
- The crash screen uses no interrupts and draws straight into the XFBs.
- A file that `ultra/pack.py` packs may only be read by the readers in `unpack.c` (see "Packed files").

## Settings and the save

Each setting is one byte in `ultra_value[]` (`ultra.h`). The save file can't grow, so `persist.c` stores the settings
in the unused padding of the 8 cup records (`Spoil`): a 2-byte signature followed by 4 bits per setting. New settings
go at the end of `saved_settings`.

## The Ultra menu

The Ultra menu is the game's gameplay options page (`Slide3` of `main_options_v2.fen`), built by the game's
`OptionsGameplayMenuV2` constructor with our own vtable. The options scene reaches it through entry 6 (CREDITS) of the
`ChangeMenuState` jump table (`ultra_state_6`). `TLTextInstance::SetString` takes UTF-16 and keeps the pointer, so
only pass static buffers. It handles `{clr:RRGGBB}` ... `{clr:p}` for colour and `{p}` for a new line.

Open the options the way the main menu does (pop the whole stack, then push `SCENE_OPTIONS`). Pushing them on top of
the main menu crashes on the way back.

## Adding text to a scene

An added line is a copy of a text node in our `.data`, linked into the package's ring (`ui.c`). Unloading a scene frees
the package but not our node, so:

- Never unlink our node or follow its next or prev pointers, and never keep a pointer into a package across frames.
  Look the scene up again every frame (`GetScene`, then `m_bValid` of its `FEScene`).
- Copy a template from the same package, so its font stays loaded as long as the copy.
- After copying, set children +0x8 = 0, start +0x10 = 0, a large duration +0x14 and `m_pFontString` +0xEC = 0, and
  give the node its own name and hash.
- Look the node up by name before copying; a new HUD loaded at the same address won't have it.
- Keep strings well under 256 characters and 16 rows (`nlTextBox::ProcessString` doesn't check), with no literal `{`.

`OverlayManager::SetVisible` doesn't check for NULL, so write +0x8 of the handler directly.

## Packed files

`ultra/pack.py` deflates the textures, models, animations, worlds, cameras, effects and texts a match reads: 212 files,
53.5 MB down to 26.1 MB. `features/unpack.c` inflates them with geckokit's `inflate.h` in 32 KB chunks, inflating one
chunk while the next is read, which makes a match load about 3 seconds faster. The code recognises a packed file by the
hash of its path (`packed.h`, generated by the build).

Four of the game's readers unpack: `nlLoadEntireFile`, `fxLoadEntireFileHigh`, `nlLoadEntireFileToVirtualMemory` and
`glplatLoadTextureBundle`. Any other reader would get the packed bytes, so `PACKED` in `pack.py` only lists files read
by those four, and `RAW` lists files something else reads too: the crowd, the jumbotron and the trophies are loaded
whole in the background. A debug build stops when anything else reads a packed file, in `GameCubeReadAsync`, which
every disc read goes through. Before packing another kind of file, find all its readers in the decompilation.

An unpack uses 71 KB of heap while it runs. Models and animations skip the game's 512 KB bounce buffer.

## boot.dol

The build also makes `build/ultra/boot.dol` (`ultra/boot_dol.py`): our loader from `ultra/loader/`, built on
geckokit's loader helpers, with our game code as a payload. It starts the retail disc, or a disc image on an SD card,
a USB drive or a GC Loader's card, and patches our code in. With no disc or the wrong one it shows a page in the style
of the Ultra menu and waits for the right disc.

The retail disc has none of the files the ISO build changes, so nothing may depend on them. `packed_disc()` (our maker
code in the disc ID) turns off unpacking and the early sample read. The lost stadium converts its textures as they load
and paints its picture into The Palace's at run time (`features/stadium.c`), in both builds.

When booted from an SD card over SPI, every disc read is served from the image's runs on the card before the call
returns (`features/image.c`). In Wii mode reads can also come from the Wii's SD card or a USB drive through IOS, which
the game polls because it has no threads to sleep on. Only the music stream's reads, which MusyX issues from its
interrupt, wait for the file system, and long reads are split into pieces so those waits stay short. The first status
check of a read reports busy, as the real drive does: the file system answers right away, and without that the music
stream would read its headers before the file position moved.

From the Homebrew Channel, boot.dol runs in Wii mode (`features/wii.c`, on geckokit's `wii_game.h`). It needs
`<ahb_access/>` in the `meta.xml` next to it, which the build writes along with the icon; without it boot.dol shows an
error. A Wii has no ARAM, so the game's ARAM lives in MEM2 and the CPU copies every transfer. Strikers uses absolute
ARAM addresses (the virtual memory at 0x700000), so each one gets MEM2's bit set. `ARGetBaseAddress` is left alone,
since the audio code subtracts it from a size. The memory card unlock gets MEM2 too, and the game's reset returns to
the Homebrew Channel.

`strikers.sh sd` packs boot.dol, meta.xml and icon.png into `apps/strikersu` in a ZIP (`ultra/sd_card.py`). This is
the SD card version offered for download.

`strikers.sh dol [--sd] [--wii] [scenario ...]` plays the test scenarios on boot.dol in Dolphin with the retail disc,
or with `--sd` from an image of it on an SD card: in slot B in GameCube mode, or on the Wii's SD card with `--wii`. A
`--wii` run fails unless the game reports Wii mode.

## Adding a feature

See `docs/features.md`. A setting needs an entry in `ultra.h`, a row in `setting_table` in `settings.c`, a place in its
`pages`, and an entry at the end of `saved_settings` in `persist.c`.

## Files left off the disc

`ultra/iso.py` writes the ISO without the files the developers left on the disc: their debug builds and link maps, the
CodeWarrior project, build scripts and the sources of their sound and animation tools (88 MB). The game opens files
only by full path (`nlOpen`, `nlLoadEntireFileToVirtualMemory`) and never lists a folder, and no string or format in
the DOL names these files. Unused game content (stadiums, characters, streams, other languages) stays on the disc for
features like the lost stadium.

Before our code names a file the retail game doesn't use (a stream in `music.c`, a world in `stadium.c`), check that
it isn't in `UNUSED`.

## Releases

`strikers.sh publish` copies `Super Mario Strikers Ultra v<version> [G4QEJ8].trim.iso` to each folder in `PUBLISH`
(separated by `;`). `strikers.sh rvz` puts a numbered RVZ test build in `TEST_BUILDS`. Public releases are made
separately.

## Testing

| Command | What it does |
|---|---|
| `./strikers.sh test [scenario ...]` | makes a debug build and plays the scenarios in `tests/scenarios.py` in Dolphin, several at once, checking what the game logs |
| `./strikers.sh dol [--sd] [--wii] [scenario ...]` | the same scenarios on boot.dol with the retail disc, or with `--sd` from an image of it on an SD card; `--wii` runs in Wii mode |
| `./strikers.sh stress` | plays every stadium in every game mode with random captains and settings, to find crashes |
| `./strikers.sh same` | checks that a cleanup still builds the same DOL |
| `./strikers.sh same --disc` | checks that the ISO matches the one saved with `same --disc --keep` and lists the files that differ |

The Dolphin tests need Felk's Dolphin with Python scripting, which `setup` builds from
[dolphin-scripting](https://github.com/ultra-gc/dolphin-scripting). On macOS that needs
`brew install cmake ninja pkg-config qt libusb`, on Windows Visual Studio with "Desktop development with C++".
All commands are listed at the top of `strikers.sh`.

`strikers.sh test [scenario ...]` makes a debug build in `build/ultra/test/` and plays the scenarios in
`tests/scenarios.py`, as many at once as geckokit allows for the machine's cores (`AT_ONCE`, six on ten cores). A
scenario navigates by the scene on top of the game's scene stack and is judged by what the game logged, including
`ULTRA_EVENT`s. It fails on a crash, a failed `ULTRA_ASSERT`, or less than 160 KB free in the game's heap at a kickoff.
New gameplay needs a scenario. A scenario's time limit is in game time (`fields`), so a busy machine doesn't fail it; a
run also stops when its script writes no heartbeat for 30 seconds. Build before starting runs side by side: every test
command builds first, and a build replaces the ISO the other runs are reading.

The heaviest match (The Battle Dome with every setting that loads something) kicks off with 210 KB free. These numbers
shift with the size of our code alone (by up to 20 KB, depending on where the page table goes; see "Memory" in
`docs/loading.md`), so compare builds with the same padding before calling a drop a leak.

`tests/dolphin_shot.py <out> <plan.json>` takes screenshots from a plan of button presses; `tests/dolphin_script.py`
describes the format.

The tests run with `MMU = True`, so the virtual memory's page faults and ARAM swaps happen as on hardware. Without it
Dolphin fakes the memory at 0x7E000000 in GameCube mode and has none at all in Wii mode. Felk's Dolphin read a load
that crosses two pages untranslated, so with the MMU on it crashed loading a match, even on the retail disc.
dolphin-scripting's `mmu-page-cross.patch` fixes that (its mac6 and win1 builds, which `setup` installs). Dolphin
carries on after a null read that would crash a GameCube, so the tests also look for that line in its log. To see the
crash screen in Dolphin, set `XFBToTextureEnable = False` in `GFX.ini`.

16:9 in Dolphin needs `dolphin/G4QEJ8.ini` (`strikers.sh run` and `rvz` install it), because otherwise Dolphin's
widescreen heuristic doesn't recognise the game's projection aspect ratios.
