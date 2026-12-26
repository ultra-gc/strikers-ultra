"""Plays each scenario on a debug build in the scripting Dolphin and judges it by what the game logged.

Usage: strikers.sh test|dol [scenario ...]
   or: dolphin_test.py <iso> <symbols.json> <out> [scenario ...] [--pictures] [--dol <boot.dol>] [--sd] [--wii]
A failed run keeps its folder in <out>; screenshots a scenario asks for go to <out>/pictures. With --dol the iso is
the retail disc, which boot.dol starts; --sd puts an image of it on an SD card in slot B instead of a disc. --wii runs
in Wii mode, with the --sd image on the Wii's SD card.
"""
import json
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from geckokit import code, dolphin
from geckokit.disc import Disc
from geckokit.dolphin import card
from scenarios import DOL, SCENARIOS, SOURCE, WII, Log

root = Path(__file__).resolve().parents[1]

KEEP = "--pictures" in sys.argv     # keep every screenshot in <out>/pictures
SD = "--sd" in sys.argv
SD_IMAGE = "GAMES/STRIKERS.ISO"         # boot.dol searches the whole card
SAVE_NAME = "J8-G4QE"   # our maker code, from boot.dol too, so the retail game's save is left alone
USA = 1             # DiscIO::Region for a DOL, which has none
HALT = 5            # seconds without a heartbeat before Dolphin's Homebrew Channel stub counts as having stopped it
MIN_FREE = 160 << 10    # the heaviest match has 210 KB free at kickoff ("Testing" in docs/ultra.md)


def event_value(line):
    """A crash reports its address, an assert its line."""
    return f"{line['value'] & 0xFFFFFFFF:#x}" if line["name"] == "crash" else f"line {line['value']}"


def sd_card(iso, card_path):
    """Makes an SD card image with the trimmed disc on it, unless it's newer than the disc. The trimmed image is kept
    for the Wii's SD card, which is a folder."""
    trimmed = card_path.with_suffix(".iso")
    if card_path.exists() and card_path.stat().st_mtime > iso.stat().st_mtime and trimmed.exists():
        return
    Disc(iso).save(trimmed)
    card_path.write_bytes(card.image([(SD_IMAGE, trimmed.read_bytes())]))


def wii_sd(image, folder):
    """A folder Dolphin syncs as the Wii's SD card, with the image as an APFS clone or else a copy. Each run gets its
    own, since Dolphin writes the card back to it."""
    target = folder / SD_IMAGE.lower()
    target.parent.mkdir(parents=True)
    if sys.platform != "darwin" or subprocess.run(["cp", "-c", str(image), str(target)],
                                                  capture_output=True).returncode:
        shutil.copy(image, target)
    return folder


