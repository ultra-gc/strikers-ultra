# Super Mario Strikers Ultra

A Super Mario Strikers mod made for fun, for real GameCube hardware, the Wii and Dolphin.

![A captain power in a match](https://ultra-gc.github.io/strikers/img/captain-powers.jpg)

- five game modes and more than 30 settings in an in-game menu
- a power for every captain
- red cards, penalties, best of 3, 5 or 7 and rotating teams
- the Lost Palace and other beta content back in the game
- faster loading

**[Download it and see everything it does on the site](https://ultra-gc.github.io/strikers/)**. The rest of this
page is for people who want to build or change it.

## Not an official Nintendo product

This is an unofficial, free fan project. It isn't made, approved or supported by Nintendo or Next Level Games, and we have no
ties with them. Super Mario Strikers and its characters are trademarks of Nintendo.

We don't support piracy. You need your own copy of the game, and this repo doesn't have the game or a link to it. Don't
ask for one or share one here: those issues get deleted.

## Building

You need:

- your own USA disc of Super Mario Strikers as an ISO, for example dumped with CleanRip on a Wii
- macOS, or Windows with Git Bash
- Python 3.12 or newer, git, curl and 7-Zip (macOS: `brew install python@3.12 p7zip`, Windows:
  `winget install Python.Python.3.12 7zip.7zip`)

```bash
git clone --recursive https://github.com/ultra-gc/strikers-ultra.git
cd strikers-ultra
mkdir -p iso && cp "<your ISO>" "iso/Super Mario Strikers (USA).iso"
./strikers.sh setup     # installs the tools
./strikers.sh build     # makes the ISO in build/
./strikers.sh run       # starts it in Dolphin
```

`setup` also builds the Dolphin that the tests use. For that it needs `brew install cmake ninja pkg-config qt libusb` on
macOS, or Visual Studio with "Desktop development with C++" on Windows. Without them it tells you what's missing, and
you can still build and play. On macOS, `run` uses the Dolphin in your Applications folder, and Apple Silicon needs
Rosetta for the compiler.

The build only works with an untouched USA disc (MD5 `8788cfdf60258c975fcb8632eb295f58`).

## Changing something

Ultra is C code that gets added to the game. Every feature is one file in `ultra/src/features/` that hooks into
functions of the original game, and [docs/features.md](docs/features.md) shows how to write one. Change a file, run
`./strikers.sh run` and you're playing it.

| I want to | Look at |
|---|---|
| change a feature | its file in `ultra/src/features/`; the list is in [docs/ultra.md](docs/ultra.md) |
| make a new feature | [docs/features.md](docs/features.md) |
| add or change a setting | `ultra/src/ultra.h`, `ultra/src/settings.c` and `ultra/src/persist.c`; see "Adding a feature" in [docs/ultra.md](docs/ultra.md) |
| find something in the game itself | `./strikers.sh reference` downloads the decompilation; our own notes are in [docs/reference.md](docs/reference.md) |

The tools that aren't about Strikers are in [geckokit](https://github.com/ultra-gc/geckokit), which
[Double Dash Ultra](https://github.com/ultra-gc/mkdd-ultra) uses too.

## Contributing

Bug reports, ideas and pull requests are welcome. [CONTRIBUTING.md](CONTRIBUTING.md) explains how.

## Credits and license

Ultra builds on the work of others, see [CREDITS.md](CREDITS.md). Our code is GPLv3 ([LICENSE](LICENSE)). Files made by
others keep their own license.
