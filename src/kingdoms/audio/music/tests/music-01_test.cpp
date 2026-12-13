// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This unit declares no routine. The shared definition-text cursor takes
// the document and nothing else. A null cursor means the root.

#include "oa/kingdoms/audio/music.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

void check_not_implemented_names() {
    const auto names = oa::kingdoms::audio::music::not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    for (const std::string_view name : names) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(names.empty());
}

// cursor takes the document and nothing else.
void check_shared_cursor() {
    namespace text = oa::formats::tdf;
    static_assert(
        std::is_same_v<decltype(text::cursor), const text::Block*(const text::Document*) noexcept>
    );
    text::OwnedDocument document;
    OA_CHECK(document.parse("[Profile]\n{\nMission=1;\n}\n"));
    const text::Block* root = document.root();
    OA_CHECK(root != nullptr);
    if (root == nullptr)
        return;
    const text::Block* section = text::child_at(root, 0);
    OA_CHECK(section != nullptr);
    text::set_cursor(document.get(), section);
    OA_CHECK(text::cursor(document.get()) == section);
    text::reset_cursor(document.get());
    OA_CHECK(text::cursor(document.get()) == nullptr);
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
            oa::kingdoms::audio::music::not_implemented("pending");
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
    check_not_implemented_names();
    check_shared_cursor();
#ifndef _WIN32
    check_not_implemented_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
