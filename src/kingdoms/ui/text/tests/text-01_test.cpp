// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// No routine is declared. The kerning table is the shared reader, and a
// caption width is the shared measure. These checks use hand-written tables.
// A call ends the program and names what was called.

#include "oa/kingdoms/ui/text.hpp"

#include "oa/formats/fnt.hpp"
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

int32_t stored_adjustment(const oa::formats::fnt::KerningTable& table, char first, char second) {
    const auto key = static_cast<uint16_t>(
        (static_cast<uint16_t>(static_cast<unsigned char>(first)) << 8) |
        static_cast<unsigned char>(second)
    );
    const auto found = table.pairs.find(key);
    OA_CHECK(found != table.pairs.end());
    if (found == table.pairs.end())
        return 0;
    return found->second;
}

void check_kerning() {
    namespace text = oa::kingdoms::ui::text;
    const auto kerning = text::kerning::not_implemented_routines();
    const auto screens = text::screens::not_implemented_routines();
    const auto startup = text::startup::not_implemented_routines();
    const auto fonts = text::fonts::not_implemented_routines();
    const std::size_t count = kerning.size() + screens.size() + startup.size() + fonts.size();
    std::printf("not implemented %zu\n", count);
    OA_CHECK(count == 0);
    OA_CHECK(kerning.empty());

    namespace font = oa::formats::fnt;
    static_assert(std::is_same_v<
                  decltype(font::parse_kerning_table),
                  oa::base::bytes::Decoded<font::KerningTable>(std::string_view)>);
    static_assert(std::is_same_v<
                  decltype(font::layout_width),
                  int32_t(const font::Font&, std::string_view) noexcept>);

    constexpr std::string_view table_text = "[Kerning Table]\n"
                                            "{\n"
                                            "Tracking = -1;\n"
                                            "NumeralTracking = 2;\n"
                                            "[Uppercase Lowercase Pairs]\n"
                                            "{\n"
                                            "Av = -3;\n"
                                            "}\n"
                                            "}\n";
    const auto table = font::parse_kerning_table(table_text);
    OA_CHECK(table.ok());
    if (!table.ok())
        return;
    OA_CHECK(table.value->present);
    OA_CHECK(table.value->tracking == -1);
    OA_CHECK(table.value->numeral_tracking == 2);
    // The glyph widths in this face are invented.
    font::Font face;
    face.glyphs[static_cast<unsigned char>('A')] = font::Glyph{10, 8, -2, 0, {}, {}};
    face.glyphs[static_cast<unsigned char>('v')] = font::Glyph{6, 8, 1, 0, {}, {}};
    face.kerning = *table.value;
    // 'A' is width 10 plus |origin| 2 plus tracking -1, then the pair -3.
    // 'v' is width 6 plus origin 1 plus tracking -1.
    OA_CHECK(font::layout_width(face, "Av") == 14);

    constexpr std::string_view folded = "[Kerning Table]\n"
                                        "{\n"
                                        "Tracking = 0;\n"
                                        "NumeralTracking = 3;\n"
                                        "[Uppercase Lowercase Pairs]\n"
                                        "{\n"
                                        "bq = 4;\n"
                                        "A = 7;\n"
                                        "}\n"
                                        "[Lowercase Uppercase Pairs]\n"
                                        "{\n"
                                        "bQ = 6;\n"
                                        "}\n"
                                        "}\n";
    const auto cases = font::parse_kerning_table(folded);
    OA_CHECK(cases.ok());
    if (!cases.ok())
        return;
    OA_CHECK(cases.value->tracking == 0);
    OA_CHECK(cases.value->numeral_tracking == 3);
    OA_CHECK(cases.value->pairs.size() == 3);
    OA_CHECK(stored_adjustment(*cases.value, 'B', 'q') == 4);
    OA_CHECK(stored_adjustment(*cases.value, 'A', '\0') == 7);
    OA_CHECK(stored_adjustment(*cases.value, 'b', 'Q') == 6);
    // The glyph widths in this face are invented. Digits take numeral
    // tracking. '/' sits before '0' and ':' sits after '9', so both take
    // the ordinary tracking.
    font::Font digits;
    digits.kerning = *cases.value;
    digits.glyphs[static_cast<unsigned char>('0')] = font::Glyph{4, 8, 0, 0, {}, {}};
    digits.glyphs[static_cast<unsigned char>('9')] = font::Glyph{5, 8, 0, 0, {}, {}};
    digits.glyphs[static_cast<unsigned char>('/')] = font::Glyph{6, 8, 0, 0, {}, {}};
    digits.glyphs[static_cast<unsigned char>(':')] = font::Glyph{7, 8, 0, 0, {}, {}};
    OA_CHECK(font::layout_width(digits, "0") == 7);
    OA_CHECK(font::layout_width(digits, "9") == 8);
    OA_CHECK(font::layout_width(digits, "/") == 6);
    OA_CHECK(font::layout_width(digits, ":") == 7);
    OA_CHECK(font::layout_width(digits, "09/:") == 28);

    constexpr std::string_view no_tracking = "[Kerning Table]\n"
                                             "{\n"
                                             "NumeralTracking = 4;\n"
                                             "}\n";
    const auto omitted = font::parse_kerning_table(no_tracking);
    OA_CHECK(omitted.ok());
    if (!omitted.ok())
        return;
    OA_CHECK(omitted.value->present);
    OA_CHECK(omitted.value->tracking == 0);
    OA_CHECK(omitted.value->numeral_tracking == 4);
    OA_CHECK(omitted.value->pairs.empty());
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
            oa::kingdoms::ui::text::not_implemented("pending");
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

void check_screens();
void check_startup();
void check_fonts();

int main() {
    check_kerning();
    check_screens();
    check_startup();
    check_fonts();
#ifndef _WIN32
    check_named_call_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
