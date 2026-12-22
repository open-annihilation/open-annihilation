// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_hud.hpp"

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

} // namespace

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
    return true;
}

} // namespace oa::kingdoms::ui::screens_hud
