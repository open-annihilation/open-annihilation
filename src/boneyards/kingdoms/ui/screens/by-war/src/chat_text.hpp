// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the War Room shows what is said: the colours of its lines and the marks
// other players' programs put in them.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_war {

/// Colours of the chat lines.
enum class LineStyle : int32_t {
    plain = -1,     ///< the list's own white
    notice = 1,     ///< red
    whisper = 2,    ///< blue
    system = 3,     ///< grey
    privileged = 4, ///< green: staff
    intel = 5,      ///< yellow
};

/// Marks a whisper's text for its target.
inline constexpr const char* kWhisperMark = "<Eg95> ";

/// Marks a line sent from a battle room to a gathering.
inline constexpr std::string_view kIntelMark = "<Eg91>";

/// One line as it is shown.
struct ChatLine {
    std::string text{};
    LineStyle style{LineStyle::plain};
};

/// Turns what somebody said into the line the list shows.
///
/// A whisper's mark becomes "<Whispered>", and an intelligence mark goes. Each
/// gives the line its own colour, which a member of the staff's green replaces.
///
/// @param name the speaker
/// @param text what was said
/// @param privileged true for a member of the staff
/// @return the line
[[nodiscard]] ChatLine spoken_line(std::string_view name, std::string_view text, bool privileged);

/// What the further rows of a line that does not fit in one begin with.
inline constexpr std::string_view kHangingSpaces = "  ";

/// Breaks the server's name into the rows over the gatherings, of 22 letters each.
///
/// A row ends before a space, a slash or a full stop, or in a longer word.
///
/// @param name the server's name
/// @return the rows; none for an empty name
[[nodiscard]] std::vector<std::string> server_rows(std::string_view name);

} // namespace oa::boneyards::kingdoms_ui_screens_by_war
