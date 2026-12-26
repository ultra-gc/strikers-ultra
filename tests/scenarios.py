"""The scenarios dolphin_test.py plays: what each sets and presses, when it's done and how it's judged."""
import json
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]

SOURCE = root / "ultra/src"
SETTINGS = re.findall(r"^\s+(S_\w+),", (SOURCE / "ultra.h").read_text(), re.M)
# Game time a scenario may take, in fields. Many depend on chance (a goal, a zap, overtime): fence_off has taken from
# 13,500 to over 30,000.
FIELDS = 60 * 900
DOL = Path(sys.argv[sys.argv.index("--dol") + 1]).resolve() if "--dol" in sys.argv else None
WII = "--wii" in sys.argv               # a boot.dol with Wii code, which Dolphin starts in Wii mode

# SceneList
POPUP, TITLE, MAIN_MENU, CAPTAINS, STADIUMS, POST_GAME, SUMMARY, HIGHLIGHTS, OPTIONS = 27, 2, 3, 8, 9, 61, 70, 77, 38
LOGOS = 39
MEMORY_CARD = 35        # the memory card's pages: its check, then the note on saving automatically
# GameInfoManager's mUserInfo.mAudioOptions.Mode, and Dolby Pro Logic II
AUDIO_MODE, DOLBY = 0x2EE4, 2
# SkillTweaks' size, and Off_CaptainS2SChance
SKILL_TWEAKS_SIZE, OFF_STRIKE_CHANCE = 0x14C, 0x24
# eGameState (game.h)
PRE_GAME, KICKOFF, POST_GOAL, END_GAME, GAMEPLAY, OVERTIME = 0, 1, 2, 3, 4, 5

# No memory card, so go on without saving. On the team select P1 goes to the left side.
ROUTE = {POPUP: [["DOWN"], ["A"]], TITLE: [["START"]], MAIN_MENU: [["A"]],
         CAPTAINS: [*[["A"]] * 4, ["LEFT"], ["A"], ["A"], ["A"]], STADIUMS: [["A"]], SUMMARY: [["A"]],
         HIGHLIGHTS: [["A"]], POST_GAME: [["A"]]}


class Log:

    def __init__(self, lines):
        self.lines = lines

    @staticmethod
    def read(path):
        # The last line may still be being written
        return Log([json.loads(line) for line in path.read_text().split("\n")[:-1] if line.startswith("{")])

    def values(self, name):
        return [line["value"] for line in self.lines if line["name"] == name]

    def count(self, name):
        return len(self.values(name))

    def matches_ended(self):
        return self.values("state").count(END_GAME)


class Scenario:
    """settings: values for ultra.h's settings. mash: the pads that play at random. route: added to ROUTE. ends_at:
    when to stop. card: a memory card folder in slot A; the save the game makes must have our maker code. level: the
    goals both sides are held at, or (home, away). leaves: in Wii mode the run ends once Dolphin stops after this event,
    as its Homebrew Channel stub does (a hung game would still draw fields)."""

    def __init__(self, name, settings=None, ends_at=None, check=None, pads=1, mash=(0,), route=None, draws=False,
                 watch=None, pictures=None, seed=1, hold=None, level=None, fields=FIELDS, dolby=False,
                 cpu_strikes=False, pulse=None, card=False, leaves=None):
        self.name, self.settings, self.check = name, settings or {}, check
        self.ends_at = ends_at or ended(2)
        self.pads, self.mash, self.route, self.draws, self.watch = pads, mash, route or {}, draws, watch or {}
        self.pictures, self.seed, self.hold, self.level, self.fields = pictures or [], seed, hold, level, fields
        self.dolby, self.cpu_strikes, self.pulse, self.card, self.leaves = dolby, cpu_strikes, pulse, card, leaves

    def plan(self, game, symbols):
        scores = {"home": game["g_pTeams"], "away": game["g_pTeams"] + 4}
        watch = {"state": [[game["g_pGame"], 0x24], "u32"],
                 **{name: [[team, 0x3C], "u32"] for name, team in scores.items()}}
        for name in self.watch:
            watch[name] = [symbols["ultra_value"] + SETTINGS.index(name), "u8"]
        pokes = [["scene", TITLE, symbols["ultra_value"] + SETTINGS.index(setting), value]
                 for setting, value in self.settings.items()]
        if self.dolby:
            pokes += [["scene", LOGOS, [game["g_pGameInfoManager"], AUDIO_MODE + 3], DOLBY]]
        if self.level:
            # Kept at that many goals, but not in overtime, where the penalties winner gets a goal
            levels = dict(zip(scores, self.level if isinstance(self.level, tuple) else (self.level, self.level)))
            pokes += [["state", KICKOFF, [scores[name], 0x3F], level] for name, level in levels.items()]
            pokes += [[name, value, [scores[name], 0x3F], level, (GAMEPLAY, POST_GOAL)]
                      for name, level in levels.items() for value in range(level + 1, level + 4)]
        if self.cpu_strikes:
            # The away CPU always goes for a Super Strike (the chance set to 1.0)
            chance = game["g_sSkillTweaks"] + SKILL_TWEAKS_SIZE + OFF_STRIKE_CHANCE
            pokes += [["state", KICKOFF, chance, 0x3F], ["state", KICKOFF, chance + 1, 0x80]]
        if self.draws:
            pokes += [[name, value, [team, 0x3F], 0, (GAMEPLAY, POST_GOAL)] for name, team in scores.items()
                      for value in (1, 2, 3)]
        return {"presses": [], "shots": [], "pads": self.pads, "route_every": 120, "route_popup": POPUP,
                "scene_managers": [game["GameSceneManager__s_pInstance"], game["OverlayManager__s_pInstance"]],
                "route": {str(scene): presses for scene, presses in {**ROUTE, **self.route}.items()},
                "watch": watch,
                "events": [symbols["test_events"], symbols["test_event_count"]],
                "mash": {"ports": list(self.mash), "seed": self.seed, "hold": self.hold, "pulse": self.pulse},
                "pokes_on": pokes, "shots_on": self.pictures}


