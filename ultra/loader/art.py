"""The look of boot.dol's pages (loader.c), copied from the Ultra menu: slanted Impact letters with a black outline,
dark bands above and below a lit panel, the selected row orange on a dark bar, and the A button. The colors are
measured from the menu. Everything is drawn with geckokit's loader helpers; nothing is read from the disc.
"""
from geckokit.graphics.crash_art import ycbcr
from geckokit.loader.art import drawn, font_at, letters_header, picture

SIZES = {"TITLE": 34, "ROW": 24, "TEXT": 16, "SMALL": 13}   # letter height with the outline
SLANT = 0.2                             # the menu's letters lean right; Impact has no italics
OUTLINE = (0, 0, 0)
COLORS = {"BAND": (21, 32, 46), "PANEL_MIDDLE": (63, 137, 179), "PANEL_EDGE": (27, 41, 57), "BAR": (25, 40, 55),
          "WHITE": (255, 255, 255), "GOLD": (255, 200, 0), "ORANGE": (255, 168, 0), "VERSION": (130, 160, 190),
          "OUTLINE": OUTLINE}
BUTTON = 22
BUTTON_A = (40, 180, 70)


def button(path, letter, color):
    font = font_at(path, 10)

    def draw(d, s):
        d.ellipse([0, 0, BUTTON * s - 1, BUTTON * s - 1], fill=OUTLINE + (255,))
        d.ellipse([2 * s, 2 * s, (BUTTON - 2) * s - 1, (BUTTON - 2) * s - 1], fill=color + (255,))
        d.text((BUTTON * s / 2, BUTTON * s / 2), letter, font=font, fill=(255, 255, 255, 255), anchor="mm",
               stroke_width=s, stroke_fill=OUTLINE + (255,))
    return drawn(BUTTON, BUTTON, draw)


def header(path):
    """Returns the colors, letters (from the font at path) and the A button for screen.h, and per size a function
    that measures a line in pixels, for boot_dol.py's checks."""
    letters, widths = letters_header(path, SIZES, SLANT)
    parts = [f"#define SCREEN_{name} {ycbcr(rgb):#08x}\n" for name, rgb in COLORS.items()]
    return "".join(parts) + letters + picture("BUTTON_A", button(path, "A", BUTTON_A)), widths
