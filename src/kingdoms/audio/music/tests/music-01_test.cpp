// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This unit declares no routine. The shared definition-text cursor takes
// the document and nothing else. A null cursor means the root.

#include "oa/kingdoms/audio/music.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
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

// Reference cases, generated: set jhzrmgypsg, 4 cases. Do not edit by hand.
enum SectionCursorBuffer : int8_t {
    section_cursor_document,
    section_cursor_root,
    section_cursor_side,
    section_cursor_panel
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SectionCursorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SectionCursorCase {
    const char* name{};
    SectionCursorRef doc{};
    SectionCursorRef document_root{};
    SectionCursorRef document_cursor{};
    SectionCursorRef result{};
};

inline constexpr SectionCursorCase section_cursor_cases[] = {
    {"root scope", {section_cursor_document, 0}, {section_cursor_root, 0}, {-1, 0}, {-1, 0}},
    {"selected side",
     {section_cursor_document, 0},
     {section_cursor_root, 0},
     {section_cursor_side, 0},
     {section_cursor_side, 0}},
    {"nested panel",
     {section_cursor_document, 0},
     {section_cursor_root, 0},
     {section_cursor_panel, 0},
     {section_cursor_panel, 0}},
    {"explicit root",
     {section_cursor_document, 0},
     {section_cursor_root, 0},
     {section_cursor_root, 0},
     {section_cursor_root, 0}},
};
// End of reference cases jhzrmgypsg.

/// Checks that reading the selected section preserves both document pointers.
void check_shared_cursor() {
    namespace text = oa::formats::tdf;
    static_assert(
        std::is_same_v<decltype(text::cursor), const text::Block*(const text::Document*) noexcept>
    );
    text::OwnedDocument document;
    OA_CHECK(document.parse("[Side0]\n{\n[Panel]\n{\nx=1;\n}\n}\n"));
    const auto* root = document.root();
    const auto* side = text::child_at(root, 0);
    const auto* panel = text::child_at(side, 0);
    OA_CHECK(panel != nullptr);
    if (panel == nullptr)
        return;

    const auto block = [&](SectionCursorRef ref) -> const text::Block* {
        OA_CHECK(ref.offset == 0);
        switch (ref.buffer) {
        case section_cursor_root:
            return root;
        case section_cursor_side:
            return side;
        case section_cursor_panel:
            return panel;
        default:
            OA_CHECK(ref.buffer == -1);
            return nullptr;
        }
    };

    for (const auto& sample : section_cursor_cases) {
        OA_CHECK(sample.doc.buffer == section_cursor_document);
        OA_CHECK(sample.doc.offset == 0);
        const auto* selected = block(sample.document_cursor);
        text::set_cursor(document.get(), selected);
        OA_CHECK(text::cursor(document.get()) == block(sample.result));
        OA_CHECK(document.root() == block(sample.document_root));
        OA_CHECK(document.get()->cursor == selected);
    }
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
