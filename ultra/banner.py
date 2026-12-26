"""Makes the disc banner and names: Mario from the USA logo and our ULTRA lettering over art/banner_backdrop.png.
With --icon, the Homebrew Channel icon for boot.dol instead.
Usage: banner.py <retail iso> <layer>
       banner.py --icon <png>
"""
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

from geckokit.disc import Disc, banner

ART = Path(__file__).resolve().parent / "art"
VERSION = (ART.parent / "version.txt").read_text().strip()
W, H = 576, 192
ICON = (128, 48)                        # exactly, or the Homebrew Channel shows none


def trim(image):
    return image.crop(image.getchannel("A").point(lambda v: 255 if v > 20 else 0).getbbox())


def fit(image, height=None, width=None):
    if width:
        height = round(image.height * width / image.width)
    else:
        width = round(image.width * height / image.height)
    return image.resize((width, height), Image.LANCZOS)


def put(background, image, x, y):
    shadow = Image.new("RGBA", (image.width + 40, image.height + 40), (0, 0, 0, 0))
    shadow.paste(Image.new("RGBA", image.size, (0, 0, 0, 170)), (26, 27), image.getchannel("A"))
    shadow = shadow.filter(ImageFilter.GaussianBlur(4))
    shadow.alpha_composite(image, (20, 20))
    background.alpha_composite(shadow, (round(x) - 20, round(y) - 20))


def cut_mario(logo):
    """Cuts out Mario without the flames: the piece with his face, plus his outline left of the ball's sparks."""
    solid = logo.getchannel("A").point(lambda v: 255 if v > 8 else 0)
    ImageDraw.floodfill(solid, (600, 700), 0)    # the ball, the flames and the lettering are one piece
    ImageDraw.floodfill(solid, (480, 210), 128)
    strokes = Image.new("L", logo.size, 0)
    ImageDraw.Draw(strokes).rectangle((0, 0, 624, 499), fill=255)
    strokes = ImageChops.multiply(strokes, solid.point(lambda v: 255 if v == 255 else 0))
    mask = ImageChops.lighter(solid.point(lambda v: 255 if v == 128 else 0), strokes).filter(ImageFilter.MaxFilter(7))
    mario = logo.copy()
    mario.putalpha(ImageChops.multiply(logo.getchannel("A"), mask))
    return trim(mario)


def picture():
    mario = fit(cut_mario(Image.open(ART / "title_logo.png").convert("RGBA")), height=178)
    word = fit(trim(Image.open(ART / "ultra_logo.png").convert("RGBA")), width=340)
    banner = Image.open(ART / "banner_backdrop.png").convert("RGBA").resize((W, H), Image.LANCZOS)
    put(banner, mario, 14, (H - mario.height) / 2 - 1)
    put(banner, word, 222, (H - word.height) / 2 - 2)
    return banner.convert("RGB")


def icon():
    image = Image.open(ART / "banner_backdrop.png").convert("RGB").resize(ICON, Image.LANCZOS)
    small = fit(picture(), width=ICON[0])
    image.paste(small, (0, (ICON[1] - small.height) // 2))
    return image


if __name__ == "__main__" and sys.argv[1] == "--icon":
    icon().save(sys.argv[2])
elif __name__ == "__main__":
    banner.write(Disc(sys.argv[1], sys.argv[2]), picture(), [
        "Super Mario Strikers Ultra",
        "NINTENDO, AsmGecko",
        "Super Mario Strikers Ultra",
        "NINTENDO, AsmGecko",
        f"Made for FUN!\nVersion {VERSION} by AsmGecko",
    ], "Super Mario Strikers Ultra")
