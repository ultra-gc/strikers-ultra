"""Builds boot.dol: loader/loader.c on geckokit's loader helpers, drawn with loader/art.py, with our code as a
payload. It starts the retail disc, or its image on an SD card, a USB drive or a GC Loader's card, and patches our code
in.

Run: boot_dol.py <payload> <retail iso> <boot.dol> <FatFs folder> <card folder> [--gamecube]
  card folder: boot.dol's folder on a card (apps/strikersu), used when it's started without a path, as from Dolphin
  --gamecube: no Wii code, so Dolphin starts it in GameCube mode (for tests)
"""
import json
import sys
from pathlib import Path

from geckokit.loader import build as build_dol, game
from geckokit.loader.art import drawable
from loader import art

PROGRAM = Path(__file__).with_name("loader") / "loader.c"
FONT = Path(__file__).with_name("art") / "impact" / "Impact.TTF"
VERSION = Path(__file__).with_name("version.txt").read_text().strip()
NAME = "STRIKERS ULTRA"                 # in the top band
LINE_WIDTH = 576                        # pixels for a line in the bottom band, 48 from either side


def screen_header(iso, folder):
    """screen.h for loader.c: the game's ID and title from the retail ISO, our folder, name, version and look."""
    game_id, title, region = game(iso)
    region = f" {region}" if region else ""
    needed = f"This needs {title}{region} ({game_id})."
    look, widths = art.header(FONT)
    # Fall back to the ID when the title has letters the font lacks or doesn't fit
    if not drawable(needed) or widths["TEXT"](needed) > LINE_WIDTH:
        needed = f"This needs {game_id}{region}."
    assert drawable(NAME) and widths["TITLE"](NAME) <= LINE_WIDTH, "the name doesn't fit the band"
    assert drawable(VERSION) and widths["SMALL"](VERSION) <= LINE_WIDTH, "the version doesn't fit"
    return (f"#define GAME_ID {json.dumps(game_id)}\n#define NEEDED {json.dumps(needed)}\n"
            f"#define ISO_FOLDER {json.dumps(f'/{folder.strip(chr(47))}/')}\n"
            f"#define NAME {json.dumps(NAME)}\n#define VERSION {json.dumps(VERSION)}\n" + look)


def build(payload, iso, fatfs, folder, gamecube_only=False):
    return build_dol(PROGRAM, {"screen.h": screen_header(iso, folder)}, payload, fatfs, gamecube_only)


if __name__ == "__main__":
    dol = build(Path(sys.argv[1]).read_bytes(), sys.argv[2], sys.argv[4], sys.argv[5], "--gamecube" in sys.argv[6:])
    Path(sys.argv[3]).write_bytes(dol)
    print(f"ok: {sys.argv[3]}")
