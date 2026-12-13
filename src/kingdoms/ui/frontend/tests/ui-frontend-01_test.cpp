// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named message and game-list routines have no body yet. Calling the
// shared end names the routine. The four groups together are the module's
// whole list.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using std::string_view;

constexpr string_view k_messages[] = {
    "ui_open_message_box",
    "ui_open_ok_cancel",
    "ui_show_matchmaking_wait",
    "ui_show_main_menu",
    "ui_read_player_options",
    "ui_fill_game_summary",
    "ui_describe_game_rules",
    "ui_show_join_error",
    "ui_handle_game_list_clicks",
};

void expect_names(std::span<const string_view> names, std::span<const string_view> expected) {
    OA_CHECK(names.size() == expected.size());
    for (std::size_t i = 0; i < names.size() && i < expected.size(); ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == expected[i]);
    }
}

void check_messages() {
    expect_names(oa::kingdoms::ui::frontend::messages::not_implemented_routines(), k_messages);
}

#ifndef _WIN32
void expect_named_end(string_view name) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        oa::kingdoms::ui::frontend::not_implemented(name);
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
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[80];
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

void check_profiles();
void check_screens();
void check_options();
void check_startup();

int main() {
    const auto messages = oa::kingdoms::ui::frontend::messages::not_implemented_routines();
    const auto profiles = oa::kingdoms::ui::frontend::profiles::not_implemented_routines();
    const auto screens = oa::kingdoms::ui::frontend::screens::not_implemented_routines();
    const auto options = oa::kingdoms::ui::frontend::options::not_implemented_routines();
    std::printf(
        "not implemented %zu\n", messages.size() + profiles.size() + screens.size() + options.size()
    );
    check_messages();
    check_profiles();
    check_screens();
    check_options();
    check_startup();
#ifndef _WIN32
    expect_named_end("ui_open_message_box");
    expect_named_end("ui_open_map_chooser");
    expect_named_end("ui_submit_help_line");
    expect_named_end("ui_bind_visual_options");
#endif
    return oa::test::check_exit_status();
}
