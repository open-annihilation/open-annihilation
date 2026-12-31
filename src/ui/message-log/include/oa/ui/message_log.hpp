// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where the lines of a battle's message log are drawn, as ui.chat-layout
// places them.
#pragma once

#include "oa/data/mod_profile.hpp"
#include "oa/ui/display_layout.hpp"

#include <cstdint>
#include <vector>

namespace oa::ui::message_log {

/// Which lines of the message log are drawn (ui.chat-layout's split).
enum class MessageLogPart : uint8_t {
    all,
    chat, ///< what players typed, and their pings
    game, ///< every other line
};

/// Where a part of the message log is drawn.
struct MessageLogPlace {
    oa::ui::display_layout::Point corner{}; ///< canvas pixels of the log's first row
    MessageLogPart part{MessageLogPart::all};
    int32_t most_rows{}; ///< rows shown at most; 0 for no limit of the layout's own
    bool grow_up{};      ///< corner is the last row's, and older rows lie above it
};

/// Returns where the message log's lines are drawn: all of them from the
/// game's own corner, or as ui.chat-layout places them.
///
/// @param rule ui.chat-layout
/// @param area the battlefield, in canvas pixels
/// @param corner where the game starts the log
/// @param step the height of a row in canvas pixels
/// @param scale canvas pixels of one of the rule's pixels
/// @return one place for the whole log, or the game's messages' and the
///         players' chat's
[[nodiscard]] std::vector<MessageLogPlace> message_log_places(
    const oa::data::mod_profile::UiChatLayout& rule,
    const oa::ui::display_layout::Rect& area,
    oa::ui::display_layout::Point corner,
    int32_t step,
    int32_t scale
);

} // namespace oa::ui::message_log
