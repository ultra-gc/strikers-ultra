# Contributing

Playing Ultra and telling us what breaks already helps a lot, and you don't need to write code for that.

## Bugs and ideas

[Open an issue](https://github.com/ultra-gc/strikers-ultra/issues/new/choose). For a bug, tell us what you did, what
happened, which version you have and what you play on. If the game crashed, add a photo of the crash screen. It tells us
where in the code it went wrong.

## Pull requests

1. For something big, like a new game mode, open an issue first, so you don't build something that won't fit.
2. Fork the repo, clone your fork with `--recursive` and make a branch.
3. Build it as the [README](README.md) explains, make your change and play it.
4. Run the tests for what you changed (see below).
5. Open a pull request against `master`. Say what changes for the player and how you tested it. A screenshot helps for
   anything you can see.

Keep a pull request to one subject. If you can't run the tests or don't have a GameCube, say so and we'll test it.
Never put an ISO or files from the game in a commit, an issue or a pull request.

Your code comes under the same license as the rest, GPLv3.

## Work by others

- A Gecko code by someone else goes into the C as hooks, with the author's name in a comment above it.
- Files by someone else don't go in git. Add them to `third-party.json` with their download link and SHA-256.
- Credit the maker in `CREDITS.md`, and only use work they allow others to use.

## Code style

Look at the file you're in and write it the same way.

- Lines are at most 120 columns, with 4 spaces in C and Python and 2 in shell.
- In C, braces go on their own line and every `if` and loop has them.
- Write a comment when the code can't explain itself, and keep it short.
- All C is compiled as one file, so start names with the name of the feature and make helpers `static`.
- Fields of a game struct are `FIELD(offset, type, name)`, with the decompilation's name in a comment.
- A `WORD_HOOK` changes one instruction, so show what it was and what it becomes, like `// bne 0x24 -> nop`.

## Tests

The tests play the game in Dolphin and check what happens.

| You changed | Run |
|---|---|
| a cleanup that shouldn't change the built code | `./strikers.sh same` |
| something in a match | `./strikers.sh test <scenario>`, with a new scenario in `tests/scenarios.py` for a new feature |
| the SD card version | `./strikers.sh dol`, also with `--sd` and `--wii` |
| a lot at once | `./strikers.sh test` for every scenario, and `./strikers.sh stress` |

A scenario can't depend on luck to pass. "Testing" in [docs/ultra.md](docs/ultra.md) explains more. Changes to
`geckokit/` go to [its own repo](https://github.com/ultra-gc/geckokit).
