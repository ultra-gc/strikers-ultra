# Lists every texture of a .glt (retail PTLG with 0x20 headers, or the old layout with 0x10 file and 0x14 texture
# headers) and saves the CMPR ones as PNG
# Usage: gltdump.py <file.glt> <out dir>
import os
import struct
import sys

from geckokit.graphics.gx import cmpr_picture


def entries(d):
    n = struct.unpack(">I", d[4:8])[0]
    old = struct.unpack(">I", d[0x1C:0x20])[0] == 0xC
    dict_at = 0x10 if old else 0x20
    base = dict_at + n * 16
    for i in range(n):
        hs, off, size, pad = struct.unpack(">IIII", d[dict_at+i*16:dict_at+i*16+16])
        t = d[base+off:base+off+size]
        levels, fmt = struct.unpack(">II", t[:8])
        if old:
            w, h = struct.unpack(">HH", t[0xC:0x10])
            hdr = 0x14
        else:
            w, h = struct.unpack(">HH", t[0xE:0x12])
            hdr = 0x20
        yield hs, fmt, w, h, levels, t[hdr:], old


if __name__ == "__main__":
    path, outdir = sys.argv[1], sys.argv[2]
    os.makedirs(outdir, exist_ok=True)
    d = open(path, "rb").read()
    for hs, fmt, w, h, levels, data, old in entries(d):
        print("%s %08X fmt=%d %dx%d lv=%d old=%s" % (os.path.basename(path), hs, fmt, w, h, levels, old))
        if fmt == 2:
            cmpr_picture(data, w, h).save(
                os.path.join(outdir, "%s_%08X.png" % (os.path.splitext(os.path.basename(path))[0], hs)))