def run(scenario, iso, game, symbols, out):
    folder = out / scenario.name
    user, shots = folder / "user", folder / "shots"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    plan = scenario.plan(game, symbols)
    # A DOL has no region, so the disc's comes from FallbackRegion
    core = (f"DefaultISO = {iso}\n" if not SD else "") + f"FallbackRegion = {USA}\n" if DOL else ""
    core += "SlotA = 8\n" if scenario.card else ""      # a folder of .gci files
    # The virtual memory's page faults and ARAM swaps, as on hardware: without it Dolphin fakes the memory at 0x7E000000
    # in GameCube mode, and has none in Wii mode
    core += "MMU = True\n"
    dolphin.user_folder(user, scenario.pads, card=scenario.card, game_ini=root / "dolphin/G4QEJ8.ini", core=core,
                        sd=out / "sd.img" if SD and not WII else None,
                        wii_sd=wii_sd(out / "sd.iso", folder / "wii_sd") if SD and WII else None)
    shots.mkdir()
    (folder / "plan.json").write_text(json.dumps(plan))
    log_path = folder / "script.log"
    process = dolphin.start(user, DOL or iso, Path(__file__).with_name("dolphin_script.py"), folder / "plan.json",
                            log_path, shots)
    start = time.time()
    failures, heart = [], dolphin.Heartbeat(log_path)
    try:
        while True:
            time.sleep(1)
            log = Log.read(log_path) if log_path.exists() else None
            bad = [line for line in log.lines if line["kind"] == "event"
                   and (line["name"] == "crash" or line["name"].endswith(".c"))] if log else []
            leaving = WII and scenario.leaves and log and log.count(scenario.leaves)
            ended = process.poll() is not None
            stopped = None if leaving and ended else dolphin.stopped([process],
                                                                     [user / "Logs" / "dolphin.log", log_path])
            if bad:
                failures.append(f"{bad[0]['name']} {event_value(bad[0])}")
            if stopped:
                failures.append(stopped)
            left = leaving and (ended or time.time() - heart.since > HALT)
            if failures or left or (log and not (WII and scenario.leaves) and scenario.ends_at(log)):
                break
            scene = log.values("scene")[-1:] if log else "?"
            if heart.stuck():
                failures.append(f"no new field for {dolphin.QUIET_LIMIT} seconds, scene {scene}")
                break
            if heart.field and heart.field > scenario.fields:
                failures.append(f"not there after {scenario.fields // 60} seconds of game time, scene {scene}")
                break
    finally:
        process.kill()
        process.wait()
    log = Log.read(log_path) if log_path.exists() else Log([])
    if scenario.check and log.lines:
        failures += scenario.check(log)
    if WII and log.lines and not log.count("wii mode"):
        failures.append("the game didn't run in Wii mode")
    if scenario.card:
        saves = [path.name for path in (user / "GC" / "USA" / "Card A").glob("*.gci")]
        failures += [f"a save with another maker code: {name}" for name in saves if not name.startswith(SAVE_NAME)]
        failures += [] if saves else ["no save on the memory card"]
    low = min(log.values("free"), default=MIN_FREE)
    if low < MIN_FREE:
        failures.append(f"only {low >> 10} KB free in a match")
    dolphin.pngs(shots)
    if KEEP or scenario.pictures:
        keep = out / "pictures" / scenario.name
        shutil.rmtree(keep, ignore_errors=True)
        shutil.copytree(shots, keep)
    if not failures:
        shutil.rmtree(folder, ignore_errors=True)
    return scenario.name, failures, time.time() - start, log, heart.field


def main():
    iso, out = Path(sys.argv[1]).resolve(), Path(sys.argv[3]).resolve()
    symbols = json.loads(Path(sys.argv[2]).read_text())
    names = sys.argv[4:]
    if DOL:
        del names[names.index("--dol"):names.index("--dol") + 2]
    wanted = [name for name in names if name not in ("--pictures", "--sd", "--wii")]
    if SD:
        sd_card(iso, out / "sd.img")
    unknown = set(wanted) - {scenario.name for scenario in SCENARIOS}
    if unknown:
        sys.exit(f"no scenario {', '.join(sorted(unknown))}; there are {', '.join(s.name for s in SCENARIOS)}")
    game = code.symbols(SOURCE)
    chosen = [scenario for scenario in SCENARIOS if not wanted or scenario.name in wanted]
    with ThreadPoolExecutor(dolphin.AT_ONCE) as pool:
        results = list(pool.map(lambda scenario: run(scenario, iso, game, symbols, out), chosen))
    for name, failures, seconds, log, field in results:
        print(f"{'ok  ' if not failures else 'FAIL'} {name} ({seconds:.0f} s, {field} fields)")
        for failure in failures:
            print(f"     {failure}")
        free = log.values("free")
        if free:
            print(f"     free at the first kickoff {free[0] >> 10} KB, the lowest {min(free) >> 10} KB")
    sys.exit(1 if any(failures for _, failures, *_ in results) else 0)


if __name__ == "__main__":
    main()
