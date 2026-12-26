# Super Mario Strikers Ultra

A Super Mario Strikers mod made for fun! New game modes, rules and tuning, all set in an in-game menu. Created for real
GameCube hardware!

The repo contains no game files. The build patches your own copy of the retail USA disc.

## Building

You need a Redump dump of the USA disc, `Super Mario Strikers (USA).iso` (MD5 `8788cfdf60258c975fcb8632eb295f58`),
Python 3.12 or newer, git and curl. On Windows the scripts run in Git Bash and also need 7-Zip. macOS:
`brew install python@3.12`. Windows: `winget install Python.Python.3.12 7zip.7zip`.

```bash
git clone --recursive https://github.com/ultra-gc/strikers-ultra.git
cd strikers-ultra
mkdir -p iso && cp "<your dump>" "iso/Super Mario Strikers (USA).iso"
./strikers.sh setup     # fetches the tools into tools/ and the files in third-party.json; run it again after a pull
./strikers.sh build     # writes build/Super Mario Strikers Ultra [G4QEJ8].iso
./strikers.sh run       # builds and starts it in Dolphin
```

Several of these repos can share `tools/`, `iso/` and `reference/`: put the repos in one folder and create `tools/`
there (or set `GAMECUBE_HOME` to such a folder).

## How the build works

The retail ISO is never extracted. Each step writes the files it changes to `build/ultra/disc/`, and the new ISO is
written from the retail disc plus that folder (`build_strikers` in `strikers.sh`):

1. `ultra/title_screen.py`, `title_art.py`, `buttons.py`, `crash_art.py` and `lost_stadium.py` convert our images to
   C headers in `build/ultra/art/`, and `ultra/pack.py names` writes `packed.h` there.
2. `ultra/dol_patch.py` compiles `ultra/src/` into `main.dol`. Every word a hook replaces is checked against retail,
   so a wrong address stops the build. `ultra/boot_dol.py` builds `boot.dol` from the same code plus the loader in
   `ultra/loader/`, which starts the retail disc (see "boot.dol" in `docs/ultra.md`).
3. `ultra/banner.py` makes the banner. `ultra/sort_samples.py`, `ultra/pack.py` and `ultra/disc_order.py` cut the
   loading times. `ultra/iso.py` then writes the ISO, leaving out the developer files the game never opens.

Each feature is one file in `ultra/src/features/`, included and called from `ultra/src/ultra.c`. `docs/ultra.md` lists
them.

## Where to start

| To | Start at |
|---|---|
| add a feature | `docs/features.md` |
| add or change a setting | `ultra/src/ultra.h`, `setting_table` in `ultra/src/settings.c` and `saved_settings` in `ultra/src/persist.c`; see "Adding a feature" in `docs/ultra.md` |
| find a game function or struct | `./strikers.sh reference` (the decompilation, which fully matches the USA game), `ultra/src/game.h`, `ultra/src/game.ld` |
| change the toolkit | `geckokit/` and its README |

Code style, credits and which tests to run are in `CONTRIBUTING.md`.

## Testing

| Command | What it does |
|---|---|
| `./strikers.sh test [scenario ...]` | makes a debug build and plays the scenarios in `tests/scenarios.py` in Dolphin, several at once, checking what the game logs |
| `./strikers.sh dol [--sd] [--wii] [scenario ...]` | the same scenarios on boot.dol with the retail disc, or with `--sd` from an image of it on an SD card; `--wii` runs in Wii mode |
| `./strikers.sh stress` | plays every stadium in every game mode with random captains and settings, to find crashes |
| `./strikers.sh same` | checks that a cleanup still builds the same DOL |
| `./strikers.sh same --disc` | checks that the ISO matches the one saved with `same --disc --keep` and lists the files that differ |

New gameplay needs a scenario (see "Testing" in `docs/ultra.md`). `tests/dolphin_shot.py` takes screenshots from a
plan. The Dolphin tests need Felk's Dolphin with Python scripting, which `setup` builds from
[dolphin-scripting](https://github.com/ultra-gc/dolphin-scripting). On macOS that needs
`brew install cmake ninja pkg-config qt libusb`, on Windows Visual Studio with "Desktop development with C++".
All commands are listed at the top of `strikers.sh`.

## Layout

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

## Credits and licence

`ultra/CREDITS.md` lists who made what. Our code is GPLv3 (`LICENSE`); third-party files keep their own licences.
