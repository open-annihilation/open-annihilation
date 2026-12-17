// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_hud.hpp"

#include <array>
#include <string_view>

namespace oa::kingdoms::ui::screens_hud {
namespace {

void set_span(formats::gui::TextSpan& span, std::string_view text) {
    span.text.assign(text.begin(), text.end());
    span.length = static_cast<int32_t>(text.size());
}

void set_caption(formats::gui::Caption& caption, std::string_view text) {
    set_span(caption.text, text);
}

formats::gui::Widget* find_named(formats::gui::Widget& widget, std::string_view name) {
    if (widget.name.text == name)
        return &widget;
    for (auto& child : widget.children)
        if (auto* found = find_named(child, name))
            return found;
    return nullptr;
}

constexpr std::array<ReplayMark, 3> kMarks{{
    {404, 214, 24, 24, 20, 16, 10, true},
    {404, 214, 24, 24, 214, 172, 66, false},
    {406, 216, 20, 20, 150, 112, 40, false},
}};

} // namespace

std::span<const ReplayMark> replay_marks() noexcept {
    return kMarks;
}

const char* playback_art() noexcept {
    return "f2menumultiplayer";
}

const char* playback_name() noexcept {
    return "oa_f2menu_replay";
}

bool prepare_replay(formats::gui::Widget& panel) {
    auto* exit = find_named(panel, "Exit");
    auto* diplomacy = find_named(panel, "Diplomacy");
    auto* control = find_named(panel, "Control");
    if (exit == nullptr || diplomacy == nullptr || control == nullptr)
        return false;
    if (exit->texts.empty())
        exit->texts.emplace_back();
    for (auto& caption : exit->texts)
        set_caption(caption, "Stop watching");
    set_caption(exit->help, "Stop watching");
    for (auto* button : {diplomacy, control}) {
        button->enabled = 0;
        button->hittable = 0;
        button->state = 0;
    }
    if (find_named(panel, "OAButton") != nullptr)
        return true;
    const ReplayMark spot = replay_marks().front();
    auto mark = *exit;
    set_span(mark.name, "OAButton");
    mark.x = spot.x;
    mark.y = spot.y;
    mark.width = spot.width;
    mark.height = spot.height;
    mark.enabled = 1;
    mark.hittable = 1;
    // The resting face takes a click. The disabled face refuses one.
    mark.state = 2;
    mark.frames.clear();
    mark.children.clear();
    if (mark.texts.empty())
        mark.texts.emplace_back();
    for (auto& caption : mark.texts)
        set_caption(caption, "OA");
    set_caption(mark.help, "OA");
    panel.children.push_back(std::move(mark));
    return true;
}

} // namespace oa::kingdoms::ui::screens_hud
