"""Writes crash_art.h for src/features/crash.c: the colours, the font, the OH NO! title and the kitties.
Usage: crash_art.py <out dir>
"""
import sys
from pathlib import Path

from PIL import Image

from geckokit.graphics import crash_art
import title_art

HERE = Path(__file__).resolve().parent
ART = HERE / "art"
TITLE_COLORS = 32
PAGE = {"BACKGROUND": (14, 28, 46), "WHITE": (255, 255, 255), "DIM": (120, 140, 170), "BAND": (28, 70, 150),
        "BAND_EDGE": (90, 140, 230)}


def title():
    width, height = 170, 46
    layer = title_art.text_layer((width, height), [("OH NO!", 34, 23, 0.12)], 1.5, (255, 226, 70), (240, 110, 20))
    return layer.resize((width, height), Image.LANCZOS)


def main(out):
    version = (HERE / "version.txt").read_text().strip()
    header = crash_art.header(crash_art.FONT, PAGE, {"title": crash_art.quantized(title(), TITLE_COLORS),
                                                              "kitties": Image.open(ART / "kitties.png")})
    (Path(out) / "crash_art.h").write_text(f'#define CRASH_VERSION "Super Mario Strikers Ultra {version}"\n' + header)


if __name__ == "__main__":
    main(sys.argv[1])
