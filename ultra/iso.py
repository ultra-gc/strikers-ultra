"""Writes the ISO: the retail disc with the layer over it, minus the developers' files the game never opens.

The game opens files only by path (nlOpen, nlLoadEntireFileToVirtualMemory) and never lists a folder, so a file that
no string or format in the DOL names can go. UNUSED lists those build and tool files. Unused game content (stadiums,
characters, streams, other languages) stays, since features like the lost stadium use it.
Usage: iso.py <retail iso> <out.iso> <layer> <disc_order.txt>
"""
import sys
from fnmatch import fnmatchcase

from geckokit.disc import Disc

# Folder below files/ and name patterns in it, both case-insensitive
UNUSED = {
    # Debug builds with their maps, the CodeWarrior project and build scripts
    "": ["MarioSoccer?.MAP", "MarioSoccer?.elf", "mariosoccer?.ddf", "mariosoccerz.dol", "mariosoccerz.elf.idb",
         "mariosoccerz.mcp", "tag_elf_region.*", "call", "cd", "copy", "country makeupload", "ddpackD", "del",
         "makedol", "makegcm", "move", "odemmakedlf", "rem", "setodenv"],
    "mariosoccerz_Data": ["CWSettingsWindows.stg"],
    "mariosoccerz_Data/Default_GCN_Project": ["TargetDataWindows.tdt"],
    # Sound tool pages and scripts; the DOL names some others (birdogensoundproperties.htm), which stay
    "audio": ["birdo*.htm", "critter*.htm", "daisy*.htm", "dk*.htm", "hambros*.htm", "koopa*.htm", "luigi*.htm",
              "mario*.htm", "peach*.htm", "toad*.htm", "waluigi*.htm", "wario*.htm", "yoshi*.htm"],
    "art/lua": ["globalanimproperties.lua", "goalieanimproperties.lua", "luigisoundproperties.lua",
                "mariosoundproperties.lua", "waluigisoundproperties.lua", "wariosoundproperties.lua"],
    # Animation tool sources: the game loads the .trg built from each _triggers.txt
    "art": ["AnimationList", "SharedAnimationList"],
    "art/animation": ["*_triggers.txt"],
}


def unused(paths):
    """The paths that match UNUSED. A pattern that matches nothing stops the build."""
    folders = {folder.upper(): names for folder, names in UNUSED.items()}
    found = {}
    for path in paths:
        folder, _, name = path.removeprefix("files/").rpartition("/")
        for pattern in folders.get(folder.upper(), ()):
            if fnmatchcase(name.upper(), pattern.upper()):
                found[path] = folder.upper(), pattern
                break
    matched = set(found.values())
    missing = [f"{folder}/{pattern}" for folder, names in UNUSED.items() for pattern in names
               if (folder.upper(), pattern) not in matched]
    assert not missing, f"no file on the disc for {', '.join(missing)}"
    return sorted(found)


def main():
    disc = Disc(sys.argv[1], sys.argv[3])
    # Includes the layer, so a file a build step writes can't be left off
    for path in unused(path for path in disc.paths() if path.startswith("files/")):
        assert not (disc.layer / path).is_file(), f"{path} is written by the build and listed as unused"
        disc.remove(path)
    disc.save(sys.argv[2], sys.argv[4])


if __name__ == "__main__":
    main()
