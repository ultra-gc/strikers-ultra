"""Makes the title screen picture behind PRESS START, 640x480 CMPR. art/title_logo.png (third-party.json) is the
game's logo (D57EC0DC in MainUI.Dmn), upscaled and cut out.
Usage: title_screen.py <MainUI.Dmn> <out dir>
"""

import sys
from pathlib import Path

from PIL import Image

import gx_texture
from geckokit.graphics import gx

ART = Path(__file__).resolve().parent / "art"
CMPR_HASH = 0xC943C096        # any CMPR texture, for its header
W, H = 640, 480


def place(canvas, image, width, centre_x, top):
    image = image.resize((width, round(image.height * width / image.width)), Image.LANCZOS)
    canvas.alpha_composite(image, (round(centre_x - width / 2), top))


def turned(image, width, degrees):
    """Rotates clockwise, premultiplied and at three times the size so the edges don't pick up black."""
    big = image.resize((width * 3, round(image.height * width * 3 / image.width)), Image.LANCZOS)
    big = big.convert("RGBa").rotate(-degrees, Image.BICUBIC, expand=True).convert("RGBA")
    return big.resize((big.width // 3, big.height // 3), Image.LANCZOS)


def screen():
    canvas = Image.open(ART / "title_backdrop.png").convert("RGBA").resize((W, H), Image.LANCZOS)
    place(canvas, Image.open(ART / "title_logo.png").convert("RGBA"), 320, 322, 4)
    ultra = turned(Image.open(ART / "ultra_logo.png").convert("RGBA"), 250, 8)
    canvas.alpha_composite(ultra, (W // 2 - ultra.width // 2, 300 - ultra.height // 2))
    return canvas.convert("RGB")


def main(dmn_path, out):
    dmn = open(dmn_path, "rb").read()
    picture = screen()
    header = gx_texture.bundle_file(dmn, CMPR_HASH)[:0x20]
    header = header[:0x0E] + W.to_bytes(2, "big") + H.to_bytes(2, "big") + header[0x12:]
    texture = header + gx.cmpr(picture)
    Path(out).mkdir(parents=True, exist_ok=True)
    picture.save(Path(out) / "title_screen.png")
    gx.cmpr_picture(texture[0x20:], W, H).convert("RGB").save(Path(out) / "title_screen_decoded.png")
    (Path(out) / "title_screen.h").write_text(
        "// The title screen behind PRESS START as a texture of the game (CMPR), made by "
        "ultra/title_screen.py\n" + gx_texture.c_array("title_screen_texture", texture))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
