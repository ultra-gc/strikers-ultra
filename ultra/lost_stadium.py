"""Writes lost_stadium.h: our view of the lost stadium (art/stadium_lost_view.png), which stadium.c paints into the
panel of The Palace's stadium select picture at run time, so the disc keeps the retail picture.

The view uses the palette entries the picture's frame doesn't. Inside pixels are found as in stadium.c: opaque, in
the panel and at least three pixels in from the slanted frame; everything else is frame. The header has the view's
colors and, deflated, a palette index for each inside pixel, row by row.
Usage: lost_stadium.py <retail iso> <art folder>
"""

import struct
import sys
import zlib
from pathlib import Path

import numpy as np
from PIL import Image

import gx_texture
from pack import name_hash
from geckokit.disc import Disc
from geckokit.graphics.gx import rgb5a3

VIEW = Path(__file__).resolve().parent / "art" / "stadium_lost_view.png"
BUNDLE = "files/art/fe/StadiumsUI.Res"
SIDE = 256
# The panel in the 256x256 picture, between the navy bands, and how far inside the frame it starts
PANEL = (50, 12, 205, 245)
MARGIN = 3
OPAQUE = 0x8000


PALACE_PICTURE = name_hash("fe/mainv2/targas/stadium_peach")


def inside(rows, palette):
    """The pixels the view replaces, as stadium_inside in stadium.c."""
    opaque = (np.array(palette) & OPAQUE != 0)[rows]
    mask = np.zeros_like(opaque)
    left, top, right, bottom = PANEL
    mask[top:bottom, left:right] = opaque[top:bottom, left:right]
    for shift in range(1, MARGIN + 1):
        mask[:, shift:] &= opaque[:, :-shift]
        mask[:, :-shift] &= opaque[:, shift:]
    return mask


def view(size):
    """The view cropped to the panel's shape and scaled to it."""
    picture = Image.open(VIEW).convert("RGB")
    width, height = size
    crop = round(picture.height * width / height)
    picture = picture.crop(((picture.width - crop) // 2, 0, (picture.width + crop) // 2, picture.height))
    return picture.resize(size, Image.LANCZOS)


def header(palace):
    _, _, palette = gx_texture.decode_ci8(palace)
    assert len(palette) == 256 and len(palace) == 0x20 + SIDE * SIDE + 512, "not The Palace's CI8 picture"
    rows = np.frombuffer(palace[0x20:0x20 + SIDE * SIDE], np.uint8).reshape(SIDE // 4, SIDE // 8, 4, 8) \
        .swapaxes(1, 2).reshape(SIDE, SIDE)
    mask = inside(rows, palette)
    free = sorted(set(range(256)) - set(rows[~mask].tolist()))
    left, top, right, bottom = PANEL
    reduced = view((right - left, bottom - top)).quantize(colors=len(free), method=Image.FASTOCTREE,
                                                           dither=Image.NONE)
    colors = reduced.getpalette()[:3 * len(free)]
    count = len(colors) // 3
    pixels = np.asarray(reduced)[mask[top:bottom, left:right]].tobytes()
    packer = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
    packed = packer.compress(pixels) + packer.flush()
    words = ", ".join(f"{rgb5a3(*colors[3 * i:3 * i + 3], 255):#06x}" for i in range(count))
    data = ",\n    ".join(", ".join(f"{b:#04x}" for b in packed[i:i + 16]) for i in range(0, len(packed), 16))
    return (f"// lost_stadium.py: the lost stadium's view for The Palace's picture\n"
            f"#define LOST_PANEL_LEFT {left}\n#define LOST_PANEL_TOP {top}\n"
            f"#define LOST_PANEL_RIGHT {right}\n#define LOST_PANEL_BOTTOM {bottom}\n"
            f"#define LOST_MARGIN {MARGIN}\n#define LOST_INSIDE {len(pixels)}\n"
            f"static const unsigned short lost_colors[{count}] = {{{words}}};\n"
            f"static const unsigned char lost_pixels[{len(packed)}] = {{\n    {data}}};\n")


def main(iso, art):
    palace = gx_texture.bundle_file(Disc(iso).read(BUNDLE), PALACE_PICTURE)
    Path(art, "lost_stadium.h").write_text(header(palace))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
