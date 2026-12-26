"""Makes buttons.h: the Z, L and R button textures (CI8) from ultra/art/, the game's Y (which the options scene
doesn't load) and the captain power meter's textures.
Usage: buttons.py <files/art/fe/MainUI.Dmn> <out dir>
"""

import sys
from pathlib import Path

from PIL import Image

import gx_texture

ART = Path(__file__).resolve().parent / "art"
Y_BUTTON_HASH = 0x12FA669A
# letter, picture, size in pixels (one pixel per screen unit)
BUTTONS = (("z", "button_z.png", (40, 20)), ("l", "button_l.png", (48, 24)), ("r", "button_r.png", (48, 24)))


def small(name, size):
    return Image.open(ART / name).convert("RGBA").resize(size, Image.LANCZOS)


def c_texture(letter, texture, size):
    return (gx_texture.c_array(f"{letter}_button_texture", texture)
            + f"#define {letter.upper()}_BUTTON_WIDTH {size[0]}\n#define {letter.upper()}_BUTTON_HEIGHT {size[1]}\n")


def main(dmn, out):
    original = gx_texture.bundle_file(open(dmn, "rb").read(), Y_BUTTON_HASH)
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    header = "// The Z, L and R buttons of the prompt bars as texture files of the game (CI8), made by\n" \
             "// ultra/buttons.py from ultra/art/, and the game's own Y\n"
    sheet = Image.new("RGBA", (3 * 300, 140), (22, 96, 160, 255))
    for n, (letter, name, size) in enumerate(BUTTONS):
        texture = gx_texture.quantize_ci8(small(name, size), original[:0x20])
        back = gx_texture.decode_ci8(texture)[0]
        big = back.resize((back.width * 4, back.height * 4), Image.NEAREST)
        sheet.alpha_composite(big, (n * 300 + 10, 10))
        header += c_texture(letter, texture, size)
    header += c_texture("y", original, (32, 32))
    # The captain power meter (powers.c), white so the node can tint it
    meter = gx_texture.quantize_ci8(Image.new("RGBA", (8, 4), "white"), original[:0x20])
    header += gx_texture.c_array("meter_texture", meter)
    # Its glow, fading toward the edges
    glow = Image.new("RGBA", (32, 8))
    for y in range(8):
        for x in range(32):
            along = min(1.0, min(x + 0.5, 31.5 - x) / 6.0)
            across = 1.0 - abs(y - 3.5) / 4.0
            glow.putpixel((x, y), (255, 255, 255, int(255 * along * across)))
    header += gx_texture.c_array("meter_glow_texture", gx_texture.quantize_ci8(glow, original[:0x20]))
    sheet.save(out / "buttons.png")
    (out / "buttons.h").write_text(header)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
