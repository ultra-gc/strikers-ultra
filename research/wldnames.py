# Lists the object (0x19003) and helper (0x19201) names of a .wld and checks the ones the game looks up by name
# Usage: wldnames.py <file.wld> ...
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "ultra"))
from pack import string_hash  # noqa: E402


def lowerhash(s):
    return string_hash(s.lower())


def walk(d, start, end, out):
    p = start
    while p + 8 <= end:
        cid, size = struct.unpack(">II", d[p:p+8])
        base = cid & ~0x7F000000
        if base & 0x80000000:
            walk(d, p + 8, p + 8 + size, out)
        elif base in (0x19003, 0x19201, 0x19101, 0x19005):
            data = d[p+8:p+8+size]
            name = data[:60].split(b'\0')[0].decode("latin1")
            out.append((base, name, data))
        p += 8 + size

for path in sys.argv[1:]:
    d = open(path, "rb").read()
    out = []
    walk(d, 0, len(d), out)
    base = os.path.splitext(os.path.basename(path))[0].lower()
    objs = [n for b, n, _ in out if b == 0x19003]
    helpers = [n for b, n, _ in out if b == 0x19201]
    prefixes = sorted(set(n.split("/")[0] for n in objs + helpers if "/" in n))
    want = ["netmesh", "netmesh01", "fieldcorner", "penaltycorner", "netcorner", "skybox back", "skybox clouds"]
    lo = set(n.lower() for n in objs + helpers)
    print("==", os.path.basename(path), "objects", len(objs), "helpers", len(helpers), "prefixes", prefixes)
    for w in want:
        hits = [n for n in lo if n.endswith("/" + w)]
        print("   %-14s %s" % (w, hits))
    print("   helpers:", ", ".join(sorted(set(h.split("/")[-1].rstrip("0123456789_") for h in helpers)))[:400])
    # A helper stores a hash right after its 60 byte name; check that it's lowerhash(name)
    hb = [(n, struct.unpack(">I", data[0x3C:0x40])[0]) for b, n, data in out if b == 0x19201]
    if hb:
        ok = sum(1 for n, h in hb if h == lowerhash(n))
        print("   helper hash == lowerhash(name): %d/%d" % (ok, len(hb)))