def ended(matches):
    return lambda log: log.matches_ended() >= matches


def saw(event):
    return lambda log: log.count(event) > 0


def in_play_after(event):
    return lambda log: saw(event)(log) and log.values("state")[-1] in (GAMEPLAY, OVERTIME)


def has(*events):
    return lambda log: [f"no {event}" for event in events if not log.count(event)]


def carrier_zapped(log):
    """High voltage took a player running with the ball."""
    return any(action in (14, 15, 16) for action in log.values("high voltage"))


def and_on(done, fields=600):
    """Ends ten seconds of game time after done. Only for runs that keep logging, since the log is the clock."""
    first = []

    def ended(log):
        if done(log) and not first:
            first.append(log.lines[-1]["field"])
        return first and log.lines[-1]["field"] > first[0] + fields
    return ended


def in_rematch(check):
    """Runs check on what came after the first match."""
    def judged(log):
        ends = [i for i, line in enumerate(log.lines) if line["name"] == "state" and line["value"] == END_GAME]
        return check(Log(log.lines[ends[0] + 1:])) if ends else ["no end of a match"]
    return judged


def modes_seen(*modes):
    return lambda log: [f"no mode {mode}" for mode in modes if mode not in log.values("mode")]


def last_man_rules(log):
    """No more than three of a team's sidekicks out at once. Counted per match (reset at its mode line), since a match
    that ends on time is followed by another."""
    out, failures = [0, 0], []
    for line in log.lines:
        if line["name"] == "mode":
            out = [0, 0]
        elif line["name"] in ("last man out", "last man back"):
            team = line["value"]
            out[team] += 1 if line["name"] == "last man out" else -1
            if out[team] > 3:
                failures.append(f"{out[team]} of team {team} out")
    home, away, won = log.values("home"), log.values("away"), log.values("last man won")
    if won and max(home[-1], away[-1]) < 4:
        failures.append(f"won at {home[-1]} - {away[-1]}")
    return failures + has("last man out")(log)


def out_of_each_team(count):
    def check(log):
        out = log.values("last man out")
        return [f"{out.count(team)} of team {team} out, not {count}" for team in (0, 1) if out.count(team) != count]
    return check


def series_rules(log):
    """First to two, one win per match; a win counted twice would end the series early."""
    failures = has("series won")(log)
    for played, score in enumerate(log.values("series game"), 1):
        if score // 10 + score % 10 != played:
            failures.append(f"{score // 10} - {score % 10} after {played} matches")
        if score // 10 == 2 or score % 10 == 2:
            return failures
    return failures + ["no side got to 2"]


