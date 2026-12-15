// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Live piece operations and the error on requesting an unfinished transform.
#include "oa/kingdoms/present/model/pieces.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
namespace model = oa::kingdoms::present::model;

#ifndef _WIN32
void check_angle_diagnostic() {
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
        close(ends[1]);
        oa::kingdoms::KingdomsModelObject object{};
        oa::kingdoms::KingdomsModelPiece root{};
        oa::kingdoms::KingdomsUnit unit{};
        model::render_store_object_angles(object, root, unit);
        _exit(1);
    }
    close(ends[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        char message[128]{};
        const auto size = read(ends[0], message, sizeof(message) - 1);
        OA_CHECK(size > 0);
        OA_CHECK(std::string_view(message) == "not implemented: render_store_object_angles\n");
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
        "render_alloc_model_object_state",
        "render_build_unit_object_state",
        "render_free_model_object_state",
        "render_build_object_rotation",
        "render_link_piece_tree",
        "render_restore_piece_points",
        "render_store_object_angles",
        "render_transform_piece",
        "render_stamp_piece",
    };
    OA_CHECK(std::ranges::equal(model::pieces_not_implemented(), expected));
#ifndef _WIN32
    check_angle_diagnostic();
#endif
    return oa::test::check_exit_status();
}
