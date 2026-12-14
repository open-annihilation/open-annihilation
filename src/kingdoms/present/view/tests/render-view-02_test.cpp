// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the camera interface and the diagnostic on an unfinished call.
#include "oa/kingdoms/present/view/camera.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
namespace view = oa::kingdoms::present::view;

#ifndef _WIN32
/// Run the reset in a child so the parent can check its error and exit.
void check_reset() {
    int ends[2];
    if (pipe(ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const auto child = fork();
    if (child == 0) {
        close(ends[0]);
        if (dup2(ends[1], STDERR_FILENO) < 0)
            _exit(1);
        oa::kingdoms::KingdomsGame game{};
        view::render_zero_camera_block(game);
        _exit(1);
    }
    close(ends[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        char message[128]{};
        const auto size = read(ends[0], message, sizeof(message) - 1);
        OA_CHECK(size > 0);
        OA_CHECK(std::string_view(message) == "not implemented: render_zero_camera_block\n");
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
    close(ends[0]);
}
#endif
} // namespace

int main() {
    constexpr std::string_view expected[] = {
        "render_write_screenshot",
        "render_zero_camera_block",
        "render_load_camera_presets",
        "render_save_camera_presets",
        "render_draw_clipped_beam",
    };
    OA_CHECK(std::ranges::equal(view::camera_not_implemented(), expected));
    OA_CHECK(OA_KINGDOMS_VIEW_LIMIT == 320);
#ifndef _WIN32
    check_reset();
#endif
    return oa::test::check_exit_status();
}
