"""Builds src/ultra.c into the USA main.dol, in a new text section at the start of the arena.
OSInit sets the arena with two lis/addi pairs (__ArenaLo and _stack_addr); both are moved past our code.

Run: dol_patch.py <main.dol> <art folder> <out.dol> [symbols.json] [boot.dol payload]
"""
import json
import sys
from pathlib import Path

from geckokit import code

SOURCE = Path(__file__).with_name("src")
ARENA = 0x8038A000                                    # __ArenaLo, where our code goes
ARENA_INSTRUCTIONS = {0x80253438: ARENA, 0x80253470: 0x80388000}  # retail lis/addi of __ArenaLo, _stack_addr

SYMBOLS = code.symbols(SOURCE)


def patch_dol(data, art):
    hooks = code.hooks(SOURCE)
    headers = sorted(Path(art).glob("*.h"))
    assert headers, f"no pictures in {art}"
    with code.workspace(data, SOURCE) as dol:
        for header in headers:
            Path(header.name).write_text(header.read_text())
        return code.build(dol, "ultra.c", SYMBOLS, hooks, ARENA, ARENA_INSTRUCTIONS)


if __name__ == "__main__":
    retail = Path(sys.argv[1]).read_bytes()
    dol, variables = patch_dol(retail, Path(sys.argv[2]).resolve())
    Path(sys.argv[3]).write_bytes(dol)
    if len(sys.argv) > 4:
        Path(sys.argv[4]).write_text(json.dumps(variables, indent=1))
    if len(sys.argv) > 5:
        # The same code as a payload for boot.dol, checked to rebuild this exact DOL
        payload = code.payload(retail, dol, variables["boot_iso"])
        assert code.apply(retail, payload) == dol, "the payload doesn't make the DOL"
        Path(sys.argv[5]).write_bytes(payload)
