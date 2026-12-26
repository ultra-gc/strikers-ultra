"""Reads and writes front end textures: a 32 byte GXTextureHeader, the texels and, for CI8, 256 RGB5A3 palette
entries.
"""

import struct

import numpy as np
from PIL import Image

from geckokit.graphics.gx import rgb5a3, rgb5a3_to_rgba, tiled


def parse(data):
    levels, fmt = struct.unpack(">II", data[:8])
    width, height = struct.unpack(">HH", data[0x0E:0x12])
    entries = struct.unpack(">I", data[0x14:0x18])[0]
    return levels, fmt, width, height, entries


def decode_ci8(data):
    levels, fmt, width, height, entries = parse(data)
    assert fmt == 8 and levels == 1, (fmt, levels)
    texels = data[0x20:0x20 + width * height]
    palette = struct.unpack(f">{entries}H", data[0x20 + width * height:0x20 + width * height + entries * 2])
    # Blocks of 8 by 4 texels, left to right, top to bottom
    rows = np.frombuffer(texels, np.uint8).reshape(height // 4, width // 8, 4, 8).swapaxes(1, 2).reshape(height, width)
    colours = np.array([rgb5a3_to_rgba(value) for value in palette], np.uint8)
    return Image.fromarray(colours[rows], "RGBA"), texels, palette


def quantize_ci8(image, header):
    """Converts an RGBA image to CI8, reusing the header of one of the game's CI8 textures."""
    width, height = image.size
    assert width % 8 == 0 and height % 4 == 0, image.size
    reduced = image.quantize(colors=256, method=Image.FASTOCTREE, dither=Image.NONE)
    palette = reduced.getpalette(rawmode="RGBA")
    entries = [tuple(palette[4 * i:4 * i + 4]) for i in range(256)]
    values = [rgb5a3(*entry) for entry in entries]
    texels = tiled(np.asarray(reduced), 8, 4)
    header = header[:0x0E] + struct.pack(">HH", width, height) + header[0x12:]
    return header + bytes(texels) + struct.pack(">256H", *values)


def bundle_file(bundle, texture_hash):
    """A file of a front end bundle (.Dmn, .Res) by its hash."""
    sector, count, directory = struct.unpack(">3I", bundle[:12])
    for i in range(count):
        at = directory * sector + 12 * i
        entry_hash, offset, size = struct.unpack(">3I", bundle[at:at + 12])
        if entry_hash == texture_hash:
            return bundle[offset * sector:offset * sector + size]
    raise KeyError(hex(texture_hash))


def c_array(name, texture):
    rows = ",\n".join("    " + ", ".join(f"0x{b:02X}" for b in texture[i:i + 16]) for i in range(0, len(texture), 16))
    return f"static const unsigned char {name}[{len(texture)}] __attribute__((aligned(32))) = {{\n{rows}\n}};\n"

