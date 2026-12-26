// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/oa_layer/room_packages.hpp"

#include "oa/ui/kit/components_more.hpp"

namespace oa::ui::oa_layer::room {

void add_progress(
    kit::DisplayList& list, kit::Rect rect, int32_t done, kit::ControlId id, std::string name
) {
    constexpr int32_t bar_whole = 1000, bar_per_percent = 10;
    kit::add_progress(list, rect, done, bar_whole);
    kit::Control bar;
    bar.id = id;
    bar.rect = rect;
    bar.enabled = false;
    bar.focusable = false;
    bar.name = std::move(name);
    bar.kind = kit::ControlKind::area;
    bar.text = std::to_string(done / bar_per_percent) + "%";
    list.controls.push_back(std::move(bar));
}

void add_line(
    kit::DisplayList& list,
    kit::Rect rect,
    const std::string& line,
    const std::string& drawn,
    kit::Colour colour,
    kit::ControlId id,
    std::string name
) {
    kit::Item words;
    words.role = kit::Role::text;
    words.rect = rect;
    words.text = drawn;
    words.font = kit::FontRole::small;
    words.align = kit::Align::left;
    words.colour = colour;
    list.items.push_back(std::move(words));
    kit::Control said;
    said.id = id;
    said.rect = rect;
    said.enabled = false;
    said.focusable = false;
    said.name = std::move(name);
    said.kind = kit::ControlKind::area;
    said.text = line;
    list.controls.push_back(std::move(said));
}

} // namespace oa::ui::oa_layer::room
