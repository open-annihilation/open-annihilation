// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Computer-player profiles: one weight or limit for a unit, in the order the
// profile file states them.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::data::defs_ai {

/// Whether a profile line sets a build weight or a build limit.
enum class ProfileLineKind : uint8_t {
    weight, ///< how strongly the computer wants to build the unit
    limit,  ///< how many of the unit the computer will build
};

/// One weight or limit line from a computer-player profile.
///
/// A weight line fills `weight` and leaves `limit` at 0. A limit line fills
/// `limit` and leaves `weight` at 0. `unit` is empty when the line names no unit.
struct ProfileLine {
    ProfileLineKind kind{};
    std::string unit{};
    float weight{};
    int32_t limit{};
};

/// The weight and limit lines of one computer-player profile, in file order.
///
/// Lines that are blank, or that a '#' comment removes, are left out.
/// `weight` and `limit` are matched ignoring ASCII case. Any other command
/// is ignored. A word is kept as written, including a word that begins with
/// a percent sign. A `plan` line does not change which later lines are kept:
/// the profile accepts weights and limits from the first line.
struct Profile {
    std::vector<ProfileLine> lines{};
};

/// Reads a computer-player profile.
///
/// Words are separated by spaces, including the line break characters other
/// than the newline that ends the line. A '#' ends the line. At most 128 words
/// are kept on a line, and the words of one line share 126 bytes of text. The
/// same split serves the other game's profile walk, which keeps 20 words and
/// lets a plan line decide whether later lines apply. The unit is the second
/// word. A weight's number is the third word read as a decimal, and a limit's
/// number is the third word read as a whole number. A missing word is an
/// empty unit or the number 0. A word that begins with a percent sign is
/// left as written.
///
/// @param text the profile file's bytes; they need not be NUL-terminated
/// @return the weight and limit lines, in file order
[[nodiscard]] Profile parse_profile(std::string_view text);

} // namespace oa::kingdoms::data::defs_ai
