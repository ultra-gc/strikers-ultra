# Dumps the resources, slides and instance tree of a front end package (.fen), with the strings of a .loc
# Usage: fen_dump.py <package.fen> <strings.loc> [slide] [depth]
import struct
import sys

TYPES = {0: "SLIDE", 1: "LAYER", 2: "IMAGE", 3: "TEXT", 4: "COMP", 5: "GROUP"}


def load_loc(path):
    d = open(path, "rb").read()
    magic, ver, lang, count, flags = struct.unpack(">4sIIII", d[:20])
    table = {}
    first = 20 + count * 8
    for i in range(count):
        h, off = struct.unpack(">II", d[20 + i * 8:28 + i * 8])
        p = first + off * 2
        out = []
        while True:
            ch = struct.unpack(">H", d[p:p + 2])[0]
            if ch == 0:
                break
            out.append(chr(ch))
            p += 2
        table[h] = "".join(out)
    return table, (magic, ver, hex(lang), count, flags)


class Fen:
    def __init__(self, path):
        raw = open(path, "rb").read()
        self.magic, self.ver, self.dlen, self.plen = struct.unpack(">4sIII", raw[:16])
        self.data = raw[16:16 + self.dlen]
        pt = raw[16 + self.dlen:16 + self.dlen + self.plen]
        self.ptrs = set(struct.unpack(">%dI" % (len(pt) // 4), pt[: len(pt) // 4 * 4]))
        self.trailing = len(raw) - 16 - self.dlen - self.plen

    def u32(self, o):
        return struct.unpack(">I", self.data[o:o + 4])[0]

    def f32(self, o):
        return struct.unpack(">f", self.data[o:o + 4])[0]

    def ptr(self, o):
        v = self.u32(o)
        if v == 0xFFFFFFFF:
            return None
        return v

    def name(self, o, n=32):
        b = self.data[o:o + n]
        return b.split(b"\0")[0].decode("latin1")

    def ring(self, head):
        if head is None:
            return []
        out = []
        cur = self.ptr(head)  # head->m_next
        seen = set()
        while cur is not None and cur not in seen:
            seen.add(cur)
            out.append(cur)
            if cur == head:
                break
            cur = self.ptr(cur)
        return out


def dump_inst(f, o, depth, loc, maxdepth, comp_seen):
    ind = "  " * depth
    name = f.name(o + 0x18)
    t = f.u32(o + 0x78)
    vis = f.data[o + 0x7E]
    lib = f.ptr(o + 0xC)
    extra = ""
    if t == 3:
        sid = f.u32(o + 0x80)
        flags = f.u32(o + 0x90)
        s = loc.get(sid)
        extra = " loc=%08X flags=%X %r" % (sid, flags, s)
    print("%s%s [%s] lib=%s vis=%d%s" % (ind, name, TYPES.get(t, t), hex(lib) if lib is not None else None, vis, extra))
    if t == 4 and lib is not None and depth < maxdepth:
        comp_seen.setdefault(lib, []).append(name)
        slides = f.ring(f.ptr(lib + 0x68))
        for s in slides:
            print("%s  <comp slide %s>" % (ind, f.name(s + 0x20)))
            for i in f.ring(f.ptr(s + 0x8)):
                dump_inst(f, i, depth + 2, loc, maxdepth, comp_seen)
    ch = f.ptr(o + 0x8)
    if ch is not None:
        for c in f.ring(ch):
            dump_inst(f, c, depth + 1, loc, maxdepth, comp_seen)


def main():
    f = Fen(sys.argv[1])
    loc, hdr = load_loc(sys.argv[2])
    only = sys.argv[3] if len(sys.argv) > 3 else None
    maxdepth = int(sys.argv[4]) if len(sys.argv) > 4 else 99
    print("FEN", f.magic, f.ver, hex(f.dlen), hex(f.plen), "ptrs", len(f.ptrs), "trailing", f.trailing, "LOC", hdr)
    pres = f.ptr(4)
    print("package: complist", hex(f.u32(0)), "pres", hex(pres), "res", hex(f.u32(8)), "lib", hex(f.u32(12)),
          "rescount", f.u32(0x14))
    res = f.ptr(8)
    for r in f.ring(res):
        print(" resource type=%d hash=%08X" % (f.u32(r + 8), f.u32(r + 0xC)))
    comp_seen = {}
    for s in f.ring(f.ptr(pres)):
        nm = f.name(s + 0x20)
        print("SLIDE %s start=%.2f dur=%.2f mode=%d" % (nm, f.f32(s + 0x10), f.f32(s + 0x14), f.u32(s + 0x1C)))
        if only and nm != only:
            continue
        for i in f.ring(f.ptr(s + 0x8)):
            dump_inst(f, i, 1, loc, maxdepth, comp_seen)
    shared = {k: v for k, v in comp_seen.items() if len(v) > 1}
    print("components used by more than one instance:", len(shared))
    for k, v in list(shared.items())[:40]:
        print("  ", hex(k), v)


if __name__ == "__main__":
    main()
