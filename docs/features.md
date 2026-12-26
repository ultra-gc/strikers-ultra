# Writing a feature

A feature is one file, `ultra/src/features/<name>.c`, included and called from `ultra/src/ultra.c`. It reads its
settings from `ultra_value[S_...]` (`ultra/src/ultra.h`), where 0 is the stock game.

## File outline

```c
// A hook goes on its own line right above the function or asm it points to (geckokit.h defines them all):
CALL_HOOK(0x80012340, Class__method, my_hook)     // the bl there calls my_hook instead of Class__method (game.ld)
LINK_HOOK(0x80012340, 0x48001234, my_hook)        // a bl to my_hook in place of that instruction
BRANCH_HOOK(0x80012340, 0x80630008, my_stub)      // a b to my_stub, which can jump back to my_stub_return
VTABLE_HOOK(0x802A0000, Class__method, my_hook)   // the vtable slot holding Class__method gets my_hook
ENTRY_HOOK(0x80012340, 0x9421FFE0, Class__method, my_hook)  // a b at the entry of Class__method; my_hook may call it
WORD_HOOK(0x80012340, 0x40820024, 0x60000000)     // bne 0x24 -> nop: one word of the game, both disassembled
// Words written at run time go in a table, which also holds the retail word:
static const CodeWord MY_CODE[] = {
    CODE_HOOK(0x80012340, 0x40820024),            // MY_CODE[0].word, MY_CODE[0].retail
};

// Once, when a match is created (g_pGame is new)
void name_match_start(void)
{
}

// Every frame, in the menus too: check g_pGame before touching the match
void name_frame(void)
{
}

// The menu after a friendly, as the game built it
void name_post_game(BaseSceneHandler *scene)
{
}
```

- Add the file to the includes in `ultra.c`, and its functions to `features_match_start`, `features_frame` or
  `features_post_game` there. The build checks the retail word, bl target or vtable slot of every hook.
- `ULTRA_ASSERT(check)` and `ULTRA_EVENT("what", value)` only exist in a debug build; the scenarios in
  `tests/scenarios.py` are judged by the events. A new feature gets a scenario there.
- Game functions and globals get their address in `src/game.ld`, taken from
  `reference/smstrikers-decomp/config/G4QE01/symbols.txt`. Don't trust the addresses in the decompilation's source
  comments; check patched instructions in `reference/smstrikers-decomp/build/G4QE01/asm/`.
- A method is a C function `Class__method` with `this` as the first argument. A class is a struct of
  `FIELD(offset, type, name)`s with the decompilation's member name in a comment. It goes in `src/game.h` when more
  than one file uses it.
- Shared helpers are in `src/match.c` (the match) and `src/ui.c` (the front end). A setting's value indexes a
  table in the feature, and `SAME_COUNT(match_times, rules_times)` (geckokit.h) checks at compile time that the table
  has one entry per value in the menu.
- Everything is compiled as one translation unit, so prefix names with the feature's name and make helpers `static`.
  Warnings stop the build, there is no libc, and mutable variables need `STATE` (our section has no .bss).
- A hook that replaces a call must preserve the registers the caller expects, so call the original with the same
  arguments and return its result.
- Memory comes from the game's heap (about 770 KB free in a match); keep allocations small.
- The game keeps paired singles in f14 to f31 across calls, so geckokit compiles with those registers reserved. A
  BRANCH or LINK hook in the middle of a function has f0 to f13 live, so use integers only there.
