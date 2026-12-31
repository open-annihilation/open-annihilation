# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The games an entry of the hack registry is for.

An entry names its games in `games`, a list of totala and kingdoms; without it
the entry is Total Annihilation's alone. The entry's own fields describe the
first game it names. Where Kingdoms differs from Total Annihilation, the entry
holds a `kingdoms` mapping, laid over those fields for that game:

  - a field written there takes the place of the entry's;
  - `value` and each parameter under `params` are laid over field by field, so
    only what differs is written;
  - a field, preset set or parameter written `null` is left out for Kingdoms.
"""

GAMES = ("totala", "kingdoms")
GAME_NAMES = {"totala": "Total Annihilation", "kingdoms": "Kingdoms"}
# The version whose behaviour a baseline reproduces.
BASE_VERSIONS = {"totala": "3.1c", "kingdoms": "4.0BB"}
# Fields that hold for every game an entry is for.
SHARED_FIELDS = ("games", "kind", "area", "title", "key", "retired", "kingdoms")


def games_of(entry):
    """The games an entry is for, in GAMES' order."""
    listed = entry.get("games", ["totala"])
    return [game for game in GAMES if game in listed]


def first_game(entry):
    """The game the entry's own fields describe."""
    return games_of(entry)[0]


def entry_for(entry, game):
    """The entry as one game has it, or None when it is not for that game."""
    if game not in games_of(entry):
        return None
    own = {key: value for key, value in entry.items() if key not in ("games", "kingdoms")}
    if game == first_game(entry):
        return own
    for key, value in (entry.get("kingdoms") or {}).items():
        if key == "params":
            params = dict(own.get("params") or {})
            for name, spec in value.items():
                if spec is None:
                    params.pop(name, None)
                else:
                    params[name] = without_nulls(dict(params.get(name, {}), **spec))
            own["params"] = params
        elif key == "value" and isinstance(value, dict):
            own["value"] = without_nulls(dict(own.get("value", {}), **value))
        elif value is None:
            own.pop(key, None)
        else:
            own[key] = value
    return own


def without_nulls(fields):
    return {key: value for key, value in fields.items() if value is not None}


def registry_for(reg, game):
    """One game's registry: the entries it has, as it has them, and the areas its hacks are in."""
    entries = {}
    for eid, entry in reg["entries"].items():
        own = entry_for(entry, game)
        if own is not None:
            entries[eid] = own
    areas = {own.get("area") for own in entries.values() if own.get("kind") == "hack"}
    titles = {area: title for area, title in reg.get("area-titles", {}).items() if area in areas}
    return dict(reg, entries=entries, **({"area-titles": titles} if "area-titles" in reg else {}))


def games_problems(eid, entry):
    """What is wrong with an entry's `games` and `kingdoms`; a list of problems."""
    where = f"registry {eid}"
    listed = entry.get("games", ["totala"])
    if not isinstance(listed, list) or not listed or any(game not in GAMES for game in listed) \
            or len(set(listed)) != len(listed):
        return [f"{where}: games is a list of {' and '.join(GAMES)}"]
    if "kingdoms" not in entry:
        return []
    if set(listed) != set(GAMES):
        return [f"{where}: a kingdoms mapping is for an entry of both games"]
    changes = entry["kingdoms"]
    if not isinstance(changes, dict) or not changes:
        return [f"{where}: kingdoms is a mapping of the fields that differ"]
    problems = [f"{where}: {key} is the same for both games" for key in changes if key in SHARED_FIELDS]
    params = changes.get("params", {})
    if not isinstance(params, dict) or any(not isinstance(spec, (dict, type(None))) for spec in params.values()):
        problems.append(f"{where}: kingdoms params maps each parameter to what differs, or null")
        return problems
    shared = entry.get("params") or {}
    for name, spec in params.items():
        # Both games keep a parameter in one field, so its type and spellings are one.
        if spec and name in shared:
            for key in ("type", "values"):
                if key in spec and spec[key] != shared[name].get(key):
                    problems.append(f"{where}.{name}: {key} is the same for both games")
    return problems