def block_verdict(log):
    """Done at a verdict, or three seconds after a save, which shows the strike didn't go in."""
    saved = [line["field"] for line in log.lines if line["name"] == "block saved"]
    return log.count("block wrong") or log.count("block perfect") or (saved and log.lines[-1]["field"] > saved[0] + 180)


def block_rules(corner):
    """The stick picks the corner whatever the camera does. For three seconds after a save no score may jump by two
    (a Super Strike goal); a rebound counts as a normal goal."""
    def check(log):
        failures = has("block prompt")(log)
        score = {"home": 0, "away": 0}
        saved = None
        for line in log.lines:
            if line["name"] in ("block saved", "block wrong", "block perfect") and line["value"] != corner:
                failures.append(f"{line['name']} with corner {line['value']}, the stick says {corner}")
            if line["name"] == "block saved":
                saved = line["field"]
            if line["name"] in score and line["value"] is not None:
                if saved and line["field"] < saved + 180 and line["value"] - score[line["name"]] >= 2:
                    failures.append(f"a Super Strike goal right after the save of field {saved}")
                score[line["name"]] = line["value"]
        return failures
    return check


def at_title(log):
    return TITLE in log.values("scene")


def reset_in_mode(log):
    """The reset knew the mode: in Wii mode it goes back to the Homebrew Channel."""
    return [] if log.values("reset")[:1] == [int(WII)] else [f"the reset saw Wii mode {log.values('reset')}"]


def logo_samples(log):
    """After the front read, every sample at the logos comes from memory. On the retail disc, which boot.dol starts,
    the samples aren't sorted, so nothing is read ahead."""
    if DOL:
        return ["samples from memory on the retail disc"] if log.count("samples from memory") else []
    before_title = [line for line in log.lines if line["kind"] == "event" and line["field"] < next(
        (other["field"] for other in log.lines if other["name"] == "scene" and other["value"] == TITLE), 1 << 30)]
    from_memory = [line for line in before_title if line["name"] == "samples from memory"]
    first = from_memory[0]["field"] if from_memory else 1 << 30
    late = [line for line in before_title if line["name"] == "samples from disc" and line["field"] > first]
    return (["no samples from memory"] if not from_memory else [])\
        + ([f"{len(late)} chunks from the disc after the first from memory, at {late[0]['value']:#x}"] if late else [])


def menu_rows_changed(log):
    return all(log.values(name)[-1:] and log.values(name)[-1] for name in PAGE_FIRST_ROWS)


PAGE_FIRST_ROWS = ["S_GAME_MODE", "S_BOWSER", "S_SERIES", "S_PLAYER_SPEED", "S_SIDEKICK_STRIKE", "S_DBG_MEMORY"]
SHORT = {"S_MATCH_TIME": 1}             # 0:30
ONE_MINUTE = {"S_MATCH_TIME": 2}
LONG = {"S_MATCH_TIME": 3}              # 7:00; the run stops once it has seen what it needs
# P1 keeps the goal at -x, whose goalie has +y on his left
BLOCK_LEFT = 1
FOUR_SIDES = {**{str(port): ["LEFT"] for port in (0, 1)}, **{str(port): ["RIGHT"] for port in (2, 3)}}
FOUR_A = {str(port): ["A"] for port in range(4)}
THREE_A = {str(port): ["A"] for port in range(3)}

