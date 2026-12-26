# Recolours the CMPR endpoints of a retail .glt's largest texture, as colours.c does for mirror matches, and saves
# the results as PNG
# Usage: recolour.py <file.glt> <out dir>
import colorsys
import os
import struct
import sys

from geckokit.graphics.gx import cmpr_picture
from gltdump import entries


def to565(r, g, b):
    return ((min(31, (r * 31 + 127) // 255) << 11) | (min(63, (g * 63 + 127) // 255) << 5)
            | min(31, (b * 31 + 127) // 255))


def from565(v):
    r = v >> 11
    g = v >> 5 & 63
    b = v & 31
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)


def shadow(c):
    r, g, b = c
    y = (77 * r + 150 * g + 29 * b) >> 8
    return (y * 3 // 8 + 8, y * 2 // 8 + 4, y * 5 // 8 + 24)


def hue(deg, minsat=0.45):
    def f(c):
        r, g, b = [x / 255 for x in c]
        h, s, v = colorsys.rgb_to_hsv(r, g, b)
        if s < minsat:
            return c
        h = (h + deg / 360) % 1
        return tuple(int(x * 255 + 0.5) for x in colorsys.hsv_to_rgb(h, s, v))
    return f


def recolour(data, fn):
    out = bytearray(data)
    for p in range(0, len(out) - 7, 8):
        c0, c1, idx = struct.unpack(">HHI", out[p:p+8])
        four = c0 > c1
        n0 = to565(*fn(from565(c0)))
        n1 = to565(*fn(from565(c1)))
        if four:
            if n0 < n1:
                n0, n1 = n1, n0
                idx ^= 0x55555555
            elif n0 == n1:
                idx = 0
        else:
            if n0 > n1:
                n0, n1 = n1, n0
                hi = (idx >> 1) & 0x55555555
                idx ^= ~hi & 0x55555555
        out[p:p+8] = struct.pack(">HHI", n0, n1, idx & 0xFFFFFFFF)
    return bytes(out)


if __name__ == "__main__":
    src, outdir = sys.argv[1], sys.argv[2]
    d = open(src, "rb").read()
    body = max(entries(d), key=lambda e: e[2] * e[3])
    hs, fmt, w, h, levels, data, old = body
    name = os.path.splitext(os.path.basename(src))[0]
    for tag, fn in [("shadow", shadow), ("hue180", hue(180)), ("hue120", hue(120)), ("hue240", hue(240))]:
        cmpr_picture(recolour(data, fn), w, h).save(os.path.join(outdir, "%s_%s.png" % (name, tag)))
    # Mip level 1 at half resolution
    cmpr_picture(recolour(data[w * h // 2:], shadow), w // 2, h // 2).save(
        os.path.join(outdir, "%s_shadow_half.png" % name))
