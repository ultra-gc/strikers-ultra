"""Makes the SD card ZIP to unpack onto a card: boot.dol with its Homebrew Channel entry and icon, in their folder
(apps/strikersu). Stored uncompressed with fixed dates, so the same build gives the same ZIP.

Run: sd_card.py <build/ultra> <card folder> <zip>   (strikers.sh sd)
"""
import sys
import zipfile
from pathlib import Path


def main():
    out, app, target = Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3])
    with zipfile.ZipFile(target, "w", zipfile.ZIP_STORED) as card:
        for name in ("boot.dol", "meta.xml", "icon.png"):
            info = zipfile.ZipInfo(f"{app}/{name}", (1980, 1, 1, 0, 0, 0))
            info.external_attr = 0o644 << 16
            card.writestr(info, (out / name).read_bytes())
    print(f"ok: {target}, {target.stat().st_size:,} bytes")


if __name__ == "__main__":
    main()
