// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The movie player lists the routines that have no body yet, and the paths and
// piece count it publishes match the movies the menus and the load screen play.

#include "oa/kingdoms/media/video.hpp"

#include "oa/formats/bink.hpp"
#include "oa/kingdoms/core/ui.h"
#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <iterator>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

constexpr std::string_view k_expected[] = {
    "video_blit_bink_frame",
    "video_play_bink",
    "video_upload_bink_frame",
    "video_open_bink_miles",
    "video_present_bink_frame",
    "video_upload_bink_rect",
    "video_play_named_movie",
};

void check_listed_names() {
    using oa::kingdoms::media::video::not_implemented_routines;
    const auto listed = not_implemented_routines();
    std::printf("not implemented %zu\n", listed.size());
    OA_CHECK(listed.size() == std::size(k_expected));
    for (std::size_t i = 0; i < listed.size() && i < std::size(k_expected); ++i) {
        std::fwrite(listed[i].data(), 1, listed[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(listed[i] == k_expected[i]);
    }
}

void check_movie_parameters() {
    using namespace oa::kingdoms::media::video;
    OA_CHECK(intro_movie == "Movies\\intro.bik");
    OA_CHECK(credits_movie == "Movies\\Credits.bik");
    OA_CHECK(victory_movie == "Movies\\Victory.bik");
    OA_CHECK(post_credits_movie == "Movies\\PostTakCredits.bik");
    OA_CHECK(side_movie_pattern == "Movies\\%s.bik");
    OA_CHECK(load_screen_movie == "Movies\\Gui\\Loadscreen.bik");
    OA_CHECK(interface_movie_pieces == 5);
    OA_CHECK(oa::formats::bink::kPieceBytes == 1048576u);
    OA_CHECK(OA_KINGDOMS_MOVIE_PLAYED == 1);
    OA_CHECK(OA_KINGDOMS_MOVIE_INTERRUPTED == 2);
}

#ifndef _WIN32
void check_named_call_ends_the_program() {
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(stdout);
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1)
            oa::kingdoms::media::video::not_implemented("video_play_bink");
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(text, "not implemented: video_play_bink") != nullptr);
}
#endif

} // namespace

int main() {
    check_listed_names();
    check_movie_parameters();
#ifndef _WIN32
    check_named_call_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
