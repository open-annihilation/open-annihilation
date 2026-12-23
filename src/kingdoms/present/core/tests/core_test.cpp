// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every named software-drawing routine is registered, and a call ends the program.
// The picture decode and the palette tables are the shared calls this module can make.

#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"

#include "oa/formats/jpeg.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <span>
#include <string_view>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

void check_render_core_01();
void check_render_core_02();
void check_render_core_03();
void check_render_core_04();
void check_render_core_05();
void check_render_core_06();
void check_render_core_07();
void check_render_core_08();
void check_render_core_14();
void check_render_core_15();
void check_render_core_16();
void check_render_core_17();
void check_render_core_18();
void check_render_core_19();
void check_render_core_20();
void check_render_core_21();

namespace {

void check_shared_picture_calls() {
    namespace jpeg = oa::formats::jpeg;
    namespace tables = oa::formats::palette_sets;
    static_assert(std::is_same_v<
                  decltype(jpeg::decode),
                  jpeg::Decoded(
                      std::span<const uint8_t>, std::span<const uint8_t>, jpeg::DiagnosticHooks
                  )>);
    static_assert(std::is_same_v<
                  decltype(tables::build_tables),
                  oa::base::bytes::Decoded<tables::TableSet>(std::span<const uint8_t>)>);
    static_assert(tables::palette_bytes == 1024);
    const jpeg::Decoded picture = jpeg::decode({});
    OA_CHECK(picture.error == jpeg::Error::empty);
    const auto built = tables::build_tables({});
    OA_CHECK(!built.ok());
}

/// A bound service comes back untouched; an unset one reaches the stop with its name.
void check_require_hook() {
    using oa::kingdoms::present::core::require_hook;
    using Service = int (*)(int);
    std::string_view stopped;
    int stops = 0;
    const auto stop = [&](std::string_view name) {
        stopped = name;
        ++stops;
    };
    const Service twice = [](int value) { return value * 2; };
    const Service bound = require_hook(twice, "bound service", stop);
    OA_CHECK(bound == twice);
    OA_CHECK(bound(21) == 42);
    OA_CHECK(stops == 0);
    const Service unset = require_hook(Service{}, "unset service", stop);
    OA_CHECK(unset == nullptr);
    OA_CHECK(stops == 1);
    OA_CHECK(stopped == "unset service");
}

#ifndef _WIN32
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
            oa::kingdoms::present::core::not_implemented("render_closest_palette_index");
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
    OA_CHECK(std::strstr(text, "not implemented: render_closest_palette_index") != nullptr);
}
#endif

} // namespace

int main() {
    std::size_t count = 0;
    count += oa::kingdoms::present::core::pending_render_core_01().size();
    count += oa::kingdoms::present::core::pending_render_core_02().size();
    count += oa::kingdoms::present::core::pending_render_core_03().size();
    count += oa::kingdoms::present::core::pending_render_core_04().size();
    count += oa::kingdoms::present::core::pending_render_core_06().size();
    count += oa::kingdoms::present::core::pending_render_core_07().size();
    count += oa::kingdoms::present::core::pending_render_core_08().size();
    count += oa::kingdoms::present::core::pending_render_core_14().size();
    count += oa::kingdoms::present::core::pending_render_core_15().size();
    count += oa::kingdoms::present::core::pending_render_core_16().size();
    count += oa::kingdoms::present::core::pending_render_core_17().size();
    count += oa::kingdoms::present::core::pending_render_core_18().size();
    count += oa::kingdoms::present::core::pending_render_core_19().size();
    count += oa::kingdoms::present::core::pending_render_core_20().size();
    std::printf("not implemented %zu\n", count);
    OA_CHECK(count == 5);
    OA_CHECK(oa::kingdoms::present::core::pending_name_count() == count);
    check_render_core_01();
    check_render_core_02();
    check_render_core_03();
    check_render_core_04();
    check_render_core_05();
    check_render_core_06();
    check_render_core_07();
    check_render_core_08();
    check_render_core_14();
    check_render_core_15();
    check_render_core_16();
    check_render_core_17();
    check_render_core_18();
    check_render_core_19();
    check_render_core_20();
    check_render_core_21();
    check_shared_picture_calls();
    check_require_hook();
#ifndef _WIN32
    check_not_implemented_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
