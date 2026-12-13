// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu is MainMenu and its eight controls, in order.

#include "oa/kingdoms/ui/shell.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

oa::formats::gui::Widget control(oa::formats::gui::Kind kind, std::string name) {
    oa::formats::gui::Widget widget;
    widget.kind = kind;
    widget.name.length = static_cast<int32_t>(name.size());
    widget.name.text = std::move(name);
    return widget;
}

oa::formats::gui::Document main_menu_document() {
    oa::formats::gui::Widget root = control(oa::formats::gui::Kind::panel, "MainMenu");
    root.width = 640;
    root.height = 480;
    root.children.push_back(control(oa::formats::gui::Kind::static_widget, "Version"));
    root.children.push_back(control(oa::formats::gui::Kind::button, "PlayComputer"));
    root.children.push_back(control(oa::formats::gui::Kind::button, "PlayStory"));
    root.children.push_back(control(oa::formats::gui::Kind::button, "Options"));
    root.children.push_back(control(oa::formats::gui::Kind::button, "PlayPlayer"));
    root.children.push_back(control(oa::formats::gui::Kind::static_widget, "HelpText"));
    root.children.push_back(control(oa::formats::gui::Kind::button, "Exit"));
    root.children.push_back(control(oa::formats::gui::Kind::button, "Credits"));
    oa::formats::gui::Document document;
    document.roots.push_back(std::move(root));
    return document;
}

const std::vector<std::string> kMenuControls = {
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

} // namespace

int main() {
    const auto menu = oa::kingdoms::ui::shell::open_screen(main_menu_document());
    OA_CHECK(menu.main_menu);
    OA_CHECK(menu.width == 640);
    OA_CHECK(menu.height == 480);
    OA_CHECK(menu.controls == kMenuControls);

    std::ostringstream written;
    oa::kingdoms::ui::shell::write_menu(written, menu);
    OA_CHECK(
        written.str() ==
        "main menu\nMainMenu\nVersion\nPlayComputer\nPlayStory\nOptions\nPlayPlayer\n"
        "HelpText\nExit\nCredits\n"
    );

    auto swapped = main_menu_document();
    std::swap(
        swapped.roots.front().children[6].name.text, swapped.roots.front().children[7].name.text
    );
    const auto not_ordered = oa::kingdoms::ui::shell::open_screen(swapped);
    OA_CHECK(!not_ordered.main_menu);
    std::ostringstream silent;
    oa::kingdoms::ui::shell::write_menu(silent, not_ordered);
    OA_CHECK(silent.str().empty());

    oa::formats::gui::Document other;
    other.roots.push_back(control(oa::formats::gui::Kind::button, "Exit"));
    const auto exit_only = oa::kingdoms::ui::shell::open_screen(other);
    OA_CHECK(!exit_only.main_menu);
    OA_CHECK(exit_only.controls.size() == 1);
    OA_CHECK(exit_only.controls.front() == "Exit");

    auto renamed = main_menu_document();
    renamed.roots.front().name.text = "Other";
    renamed.roots.front().name.length = 5;
    const auto wrong_root = oa::kingdoms::ui::shell::open_screen(renamed);
    OA_CHECK(!wrong_root.main_menu);

    const auto blank = oa::kingdoms::ui::shell::open_screen({});
    OA_CHECK(!blank.main_menu);
    OA_CHECK(blank.width == 0);
    OA_CHECK(blank.height == 0);
    OA_CHECK(blank.controls.empty());

    return oa::test::check_exit_status();
}
