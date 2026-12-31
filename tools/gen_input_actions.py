#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Generate the action table from the action registry.

Reads src/data/input-actions/registry/actions.yaml, checks that every action,
context, condition, area and family agrees with the catalogue's rules, and
writes:

  src/data/input-actions/src/actions.inc
      the registry as constant C++ tables, which oa-data-input-actions reads.
  src/data/input-actions/include/oa/data/input_actions/interface_words.hpp
      the English words the registry gives the screens (each action's name and
      description, the select.tag family's, the areas' and the contexts'
      titles), which oa-tool joins into the interface catalogue's list.

Defaults stay text. The C++ grammar that parses a chord is a later ticket's.

  gen_input_actions.py              write the table
  gen_input_actions.py --check      write nothing; exit 1 when the table differs
                                    or the registry breaks a rule
  gen_input_actions.py --self-test  plant one break of each rule
  gen_input_actions.py --list       print one action id a line
"""

import argparse
import copy
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import oamod_yaml  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
REGISTRY = ROOT / "src/data/input-actions/registry/actions.yaml"
TABLE = ROOT / "src/data/input-actions/src/actions.inc"
WORDS = ROOT / "src/data/input-actions/include/oa/data/input_actions/interface_words.hpp"
HACK_REGISTRY = ROOT / "src/data/mod-profile/registry/hack-registry.yaml"
PAD_HEADER = ROOT / "src/ui/pad-controls/include/oa/ui/pad_controls.hpp"
TOUCH_HEADER = ROOT / "src/ui/touch-hud/include/oa/ui/touch_hud.hpp"

ENTRY_ID = re.compile(r"^[a-z0-9]+(?:-[a-z0-9]+)*(?:\.[a-z0-9]+(?:-[a-z0-9]+)*)+$")
PREFIXES = ("order", "panel", "pointer", "select", "group", "camera", "build", "game", "chat",
            "debug", "megamap", "whiteboard", "watch", "ui", "photo")
ID_LIMIT = 96
KINDS = ("press", "repeat", "hold", "modifier", "pointer", "wheel")
BYS = ("letter", "place")
PLAIN_SOURCES = {"3.1c", "OA", "data", "kingdoms"}
TARGETS = ("battlefield", "minimap", "build-button", "queued-site", "marker", "resource-row",
           "megamap")
MODIFIERS = ("Primary", "Ctrl", "Alt", "Shift", "Meta")
GESTURES = {"double", "hold", "release"}
NAMED_KEYS = (
    ["F" + str(number) for number in range(1, 25)]
    + ["Escape", "Enter", "Space", "Tab", "Backspace", "Delete", "Insert", "Home", "End",
       "PageUp", "PageDown", "Up", "Down", "Left", "Right"]
    + ["Numpad" + str(number) for number in range(10)]
    + ["NumpadAdd", "NumpadSubtract", "NumpadMultiply", "NumpadDivide", "NumpadDecimal",
       "NumpadEnter", "PrintScreen", "Pause", "ContextMenu"])
MOUSE_BUTTONS = ("MouseLeft", "MouseRight", "MouseMiddle", "MouseBack", "MouseForward",
                 "Mouse6", "Mouse7", "Mouse8")
WHEEL_TURNS = ("WheelUp", "WheelDown", "WheelLeft", "WheelRight")
ACTION_FIELDS = {
    "area", "order", "context", "when", "kind", "by", "source", "default", "words", "aliases",
    "replaces", "fixed", "latchable", "confirmable", "repeatable", "hacks", "left-click-default",
    "target", "gadget", "pad", "touch",
}
REQUIRED_FIELDS = ("area", "order", "context", "kind", "source", "words")
CONDITION_NAMES = ["single-player", "multiplayer", "seat", "selection", "developer", "debug-keys",
                   "wheel-zoom", "no-wheel-zoom", "pointer-keys", "replaying", "brain-lab"]
EXCLUSIVE_PAIRS = [["single-player", "multiplayer"], ["wheel-zoom", "no-wheel-zoom"],
                   ["replaying", "brain-lab"], ["multiplayer", "brain-lab"]]
AREAS = [
    ("orders", "Orders"), ("mouse", "Pointer"), ("selection", "Selection"), ("groups", "Groups"),
    ("camera", "Camera"), ("building", "Building"), ("game", "Game"), ("chat", "Chat"),
    ("watching", "Watching"), ("window", "Window"), ("menus", "Menus"), ("developer", "Developer"),
    ("megamap", "Megamap"), ("whiteboard", "Whiteboard"), ("photo", "Photo mode"),
]
CONTEXTS = [
    ("global", None, False, "Everywhere"),
    ("oa-screens", "global", False, "Open Annihilation"),
    ("menus", "global", False, "Menus"),
    ("match", "global", False, "Match"),
    ("play", "match", False, "Playing"),
    ("watch", "match", False, "Watching"),
    ("chat", "match", True, "Chat line"),
    ("panel", "match", True, "Panels"),
    ("unit-info", "match", True, "Unit info"),
    ("megamap", "match", True, "Megamap"),
    ("whiteboard", "match", True, "Whiteboard"),
    ("placing", "play", True, "Placing"),
    ("box", "match", True, "Selection box"),
    ("photo", "match", True, "Photo mode"),
]
FAMILIES = ("gui", "select.category", "select.tag")
FAMILY_FIELDS = {
    "area", "context", "kind", "by", "source", "default-template", "order-panel", "words",
}
NAME_LIMIT = 64
DESCRIPTION_LIMIT = 200
DEFAULT_LIMIT = 4
GENERATED = ("// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT\n"
             "// SPDX-License-Identifier: GPL-3.0-only\n\n"
             "// Generated by tools/gen_input_actions.py from "
             "src/data/input-actions/registry/actions.yaml;\n"
             "// do not edit. Run the tool after changing the registry.\n\n")


class RegistryError(Exception):
    def __init__(self, problems):
        self.problems = problems
        super().__init__("\n".join(problems))


def is_int(value):
    return isinstance(value, int) and not isinstance(value, bool)


def catalogue_safe(text):
    if not isinstance(text, str) or text != text.strip():
        return False
    return "\n" not in text and "\r" not in text and "]" not in text and "//" not in text \
        and "/*" not in text


def add(problems, owner, field, message):
    problems.append(f"{owner}: {field}: {message}")


def as_strings(value):
    return isinstance(value, list) and all(isinstance(item, str) for item in value)


# --------------------------------------------------------------------------------------- chords
def chord_parts(text):
    """(modifiers, trigger class, trigger, gesture, error).

    trigger class is character, position, named, mouse, wheel, pad or modifier.
    """
    if not isinstance(text, str) or text == "":
        return None, None, None, None, "the chord is empty"
    gesture = None
    body = text
    if ":" in text:
        body, gesture = text.rsplit(":", 1)
        if gesture not in GESTURES:
            return None, None, None, None, "a gesture the grammar does not name"
    # A last part of "+" is the plus key, as the C++ grammar reads it: "+"
    # alone, or modifiers and "++".
    if body == "+":
        parts = ["+"]
    elif body.endswith("++"):
        parts = body[:-2].split("+") + ["+"]
    else:
        parts = body.split("+")
    if any(part == "" for part in parts):
        return None, None, None, None, "the chord has an empty part"
    if len(parts) == 1 and parts[0] in MODIFIERS:
        if gesture is not None:
            return None, None, None, None, "a gesture on a modifier alone"
        return (), "modifier", parts[0], None, None
    trigger = parts[-1]
    modifiers = parts[:-1]
    if trigger in MODIFIERS or any(part not in MODIFIERS for part in modifiers):
        return None, None, None, None, "a chord needs a trigger"
    if len(modifiers) != len(set(modifiers)):
        return None, None, None, None, "modifier twice"
    order = [MODIFIERS.index(part) for part in modifiers]
    if order != sorted(order):
        return None, None, None, None, "modifiers are out of order"
    kind = trigger_class(trigger)
    if kind is None:
        return None, None, None, None, "not a trigger"
    if gesture is not None and kind in ("wheel", "modifier"):
        return None, None, None, None, "a gesture on a wheel or a modifier alone"
    return tuple(modifiers), kind, trigger, gesture, None


def trigger_class(trigger):
    if trigger in MOUSE_BUTTONS:
        return "mouse"
    if trigger in WHEEL_TURNS:
        return "wheel"
    if trigger in NAMED_KEYS:
        return "named"
    if trigger.startswith("Pad.") and re.fullmatch(r"[A-Z][A-Za-z0-9]*", trigger[4:]):
        return "pad"
    if trigger.startswith("@") and re.fullmatch(r"[A-Z][A-Za-z0-9]*", trigger[1:]):
        return "position"
    if len(trigger) == 1 and 0x21 <= ord(trigger) <= 0x7E:
        if trigger.isalpha() and not trigger.isupper():
            return None
        return "character"
    return None


def check_chord(text, kind, by, problems, owner, field):
    modifiers, trigger, _token, _gesture, error = chord_parts(text)
    if error is not None:
        add(problems, owner, field, error)
        return
    if trigger == "modifier" and kind != "modifier":
        add(problems, owner, field, "a modifier alone on a kind other than modifier")
    if trigger == "mouse" and kind != "pointer":
        add(problems, owner, field, "a mouse button on a kind other than pointer")
    if trigger == "wheel" and kind in ("press", "hold", "modifier"):
        add(problems, owner, field, "a wheel turn on a press, hold or modifier")
    if trigger in ("character", "position") and by not in BYS:
        add(problems, owner, field, "by is missing")
    if by == "letter" and trigger == "position":
        add(problems, owner, field, "by letter default written as a position")
    if by == "place" and trigger == "character":
        add(problems, owner, field, "by place default written as a character")


def check_defaults(chords, kind, by, problems, owner, field):
    if not as_strings(chords):
        add(problems, owner, field, "defaults are not a list of chords")
        return
    if len(chords) > DEFAULT_LIMIT:
        add(problems, owner, field, "more than four defaults")
    if len(chords) != len(set(chords)):
        add(problems, owner, field, "one default twice")
    if not chords:
        add(problems, owner, field, "defaults are empty")
    for chord in chords:
        check_chord(chord, kind, by, problems, owner, field)


# --------------------------------------------------------------------------------------- enums
def enum_block(text, name):
    match = re.search(r"enum class " + name + r"\b[^{]*\{", text)
    if match is None:
        raise RegistryError([f"registry: field: enum class {name} was not found"])
    end = text.find("};", match.end())
    if end < 0:
        raise RegistryError([f"registry: field: enum class {name} does not close"])
    body = re.sub(r"//.*", "", text[match.end():end])
    return set(re.findall(r"\b([A-Za-z_][A-Za-z0-9_]*)\b", body))


def load_references():
    hacks = oamod_yaml.load_file(HACK_REGISTRY)
    entries = hacks.get("entries", {}) if isinstance(hacks, dict) else {}
    hack_ids = {entry_id for entry_id, entry in entries.items()
                if isinstance(entry, dict) and entry.get("kind") == "hack"}
    pad = enum_block(PAD_HEADER.read_text(encoding="utf-8"), "Action")
    touch = TOUCH_HEADER.read_text(encoding="utf-8")
    return hack_ids, pad, {
        "latch": enum_block(touch, "Latch"),
        "radial": enum_block(touch, "RadialItem"),
        "select": enum_block(touch, "SelectItem"),
    }


# ----------------------------------------------------------------------------------- structure
def check_top(reg, problems):
    if not isinstance(reg, dict):
        add(problems, "registry", "top-level", "the registry is not a mapping")
        return False
    for key in reg:
        if key not in ("input-actions", "contexts", "conditions", "areas", "families", "actions"):
            add(problems, "registry", "top-level", f"{key} is not a top-level key")
    version = reg.get("input-actions", None)
    if isinstance(version, bool) or version != 1:
        add(problems, "registry", "top-level", "input-actions is not 1")
    return True


def check_contexts(reg, problems):
    raw = reg.get("contexts") if isinstance(reg, dict) else None
    if not isinstance(raw, dict):
        add(problems, "registry", "field", "contexts is missing")
        return {}
    found = []
    for name, body in raw.items():
        if not isinstance(body, dict):
            add(problems, name, "field", "the context is not a mapping")
            continue
        for key in body:
            if key not in ("parent", "overlay", "title"):
                add(problems, name, "field", f"{key} is not a field")
        parent = body.get("parent", "")
        if parent is not None and not isinstance(parent, str):
            add(problems, name, "field", "parent is not a context")
            parent = None
        overlay = body.get("overlay", None)
        if not isinstance(overlay, bool):
            add(problems, name, "field", "overlay is not a boolean")
            overlay = False
        title = body.get("title", "")
        if not catalogue_safe(title) or title == "":
            add(problems, name, "field", "the title cannot be a catalogue section")
        found.append((name, parent, overlay, title))
    if found != CONTEXTS:
        for (name, parent, _overlay, _title), expected in zip(found, CONTEXTS):
            if name == expected[0] and parent != expected[1]:
                add(problems, "registry", "tree",
                    f"{name} parent {parent} is not {expected[1]}")
                break
        else:
            add(problems, "registry", "tree", "the context tree is not the catalogue's")
    parents = {}
    names = {name for name, _parent, _overlay, _title in found}
    for name, parent, _overlay, _title in found:
        if parent is not None and parent not in names:
            add(problems, "registry", "tree", f"{name} parent {parent} is not a context")
            parents[name] = None
        else:
            parents[name] = parent
    for name in names:
        seen = set()
        current = name
        while current is not None:
            if current in seen:
                add(problems, "registry", "tree", f"{name} cycles")
                break
            seen.add(current)
            current = parents.get(current)
        else:
            if "global" not in seen:
                add(problems, "registry", "tree", f"{name} does not reach global")
    return {name: index for index, (name, _parent, _overlay, _title) in enumerate(found)}


def check_conditions(reg, problems):
    raw = reg.get("conditions") if isinstance(reg, dict) else None
    if not isinstance(raw, dict):
        add(problems, "registry", "field", "conditions is missing")
        return {}
    for key in raw:
        if key not in ("names", "exclusive"):
            add(problems, "registry", "field", f"conditions.{key} is not a field")
    names = raw.get("names")
    if names != CONDITION_NAMES:
        add(problems, "registry", "field", "conditions are not the catalogue's, in order")
        names = names if as_strings(names) else []
    if raw.get("exclusive") != EXCLUSIVE_PAIRS:
        add(problems, "registry", "exclusive", "the exclusive pairs are not the catalogue's")
    return {name: index for index, name in enumerate(names)}


def check_areas(reg, problems):
    raw = reg.get("areas") if isinstance(reg, dict) else None
    if not isinstance(raw, dict):
        add(problems, "registry", "field", "areas is missing")
        return {}
    expected = {name: (index, title) for index, (name, title) in enumerate(AREAS, start=1)}
    if list(raw) != [name for name, _title in AREAS]:
        add(problems, "registry", "field", "the areas are not the catalogue's, in order")
    for name, body in raw.items():
        if not isinstance(body, dict):
            add(problems, name, "field", "the area is not a mapping")
            continue
        for key in body:
            if key not in ("order", "title"):
                add(problems, name, "field", f"{key} is not a field")
        order = body.get("order")
        title = body.get("title", "")
        want = expected.get(name)
        if want is None or order != want[0] or title != want[1]:
            add(problems, name, "order", "the area's order or title differs from the catalogue")
        if not catalogue_safe(title) or title == "":
            add(problems, name, "field", "the title cannot be a catalogue section")
    return {name: index for index, name in enumerate(raw)}


def check_name_list(value, known, problems, owner, field):
    if not as_strings(value) or not value:
        add(problems, owner, field, f"{field} is not a list of names")
        return []
    if len(value) != len(set(value)):
        add(problems, owner, field, f"{field} names one twice")
    for name in value:
        if name not in known:
            add(problems, owner, field, f"{name} is not a {field}")
    return value


def exclusive_together(names):
    held = set(names)
    for pair in EXCLUSIVE_PAIRS:
        if pair[0] in held and pair[1] in held:
            return pair
    return None


def check_when(value, problems, owner, field):
    if not as_strings(value):
        add(problems, owner, field, "when is not a list of conditions")
        return
    if len(value) != len(set(value)):
        add(problems, owner, field, "when names one condition twice")
    for name in value:
        if name not in CONDITION_NAMES:
            add(problems, owner, field, f"{name} is not a condition")
    pair = exclusive_together(value)
    if pair is not None:
        add(problems, owner, field, f"exclusive conditions {pair[0]} and {pair[1]}")


def check_source(value, hack_ids, problems, owner):
    if not as_strings(value) or not value:
        add(problems, owner, "source", "source is not a list")
        return []
    for item in value:
        if item not in PLAIN_SOURCES and item not in hack_ids:
            add(problems, owner, "source", f"{item} is not a source")
    return value


def check_families(reg, areas, contexts, hack_ids, problems):
    raw = reg.get("families") if isinstance(reg, dict) else None
    if not isinstance(raw, dict):
        add(problems, "registry", "field", "families is missing")
        return
    if list(raw) != list(FAMILIES):
        add(problems, "registry", "field",
            "families are not gui, select.category and select.tag")
    for family_id, body in raw.items():
        if family_id not in FAMILIES:
            add(problems, family_id, "id", "is not a load-time family")
        if not isinstance(body, dict):
            add(problems, family_id, "field", "the family is not a mapping")
            continue
        for key in body:
            if key not in FAMILY_FIELDS:
                add(problems, family_id, "field", f"{key} is not a field")
        for key in ("area", "context", "kind", "by", "source"):
            if key not in body:
                add(problems, family_id, "field", f"{key} is missing")
        if body.get("area") not in areas:
            add(problems, family_id, "area", "the area is not declared")
        if "context" in body:
            check_name_list(body["context"], contexts, problems, family_id, "context")
        if body.get("kind") not in KINDS:
            add(problems, family_id, "kind", "the kind is not one of the six")
        if body.get("by") not in BYS:
            add(problems, family_id, "by", "by is not letter or place")
        if "source" in body:
            check_source(body["source"], hack_ids, problems, family_id)
        template = body.get("default-template", None)
        if template is not None and (not isinstance(template, str) or template == ""
                                      or not catalogue_safe(template)):
            add(problems, family_id, "field", "default-template cannot be kept as text")
        panel = body.get("order-panel", None)
        if panel is not None:
            if not isinstance(panel, dict):
                add(problems, family_id, "field", "order-panel is not a mapping")
            else:
                for key in panel:
                    if key not in ("area", "context"):
                        add(problems, family_id, "field", f"order-panel.{key} is not a field")
                if panel.get("area") not in areas:
                    add(problems, family_id, "area", "the order-panel area is not declared")
                if "context" in panel:
                    check_name_list(panel["context"], contexts, problems, family_id, "context")
        if "words" in body:
            check_words(body, problems, family_id)


def check_id(action_id, problems, seen):
    if not isinstance(action_id, str) or not ENTRY_ID.fullmatch(action_id) \
            or len(action_id.encode()) > ID_LIMIT:
        add(problems, action_id, "id", "the id is not kebab words joined by dots")
    if action_id.startswith("gui.") or action_id.startswith("select.category-") \
            or action_id.startswith("select.tag-"):
        add(problems, action_id, "id", "made at load")
    prefix = action_id.split(".", 1)[0]
    if prefix not in PREFIXES:
        add(problems, action_id, "id", "the prefix is not in the catalogue")
    if action_id in seen:
        add(problems, action_id, "id", "equals another id or alias")
    seen.add(action_id)


def check_words(body, problems, owner):
    words = body.get("words")
    if not isinstance(words, dict):
        add(problems, owner, "field", "words is missing")
        return "", ""
    for key in words:
        if key not in ("name", "description"):
            add(problems, owner, "field", f"words.{key} is not a field")
    name = words.get("name", "")
    description = words.get("description", "")
    if not isinstance(name, str) or name == "" or len(name.encode()) > NAME_LIMIT \
            or not catalogue_safe(name):
        add(problems, owner, "words", "name is empty, too long or not a catalogue section")
    if not isinstance(description, str) or description == "" \
            or len(description.encode()) > DESCRIPTION_LIMIT or not catalogue_safe(description):
        add(problems, owner, "words", "description is empty, too long or not a catalogue section")
    return name if isinstance(name, str) else "", description if isinstance(description, str) else ""


def check_touch(value, touch_enums, problems, owner):
    if not isinstance(value, str):
        add(problems, owner, "touch", "touch is not a name")
        return
    prefix, dot, enumerator = value.partition(".")
    if dot != "." or prefix not in touch_enums or enumerator not in touch_enums[prefix]:
        add(problems, owner, "touch", f"{value} is not a touch action")


def check_flags(body, kind, problems, owner):
    for flag in ("fixed", "latchable", "confirmable", "repeatable"):
        if flag not in body:
            continue
        if not isinstance(body[flag], bool):
            add(problems, owner, flag, f"{flag} is not a boolean")
    if body.get("fixed") is True and body.get("default") != ["Escape"]:
        add(problems, owner, "fixed", "the one fixed job is Escape")
    if body.get("latchable") is True and kind not in ("hold", "modifier"):
        add(problems, owner, "latchable", "latchable is only for a hold or a modifier")
    if body.get("repeatable") is True and kind != "repeat":
        add(problems, owner, "repeatable", "repeatable is only for a repeat action")


def check_hacks(body, kind, by, hack_ids, problems, owner):
    hacks = body.get("hacks")
    if hacks is None:
        return
    if not isinstance(hacks, dict):
        add(problems, owner, "hacks", "hacks is not a mapping")
        return
    setting_default = 0
    for hack_id, change in hacks.items():
        if hack_id not in hack_ids:
            add(problems, owner, "hacks", f"{hack_id} is not a hack id")
        if not isinstance(change, dict):
            add(problems, owner, "hacks", f"{hack_id} is not a mapping")
            continue
        for key in change:
            if key not in ("default", "when"):
                add(problems, owner, "hacks", f"{hack_id}.{key} is not a field")
        if "default" not in change and "when" not in change:
            add(problems, owner, "hacks", f"{hack_id} sets neither default nor when")
        if "default" in change:
            setting_default += 1
            check_defaults(change["default"], kind, by, problems, owner, "default")
        if "when" in change:
            check_when(change["when"], problems, owner, "hacks")
    if setting_default > 1:
        add(problems, owner, "hacks", "two entries set default")


def parse_action(action_id, body, areas, contexts, hack_ids, pads, touch_enums, problems, seen):
    check_id(action_id, problems, seen)
    if not isinstance(body, dict):
        add(problems, action_id, "field", "the entry is not a mapping")
        return None
    for key in body:
        if key not in ACTION_FIELDS:
            add(problems, action_id, "field", f"{key} is not a field")
    for key in REQUIRED_FIELDS:
        if key not in body:
            add(problems, action_id, "field", f"{key} is missing")
    area = body.get("area")
    if area not in areas:
        add(problems, action_id, "area", f"{area} is not an area")
    order = body.get("order")
    if not is_int(order) or order < 1 or order > 65535:
        add(problems, action_id, "order", "order is not a positive integer")
        order = None
    context = []
    if "context" in body:
        context = check_name_list(body["context"], contexts, problems, action_id, "context")
    if "when" in body:
        check_when(body["when"], problems, action_id, "when")
    kind = body.get("kind")
    if kind not in KINDS:
        add(problems, action_id, "kind", "the kind is not one of the six")
    by = body.get("by", None)
    if "by" in body and by not in BYS:
        add(problems, action_id, "by", "by is not letter or place")
    source = check_source(body.get("source", None), hack_ids, problems, action_id) \
        if "source" in body else []
    if "default" in body:
        check_defaults(body["default"], kind, by, problems, action_id, "default")
    name, description = check_words(body, problems, action_id)
    aliases = []
    if "aliases" in body:
        if not as_strings(body["aliases"]) or not body["aliases"]:
            add(problems, action_id, "id", "aliases are not a list of ids")
        else:
            for alias in body["aliases"]:
                if not ENTRY_ID.fullmatch(alias) or len(alias.encode()) > ID_LIMIT:
                    add(problems, action_id, "id", f"alias {alias} is not an id")
                elif alias in seen:
                    add(problems, action_id, "id", f"alias {alias} equals another id or alias")
                else:
                    seen.add(alias)
                    aliases.append(alias)
    check_flags(body, kind, problems, action_id)
    check_hacks(body, kind, by, hack_ids, problems, action_id)
    if "left-click-default" in body:
        if kind != "pointer":
            add(problems, action_id, "left-click-default", "only a pointer action has one")
        elif not isinstance(body["left-click-default"], str):
            add(problems, action_id, "left-click-default", "is not a chord")
        else:
            check_chord(body["left-click-default"], kind, by, problems, action_id,
                        "left-click-default")
    if kind in ("pointer", "wheel"):
        if "target" not in body:
            add(problems, action_id, "target", f"a {kind} action needs a target")
        elif body["target"] not in TARGETS:
            add(problems, action_id, "target", f"{body['target']} is not a target")
    elif "target" in body:
        add(problems, action_id, "target", f"a {kind} action has a target")
    gadget = body.get("gadget", None)
    if gadget is not None and (not isinstance(gadget, str) or re.fullmatch(r"[A-Z]+", gadget) is None):
        add(problems, action_id, "gadget", "a gadget is upper-case letters")
        gadget = None
    if "pad" in body and body["pad"] not in pads:
        add(problems, action_id, "pad", f"{body['pad']} is not an Action enumerator")
    if "touch" in body:
        check_touch(body["touch"], touch_enums, problems, action_id)
    return {
        "id": action_id,
        "area": area if isinstance(area, str) else "",
        "order": order,
        "context": context,
        "when": body.get("when", []) if as_strings(body.get("when", [])) else [],
        "kind": kind if kind in KINDS else "press",
        "by": by if by in BYS else None,
        "source": source,
        "default": body.get("default", []) if as_strings(body.get("default", [])) else [],
        "name": name,
        "description": description,
        "aliases": aliases,
        "replaces": body.get("replaces", None),
        "fixed": body.get("fixed") is True,
        "latchable": body.get("latchable") is True,
        "confirmable": body.get("confirmable") is True,
        "repeatable": body.get("repeatable") is True,
        "hacks": body.get("hacks") if isinstance(body.get("hacks"), dict) else {},
        "left": body.get("left-click-default") if isinstance(body.get("left-click-default"), str)
        else None,
        "target": body.get("target") if body.get("target") in TARGETS else None,
        "gadget": gadget if isinstance(gadget, str) else None,
        "pad": body.get("pad") if isinstance(body.get("pad"), str) else None,
        "touch": body.get("touch") if isinstance(body.get("touch"), str) else None,
        "raw": body,
    }


def check_cross(parsed, hack_ids, problems):
    by_id = {row["id"]: row for row in parsed}
    orders = {}
    gadgets = {}
    for row in parsed:
        if row["order"] is not None and row["area"]:
            slot = (row["area"], row["order"])
            if slot in orders:
                add(problems, row["id"], "order",
                    f"order {row['order']} is already used in {row['area']}")
            else:
                orders[slot] = row["id"]
        if row["gadget"]:
            if row["gadget"] in gadgets:
                add(problems, row["id"], "gadget",
                    f"{row['gadget']} is shared with {gadgets[row['gadget']]}")
            else:
                gadgets[row["gadget"]] = row["id"]
        if "replaces" not in row["raw"]:
            continue
        replacement = row["raw"]["replaces"]
        if not isinstance(replacement, str):
            add(problems, row["id"], "replaces", "replaces is not an id")
            continue
        if "default" in row["raw"]:
            add(problems, row["id"], "replaces", "replaces is set together with a default")
        sources = row["raw"].get("source", [])
        if not as_strings(sources) or not sources \
                or any(item not in hack_ids for item in sources):
            add(problems, row["id"], "replaces", "sources are not all hack ids")
        base = by_id.get(replacement)
        if base is None:
            add(problems, row["id"], "replaces", f"{replacement} is not a base action")
            continue
        base_sources = base["raw"].get("source", [])
        if as_strings(base_sources) and base_sources \
                and all(item in hack_ids for item in base_sources):
            add(problems, row["id"], "replaces", f"{replacement} is not a base action")
        shared = set(row["context"]) & set(base["context"])
        if not shared:
            add(problems, row["id"], "replaces", f"{replacement} shares no context")


def check_registry(reg, hack_ids, pads, touch_enums):
    """Every problem in the registry. Collects them all; it does not stop at the first."""
    problems = []
    if not check_top(reg, problems):
        return problems
    contexts = check_contexts(reg, problems)
    check_conditions(reg, problems)
    areas = check_areas(reg, problems)
    check_families(reg, areas, contexts, hack_ids, problems)
    raw = reg.get("actions")
    if not isinstance(raw, dict):
        add(problems, "registry", "field", "actions is missing")
        return problems
    seen = set()
    parsed = []
    for action_id, body in raw.items():
        row = parse_action(action_id, body, areas, contexts, hack_ids, pads, touch_enums,
                           problems, seen)
        if row is not None:
            parsed.append(row)
    check_cross(parsed, hack_ids, problems)
    return problems


# ------------------------------------------------------------------------------------ generate
def cxx_string(text):
    out = ['"']
    for character in text:
        if character == "\\":
            out.append("\\\\")
        elif character == '"':
            out.append('\\"')
        elif 32 <= ord(character) <= 126:
            out.append(character)
        else:
            out.append("\\u%04x" % ord(character))
    out.append('"')
    return "".join(out)


def snake(name):
    return name.replace("-", "_").replace(".", "_")


def bits(names, index):
    value = 0
    for name in names:
        if name in index:
            value |= 1 << index[name]
    return value


def emit_string_array(lines, name, items):
    if not items:
        return None
    values = ", ".join(cxx_string(item) for item in items)
    lines.append(f"constexpr std::string_view {name}[]{{{values}}};\n")
    return name


def span_of(array_name):
    if array_name is None:
        return "std::span<const std::string_view>{}"
    return f"std::span<const std::string_view>({array_name})"


def kind_of(kind):
    return "Kind::" + kind


def by_of(by):
    return "By::" + (by if by else "none")


def target_of(target):
    if not target:
        return "Target::none"
    return "Target::" + target.replace("-", "_")


def bool_of(value):
    return "true" if value else "false"


def generate_text(reg):
    context_index = {name: index for index, (name, _parent, _overlay, _title) in enumerate(CONTEXTS)}
    condition_index = {name: index for index, name in enumerate(CONDITION_NAMES)}
    lines = [GENERATED]
    lines.append("constexpr Context k_contexts[]{\n")
    for name, parent, overlay, title in CONTEXTS:
        parent_text = "uint8_t{255}" if parent is None else f"uint8_t{{{context_index[parent]}}}"
        lines.append(f"    {{{cxx_string(name)}, {parent_text}, {bool_of(overlay)}, "
                     f"{cxx_string(title)}}},\n")
    lines.append("};\n\n")
    condition_values = ", ".join(cxx_string(name) for name in CONDITION_NAMES)
    lines.append(f"constexpr std::string_view k_conditions[]{{{condition_values}}};\n\n")
    exclusive_text = ", ".join(
        "{uint8_t{%d}, uint8_t{%d}}" % (condition_index[pair[0]], condition_index[pair[1]])
        for pair in EXCLUSIVE_PAIRS)
    lines.append(f"constexpr ExclusivePair k_exclusive[]{{{exclusive_text}}};\n\n")
    lines.append("constexpr Area k_areas[]{\n")
    for index, (name, title) in enumerate(AREAS, start=1):
        lines.append(f"    {{{cxx_string(name)}, uint16_t{{{index}}}, {cxx_string(title)}}},\n")
    lines.append("};\n\n")

    families = reg["families"]
    for family_id, body in families.items():
        emit_string_array(lines, snake(family_id) + "_source", body["source"])
    lines.append("constexpr Family k_families[]{\n")
    for family_id, body in families.items():
        panel = body.get("order-panel") or {}
        panel_area = panel.get("area", "")
        panel_context = bits(panel.get("context", []), context_index) if panel else 0
        template = body.get("default-template", "")
        words = body.get("words") or {}
        word_name = words.get("name", "") if isinstance(words, dict) else ""
        word_description = words.get("description", "") if isinstance(words, dict) else ""
        if word_name or word_description:
            words_text = (
                "Words{" + cxx_string(word_name) + ", " + cxx_string(word_description) + "}"
            )
        else:
            words_text = "Words{}"
        lines.append(
            "    {" + ", ".join([
                cxx_string(family_id),
                cxx_string(body["area"]),
                f"uint32_t{{{bits(body['context'], context_index)}}}",
                kind_of(body["kind"]),
                by_of(body["by"]),
                span_of(snake(family_id) + "_source"),
                cxx_string(template) if template else "std::string_view{}",
                cxx_string(panel_area) if panel_area else "std::string_view{}",
                f"uint32_t{{{panel_context}}}",
                words_text,
            ]) + "},\n")
    lines.append("};\n\n")

    hack_names = set()
    for body in reg["actions"].values():
        for item in body.get("source", []):
            if item not in PLAIN_SOURCES:
                hack_names.add(item)
        for hack_id in body.get("hacks", {}):
            hack_names.add(hack_id)
    hack_names = sorted(hack_names)
    values = ", ".join(cxx_string(name) for name in hack_names)
    lines.append(f"constexpr std::string_view k_hack_ids[]{{{values}}};\n\n")

    parsed = []
    for action_id, body in reg["actions"].items():
        parsed.append((action_id, body))
    parsed.sort(key=lambda item: item[0])

    alias_rows = []
    for index, (action_id, body) in enumerate(parsed):
        stem = snake(action_id)
        emit_string_array(lines, stem + "_source", body["source"])
        emit_string_array(lines, stem + "_defaults", body.get("default", []))
        emit_string_array(lines, stem + "_aliases", body.get("aliases", []))
        for alias in body.get("aliases", []):
            alias_rows.append((alias, index))
        hacks = body.get("hacks", {})
        for number, (hack_id, change) in enumerate(hacks.items()):
            emit_string_array(lines, f"{stem}_hack_{number}_defaults", change.get("default", []))
        if hacks:
            lines.append(f"constexpr HackChange {stem}_hacks[]{{\n")
            for number, (hack_id, change) in enumerate(hacks.items()):
                sets_default = "default" in change
                sets_when = "when" in change
                when_mask = bits(change.get("when", []), condition_index) if sets_when else 0
                default_span = span_of(f"{stem}_hack_{number}_defaults" if change.get("default")
                                        else None)
                lines.append("    {" + ", ".join([
                    cxx_string(hack_id), bool_of(sets_default), default_span, bool_of(sets_when),
                    f"uint32_t{{{when_mask}}}",
                ]) + "},\n")
            lines.append("};\n")
    alias_rows.sort(key=lambda item: item[0])
    if alias_rows:
        lines.append("constexpr AliasRef k_alias_rows[]{\n")
        for alias, index in alias_rows:
            lines.append(f"    {{{cxx_string(alias)}, uint16_t{{{index}}}}},\n")
        lines.append("};\n")
        lines.append("constexpr std::span<const AliasRef> k_aliases{k_alias_rows};\n\n")
    else:
        lines.append("constexpr std::span<const AliasRef> k_aliases{};\n\n")

    lines.append("constexpr Action k_actions[]{\n")
    for action_id, body in parsed:
        stem = snake(action_id)
        hacks = body.get("hacks", {})
        hack_span = (f"std::span<const HackChange>({stem}_hacks)" if hacks
                     else "std::span<const HackChange>{}")
        left = body.get("left-click-default")
        lines.append("    {" + ", ".join([
            cxx_string(action_id),
            cxx_string(body["area"]),
            f"uint16_t{{{body['order']}}}",
            f"uint32_t{{{bits(body['context'], context_index)}}}",
            f"uint32_t{{{bits(body.get('when', []), condition_index)}}}",
            kind_of(body["kind"]),
            by_of(body.get("by")),
            span_of(stem + "_source"),
            span_of(stem + "_defaults" if body.get("default") else None),
            f"Words{{{cxx_string(body['words']['name'])}, {cxx_string(body['words']['description'])}}}",
            span_of(stem + "_aliases" if body.get("aliases") else None),
            cxx_string(body["replaces"]) if "replaces" in body else "std::string_view{}",
            bool_of(body.get("fixed") is True),
            bool_of(body.get("latchable") is True),
            bool_of(body.get("confirmable") is True),
            bool_of(body.get("repeatable") is True),
            hack_span,
            cxx_string(left) if isinstance(left, str) else "std::string_view{}",
            target_of(body.get("target")),
            cxx_string(body["gadget"]) if "gadget" in body else "std::string_view{}",
            cxx_string(body["pad"]) if "pad" in body else "std::string_view{}",
            cxx_string(body["touch"]) if "touch" in body else "std::string_view{}",
        ]) + "},\n")
    lines.append("};\n")
    return "".join(lines)


def registry_words(reg):
    """The English texts the registry gives the screens, sorted, each once."""
    words = set()
    for body in reg["actions"].values():
        words.add(body["words"]["name"])
        words.add(body["words"]["description"])
    for body in reg["families"].values():
        family_words = body.get("words") or {}
        if isinstance(family_words, dict):
            for key in ("name", "description"):
                if family_words.get(key):
                    words.add(family_words[key])
    for _name, title in AREAS:
        words.add(title)
    for _name, _parent, _overlay, title in CONTEXTS:
        words.add(title)
    return sorted(words, key=lambda text: text.encode("utf-8"))


def generate_words(reg):
    lines = [GENERATED]
    lines.append(
        "// The English texts the action registry gives the screens: each action's name\n"
        "// and description, the select.tag family's, and the areas' and contexts'\n"
        "// titles. The screens look each up in the interface catalogue. oa-tool joins\n"
        "// this list with the other modules' lists.\n\n"
        "#pragma once\n\n"
        "#include <string_view>\n\n"
        "namespace oa::data::input_actions {\n\n"
        "// clang-format off\n"
        "/// English texts the registry gives the interface catalogue\n"
        "/// (oa/data/languages/interface_text.hpp), sorted, each once.\n"
        "inline constexpr std::string_view interface_words[] = {\n")
    for text in registry_words(reg):
        lines.append(f"    {cxx_string(text)},\n")
    lines.append("};\n"
                 "// clang-format on\n\n"
                 "} // namespace oa::data::input_actions\n")
    return "".join(lines)


def generate():
    reg = oamod_yaml.load_file(REGISTRY)
    hack_ids, pads, touch_enums = load_references()
    problems = check_registry(reg, hack_ids, pads, touch_enums)
    if problems:
        raise RegistryError(problems)
    return {TABLE: generate_text(reg), WORDS: generate_words(reg)}


# ------------------------------------------------------------------------------------ self-test
def chord_case(failures):
    samples = [
        ("A", "press", "letter", False),
        ("A", "press", None, True),
        ("@KeyA", "press", "letter", True),
        ("@KeyA", "press", "place", False),
        ("A", "press", "place", True),
        ("a", "press", "letter", True),
        ("A:triple", "press", "letter", True),
        ("Shift", "modifier", None, False),
        ("Shift", "press", None, True),
        ("Shift:hold", "modifier", None, True),
        ("Ctrl+Shift", "modifier", None, True),
        ("Shift+Ctrl+A", "press", "letter", True),
        ("Ctrl+Shift+A", "press", "letter", False),
        ("Ctrl+Ctrl+A", "press", "letter", True),
        ("Primary+,", "press", "letter", False),
        ("+", "repeat", "letter", False),
        ("Shift++", "press", "letter", False),
        ("++", "press", "letter", True),
        ("+", "repeat", "place", True),
        ("MouseLeft", "pointer", None, False),
        ("MouseLeft", "press", None, True),
        ("WheelUp", "press", None, True),
        ("WheelUp", "repeat", None, False),
        ("WheelUp:double", "wheel", None, True),
        ("Alt+WheelUp", "wheel", None, False),
        ("F25", "press", None, True),
        ("F11", "press", None, False),
        ("Pad.South", "press", None, False),
        ("Pad.south", "press", None, True),
    ]
    for text, kind, by, bad in samples:
        problems = []
        check_chord(text, kind, by, problems, "sample", "default")
        if bad and not problems:
            failures.append(f"chord {text!r} on {kind} was accepted")
        if not bad and problems:
            failures.append(f"chord {text!r} on {kind}: {problems}")


def self_test():
    failures = []
    chord_case(failures)
    try:
        base = oamod_yaml.load_file(REGISTRY)
        hack_ids, pads, touch_enums = load_references()
    except (RegistryError, oamod_yaml.OamodYamlError, OSError) as error:
        print(f"FAIL registry could not be read: {error}")
        print("gen_input_actions self-test: 1 failures")
        return 1
    good = check_registry(base, hack_ids, pads, touch_enums)
    if good:
        failures.append("good registry: " + " | ".join(good[:12]))

    def rule2(reg):
        body = copy.deepcopy(reg["actions"]["order.attack"])
        body.pop("gadget", None)
        body.pop("pad", None)
        body.pop("touch", None)
        body["order"] = 900
        reg["actions"]["gui.stolen"] = body
        stolen = copy.deepcopy(body)
        stolen["order"] = 901
        reg["actions"]["select.tag-stolen"] = stolen

    def rule3(reg):
        reg["actions"]["order.attack"]["colour"] = "red"

    def rule4(reg):
        reg["actions"]["order.attack"]["when"] = ["not-a-condition"]

    def rule5(reg):
        reg["actions"]["order.attack"]["kind"] = "song"

    def rule6(reg):
        reg["actions"]["order.attack"]["default"] = ["A:triple"]

    def rule7(reg):
        reg["actions"]["megamap.toggle"]["source"] = ["ui.no-such-hack"]

    def rule8(reg):
        reg["actions"]["order.attack"]["replaces"] = "order.stop"

    def rule9(reg):
        reg["actions"]["order.attack"]["hacks"] = {"not-a-hack": {"default": ["Z"]}}

    def rule10(reg):
        del reg["actions"]["pointer.select"]["target"]

    def rule11(reg):
        reg["actions"]["order.attack"]["fixed"] = True

    def rule12(reg):
        reg["actions"]["order.attack"]["words"]["name"] = ""

    def rule13(reg):
        reg["actions"]["order.attack"]["pad"] = "not-a-pad"

    def rule14(reg):
        reg["contexts"]["global"]["parent"] = "play"

    cases = [
        (1, "top-level", None, lambda reg: reg.__setitem__("input-actions", 2)),
        (2, "id", "gui.stolen", rule2),
        (3, "field", "order.attack", rule3),
        (4, "when", "order.attack", rule4),
        (5, "kind", "order.attack", rule5),
        (6, "default", "order.attack", rule6),
        (7, "source", "megamap.toggle", rule7),
        (8, "replaces", "order.attack", rule8),
        (9, "hacks", "order.attack", rule9),
        (10, "target", "pointer.select", rule10),
        (11, "fixed", "order.attack", rule11),
        (12, "words", "order.attack", rule12),
        (13, "pad", "order.attack", rule13),
        (14, "tree", "global", rule14),
    ]
    for number, word, token, mutate in cases:
        reg = copy.deepcopy(base)
        mutate(reg)
        problems = check_registry(reg, hack_ids, pads, touch_enums)
        if not any(word in problem and (token is None or token in problem) for problem in problems):
            failures.append(f"rule {number} ({word}) missed: {problems[:6]}")
        if number == 2 and not any("select.tag-stolen" in problem for problem in problems):
            failures.append(f"rule 2 missed select.tag-stolen: {problems[:6]}")
    both = copy.deepcopy(base)
    both["actions"]["order.stop"]["kind"] = "song"
    both["actions"]["megamap.toggle"]["source"] = ["ui.no-such-hack"]
    problems = check_registry(both, hack_ids, pads, touch_enums)
    text = "\n".join(problems)
    if "order.stop" not in text or "megamap.toggle" not in text:
        failures.append(f"two problems were not both reported: {problems[:6]}")
    for failure in failures:
        print("FAIL", failure)
    print(f"gen_input_actions self-test: {len(failures)} failures")
    return 1 if failures else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true",
                        help="write nothing; exit 1 when a file differs or the registry breaks a rule")
    parser.add_argument("--self-test", action="store_true", help="plant one break of each rule")
    parser.add_argument("--list", action="store_true", help="print one action id a line")
    args = parser.parse_args(argv)
    if args.self_test:
        return self_test()
    try:
        files = generate()
    except oamod_yaml.OamodYamlError as error:
        print(f"gen_input_actions: {error}", file=sys.stderr)
        return 2
    except RegistryError as error:
        print("gen_input_actions: the registry breaks a rule", file=sys.stderr)
        for problem in error.problems:
            print(problem, file=sys.stderr)
        return 1
    if args.list:
        reg = oamod_yaml.load_file(REGISTRY)
        for action_id in sorted(reg["actions"]):
            print(action_id)
        return 0
    differ = []
    for path, text in files.items():
        current = path.read_text(encoding="utf-8") if path.exists() else None
        if current != text:
            differ.append(path)
            if not args.check:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8")
    relative = [str(path.relative_to(ROOT)) for path in differ]
    if args.check:
        if differ:
            print("gen_input_actions: these files differ from the registry; "
                  "run tools/gen_input_actions.py:", file=sys.stderr)
            for name in relative:
                print(f"  {name}", file=sys.stderr)
            return 1
        print("gen_input_actions: every generated file matches the registry")
        return 0
    for name in relative:
        print(f"wrote {name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
