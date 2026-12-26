"""Draws the small title screen pictures (the Z hint, the version, BY ASMGECKO) as CI8 textures into a C header.
Usage: title_art.py <MainUI.Dmn> <out dir>
"""

import math
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

import gx_texture
import buttons

ART = Path(__file__).resolve().parent / "art"
# Fetched from Microsoft's installer (third-party.json), so every machine draws the same pixels
IMPACT = ART / "impact" / "Impact.TTF"
SCALE = 6      # drawn this much bigger and shrunk, for soft edges


def font(size):
    return ImageFont.truetype(IMPACT, round(size * SCALE))


def gradient(size, top, bottom):
    width, height = size
    image = Image.new("RGB", size)
    pixels = image.load()
    for y in range(height):
        t = y / max(1, height - 1)
        colour = tuple(round(top[k] + (bottom[k] - top[k]) * t) for k in range(3))
        for x in range(width):
            pixels[x, y] = colour
    return image


def text_layer(size, lines, outline, top, bottom, shadow=(0, 0, 0, 150)):
    """lines are (text, font size, y centre, slant), drawn outlined with a gradient and a drop shadow."""
    big = (size[0] * SCALE, size[1] * SCALE)
    mask = Image.new("L", big, 0)
    draw = ImageDraw.Draw(mask)
    for text, px, y, slant in lines:
        f = font(px)
        left, top_, right, bottom_ = draw.textbbox((0, 0), text, font=f)
        line = Image.new("L", (right - left + 40 * SCALE, bottom_ - top_ + 40 * SCALE), 0)
        ImageDraw.Draw(line).text((20 * SCALE - left, 20 * SCALE - top_), text, fill=255, font=f)
        # Lean forward like the game's logo
        line = line.transform(line.size, Image.AFFINE, (1, slant, -slant * line.size[1] / 2, 0, 1, 0), Image.BICUBIC)
        mask.paste(255, (round(big[0] / 2 - line.size[0] / 2), round(y * SCALE - line.size[1] / 2)), line)
    layer = Image.new("RGBA", big, (0, 0, 0, 0))
    grown = mask.filter(ImageFilter.MaxFilter(2 * round(outline * SCALE) + 1))
    shadow_mask = ImageChops.offset(grown, round(1.2 * SCALE), round(1.6 * SCALE)).filter(
        ImageFilter.GaussianBlur(SCALE))
    layer.paste(Image.new("RGBA", big, shadow), (0, 0), shadow_mask)
    layer.paste(Image.new("RGBA", big, (28, 10, 8, 255)), (0, 0), grown)
    fill = gradient(big, top, bottom).convert("RGBA")
    layer.paste(fill, (0, 0), mask)
    edge = ImageChops.subtract(mask, ImageChops.offset(mask, 0, round(1.6 * SCALE)))
    layer.paste(Image.new("RGBA", big, (255, 255, 235, 255)), (0, 0), edge.point(lambda v: v * 3 // 4))
    return layer


def hint():
    z_button = buttons.small("button_z.png", (40, 20))
    text_width = math.ceil(font(18).getlength("ULTRA MENU") / SCALE) + 10
    width = (46 + text_width + 7) // 8 * 8
    layer = text_layer((text_width, 32), [("ULTRA MENU", 18, 17, 0.12)], 1.0, (255, 255, 255), (214, 206, 240))
    layer = layer.resize((text_width, 32), Image.LANCZOS)
    # alpha_composite, since paste with a mask would apply the mask to the alpha too
    picture = Image.new("RGBA", (width, 32), (0, 0, 0, 0))
    picture.alpha_composite(layer, (46, 0))
    picture.alpha_composite(z_button, (0, 6))
    return picture


def small_line(text, centred=False):
    text_width = math.ceil(font(11).getlength(text) / SCALE) + 8
    width, height = (text_width + 7) // 8 * 8, 16
    layer = text_layer((text_width, height), [(text, 11, 8.5, 0.1)], 0.7, (255, 255, 255), (220, 216, 236),
                       shadow=(0, 0, 0, 170))
    picture = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    picture.alpha_composite(layer.resize((text_width, height), Image.LANCZOS),
                            ((width - text_width) // 2 if centred else 0, 0))
    return picture


def version():
    number = (Path(__file__).resolve().parent / "version.txt").read_text().strip()
    return small_line(f"VER. {number}")


def credit():
    return small_line("BY ASMGECKO", centred=True)


def main(dmn, out):
    original = gx_texture.bundle_file(open(dmn, "rb").read(), buttons.Y_BUTTON_HASH)
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    pictures = {"hint": hint(), "version": version(), "credit": credit()}
    header = "// The pictures of the title screen as texture files of the game (CI8), made by\n" \
             "// ultra/title_art.py\n"
    sheet = Image.new("RGBA", (330 + 8 + 330 + 8 + 330 + 8, 270), (22, 96, 160, 255))
    x = 8
    for name, image in pictures.items():
        texture = gx_texture.quantize_ci8(image, original[:0x20])
        back = gx_texture.decode_ci8(texture)[0]
        big = back.resize((back.width * 2, back.height * 2), Image.NEAREST)
        sheet.alpha_composite(big, (x, 8))
        x += big.width + 8
        header += gx_texture.c_array(f"{name}_texture", texture)
        header += f"#define {name.upper()}_WIDTH {image.width}\n#define {name.upper()}_HEIGHT {image.height}\n"
    sheet.save(out / "title_art.png")
    (out / "title_art.h").write_text(header)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
