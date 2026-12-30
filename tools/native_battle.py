# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Plays staged battles without a window for the checks that read them."""
import native_check


def play_stage(native, game_dir, workdir, name, stage, ticks, *arguments, **options):
    """Plays a stage's text for that many ticks, and returns the process and its units' trace.

    The files name.stage, name.trace and name.units are in the folder.
    options are native_check.play's.
    """
    (workdir / f"{name}.stage").write_text(stage, encoding="utf-8")
    units = workdir / f"{name}.units"
    result = native_check.play(
        native, game_dir, workdir, name, "--headless-check", "--match-ticks", ticks,
        "--stage", workdir / f"{name}.stage", "--trace-digest", workdir / f"{name}.trace",
        "--trace-units", units, *arguments, **options)
    return result, units
