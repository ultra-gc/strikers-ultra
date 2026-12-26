"""Sorts sebring.samp by sound group, the menu and permanently loaded groups first, so samples.c reads only what it
needs.
Usage: sort_samples.py <retail iso> <layer>
"""
import struct
import sys

from geckokit.disc import Disc

SAMP = "files/audio/data/sebring.samp"
SDIR = "files/audio/data/sebring.sdir"
PROJ = "files/audio/data/sebring.proj"
# The buttons, the menus, the voices at the logos, then what AudioLoader::LoadPermanentSoundGroups loads
FIRST = [2, 14, 3, 45, 44, 15, 19, 26, 34, 5, 29, 12, 28, 13, 32, 31, 30, 33, 11, 35]


def group_samples(proj):
    """Returns {group: samples}. A sample with the top bit set starts a range that ends at the next one."""
    groups, at = {}, 0
    while at + 0x28 <= len(proj):
        end, group = struct.unpack_from(">IH", proj, at)
        if end == 0xFFFFFFFF:
            break
        at_list = struct.unpack_from(">I", proj, at + 0xC)[0]
        samples = []
        while (sample := struct.unpack_from(">H", proj, at_list)[0]) != 0xFFFF:
            at_list += 2
            if sample & 0x8000:
                last = struct.unpack_from(">H", proj, at_list)[0]
                at_list += 2
                samples += range(sample & 0x7FFF, (last & 0x7FFF) + 1)
            else:
                samples.append(sample)
        groups[group] = samples
        at = end
    return groups


def main(disc):
    samp, sdir = disc.read(SAMP), bytearray(disc.read(SDIR))
    offsets = {}
    for at in range(0, len(sdir), 0x20):
        sample = struct.unpack_from(">H", sdir, at)[0]
        if sample == 0xFFFF:
            break
        offsets[sample] = struct.unpack_from(">I", sdir, at + 4)[0]
    groups = group_samples(disc.read(PROJ))
    # A sample runs up to the next, padding included
    ends = dict(zip(sorted(set(offsets.values())), sorted(set(offsets.values()))[1:] + [len(samp)]))
    moved, new = {}, bytearray()
    for group in FIRST + [group for group in groups if group not in FIRST]:
        for sample in groups[group]:
            offset = offsets.get(sample)
            if offset is not None and offset not in moved:
                moved[offset] = len(new)
                new += samp[offset:ends[offset]]
    assert len(new) == len(samp) and len(moved) == len(ends), "a sample that's in no group"
    for at in range(0, len(sdir), 0x20):
        if struct.unpack_from(">H", sdir, at)[0] == 0xFFFF:
            break
        struct.pack_into(">I", sdir, at + 4, moved[struct.unpack_from(">I", sdir, at + 4)[0]])
    disc.write(SAMP, bytes(new))
    disc.write(SDIR, bytes(sdir))


if __name__ == "__main__":
    main(Disc(sys.argv[1], sys.argv[2]))
