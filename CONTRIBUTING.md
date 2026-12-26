# Contributing

Set up and build as in `README.md`. `docs/ultra.md` explains how the mod works and `docs/features.md` how to write a
feature. `./strikers.sh reference` fetches the decompilation into `reference/smstrikers-decomp`; read a function there
before disassembling it.

## Code style

Match the file you edit: its names, its formatting and how much it comments.

- 120 columns at most, 4 spaces in C and Python, 2 in shell (`.editorconfig`).
- C braces go on their own line, and every `if`, `else`, `for` and `while` body has braces, even a single line.
- Comments are short and say what the code doesn't: a game quirk, a register the hook relies on, why an order matters.
  Don't restate the code or describe history.
- A hook sits on its own line right above the function or asm it points to (`geckokit/geckokit/code/geckokit.h`).
- Every `WORD_HOOK` gets a comment with the instruction before and after, e.g. `// bne 0x24 -> nop`.
- Struct members use `FIELD(offset, type, name)` with the decompilation's member name as the comment.
- Prefix names with the feature's name and keep helpers `static`: all C is one translation unit.

## Other people's work

Code, codes or files by someone else are credited in `ultra/CREDITS.md` first, then in the in-game credits
(`ultra/src/features/credits.c`). Another modder's Gecko code goes into the C as hooks, with the author's name in a
comment above them. Third-party files go in `third-party.json` with their source and SHA-256, never in git.

## Testing

- A cleanup that shouldn't change behaviour: `./strikers.sh same` must report an identical DOL. Otherwise it lists the
  functions that differ.
- Gameplay changes: add a scenario to `tests/scenarios.py` and run it with `./strikers.sh test <scenario>`, then the
  scenarios of the features you touched. A scenario must not depend on chance to pass.
- Changes to boot.dol, `ultra/loader/`, `features/image.c` or `features/wii.c`: `./strikers.sh dol`, with `--sd` and
  `--wii` where they apply.
- Larger changes: `./strikers.sh test` for all scenarios, and `./strikers.sh stress` to look for crashes.

Changes to the shared toolkit go in `geckokit/`; see "Working on Geckokit" in its README.
