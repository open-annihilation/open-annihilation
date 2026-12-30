// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu is the screen named MainMenu whose controls are Version,
// PlayComputer, PlayStory, Options, PlayPlayer, HelpText, Exit and Credits,
// in that order.

#include "oa/kingdoms/ui/shell.hpp"

#include <cstddef>
#include <iterator>
#include <ostream>
#include <string_view>

namespace oa::kingdoms::ui::shell {

namespace {

constexpr std::string_view kMainMenuControls[] = {
    "MainMenu",
    "Version",
    "PlayComputer",
    "PlayStory",
    "Options",
    "PlayPlayer",
    "HelpText",
    "Exit",
    "Credits",
};

void collect_names(const oa::formats::gui::Widget& widget, std::vector<std::string>& names) {
    if (!widget.name.text.empty())
        names.push_back(widget.name.text);
    for (const oa::formats::gui::Widget& child : widget.children)
        collect_names(child, names);
}

bool is_main_menu(const std::vector<std::string>& controls) {
    constexpr int32_t count = static_cast<int32_t>(std::size(kMainMenuControls));
    if (static_cast<int32_t>(controls.size()) != count)
        return false;
    for (int32_t index = 0; index < count; ++index)
        if (controls[static_cast<std::size_t>(index)] != kMainMenuControls[index])
            return false;
    return true;
}

} // namespace

OpenedScreen open_screen(const oa::formats::gui::Document& document) {
    OpenedScreen screen;
    if (!document.roots.empty()) {
        screen.width = document.roots.front().width;
        screen.height = document.roots.front().height;
    }
    for (const oa::formats::gui::Widget& root : document.roots)
        collect_names(root, screen.controls);
    screen.main_menu = is_main_menu(screen.controls);
    return screen;
}

void write_menu(std::ostream& out, const OpenedScreen& screen) {
    if (!screen.main_menu)
        return;
    out << "main menu\n";
    for (const std::string& control : screen.controls)
        out << control << '\n';
}

} // namespace oa::kingdoms::ui::shell
