#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check keyframes of a playback session: --play-demo FILE --replay-keyframe-check TICK.

The game first records a network game of its own: its in-process loopback
check (--net-loopback-check) plays one headless over 127.0.0.1 and
--net-record keeps it. The recording is played to its end once, with no
keyframe, and then with a keyframe check at the start, in the middle and near
the end. Each check must:

- print `keyframe check at TICK: digest A, restored B, same`, with A equal to B,
  and say that the state both runs ended in is the same;
- leave the replay to end on the digest, tick and frame count the plain replay
  ends on, with the plain replay's exit status;
- not move the replay when no keyframe is asked for: a second plain replay
  ends as the first did.

A check at a tick past the end of the recording says where the replay ends, and
its replay ends as the plain one does too.

Every file is written under a scratch folder of its own, and the check sets
every preference it reads, so a second run starts from the same state.
"""
from pathlib import Path
import re
import shutil
import tempfile

import native_check
from native_offline import Failure
from native_recording import play, record

CHECK_LINE = re.compile(
    r"^keyframe check at (\d+): digest ([0-9a-f]{16}), restored ([0-9a-f]{16}), (same|differs)$",
    re.MULTILINE)
STATE_LINE = re.compile(r"^keyframe check at (\d+): state at tick (\d+): (.*)$", re.MULTILINE)
KEYFRAME_LINE = re.compile(
    r"^keyframe at (\d+): raw (\d+) bytes \(fixed (\d+), varying (\d+)\), compressed (\d+) bytes, "
    r"without the base (\d+) bytes, held (\d+) bytes, taken in [\d.]+ ms, restored in [\d.]+ ms$",
    re.MULTILINE)
ENDS_LINE = re.compile(r"^keyframe check at (\d+): the replay ends at tick (\d+)$", re.MULTILINE)


def check_at(native, game_dir, workdir, recording, plain, status, name, at):
    """Plays the recording with a keyframe check at `at`; returns how many bytes the keyframe
    took raw and compressed, or None when `at` is past the end."""
    result, ended = play(native, game_dir, workdir, recording, name,
                         "--replay-keyframe-check", str(at))
    page = workdir / (name + ".txt")
    if ended != plain:
        raise Failure(f"the replay with a keyframe check at {at} ended on {ended}, the "
                      f"plain replay on {plain}; see {page}")
    if result.returncode != status:
        raise Failure(f"the replay with a keyframe check at {at} exited with status "
                      f"{result.returncode}, the plain replay with {status}; see {page}")
    if "keyframe fault" in result.stderr or "keyframe fault" in result.stdout:
        raise Failure(f"the replay with a keyframe check at {at} reported a keyframe "
                      f"fault; see {page}")
    if at > plain[0]:
        ends = ENDS_LINE.findall(result.stdout)
        if len(ends) != 1 or int(ends[0][0]) != at or int(ends[0][1]) != plain[0]:
            raise Failure(f"a keyframe check past the end said {ends}; see {page}")
        return None
    checks = CHECK_LINE.findall(result.stdout)
    if len(checks) != 1:
        raise Failure(f"the check at {at} printed {len(checks)} result lines; see {page}")
    where, first, second, verdict = checks[0]
    if int(where) != at or verdict != "same" or first != second:
        raise Failure(f"the check at {at} says digest {first}, restored {second}, "
                      f"{verdict}; see {page}")
    states = STATE_LINE.findall(result.stdout)
    if len(states) != 1 or states[0][2] != "same":
        raise Failure(f"the state the check at {at} left was not the same: {states}; "
                      f"see {page}")
    keyframes = KEYFRAME_LINE.findall(result.stdout)
    if len(keyframes) != 1 or int(keyframes[0][0]) != at:
        raise Failure(f"the check at {at} did not say what its keyframe took; see {page}")
    raw, compressed = int(keyframes[0][1]), int(keyframes[0][4])
    if not 0 < compressed < raw:
        raise Failure(f"the keyframe at {at} is {raw} bytes raw and {compressed} "
                      f"compressed; see {page}")
    return raw, compressed


def check(native, game_dir, workdir):
    """Runs every step; returns the plain replay's last tick and what each keyframe took."""
    recording = record(native, game_dir, workdir)
    first, plain = play(native, game_dir, workdir, recording, "plain")
    again, repeated = play(native, game_dir, workdir, recording, "again")
    if plain != repeated or first.returncode != again.returncode:
        raise Failure(f"two plain replays of one recording ended {plain} and "
                      f"{repeated}; see {workdir / 'plain.txt'}")
    last = plain[0]
    sizes = []
    for label, at in (("start", 0), ("middle", last // 2), ("end", last - last // 20)):
        sizes.append((label, at, check_at(native, game_dir, workdir, recording, plain,
                                          first.returncode, f"check-{label}", at)))
    # A check asked for past the end of the recording says so and changes nothing.
    check_at(native, game_dir, workdir, recording, plain, first.returncode, "check-past",
             last + 500)
    return last, sizes


def main(argv=None):
    args = native_check.arguments(__doc__)
    if not args.game_dir.is_dir():
        print(f"native-replay-keyframes: no installed game at {args.game_dir}; skipped")
        return 77
    workdir = Path(tempfile.mkdtemp(prefix="replay-keyframes-", dir=args.scratch_root))
    last, sizes = check(args.native, args.game_dir, workdir)
    shutil.rmtree(workdir, ignore_errors=True)
    taken = ", ".join(f"{label} (tick {at}) {raw} bytes raw, {compressed} compressed"
                      for label, at, (raw, compressed) in sizes)
    print(f"native-replay-keyframes: a {last}-tick game restored to the same digest and state "
          f"from keyframes at its {taken}, and ended on the plain replay's digest each time")
    return 0


if __name__ == "__main__":
    native_check.run(main, "native-replay-keyframes")
