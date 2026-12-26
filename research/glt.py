# Lists the textures of .glt files, naming a hash when it's one of the names given
# Usage: glt.py <a.glt;b.glt...> [name,name...]
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "ultra"))
from pack import string_hash  # noqa: E402

FMT = {0: "RGB565", 1: "RGB5A3", 2: "CMPR", 3: "RGBA8", 4: "I8", 5: "I4", 6: "A8", 7: "IA8", 8: "CI8"}


def parse(path):
    d = open(path, "rb").read()
    magic, n = struct.unpack(">4sI", d[:8])
    out = []
    base = 0x20 + n*16
    for i in range(n):
        hs, off, size, pad = struct.unpack(">IIII", d[0x20+i*16:0x30+i*16])
        t = d[base+off: base+off+size]
        levels, fmt = struct.unpack(">II", t[:8])
        w, hh = struct.unpack(">HH", t[0xE:0x12])
        ents = struct.unpack(">I", t[0x14:0x18])[0]
        out.append(dict(hash=hs, off=off, size=size, levels=levels, fmt=fmt, w=w, h=hh, entries=ents,
                        bits=t[8:12].hex(), data=t))
    return magic, n, out


if __name__ == "__main__":
    names = sys.argv[2].split(",") if len(sys.argv) > 2 else []
    table = {}
    for nm in names:
        table[string_hash(nm)] = nm
        table.setdefault(string_hash(nm.lower()), nm + " (lower)")
    for p in sys.argv[1].split(";"):
        magic, n, ents = parse(p)
        print(os.path.basename(p), magic, n)
        for e in ents:
            print("  %08X off=%06X size=%6d %-6s %4dx%-4d lv=%d pal=%d bits=%s %s" % (e["hash"], e["off"], e["size"],
                                                                                      FMT.get(e["fmt"], e["fmt"]),
                                                                                      e["w"], e["h"], e["levels"],
                                                                                      e["entries"], e["bits"],
                                                                                      table.get(e["hash"], "")))
