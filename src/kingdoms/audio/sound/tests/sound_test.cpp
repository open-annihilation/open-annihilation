// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// No routine is declared. The playback unit publishes the device format, the
// startup wave and the view levels.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

void print_not_implemented() {
    namespace sound = oa::kingdoms::audio::sound;
    const std::span<const std::string_view> lists[] = {
        sound::not_implemented_order_steps(),
        sound::not_implemented_playback(),
    };
    std::size_t total = 0;
    for (const std::span<const std::string_view> names : lists)
        total += names.size();
    std::printf("not implemented %zu\n", total);
    for (const std::span<const std::string_view> names : lists) {
        for (const std::string_view name : names) {
            std::fwrite(name.data(), 1, name.size(), stdout);
            std::fputc('\n', stdout);
        }
    }
    // No routine is declared, so the registered set is empty.
    OA_CHECK(total == 0);
}

void check_playback_parameters() {
    using namespace oa::kingdoms::audio::sound;
    OA_CHECK(device_sample_rate == 22050);
    OA_CHECK(device_bits == 16);
    OA_CHECK(device_channels == 2);
    OA_CHECK(startup_wave == "sounds\\menubutton.wav");
    OA_CHECK(startup_pause_ms == 200);
    OA_CHECK(startup_volume == 0);
    OA_CHECK(startup_priority == 0);
    OA_CHECK(startup_pan == 0);
    OA_CHECK(startup_flag == 0);
    OA_CHECK(volume_in_view == 127);
    OA_CHECK(volume_outside_view == 64);
    OA_CHECK(pan_min == 0);
    OA_CHECK(pan_max == 127);
}

#ifndef _WIN32
// No routine is declared. The call proves the printer ends the program and
// writes the name it was given.
void check_not_implemented_ends_the_program() {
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
            oa::kingdoms::audio::sound::not_implemented("pending");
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
    OA_CHECK(std::strstr(text, "not implemented: pending") != nullptr);
}
#endif

} // namespace

int main() {
    print_not_implemented();
    check_playback_parameters();
#ifndef _WIN32
    check_not_implemented_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
