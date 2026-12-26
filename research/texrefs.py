# Compares the texture hashes a .glg's packets use (texconfig bits) with the hashes its .glt holds
# Usage: texrefs.py <path without .glg/.glt> ...
import struct
import sys


def packets(path):
    d = open(path, "rb").read()
    refs = set()
    def walk(s, e):
        p = s
        while p + 8 <= e:
            cid, size = struct.unpack(">II", d[p:p+8])
            b = cid & ~0x7F000000
            if b & 0x80000000:
                walk(p + 8, p + 8 + size)
            elif b == 0x1B004:
                data_at = p + 8
                if cid & 0x7F000000:
                    a = 1 << ((cid & 0x7F000000) >> 24)
                    data_at = (data_at + a - 1) & ~(a - 1)
                for i in range(size // 0x4A):
                    pk = d[data_at + i*0x4A: data_at + (i+1)*0x4A]
                    tex = struct.unpack(">6I", pk[0x10+0x18:0x10+0x30])
                    cfg = pk[0x10+0x30]
                    for s_ in range(6):
                        if cfg & (1 << s_):
                            refs.add(tex[s_])
            p += 8 + size
    walk(0, len(d))
    return refs


def bundle(path):
    d = open(path, "rb").read()
    n = struct.unpack(">I", d[4:8])[0]
    da = 0x20 if d[0x10:0x20] == b'\0' * 16 else 0x10
    return set(struct.unpack(">I", d[da+i*16:da+i*16+4])[0] for i in range(n))

for name in sys.argv[1:]:
    refs = packets(name + ".glg")
    have = bundle(name + ".glt")
    missing = refs - have
    print("%-20s refs %3d  in bundle %3d  missing %3d %s" % (name, len(refs), len(refs & have), len(missing),
                                                             " ".join("%08X" % x for x in sorted(missing))[:200]))