SCENARIOS = [
    Scenario("plain", SHORT, check=has("free")),
    Scenario("quit", SHORT, route={POST_GAME: [["DOWN"], ["DOWN"], ["A"]]}, check=has("free")),
    # The CPUs pass it on most of the time, so this can take a while
    Scenario("solo_fuse", {**LONG, "S_GAME_MODE": 1}, mash=(), ends_at=saw("fuse blast"), check=modes_seen(1)),
    Scenario("team_fuse", {**LONG, "S_GAME_MODE": 2}, mash=(), ends_at=saw("fuse blast"), check=modes_seen(2)),
    Scenario("golden_ball", {**LONG, "S_GAME_MODE": 3}, mash=(), ends_at=saw("golden ball"), check=modes_seen(3)),
    Scenario("strikes_only", {**LONG, "S_GAME_MODE": 5}, ends_at=saw("no strike no goal"), check=modes_seen(5)),
    Scenario("last_man", {**LONG, "S_GAME_MODE": 4}, ends_at=saw("last man won"), check=last_man_rules,
             pictures=["last man out", "free"], fields=60 * 1350),
    # Two humans a side, so two sidekicks go, not three
    Scenario("last_man_humans", {**SHORT, "S_GAME_MODE": 4, "S_PENALTIES": 1}, pads=4, mash=(0, 1, 2, 3), level=3,
             route={CAPTAINS: [*[["A"]] * 4, FOUR_SIDES, FOUR_A, FOUR_A, FOUR_A]}, ends_at=ended(1),
             check=out_of_each_team(2)),
    # P3 alone with only the captain left, then two humans after the rotation, so a sidekick has to come back
    Scenario("last_man_rotate", {**LONG, "S_GAME_MODE": 4, "S_ROTATE": 1}, pads=3, mash=(0, 1, 2), level=3,
             route={CAPTAINS: [*[["A"]] * 4, {"0": ["RIGHT"], "1": ["RIGHT"], "2": ["LEFT"]}, *[THREE_A] * 3]},
             ends_at=in_play_after("last man back"), check=out_of_each_team(3), pictures=["state"]),
    # 1-0 at every kickoff, so each match ends on time without overtime
    Scenario("last_man_rematch", {**SHORT, "S_GAME_MODE": 4}, level=(1, 0), ends_at=ended(2),
             check=in_rematch(has("last man out"))),
    # Everyone back after the penalties and for the rematch
    Scenario("last_man_penalties", {**SHORT, "S_GAME_MODE": 4, "S_PENALTIES": 1}, level=2, ends_at=ended(1),
             check=lambda log: has("penalties won")(log) + out_of_each_team(2)(log)),
    Scenario("last_man_penalties_rematch", {**SHORT, "S_GAME_MODE": 4, "S_PENALTIES": 1}, level=2, ends_at=ended(2),
             check=in_rematch(lambda log: has("penalties won")(log) + out_of_each_team(2)(log))),
    Scenario("last_man_red_cards", {**LONG, "S_GAME_MODE": 4, "S_RED_CARDS": 2, "S_CAPTAIN_POWERS": 2},
             ends_at=saw("last man won"), check=has("sent off"), pictures=["free"]),
    # P1 holds one way and the CPUs strike at him
    Scenario("block_left", {**LONG, "S_GAME_MODE": 5, "S_STRIKE_BLOCK": 1}, mash=(0,), hold=["LEFT"], cpu_strikes=True,
             ends_at=block_verdict, check=block_rules(BLOCK_LEFT), pictures=["block prompt"]),
    Scenario("block_right", {**LONG, "S_GAME_MODE": 5, "S_STRIKE_BLOCK": 1}, mash=(0,), hold=["RIGHT"],
             cpu_strikes=True, ends_at=block_verdict, check=block_rules(1 - BLOCK_LEFT)),
    # P1 runs at the boards. fence_off runs until a flash and a hit that would have zapped.
    Scenario("fence_high_voltage", {**LONG, "S_FENCE": 2}, mash=(0,), hold=["UP"],
             ends_at=and_on(carrier_zapped),
             pictures=["high voltage"]),
    Scenario("fence_off", {**LONG, "S_FENCE": 3}, mash=(0,), hold=["UP"],
             ends_at=and_on(lambda log: saw("fence off flash")(log) and saw("fence off zap")(log)),
             check=lambda log: [f"a zap: {event}" for event in ("fence zap", "high voltage") if log.count(event)]),
    # Golden ball with rotating teams; whoever has the ball passes it right away
    Scenario("golden_ball_rotate", {**LONG, "S_GAME_MODE": 3, "S_ROTATE": 1}, pads=3, mash=(0, 1, 2), pulse=["A"],
             route={CAPTAINS: [*[["A"]] * 4, {"0": ["RIGHT"], "1": ["RIGHT"], "2": ["LEFT"]}, *[THREE_A] * 3]},
             ends_at=saw("golden ball"), check=modes_seen(3)),
    Scenario("series", {**SHORT, "S_SERIES": 1}, ends_at=saw("series restart"), check=series_rules,
             pictures=["series won"]),
    Scenario("cards", {**LONG, "S_RED_CARDS": 1}, ends_at=saw("yellow")),
    Scenario("straight_red", {**LONG, "S_RED_CARDS": 2}, ends_at=saw("sent off")),
    Scenario("powers", {**LONG, "S_CAPTAIN_POWERS": 2}, ends_at=saw("captain power"),
             check=lambda log: has("power meter")(log) + has("power half")(log), pictures=["free", "power ready"]),
    # The meter at normal speed, empty again for the rematch, gone in the penalties
    Scenario("powers_normal", {**LONG, "S_CAPTAIN_POWERS": 1}, ends_at=saw("power ready"), check=has("power half"),
             pictures=["free", "power ready"]),
    Scenario("powers_rematch", {"S_GOAL_LIMIT": 1, "S_MATCH_TIME": 4, "S_CAPTAIN_POWERS": 2}, ends_at=ended(2),
             check=in_rematch(has("power ready")), pictures=["free"]),
    Scenario("powers_penalties", {**SHORT, "S_PENALTIES": 1, "S_CAPTAIN_POWERS": 2}, draws=True,
             ends_at=saw("penalties won"), check=lambda log: has("penalty")(log) + has("power meter")(log),
             pictures=["penalty"]),
    Scenario("powers_rotate", {**SHORT, "S_ROTATE": 1, "S_CAPTAIN_POWERS": 2}, pads=4, mash=(0, 1, 2, 3),
             route={CAPTAINS: [*[["A"]] * 4, FOUR_SIDES, FOUR_A, FOUR_A, FOUR_A]}, ends_at=saw("rotated"),
             check=has("power meter"), pictures=["free", "rotated"]),
    Scenario("penalties", {**SHORT, "S_PENALTIES": 1}, draws=True, ends_at=saw("penalties won"),
             check=has("penalty", "block prompt"), pictures=["block prompt"]),
    Scenario("random_note", {**SHORT, "S_GAME_MODE": 6}, ends_at=saw("mode note")),
    # One step left on the stadium select (once it takes presses) is the Lost Palace: its picture is painted at run
    # time and its textures convert as they load
    Scenario("lost_palace", SHORT, route={STADIUMS: [[], ["LEFT"], ["A"]]}, ends_at=in_play_after("lost palace"),
             check=has("lost palace picked"), pictures=["lost palace picked", "free"]),
    Scenario("goal_limit", {"S_GOAL_LIMIT": 1, "S_MATCH_TIME": 4}, ends_at=ended(1), check=has("goal limit")),
    # Rotating teams rank players instead of playing a series
    Scenario("rotate", {**SHORT, "S_ROTATE": 1, "S_SERIES": 2, "S_PENALTIES": 1}, pads=4, mash=(0, 1, 2, 3),
             route={CAPTAINS: [*[["A"]] * 4, FOUR_SIDES, FOUR_A, FOUR_A, FOUR_A]},
             ends_at=lambda log: saw("rotated")(log) and saw("standings")(log),
             check=lambda log: ["a series with rotating teams"] if log.count("series game") else []),
    Scenario("rematch_after_limit", {"S_GOAL_LIMIT": 1, "S_MATCH_TIME": 4}, ends_at=ended(2)),
    Scenario("everything", {**ONE_MINUTE, "S_CAPTAIN_POWERS": 2, "S_RED_CARDS": 2, "S_PENALTIES": 1,
                            "S_SIDEKICK_STRIKE": 1,
                            "S_BOWSER": 2, "S_POWERUP_RATE": 2, "S_BETA_POWERUPS": 1, "S_FENCE": 2, "S_SUPER_TACKLE": 1,
                            "S_UNDERDOG": 1, "S_PLAYER_SPEED": 1, "S_SHOT_POWER": 1, "S_GAME_MODE": 6,
                            "S_STRIKE_BLOCK": 1, "S_SERIES": 2}),
    # YES to making a save on the empty memory card, then past the note on saving
    Scenario("save", ends_at=lambda log: MAIN_MENU in log.values("scene"), card=True,
             route={POPUP: [["A"]], MEMORY_CARD: [["A"]]}),
    # A debug build compares every chunk from the front read with the disc. With Dolby on the groups load earlier.
    Scenario("logos", ends_at=at_title, check=logo_samples),
    Scenario("reset", hold=["START", "X", "B"], ends_at=saw("reset"), check=reset_in_mode, leaves="reset"),
    Scenario("logos_dolby", dolby=True, ends_at=at_title, check=logo_samples),
    Scenario("menu", ends_at=menu_rows_changed, watch=PAGE_FIRST_ROWS, pictures=PAGE_FIRST_ROWS,
             route={MAIN_MENU: [["Z"]],
                    OPTIONS: [step for _ in PAGE_FIRST_ROWS for step in (["RIGHT"], ["R"])]}),
]
