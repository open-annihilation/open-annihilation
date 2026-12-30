// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Runs the checks of the screen widgets. A call the owner did not supply ends the program
// with its name.

#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"

#include <source_location>
#include <string_view>

void check_anim_controls();
void check_dialog();
void check_gui_services();
void check_progress_group();
void check_slider_list();
void check_text_handler();

namespace {

void expect_named_end(
    std::string_view name,
    void (*invoke)(std::string_view) = oa::kingdoms::ui::gui::not_implemented,
    std::source_location where = std::source_location::current()
) {
    oa::test::expect_not_implemented(name, [&] { invoke(name); }, where);
}

} // namespace

int main() {
    check_anim_controls();
    check_dialog();
    check_gui_services();
    check_progress_group();
    check_slider_list();
    check_text_handler();
    expect_named_end("missing_widget_routine");
    expect_named_end("ToolkitStore::allocate", [](std::string_view) {
        oa::kingdoms::KingdomsDialog dialog{};
        oa::kingdoms::ui::gui::Dialog::construct(dialog, 93, 72, {});
    });
    expect_named_end("gui_bind_slider_thumb", [](std::string_view) {
        oa::kingdoms::KingdomsSlider slider{};
        slider.maximum = 9;
        slider.value = 5;
        oa::kingdoms::ui::gui::gui_set_slider_range(slider, 18, {});
    });
    return oa::test::check_exit_status();
}
