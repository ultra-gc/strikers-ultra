# Walks the nlChunk tree of a .glg or .wld and counts the chunk ids and their sizes; for a .glt prints the bundle
# layout and texture formats
# Usage: chunks.py <file> ...
import os
import struct
import sys
from collections import Counter


def walk(d, start, end, depth, out):
    p = start
    while p + 8 <= end:
        cid, size = struct.unpack(">II", d[p:p+8])
        base = cid & ~0x7F000000
        out[(depth, base)] += 1
        out[("size", base)] = out.get(("size", base), 0) + size
        if base & 0x80000000:
            walk(d, p + 8, p + 8 + size, depth + 1, out)
        p += 8 + size
    return p


def glt(d):
    n = struct.unpack(">I", d[4:8])[0]
    retail = d[0x10:0x20] == b'\0' * 16
    dict_at = 0x20 if retail else 0x10
    pad = struct.unpack(">I", d[dict_at+12:dict_at+16])[0]
    base = dict_at + n * 16
    fmts = Counter()
    bad = 0
    for i in range(n):
        hs, off, size, pd = struct.unpack(">IIII", d[dict_at+i*16:dict_at+i*16+16])
        t = d[base+off:base+off+size]
        fmt = struct.unpack(">I", t[4:8])[0]
        fmts[fmt] += 1
        if size > 0x40800: bad += 1
    return "retail" if retail else "old(dict@0x10,pad=%d)" % pad, n, dict(fmts), bad

for path in sys.argv[1:]:
    d = open(path, "rb").read()
    name = os.path.basename(path)
    if path.endswith(".glt"):
        print(name, *glt(d))
        continue
    out = Counter()
    walk(d, 0, len(d), 0, out)
    ids = sorted((k for k in out if k[0] != "size"), key=lambda k: (k[0], k[1]))
    s = " ".join("%d:%X x%d" % (k[0], k[1], out[k]) for k in ids)
    extra = ""
    if path.endswith(".glg"):
        pk = out.get(("size", 0x1B004), 0)
        md = out.get(("size", 0x1B003), 0)
        st = out.get(("size", 0x1B005), 0)
        extra = " packets/0x4A=%s models/16=%s streams/6=%s" % (pk / 0x4A, md / 16, st / 6)
    if path.endswith(".wld"):
        extra = " objsize=%s" % (out.get(("size", 0x19003), 0) / max(1, out[(1, 0x19003)]))
    print(name, s, extra)
