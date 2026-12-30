// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The default font load and the glyph-run forwards.

#include "oa/kingdoms/ui/text.hpp"

#include "oa/kingdoms/core/ui.h"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/text/tests/cases/startup_test.txt"
};

enum DrawGlyphsBuffer : int8_t { draw_glyphs_iface, draw_glyphs_font, draw_glyphs_letters };

struct DrawGlyphsCase {
    const char* name{};
    oa::test::Ref ui{};
    int32_t x{};
    int32_t y{};
    oa::test::Ref text{};
    int32_t slot{};
    int32_t limit{};
    oa::test::Ref iface_font_handler{};
    /// Index into draw_glyphs_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawGlyphsCalled : uint8_t { draw_glyphs_calls_draw };

inline const auto& draw_glyphs_cases = reference_file.cases<DrawGlyphsCase, 4>("draw_glyphs");
inline const auto& draw_glyphs_calls = reference_file.calls<DrawGlyphsCalled, 6, 4>("draw_glyphs");

constexpr char k_letters[] = "ABCDEFGH";
constexpr int k_word = 0;
constexpr int k_text = 2;
constexpr int k_image = 3;

struct Arg {
    int kind = k_word;
    uint32_t bits = 0;
    const char* chars = nullptr;
};

struct Seen {
    uint8_t called = 0;
    uint8_t count = 0;
    Arg args[6]{};
};

struct Log {
    Seen seen[24]{};
    int count = 0;
    const char* letters = nullptr;
    std::size_t letter_count = 0;
};

/// Opens one logged call.
void begin(Log& log, uint8_t called) {
    OA_CHECK(log.count < static_cast<int>(std::size(log.seen)));
    if (log.count >= static_cast<int>(std::size(log.seen)))
        return;
    log.seen[log.count] = Seen();
    log.seen[log.count].called = called;
}

/// Appends one word. Numbers and handler words share this shape.
void add_word(Log& log, uint32_t bits) {
    auto& call = log.seen[log.count];
    OA_CHECK(call.count < std::size(call.args));
    if (call.count >= std::size(call.args))
        return;
    call.args[call.count].kind = k_word;
    call.args[call.count].bits = bits;
    call.count = static_cast<uint8_t>(call.count + 1);
}

/// Appends a character pointer as an offset into the case's letter buffer.
void add_text(Log& log, const char* text) {
    auto& call = log.seen[log.count];
    OA_CHECK(call.count < std::size(call.args));
    if (call.count >= std::size(call.args))
        return;
    const bool inside = log.letters != nullptr && text != nullptr && text >= log.letters &&
                        text <= log.letters + log.letter_count;
    OA_CHECK(inside);
    call.args[call.count].kind = k_text;
    call.args[call.count].bits = inside ? static_cast<uint32_t>(text - log.letters) : 0xffffffffu;
    call.count = static_cast<uint8_t>(call.count + 1);
}

/// Closes the call opened by begin.
void finish(Log& log) {
    if (log.count < static_cast<int>(std::size(log.seen)))
        log.count += 1;
}

void on_draw(
    void* context,
    uint32_t font,
    int32_t x,
    int32_t y,
    int32_t slot,
    const char* text,
    int32_t limit
) {
    auto& log = *static_cast<Log*>(context);
    begin(log, draw_glyphs_calls_draw);
    add_word(log, font);
    add_word(log, static_cast<uint32_t>(x));
    add_word(log, static_cast<uint32_t>(y));
    add_word(log, static_cast<uint32_t>(slot));
    add_text(log, text);
    add_word(log, static_cast<uint32_t>(limit));
    finish(log);
}

/// One forwarded argument against the case's reference.
template <typename Ref, typename TokenOf, typename ImageOf>
void expect_argument(
    const Arg& arg,
    const Ref& ref,
    int8_t letters,
    TokenOf token_of,
    ImageOf image_of,
    uint8_t called
) {
    if (ref.buffer == -1) {
        OA_CHECK(arg.kind == k_word);
        OA_CHECK(arg.bits == static_cast<uint32_t>(ref.offset));
        return;
    }
    if (ref.buffer == -3) {
        const char* literal = image_of(called);
        OA_CHECK(arg.kind == k_image);
        OA_CHECK(literal != nullptr);
        OA_CHECK(arg.chars != nullptr);
        if (literal != nullptr && arg.chars != nullptr)
            OA_CHECK(std::strcmp(arg.chars, literal) == 0);
        return;
    }
    OA_CHECK(ref.buffer != -2);
    if (letters >= 0 && ref.buffer == letters) {
        OA_CHECK(arg.kind == k_text);
        OA_CHECK(arg.bits == static_cast<uint32_t>(ref.offset));
        return;
    }
    OA_CHECK(ref.buffer >= 0);
    OA_CHECK(arg.kind == k_word);
    OA_CHECK(arg.bits == token_of(ref.buffer));
    OA_CHECK(ref.offset == 0);
}

/// Every call of one case, in order.
template <typename Call, typename TokenOf, typename ImageOf>
void expect_calls(
    const Log& log,
    const Call* calls,
    uint32_t first,
    uint32_t count,
    int8_t letters,
    TokenOf token_of,
    ImageOf image_of
) {
    OA_CHECK(log.count == static_cast<int>(count));
    if (log.count != static_cast<int>(count))
        return;
    for (uint32_t index = 0; index < count; ++index) {
        const auto& expect = calls[first + index];
        const auto& got = log.seen[index];
        OA_CHECK(got.called == static_cast<uint8_t>(expect.called));
        OA_CHECK(got.count == expect.argument_count);
        if (got.count != expect.argument_count)
            continue;
        for (uint8_t argument = 0; argument < got.count; ++argument) {
            expect_argument(
                got.args[argument],
                expect.arguments[argument],
                letters,
                token_of,
                image_of,
                got.called
            );
        }
    }
}

uint32_t token_of_case(uint32_t index, uint32_t base) {
    return base + index * 0x100u;
}

void check_draw() {
    namespace startup = oa::kingdoms::ui::text::startup;
    OA_CHECK(std::size(draw_glyphs_cases) == 4);
    Log log;
    startup::StartupHooks hooks{};
    hooks.context = &log;
    hooks.draw_glyphs = on_draw;
    uint32_t index = 0;
    for (const auto& one : draw_glyphs_cases) {
        const uint32_t font_token = token_of_case(index, 0xa1000001u);
        log = Log();
        log.letters = k_letters;
        log.letter_count = sizeof k_letters - 1;
        oa::kingdoms::KingdomsUi ui{};
        ui.font_handler = font_token;
        const auto before = ui;
        startup::text_draw_glyphs(
            ui, one.x, one.y, k_letters + one.text.offset, one.slot, one.limit, hooks
        );
        OA_CHECK(std::memcmp(&before, &ui, sizeof ui) == 0);
        auto token_of = [&](int8_t buffer) -> uint32_t {
            if (buffer == draw_glyphs_font)
                return font_token;
            return 0;
        };
        auto image_of = [](uint8_t) -> const char* { return nullptr; };
        expect_calls(
            log,
            draw_glyphs_calls,
            one.first_call,
            one.call_count,
            draw_glyphs_letters,
            token_of,
            image_of
        );
        ++index;
    }
}

} // namespace

void check_startup() {
    check_draw();
}
