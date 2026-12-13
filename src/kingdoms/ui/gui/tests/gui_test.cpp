// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named screen-widget routines have no body yet. Calling the shared end
// names the routine. The groups together are the module's whole list.

#include "oa/kingdoms/ui/gui.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

void check_widget_draw();
void check_text_ticker();
void check_chat_popup();
void check_anim_controls();
void check_window();
void check_slider_list();
void check_controls();
void check_item_page_state();
void check_child_visibility();

namespace {

#ifndef _WIN32
void expect_named_end(std::string_view name) {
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
        oa::kingdoms::ui::gui::not_implemented(name);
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
    total += oa::kingdoms::ui::gui::not_implemented_widget_draw().size();
    total += oa::kingdoms::ui::gui::not_implemented_text_ticker().size();
    total += oa::kingdoms::ui::gui::not_implemented_chat_popup().size();
    total += oa::kingdoms::ui::gui::not_implemented_anim_controls().size();
    total += oa::kingdoms::ui::gui::not_implemented_window().size();
    total += oa::kingdoms::ui::gui::not_implemented_slider_list().size();
    total += oa::kingdoms::ui::gui::not_implemented_controls().size();
    total += oa::kingdoms::ui::gui::not_implemented_item_page_state().size();
    total += oa::kingdoms::ui::gui::not_implemented_child_visibility().size();
    std::printf("not implemented %zu\n", total);
    OA_CHECK(total == 21);
    check_widget_draw();
    check_text_ticker();
    check_chat_popup();
    check_anim_controls();
    check_window();
    check_slider_list();
    check_controls();
    check_item_page_state();
    check_child_visibility();
    OA_CHECK(supplied_parameters().empty());
#ifndef _WIN32
    expect_named_end("gui_draw_control_icons");
    expect_named_end("gui_hide_children");
#endif
    return oa::test::check_exit_status();
}
