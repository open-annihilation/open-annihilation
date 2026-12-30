// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_hud.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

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

} // namespace

const char* playback_art() noexcept {
    return "f2menumultiplayer";
}

const char* playback_name() noexcept {
    return "oa_f2menu_replay";
}

bool prepare_replay(formats::gui::Widget& panel) {
    auto* exit = gui::panel::find_deep(panel, "Exit");
    auto* diplomacy = gui::panel::find_deep(panel, "Diplomacy");
    auto* control = gui::panel::find_deep(panel, "Control");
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
