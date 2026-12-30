// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed startup screen is the main menu: 640 by 480, with the eight
// controls in order.

#include "oa/kingdoms/ui/shell.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdio>
#include <cstdint>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

void report_controls(const std::vector<std::string>& controls) {
    std::fprintf(stderr, "controls:");
    for (const std::string& name : controls)
        std::fprintf(stderr, " [%s]", name.c_str());
    std::fprintf(stderr, "\n");
}

oa::formats::gui::Widget control(oa::formats::gui::Kind kind, std::string name) {
    oa::formats::gui::Widget widget;
    widget.kind = kind;
    widget.name.length = static_cast<int32_t>(name.size());
    widget.name.text = std::move(name);
    return widget;
}

void check_screen(const oa::kingdoms::ui::shell::OpenedScreen& screen) {
    const std::vector<std::string> expected = {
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
    if (screen.width != 640 || screen.height != 480 || screen.controls != expected)
        report_controls(screen.controls);
    OA_CHECK(screen.main_menu);
    OA_CHECK(screen.width == 640);
    OA_CHECK(screen.height == 480);
    OA_CHECK(screen.controls == expected);
}

} // namespace

int main() {
    const auto installed = oa::test::kingdoms_game_directory();
    if (installed.empty()) {
        if (oa::test::kingdoms_game_data_required())
            (void)oa::test::require_kingdoms_game_directory("the Kingdoms main menu");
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
        check_screen(oa::kingdoms::ui::shell::open_screen(document));
        return oa::test::check_exit_status();
    }
    const auto folder = installed;
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto bytes = store.read_if_present("guis/mainmenu1.gui");
    OA_CHECK(bytes.has_value());
    if (!bytes)
        return oa::test::check_exit_status();

    const std::string_view text(
        reinterpret_cast<const char*>(bytes->bytes.data()), bytes->bytes.size()
    );
    const auto decoded = oa::formats::gui::parse(text);
    OA_CHECK(decoded.ok());
    if (!decoded.ok())
        return oa::test::check_exit_status();

    check_screen(oa::kingdoms::ui::shell::open_screen(*decoded.value));
    return oa::test::check_exit_status();
}
