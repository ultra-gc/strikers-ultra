"""Plays every stadium in every game mode with random settings, captains and players, to find crashes and hangs.
Usage: strikers.sh stress [run ...] or stress.py <iso> <symbols.json> <out> [run ...]
Runs are named s<stadium>-<mode>-p<players>; a failed run keeps its folder in <out>.
"""
import json
import random
import re
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import dolphin_test as t
from geckokit import code, dolphin
from scenarios import CAPTAINS, FOUR_A, FOUR_SIDES, SOURCE, STADIUMS, THREE_A, Scenario, ended

MODES = ["normal", "solo_fuse", "team_fuse", "golden", "last_man", "strikes_only", "random"]
# Set by the run instead of drawn at random, since S_RANDOM would undo the picks
OWN = {"S_GAME_MODE", "S_MATCH_TIME", "S_RANDOM", "S_DESCRIPTIONS"}
SETTING_TABLE = (SOURCE / "settings.c").read_text()
VALUES = {name: values.count("TEXT(")
          for name, values in re.findall(r"^VALUES\((\w+), (.*?)\);", SETTING_TABLE, re.M | re.S)}
COUNTS = {setting: VALUES[values]
          for setting, values in re.findall(r"\[(S_\w+)\] = SETTING\w*\(\"[^\"]*\", (\w+)", SETTING_TABLE)
          if setting not in OWN and not setting.startswith("S_DBG_")}
# The captain select presses and the mashing pads per player count
PADS = {1: (None, (0,)),
        2: ([*[["A"]] * 4, {"0": ["LEFT"], "1": ["RIGHT"]}, *[{"0": ["A"], "1": ["A"]}] * 3], (0, 1)),
        3: ([*[["A"]] * 4, {"0": ["RIGHT"], "1": ["RIGHT"], "2": ["LEFT"]}, *[THREE_A] * 3], (0, 1, 2)),
        4: ([*[["A"]] * 4, FOUR_SIDES, FOUR_A, FOUR_A, FOUR_A], (0, 1, 2, 3))}
TEAMS = 8                       # the captains, without the Super Team
INFOS = 0x10                    # GameInfoManager::mGameInfo


class Matchup(Scenario):
    """Pokes the captains and sidekicks after the pick and logs the match-up."""

    def __init__(self, name, settings, pokes, **options):
        super().__init__(name, settings, **options)
        self.pokes = pokes

    def plan(self, game, symbols):
        made = super().plan(game, symbols)
        infos = [game["g_pGameInfoManager"], INFOS]
        made["pokes_on"] += [["scene", STADIUMS, [*infos, offset + 3], value] for offset, value in self.pokes]
        made["watch"].update(stadium=[[*infos, 0x10], "u32"], home=[[*infos, 0x0], "u32"],
                             away=[[*infos, 0x4], "u32"], lost=[symbols["stadium_lost"], "u8"])
        return made


def scenarios():
    for k in range(8 * len(MODES)):
        stadium, mode = k // len(MODES), k % len(MODES)
        rng = random.Random(k)
        settings = {name: rng.randrange(1, count) for name, count in COUNTS.items() if rng.random() < 0.35}
        settings.update(S_GAME_MODE=mode, S_MATCH_TIME=rng.choice([1, 2]))
        pads = [1, 4, 2, 3][k % 4]
        home = k % TEAMS
        away = home if settings.get("S_ALL_CAPTAINS") else (home + 1 + k // TEAMS) % TEAMS
        captains, mash = PADS[pads]
        # The carousel takes presses only after a while; the eighth stadium is the lost one
        route = {STADIUMS: [[], [], [], *[["RIGHT"]] * stadium, ["A"]]}
        if captains:
            route[CAPTAINS] = captains
        # The low byte of BasicGameInfo's teams and sidekicks
        pokes = [(0x0, home), (0x4, away), (0x8, rng.randrange(4)), (0xC, rng.randrange(4))]
        yield Matchup(f"s{stadium}-{MODES[mode]}-p{pads}", settings, pokes, pads=pads, mash=mash, route=route,
                      ends_at=ended(1), seed=k + 1, fields=60 * 720)


def main():
    iso, out = Path(sys.argv[1]).resolve(), Path(sys.argv[3]).resolve()
    symbols = json.loads(Path(sys.argv[2]).read_text())
    game = code.symbols(SOURCE)
    chosen = [s for s in scenarios() if len(sys.argv) < 5 or s.name in sys.argv[4:]]
    started, failed = time.time(), []

    def one(scenario):
        name, failures, seconds, log, _ = t.run(scenario, iso, game, symbols, out)
        seen = " ".join(f"{key} {log.values(key)[-1]}" for key in ("stadium", "lost", "home", "away")
                        if log.values(key))
        chosen = " ".join(f"{key[2:].lower()}={value}" for key, value in scenario.settings.items())
        print(f"{'ok  ' if not failures else 'FAIL'} {name} ({seconds:.0f} s, {seen}) [{chosen}]"
              + "".join(f"\n     {failure}" for failure in failures), flush=True)
        if failures:
            failed.append(name)

    with ThreadPoolExecutor(dolphin.AT_ONCE) as pool:
        list(pool.map(one, chosen))
    print(f"{len(failed)} of {len(chosen)} failed in {time.time() - started:.0f} seconds"
          f"{': ' if failed else ''}{' '.join(failed)}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
