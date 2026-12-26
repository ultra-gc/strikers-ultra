"""Runs inside the scripting Dolphin (Felk/dolphin) for dolphin_test.py and dolphin_shot.py. The plan (TEST_PLAN):

  "presses" [[frame, [buttons], pad]]   held for six frames; D-UP and the like are the D-pad
  "shots" [frames], "pokes" [[frame, address, byte]], "peek" {name: [address, "u8" | "u16" | "u32"]} (every
  "peek_every" frames); an address can be a path [pointer, offset, ...]
  "route" {scene: [[buttons] or {port: [buttons]}, ...]}   pressed in turn on that scene, resumed after "route_popup"
  "watch" {name: [address, kind]}   logged when it changes
  "events" [table, count]   what a debug build reports (ULTRA_EVENT)
  "mash" {"ports", "seed", "hold", "pulse"}   plays at random while a match is on
  "shots_on" [names], "pokes_on" [[name, value, address, byte, states]]   on a watched value or event

Everything is logged to TEST_LOG, one JSON line per entry.
"""
import json
import os
import random
import sys
from dolphin import controller, event, memory

sys.path.insert(0, os.environ["GECKOKIT_IN_DOLPHIN"])  # Felk's Python ignores PYTHONPATH
from in_dolphin import heartbeat, logged, pad, save_shot  # noqa: E402

HOLD = 6                # frames a press is held
SHOT_AFTER = 45         # frames from an event of "shots_on" to its picture
SCENE_SHOT_AFTER = 30   # and from a new scene
ROUTE_WAIT = 60         # frames on a new scene before its route starts

plan = json.load(open(os.environ["TEST_PLAN"]))
shots = os.environ["TEST_SHOTS"]
log = open(os.environ["TEST_LOG"], "w", buffering=1)
mash_rng = random.Random(plan["mash"]["seed"]) if plan.get("mash") else None

field, wanted = 0, None
watched = {}
events_seen = 0
route_scene, route_next = None, 0
route_steps = {}
mashing = []


def resolve(address):
    """None where a pointer on the way isn't one."""
    if not isinstance(address, list):
        return address
    at = address[0]
    for offset in address[1:]:
        pointer = memory.read_u32(at)
        if not 0x80000000 <= pointer < 0x81800000:
            return None
        at = pointer + offset
    return at


def value_at(address, kind):
    at = resolve(address)
    return getattr(memory, "read_" + kind)(at) if at is not None else None


def poke(address, byte):
    at = resolve(address)
    if at is not None:
        memory.write_u8(at, byte)


def note(kind, name, value):
    log.write(json.dumps({"field": field, "kind": kind, "name": name, "value": value}) + "\n")


def read_string(at):
    text = bytearray()
    while len(text) < 80 and (byte := memory.read_u8(at + len(text))):
        text.append(byte)
    return text.decode(errors="replace")


def scene():
    for address in plan["scene_managers"]:
        manager = memory.read_u32(address)
        if 0x80000000 <= manager < 0x81800000:
            depth = memory.read_u32(manager + 4)
            if 0 < depth <= 32:
                return memory.read_u32(manager + 8 + 4 * (depth - 1))
    return None


def changed(name, value):
    watched[name] = value
    note("watch", name, value)
    if name in plan.get("shots_on", []):
        plan["shots"].append(field + SHOT_AFTER)
    for who, wanted_value, poke_at, byte, *state in plan.get("pokes_on", []):
        in_state = not state or watched.get("state") in state[0]
        if who == name and wanted_value == value and in_state:
            poke(poke_at, byte)


def watch():
    for name, (address, kind) in plan.get("watch", {}).items():
        value = value_at(address, kind)
        if value != watched.get(name):
            changed(name, value)


def report():
    """New ULTRA_EVENTs from the ring of 64."""
    global events_seen
    table, count = plan["events"]
    now = memory.read_u32(count)
    events_seen = max(events_seen, now - 64)
    while events_seen < now:
        entry = table + 8 * (events_seen % 64)
        name = read_string(memory.read_u32(entry))
        note("event", name, memory.read_s32(entry + 4))
        if name in plan.get("shots_on", []):
            plan["shots"].append(field + SHOT_AFTER)
        events_seen += 1


def route_press():
    global route_scene, route_next
    current = scene()
    if current != route_scene:
        changed("scene", current)
        plan["shots"].append(field + SCENE_SHOT_AFTER)     # shows where a route went wrong
        if route_scene != plan.get("route_popup"):
            route_steps[current] = 0
        route_scene, route_next = current, field + ROUTE_WAIT
    presses = plan["route"].get(str(current))
    if not presses or field < route_next:
        return {}
    if field >= route_next + HOLD:
        route_steps[current] = route_steps.get(current, 0) + 1
        route_next = field + plan.get("route_every", 45)
        return {}
    step = presses[route_steps.get(current, 0) % len(presses)]
    return step if isinstance(step, dict) else {"0": step}


# A random direction and now and then a button, for goals, tackles and fouls
def mash_press():
    global mashing
    if watched.get("state") not in (4, 5):
        return []
    if plan["mash"].get("hold"):
        return plan["mash"]["hold"]
    if plan["mash"].get("pulse"):
        return plan["mash"]["pulse"] if field % 30 < 4 else []
    if field % 20 == 0:
        mashing = [mash_rng.choice(("LEFT", "RIGHT", "UP", "DOWN"))]
        mashing += mash_rng.choice(([], [], ["A"], ["B"], ["X"], ["Y"]))
    return mashing


def advance():
    global field, wanted
    field += 1
    heartbeat(log, field)
    if plan.get("watch"):
        watch()
    if plan.get("events"):
        report()
    routed = route_press() if plan.get("route") else {}
    if field in plan["shots"]:
        wanted = field
    for port in range(plan.get("pads", 1)):
        pressed = []
        for press in plan["presses"]:
            at, buttons = press[0], press[1]
            if (press[2] if len(press) > 2 else 0) == port and at <= field < at + HOLD:
                pressed += buttons
        pressed += routed.get(str(port), [])
        if mash_rng and port in plan["mash"]["ports"]:
            pressed += mash_press()
        controller.set_gc_buttons(port, pad(pressed))
    for at, address, value in plan.get("pokes", []):
        if at == field:
            poke(address, value)
    if field % plan.get("peek_every", 120) == 0:
        for name, (address, kind) in plan.get("peek", {}).items():
            log.write(f"{field} {name} {value_at(address, kind)!r}\n")


def drawn(width, height, data):
    global wanted
    if wanted:
        save_shot(os.path.join(shots, f"{wanted:05d}.ppm"), width, height, data)
        wanted = None


event.on_frameadvance(logged(advance, log, lambda: field))
event.on_framedrawn(drawn)
