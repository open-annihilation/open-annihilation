// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named screen-widget routines have no body yet. Calling the shared end
// names the routine. The groups together are the module's whole list.

#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

void check_anim_buttons();
void check_anim_controls();
void check_button_edit();
void check_check_box();
void check_child_visibility();
void check_controls();
void check_desktop_buttons();
void check_dialog();
void check_gadget_panel();
void check_grid_page();
void check_gui_host();
void check_gui_services();
void check_item_page_state();
void check_list_edit();
void check_progress_group();
void check_slider_list();
void check_text_handler();
void check_widget_stream_load();
void check_window();
void check_window_record();

namespace {

#ifndef _WIN32
void expect_named_end(
    std::string_view name, void (*invoke)(std::string_view) = oa::kingdoms::ui::gui::not_implemented
) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        invoke(name);
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[160];
    std::snprintf(
        expected,
        sizeof expected,
        "not implemented: %.*s\n",
        static_cast<int>(name.size()),
        name.data()
    );
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

int main() {
    using oa::kingdoms::ui::gui::supplied_parameters;
    std::size_t total = 0;
    total += oa::kingdoms::ui::gui::not_implemented_anim_buttons().size();
    total += oa::kingdoms::ui::gui::not_implemented_anim_controls().size();
    total += oa::kingdoms::ui::gui::not_implemented_button_edit().size();
    total += oa::kingdoms::ui::gui::not_implemented_check_box().size();
    total += oa::kingdoms::ui::gui::not_implemented_child_visibility().size();
    total += oa::kingdoms::ui::gui::not_implemented_controls().size();
    total += oa::kingdoms::ui::gui::not_implemented_desktop_buttons().size();
    total += oa::kingdoms::ui::gui::not_implemented_dialog().size();
    total += oa::kingdoms::ui::gui::not_implemented_gadget_panel().size();
    total += oa::kingdoms::ui::gui::not_implemented_grid_page().size();
    total += oa::kingdoms::ui::gui::not_implemented_gui_host().size();
    total += oa::kingdoms::ui::gui::not_implemented_gui_services().size();
    total += oa::kingdoms::ui::gui::not_implemented_item_page_state().size();
    total += oa::kingdoms::ui::gui::not_implemented_list_edit().size();
    total += oa::kingdoms::ui::gui::not_implemented_progress_group().size();
    total += oa::kingdoms::ui::gui::not_implemented_slider_list().size();
    total += oa::kingdoms::ui::gui::not_implemented_text_handler().size();
    total += oa::kingdoms::ui::gui::not_implemented_widget_stream_load().size();
    total += oa::kingdoms::ui::gui::not_implemented_window().size();
    total += oa::kingdoms::ui::gui::not_implemented_window_record().size();
    std::printf("not implemented %zu\n", total);
    OA_CHECK(total == 12);
    std::vector<std::string> names;
    names.reserve(total);
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_anim_buttons()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_anim_controls()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_button_edit()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_check_box()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_child_visibility()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_controls()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_desktop_buttons()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_dialog()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_gadget_panel()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_grid_page()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_gui_host()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_gui_services()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_item_page_state()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_list_edit()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_progress_group()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_slider_list()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_text_handler()) {
        names.emplace_back(name);
    }
    for (const std::string_view name :
         oa::kingdoms::ui::gui::not_implemented_widget_stream_load()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_window()) {
        names.emplace_back(name);
    }
    for (const std::string_view name : oa::kingdoms::ui::gui::not_implemented_window_record()) {
        names.emplace_back(name);
    }
    std::sort(names.begin(), names.end());
    for (const std::string& name : names) {
        std::printf("%s\n", name.c_str());
    }
    check_anim_buttons();
    check_anim_controls();
    check_button_edit();
    check_check_box();
    check_child_visibility();
    check_controls();
    check_desktop_buttons();
    check_dialog();
    check_gadget_panel();
    check_grid_page();
    check_gui_host();
    check_gui_services();
    check_item_page_state();
    check_list_edit();
    check_progress_group();
    check_slider_list();
    check_text_handler();
    check_widget_stream_load();
    check_window();
    check_window_record();
    OA_CHECK(supplied_parameters().empty());
#ifndef _WIN32
    expect_named_end("ActiveRadioButton::construct");
    expect_named_end("gui_write_widget_type_and_fields");
    expect_named_end("ToolkitStore::allocate", [](std::string_view) {
        (void)oa::kingdoms::ui::gui::window_create(0, 0, {});
    });
    expect_named_end("release desktop list", [](std::string_view) {
        oa::kingdoms::KingdomsUiBlock desktop{};
        oa::kingdoms::ui::gui::destroy_child_windows(desktop, {});
    });
    // A partial final slot cannot be advanced, and an undersized block
    // cannot take the window back after its removal.
    expect_named_end("desktop windows", [](std::string_view) {
        oa::kingdoms::KingdomsUiBlock desktop{};
        desktop.begin = 8;
        desktop.end = 11;
        desktop.cap = 12;
        oa::kingdoms::ui::gui::ProgressGroupServices services{};
        services.read_word = [](void*, uint32_t at) -> uint32_t {
            if (at != 8) {
                _exit(1);
            }
            return 5;
        };
        oa::kingdoms::ui::gui::raise_window(desktop, 6, services);
    });
    expect_named_end("desktop windows", [](std::string_view) {
        oa::kingdoms::KingdomsUiBlock desktop{};
        desktop.begin = 8;
        desktop.end = 12;
        desktop.cap = 11;
        oa::kingdoms::ui::gui::ProgressGroupServices services{};
        services.read_word = [](void*, uint32_t) -> uint32_t { return 5; };
        oa::kingdoms::ui::gui::raise_window(desktop, 5, services);
    });
    expect_named_end("load gadget", [](std::string_view) {
        oa::kingdoms::KingdomsButton button{};
        std::istringstream input{"1"};
        (void)oa::kingdoms::ui::gui::button_load_from_stream(button, input, {});
    });
    expect_named_end("ToolkitStore::allocate", [](std::string_view) {
        oa::kingdoms::KingdomsDialog dialog{};
        oa::kingdoms::ui::gui::Dialog::construct(dialog, 93, 72, {});
    });
    expect_named_end("gui_desktop_width", [](std::string_view) {
        oa::kingdoms::KingdomsDockBar bar{};
        oa::kingdoms::ui::gui::gui_move_dock_outline(bar, 1, 1, {});
    });
    expect_named_end("gui_bind_slider_thumb", [](std::string_view) {
        oa::kingdoms::KingdomsSlider slider{};
        slider.maximum = 9;
        slider.value = 5;
        oa::kingdoms::ui::gui::gui_set_slider_range(slider, 18, {});
    });
#endif
    return oa::test::check_exit_status();
}
