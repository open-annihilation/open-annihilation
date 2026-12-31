// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/message_log.hpp"

#include <algorithm>

namespace oa::ui::message_log {

std::vector<MessageLogPlace> message_log_places(
    const oa::data::mod_profile::UiChatLayout& rule,
    const oa::ui::display_layout::Rect& area,
    oa::ui::display_layout::Point corner,
    int32_t step,
    int32_t scale
) {
    using Anchor = oa::data::mod_profile::UiChatLayoutAnchor;
    if (!rule.enabled)
        return {{corner}};
    step = std::max(step, int32_t{1});
    MessageLogPlace chat{corner, MessageLogPart::all, rule.rows, rule.grow_up};
    if (rule.anchor != Anchor::top_left)
        chat.corner.x = area.x + area.width / 2;
    if (rule.anchor == Anchor::bottom_center)
        chat.corner.y = area.y + area.height - step * (rule.grow_up ? 1 : rule.rows);
    // An offset leaves the log's first row on the battlefield.
    constexpr int32_t kept_columns = 16;
    chat.corner.x = std::clamp(
        chat.corner.x + rule.offset_x * scale,
        area.x,
        std::max(area.x, area.x + area.width - kept_columns * scale)
    );
    chat.corner.y = std::clamp(
        chat.corner.y + rule.offset_y * scale, area.y, std::max(area.y, area.y + area.height - step)
    );
    if (!rule.split)
        return {chat};
    chat.part = MessageLogPart::chat;
    return {{corner, MessageLogPart::game, rule.game_rows, false}, chat};
}

} // namespace oa::ui::message_log
