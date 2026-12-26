"""Runs the disc in the scripting Dolphin with a plan of presses (see dolphin_script.py) and keeps screenshots.

With "dump_audio" in the plan Dolphin writes what the DSP plays to <out>/user/Dump/Audio."""

import argparse
import json
import shutil
import time
from pathlib import Path

from scenarios import SETTINGS
from geckokit import dolphin

root = Path(__file__).resolve().parents[1]

MARGIN = 600               # fields past the last screenshot


def resolved_pokes(pokes, symbols):
    """Pokes can name a setting of ultra.h ("S_BALL_BOUNCE")."""
    base = json.loads(symbols.read_text())["ultra_value"]
    return [[at, base + SETTINGS.index(what) if isinstance(what, str) else what, value] for at, what, value in pokes]


def prepare(out, plan, card, symbols):
    shutil.rmtree(out, ignore_errors=True)
    user = out / "user"
    dolphin.user_folder(user, plan.get("pads", 1), plan.get("dump_audio"), bool(card),
                        game_ini=root / "dolphin/G4QEJ8.ini")
    (out / "shots").mkdir()
    if card:
        (user / "GC").mkdir()
        if card.exists():
            shutil.copytree(card, user / "GC", dirs_exist_ok=True)
    if plan.get("pokes"):
        plan["pokes"] = resolved_pokes(plan["pokes"], symbols)
    (out / "plan.json").write_text(json.dumps(plan))


def run(out, iso, last):
    """Runs until the last screenshot, a crash or a stop, and returns the crash and the seconds it ran."""
    shots, log, script_log = out / "shots", out / "user" / "Logs" / "dolphin.log", out / "script.log"
    process = dolphin.start(out / "user", iso, Path(__file__).with_name("dolphin_script.py"), out / "plan.json",
                            script_log, shots)
    start = time.time()
    crash, heart = None, dolphin.Heartbeat(script_log)
    try:
        while True:
            time.sleep(2)
            if (shots / f"{last:05d}.ppm").exists():
                time.sleep(1)       # let it finish writing
                break
            crash = dolphin.stopped([process], [log, script_log])
            if crash:
                break
            if heart.stuck():
                crash = f"no new field for {dolphin.QUIET_LIMIT} seconds"
                break
            if heart.field and heart.field > last + MARGIN:
                crash = f"no screenshot at field {last}"
                break
    finally:
        process.kill()
        process.wait()
    return crash, time.time() - start


def main():
    arguments = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], allow_abbrev=False)
    arguments.add_argument("out", type=Path, help="the run's folder, made again")
    arguments.add_argument("plan", type=Path, help="what dolphin_script.py presses and when it keeps a screenshot")
    arguments.add_argument("iso", type=Path, nargs="?",
                           default=root / "build" / "Super Mario Strikers Ultra [G4QEJ8].iso")
    arguments.add_argument("--card", type=Path, help="a memory card folder that keeps what the game saved")
    arguments.add_argument("--symbols", type=Path, default=root / "build" / "ultra" / "symbols.json",
                           help="those of the build that made the iso, for pokes by setting name")
    args = arguments.parse_args()
    out = args.out.resolve()
    card = args.card.resolve() if args.card else None
    plan = json.loads(args.plan.read_text())
    prepare(out, plan, card, args.symbols)
    crash, seconds = run(out, args.iso, max(plan["shots"]))
    if card:
        shutil.rmtree(card, ignore_errors=True)
        shutil.copytree(out / "user" / "GC", card)
    dolphin.pngs(out / "shots")
    print("crash: " + crash if crash else "no crash",
          f"after {seconds:.0f} seconds; screenshots in {out / 'shots'}")


if __name__ == "__main__":
    main()
