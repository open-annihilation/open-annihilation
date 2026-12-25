#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play through the War Room console in the game itself under a Rover replay.

Opens Multiplayer, presses the War Room control, logs in on the login console
and waits for the replay's gathering. Each picture is the game's own: the page that waits, the reply to
it, the console with the people of the gathering, a person's menu and
profile, and the gatherings. A line typed must change the chat and nothing but
the chat, and Back returns to the connection screen.
"""

import argparse
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[7] / "src/kingdoms/app/tests"))
from battle_steps import check, click, dimmed, key, secondary  # noqa: E402
from check_native_start import region_digest  # noqa: E402

NAME = "native-kingdoms-war-console"
ENTER = key(13, 40)
ESCAPE = key(27, 41)


def in_entry(place):
    """Tells whether a pixel is in the chat's entry, whose caret goes when a dialogue opens."""
    return 46 <= place % 640 < 376 and 356 <= place // 640 < 385


def under_pointer(place):
    """Tells whether a pixel is in the lower left corner, where the pointer rests at full light."""
    return place % 640 < 32 and place // 640 >= 470


def changed(before, after, beside=None):
    """Returns the box around the pixels two 640x480 pictures differ in.

    Pixels `beside` is true for are left out.
    """
    head = len(before) - 640 * 480 * 3
    places = [i // 3 for i in range(head, len(before)) if before[i] != after[i]]
    places = [p - head // 3 for p in places]
    places = [p for p in places if beside is None or not beside(p)]
    if not places:
        return None
    columns = [p % 640 for p in places]
    return min(columns), min(places) // 640, max(columns), max(places) // 640


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file")
    parser.add_argument("--keep", help="folder to leave the pictures in")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]
    # The update console's pass, then a name and a password typed on the login console.
    log_in = [click(199, 140), [{"kind": "text", "text": "oacheck"}], click(199, 203),
              [{"kind": "text", "text": "secret"}], click(503, 376)]
    enter = [None, click(518, 300), click(450, 43)] + [None] * 67 + log_in + [None] * 12
    # A new player is told of the Crusades first; Escape closes that box.
    enter += [ESCAPE, None]

    def picture(name, steps, *facts, without=(), ordered=()):
        pictures = []
        check(command, f"{NAME} {name}", enter + steps + [None], None, *facts,
              extra=["--boneyards-replay", args.replay], snapshot=True, pictures=pictures, ordered=ordered,
              without=["The War Room is not in this build.", *without], timeout=60)
        if args.keep:
            (Path(args.keep) / f"{name}.ppm").write_bytes(pictures[0])
        return pictures[0]

    typed = [{"kind": "text", "text": "+sortpeoplebyrank"}]
    console = picture("console", [ESCAPE], "Multiplayer screen bywarconsole")
    picture("page", [])
    picture("reply", [click(257, 281), click(501, 303), [{"kind": "text", "text": "I will."}]],
            "Multiplayer screen bypagemessagedialogue", "Multiplayer screen bywarplayerpagedialogue")
    menu = picture("menu", [ESCAPE, secondary(470, 167)], "Multiplayer screen rc3line")
    # A refusal comes after Host closes. Check the order, since the greeting also uses Ok.
    refused = picture("refusal", [ESCAPE, click(530, 110), click(510, 368), None,
                                  [{"kind": "text", "text": "dawn"}], click(503, 376), *[None] * 8],
                      ordered=["Multiplayer screen bybattlehostdialogue",
                               "Multiplayer screen bywarconsole", "War Room: battle requested",
                               "Multiplayer screen ok"])
    # Both leave the banner at full brightness.
    errors = []
    banner = (640, 132, 26, 468, 60)
    for name, overlay in (("person menu", menu), ("battle refusal", refused)):
        if region_digest(overlay, *banner) != region_digest(console, *banner):
            errors.append(f"{name} changed the banner")
    # A press requests a tip without waiting for a random one. Move the pointer off it.
    away = [{"kind": "pointer_move", "x": 5, "y": 475}]
    requested = picture("tip", [ESCAPE, click(310, 6), away, *[None] * 60])
    strip = (640, 26, 0, 588, 13)
    installed = any(f.name.lower() == "kingdoms.icd" for f in Path(os.environ["OA_KINGDOMS_GAME_DIR"]).iterdir())
    if (region_digest(console, *strip) != region_digest(requested, *strip)) != installed:
        errors.append("the War Room tip does not match the installation")
    if errors:
        sys.exit(f"{NAME}: {', '.join(errors)}")
    picture("gatherings", [ESCAPE, click(447, 110)])
    entry = changed(console, picture("typed", [ESCAPE, typed]))
    if entry is None or entry[0] < 46 or entry[1] < 356 or entry[2] >= 376 or entry[3] >= 385:
        sys.exit(f"{NAME}: typing changed {entry}, not only the entry")
    # The caret left the column it has in the original, just before the letters.
    if entry[0] != 49:
        sys.exit(f"{NAME}: the typed line starts at {entry[0]}, not at 49")
    if console == picture("sorted", [ESCAPE, typed, ENTER]):
        sys.exit(f"{NAME}: the command left the console as it was")
    # A person's profile stands over the console and takes the input until it
    # closes, and dims it. The right button presses its Okay as the left one does.
    alone = picture("alone", [ESCAPE, away])
    profile = [ESCAPE, secondary(470, 167), click(530, 179), away, None]
    over = picture("profile", profile, "Multiplayer screen byviewprofiledialogue")
    box = changed(dimmed(alone), over, lambda place: in_entry(place) or under_pointer(place))
    if box is None or box[0] < 77 or box[1] < 68 or box[2] >= 563 or box[3] >= 412:
        sys.exit(f"{NAME}: the profile changed {box}, not only its own place")
    if over != picture("profile-typed", profile + [typed, away]):
        sys.exit(f"{NAME}: the profile did not stay as it was")
    for name, close in (("closed", [ESCAPE]), ("okay", [secondary(503, 378), away])):
        if alone != picture(f"profile-{name}", profile + [typed, *close, None]):
            sys.exit(f"{NAME}: closing the profile ({name}) did not bring the console back")
    check(command, f"{NAME} back", enter + [ESCAPE, click(80, 54), None, None, None, None], None,
          extra=["--boneyards-replay", args.replay],
          ordered=["Multiplayer screen bywarconsole", "Multiplayer screen selectgame",
                   "War Room: session closed (logout received for user 1)."])
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
