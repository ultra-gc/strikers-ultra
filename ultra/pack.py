"""Deflates the big files a match reads; unpack.c inflates each piece while the next is read. A packed file is MAGIC,
the unpacked size and the deflate stream. A texture bundle gets one stream per read of glplatLoadTextureBundle: its
header, its directory and each texture in offset order.
Usage: pack.py names <retail iso> <art>     packed.h for unpack.c
       pack.py files <retail iso> <layer>   the packed files, into the layer
"""
import fnmatch
import struct
import sys
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import disc_order
from geckokit.cache import cached
from geckokit.disc import Disc

MAGIC = b"PACK"
BUNDLE_HEADER = 0x20
BUNDLE_BUFFER = 0x40800     # glplatLoadTextureBundle's texture buffer
# Only files read by unpack.c's readers and nothing else: glplatLoadTextureBundle (.glt), glplatLoadModel and
# cAnimInventory::AddAnimBundle (.glg, .sanim), nlLoadEntireFile (.wld, .cam, .loc), fxLoadEntireFileHigh (.fx)
PACKED = ["art/*.glt", "art/*.glg", "art/animation/*.sanim", "art/environment/*.wld", "art/cameras/*.cam",
          "art/fe/english.loc", "art/effects/*.fx"]
# Read straight into memory by other readers: the crowd and the jumbotron by glBeginLoadTextureBundle, a cup's trophy
# by glBeginLoadModel and Presentation. Then texture bundles in the older layout: the lost stadium's, which stadium.c
# converts as it loads, and some the game can't read.
RAW = ["art/crowd/*", "art/jumbotron/*", "art/gameplay/*cup.*", "art/environment/peach_toad_stadium/*.glt",
       "art/environment/sideline_objects/tvtruck*.glt", "art/environment/sideline_objects/heli*.glt",
       "art/gameplay/feball.glt", "art/gameplay/testball*.glt", "art/characters/goalie/goalie.glt"]


def string_hash(text):
    """nlStringHash"""
    value = 0xFFFFFFFF
    for c in text.encode():
        value = (value * 33 + c) & 0xFFFFFFFF
    return value


def name_hash(name):
    """nlStringLowerHash"""
    return string_hash(name.lower())


def matches(path, patterns):
    return any(fnmatch.fnmatchcase(path.lower(), pattern.lower()) for pattern in patterns)


def packed_paths(disc):
    """The files to pack, without files/. Only files a match reads, which disc_order.py keeps together."""
    paths = sorted(path[6:] for path in disc.paths() if path.startswith("files/"))
    found = [path for path in paths
             if matches(path, disc_order.patterns()) and matches(path, PACKED) and not matches(path, RAW)]
    hashes = {name_hash(path) for path in found}
    assert len(hashes) == len(found) and not any(name_hash(path) in hashes for path in paths if path not in found), \
        "two paths with one hash"
    return found


def deflate(data):
    packer = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
    return packer.compress(data) + packer.flush()


def bundle_reads(data):
    """What glplatLoadTextureBundle reads of a texture bundle, in its order."""
    count = struct.unpack_from(">I", data, 4)[0]
    base = BUNDLE_HEADER + count * 16
    assert data[:4] == b"PTLG" and not any(data[0x10:BUNDLE_HEADER]), "not a texture bundle in the retail layout"
    reads = [data[:BUNDLE_HEADER], data[BUNDLE_HEADER:base]]
    # Two entries at one offset are one texture, so how the game's sort orders them doesn't matter
    entries = sorted(struct.unpack_from(">II", data, BUNDLE_HEADER + i * 16 + 4) for i in range(count))
    for offset, size in entries:
        assert size <= BUNDLE_BUFFER and base + offset + size <= len(data), "a texture outside the bundle"
        reads.append(data[base + offset:base + offset + size])
    assert all(a[1] == b[1] for a, b in zip(entries, entries[1:]) if a[0] == b[0]), "two sizes at one offset"
    return reads


def pack(path, data):
    """Padded to 32 bytes, so unpack.c always reads whole sectors."""
    reads = bundle_reads(data) if path.lower().endswith(".glt") else [data]
    out = MAGIC + struct.pack(">I", len(data)) + b"".join(deflate(read) for read in reads)
    return out + bytes(-len(out) % 32)


def write_names(disc, art):
    hashes = sorted(name_hash(path) for path in packed_paths(disc))
    words = ",\n    ".join(", ".join(f"{value:#010x}" for value in hashes[i:i + 8]) for i in range(0, len(hashes), 8))
    Path(art, "packed.h").write_text(
        "// pack.py: the packed files by nlStringLowerHash of their path, sorted\n"
        f"#define PACKED_MAGIC {int.from_bytes(MAGIC, 'big'):#x}\n"
        f"static const unsigned PACKED_FILES[] = {{\n    {words}}};\n")


def write_files(disc):
    source = Path(__file__).read_bytes()

    def packed(path):
        data = disc.read(f"files/{path}")
        return path, len(data), cached("pack", [path.lower().encode(), data, source], lambda: pack(path, data))

    raw = small = 0
    with ThreadPoolExecutor() as pool:
        for path, size, data in pool.map(packed, packed_paths(disc)):
            disc.write(f"files/{path}", data)
            raw += size
            small += len(data)
    print(f"ok: packed {raw / 1e6:.1f} MB into {small / 1e6:.1f} MB")


if __name__ == "__main__":
    if sys.argv[1] == "names":
        write_names(Disc(sys.argv[2]), sys.argv[3])
    else:
        write_files(Disc(sys.argv[2], sys.argv[3]))
