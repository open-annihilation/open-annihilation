// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "room_chat.hpp"

#include "oa/kingdoms/ui/screens_mainmenu.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"

#include <algorithm>
#include <utility>

namespace oa::kingdoms::app {
namespace {

using formats::gui::Widget;
using ui::screens_mainmenu::same_name;

constexpr int32_t row_height = 17; ///< pixels from one chat row to the next
constexpr int32_t row_inset = 3;   ///< pixels before a row's text
constexpr int32_t row_width = 287; ///< pixels a row's text stays under
constexpr int32_t align_left = 1;  ///< a label's text starts at its left edge

/// Returns how many bytes at the start of a text stay on one row: up to and
/// including its first space, comma or full stop, or sixteen without one.
///
/// @param text the text still to place
/// @return the byte count, 0 only for an empty text
std::size_t piece_length(std::string_view text) {
    constexpr std::size_t longest = 16;
    const auto stop = text.substr(0, longest - 1).find_first_of(" ,.\n");
    return std::min(text.size(), stop == std::string_view::npos ? longest : stop + 1);
}

/// Finds a direct child of the panel by name.
///
/// @param panel the room panel
/// @param name the control's name
/// @return the place of the first control so named, or the child count
std::size_t place_of(const Widget& panel, std::string_view name) {
    const auto found = std::ranges::find_if(panel.children, [&](const auto& child) {
        return same_name(child.name.text, name);
    });
    return static_cast<std::size_t>(found - panel.children.begin());
}

} // namespace

void RoomChat::add(PictureCache& fonts, int32_t face, std::string_view line) {
    if (face < 0)
        return;
    const auto width_of = [&](const std::string& text) {
        int32_t width{};
        int32_t height{};
        ui::text::fonts::gui_measure_font_text(
            fonts.font_handler(), fonts.font_store(), width, height, face, text.c_str()
        );
        return width;
    };
    std::string row;
    while (!line.empty()) {
        const auto piece = line.substr(0, piece_length(line));
        if (!row.empty() && width_of(row) + width_of(std::string(piece)) >= row_width)
            rows_.push_back(std::exchange(row, {}));
        row += piece;
        line.remove_prefix(piece.size());
    }
    if (!row.empty())
        rows_.push_back(std::move(row));
    hidden_below_ = 0;
}

bool RoomChat::scroll(const Widget& panel, const MenuEvent& event) {
    const auto at = place_of(panel, "UserChat");
    if (at == panel.children.size())
        return false;
    const auto& list = panel.children[at];
    if (event.x < list.x || event.x >= list.x + list.width || event.y < list.y ||
        event.y >= list.y + list.height)
        return false;
    const auto hidden = std::max(0, static_cast<int32_t>(rows_.size()) - list.height / row_height);
    const auto top =
        oa::ui::kit::wheel_offset(wheel_, event.notches, 1, hidden - hidden_below_, hidden);
    return std::exchange(hidden_below_, hidden - top) != hidden_below_;
}

Widget RoomChat::rows(Widget& panel) const {
    Widget shown;
    const auto at = place_of(panel, "UserChat");
    if (at == panel.children.size())
        return shown;
    const auto& list = panel.children[at];
    const auto count = static_cast<int32_t>(rows_.size());
    const auto page = list.height / row_height;
    const auto hidden = std::max(0, count - page);
    const auto first = std::max(0, hidden - hidden_below_);
    for (int32_t index = first; index < std::min(count, first + page); ++index) {
        auto& label = shown.children.emplace_back();
        label.kind = formats::gui::Kind::static_widget;
        label.x = list.x + row_inset;
        label.y = list.y + (index - first) * row_height;
        label.width = row_width;
        label.height = row_height;
        label.enabled = 1;
        label.font.name = {static_cast<int32_t>(font.size()), std::string(font)};
        const auto& text = rows_[static_cast<std::size_t>(index)];
        label.state_count = 1;
        label.texts.push_back({0, align_left, {static_cast<int32_t>(text.size()), text}});
    }
    // The list's slider is followed by its three buttons: up, thumb and down.
    const auto bar = place_of(panel, "slider");
    if (bar + 3 < panel.children.size()) {
        const auto& up = panel.children[bar + 1];
        auto& thumb = panel.children[bar + 2];
        const auto& down = panel.children[bar + 3];
        const auto top = up.y + up.height;
        const auto travel = std::max(0, down.y - thumb.height - top);
        thumb.y = top + (hidden > 0 ? travel * first / hidden : travel);
    }
    return shown;
}

} // namespace oa::kingdoms::app
