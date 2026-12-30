// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The calls the recorder test extensions had, whichever game's table they
// came through. It names no game, so an extension of either links it.
#pragma once

#include <cstdint>
#include <string>

namespace oa::app::hook_recorder {

/// The option that names the file the counts go to when the program exits.
inline constexpr const char* counts_option = "--record-hooks";

/// Counts one call of a hook, and notes its place among the others.
///
/// @param hook the hook's name, with the recording extension's own word
///        first ("follower.", "shell." or "kingdoms.") for all but the recorder
/// @param detail the enumerator it was given, or another word that tells
///        the call apart; null for none
void record(const char* hook, const char* detail = nullptr);

/// Returns how many calls of a hook were counted.
///
/// @param hook the hook's name, as record() was given it
/// @param detail the word record() was given with it; null for none
/// @return the calls counted so far
[[nodiscard]] uint64_t calls(const char* hook, const char* detail = nullptr);

/// Names the file the counts go to, one "<hook>[ <detail>] <count>" line each.
///
/// The environment variable OA_RECORD_HOOK_ORDER names a second file, to
/// which every process adds the calls themselves, one line each in the order
/// they came, below a line "process".
///
/// @param path the file; empty writes no counts
void write_counts_to(std::string path);

} // namespace oa::app::hook_recorder
