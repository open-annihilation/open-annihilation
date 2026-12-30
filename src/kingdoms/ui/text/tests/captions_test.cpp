// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Run dimensions and every glyph drawn by styled captions.
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

namespace fonts = oa::kingdoms::ui::text::fonts;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/text/tests/cases/captions_test.txt"};

enum MeasureBuffer : int8_t { measure_font, measure_line, measure_table, measure_wide, measure_high };

struct MeasureCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref width{};
    oa::test::Ref height{};
    int32_t index{};
    oa::test::Ref text{};
    int32_t font_users{};
    int32_t font_base{};
    int32_t font_current{};
    int32_t font_last{};
    oa::test::Ref font_pairs{};
    int32_t font_advance{};
    uint8_t line_codes[9]{};
    /// Index into measure_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into measure_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MeasureCalled : uint8_t { measure_calls_pair };

inline const auto& measure_cases = reference_file.cases<MeasureCase, 16>("measure");
inline const auto& measure_changes = reference_file.changes<96>("measure");
inline const auto& measure_calls = reference_file.calls<MeasureCalled, 3, 2>("measure");

enum CaptionBuffer : int8_t { caption_font, caption_line, caption_table, caption_image, caption_methods };

struct CaptionCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref text{};
    int32_t style{};
    int32_t index{};
    int32_t font_users{};
    int32_t font_base{};
    int32_t font_current{};
    int32_t font_last{};
    oa::test::Ref font_pairs{};
    int32_t font_advance{};
    uint8_t line_codes[9]{};
    /// Index into caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CaptionCalled : uint8_t { caption_calls_pair, caption_calls_blit };

inline const auto& caption_cases = reference_file.cases<CaptionCase, 55>("caption");
inline const auto& caption_calls = reference_file.calls<CaptionCalled, 7, 94>("caption");

enum LineBreakBuffer : int8_t { line_break_handler, line_break_text };

struct LineBreakCase {
    const char* name{};
    oa::test::Ref font_handler{};
    int32_t width{};
    oa::test::Ref caption{};
    int32_t slot{};
    uint32_t handler_loaded{};
    uint32_t handler_first{};
    uint32_t handler_kerning{};
    int32_t handler_width_a{};
    int32_t handler_extra_a{};
    int32_t handler_width_space{};
    int32_t handler_extra_space{};
    int32_t handler_width_b{};
    int32_t handler_extra_b{};
    int32_t handler_width_feed{};
    int32_t handler_extra_feed{};
    uint8_t text_codes[6]{};
    int32_t result{};
    /// Index into line_break_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& line_break_cases = reference_file.cases<LineBreakCase, 12>("line_break");
inline const auto& line_break_changes = reference_file.changes<4>("line_break");

enum PairPlacementBuffer : int8_t { pair_placement_font, pair_placement_line, pair_placement_table, pair_placement_image, pair_placement_methods };

struct PairPlacementCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref text{};
    int32_t style{};
    int32_t index{};
    int32_t font_users{};
    int32_t font_base{};
    int32_t font_current{};
    int32_t font_last{};
    oa::test::Ref font_pairs{};
    int32_t font_advance{};
    uint8_t line_codes[9]{};
    /// Index into pair_placement_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PairPlacementCalled : uint8_t { pair_placement_calls_pair, pair_placement_calls_blit };

inline const auto& pair_placement_cases = reference_file.cases<PairPlacementCase, 3>("pair_placement");
inline const auto& pair_placement_calls = reference_file.calls<PairPlacementCalled, 7, 17>("pair_placement");

// clang-format on

using Blit = std::array<int32_t, 6>;

/// Keeps every picture argument in order, including empty glyphs.
void blit(void* context, int32_t id, int32_t x, int32_t y, int32_t w, int32_t h, int32_t mode) {
    static_cast<std::vector<Blit>*>(context)->push_back({id, x, y, w, h, mode});
}

/// Single letters pair with the line end. With first code 1 the final B
/// pairs with byte 255 instead. Wrapping uses the unshifted BC and C.
const char* caption_table_text(void*, const char*, const char*) {
    return "[Kerning Table]{[Uppercase Uppercase Pairs]{"
           "AB=2; A=2; B=2; B\xff=2; BC=4; C=4;}}";
}

struct Fixture {
    alignas(fonts::FontHandlerWords) oa::kingdoms::KingdomsFontHandler handler{};
    fonts::FontHostStore store{};
    std::vector<Blit> drawn{};
    fonts::FontPictureHooks pictures{};

    /// Sets up the two endpoint slots, with distinct advances for the digit and the space.
    explicit Fixture(const auto& c) {
        fonts::construct_font(handler, store);
        if (c.font_pairs.buffer >= 0) {
            fonts::FontTableHooks tables{};
            tables.read_kerning_text = caption_table_text;
            store.tables = &tables;
            OA_CHECK(fonts::load_font(handler, store, "caption.gaf") == 0);
            store.tables = nullptr;
        }
        pictures.context = &drawn;
        pictures.blit = blit;
        store.pictures = &pictures;
        auto& words = fonts::font_words(handler);
        words.current = c.font_current;
        auto& slot = words.slots[0];
        if (c.font_pairs.buffer < 0)
            slot.references = c.font_users;
        slot.first_code = c.font_base;
        slot.line_height = 7;
        slot.extra_spacing = 10;
        slot.glyphs['A'] = {c.font_advance, 5, 1, 0, 17};
        slot.glyphs['B'] = {3, 6, -1, 0, 18};
        slot.glyphs[' '] = {2, 1, 0, 0, 19};
        slot.glyphs['9'] = {3, 4, 3, 0, 20};
        slot.glyphs['C'].surface = 0;
        words.slots[11] = slot;
        words.slots[11].references = c.font_last;
    }
};

/// Checks the two output words, including any bytes left untouched.
void check_measurement(const MeasureCase& c) {
    Fixture fixture(c);
    int32_t width = -1;
    int32_t height = -1;
    fonts::gui_measure_font_text(
        fixture.handler,
        fixture.store,
        width,
        height,
        c.index,
        reinterpret_cast<const char*>(c.line_codes)
    );
    uint32_t wide = UINT32_MAX;
    uint32_t high = UINT32_MAX;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& byte = measure_changes[c.first_change + i];
        auto& word = byte.buffer == measure_wide ? wide : high;
        const auto shift = byte.offset * 8;
        word = (word & ~(0xffu << shift)) | (static_cast<uint32_t>(byte.value) << shift);
    }
    OA_CHECK(width == static_cast<int32_t>(wide));
    OA_CHECK(height == static_cast<int32_t>(high));
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = measure_calls[c.first_call + i];
        OA_CHECK(static_cast<uint8_t>(call.arguments[1].offset) == 'A');
        OA_CHECK(static_cast<uint8_t>(call.arguments[2].offset) == 'B');
        OA_CHECK(call.result.offset == 2);
    }
    OA_CHECK(fixture.drawn.empty());
}

/// Checks the line count and the entire buffer, including any spaces left intact.
void check_line_break(const LineBreakCase& c) {
    alignas(fonts::FontHandlerWords) oa::kingdoms::KingdomsFontHandler handler{};
    fonts::FontHostStore store{};
    fonts::construct_font(handler, store);
    auto& slot = fonts::font_words(handler).slots[0];
    slot.references = static_cast<int32_t>(c.handler_loaded);
    slot.first_code = static_cast<int32_t>(c.handler_first);
    slot.kerning = c.handler_kerning;
    slot.glyphs['a'] = {c.handler_width_a, 0, c.handler_extra_a};
    slot.glyphs['b'] = {c.handler_width_b, 0, c.handler_extra_b};
    slot.glyphs[' '] = {c.handler_width_space, 0, c.handler_extra_space};
    slot.glyphs['\n'] = {c.handler_width_feed, 0, c.handler_extra_feed};
    std::string text(reinterpret_cast<const char*>(c.text_codes), sizeof(c.text_codes));
    auto expected = text;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& byte = line_break_changes[c.first_change + i];
        OA_CHECK(byte.buffer == line_break_text);
        expected.at(byte.offset) = static_cast<char>(byte.value);
    }
    OA_CHECK(fonts::text_wrap_font_line(handler, store, c.width, text.data(), c.slot) == c.result);
    OA_CHECK(text == expected);
}

/// Checks picture order, positions, dimensions and drawing mode.
void check_caption(const auto& c, const auto& calls, auto pair, auto table, auto image) {
    Fixture fixture(c);
    std::string text(reinterpret_cast<const char*>(c.line_codes), sizeof(c.line_codes));
    if (std::strcmp(c.name, "wide copy") == 0)
        text = std::string(765, ' ') + "ABA";
    const auto before = text;
    fonts::gui_draw_wrapped_text(
        fixture.handler, fixture.store, c.x, c.y, c.width, c.height, text.c_str(), c.style, c.index
    );
    OA_CHECK(text == before);
    std::vector<Blit> expected;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = calls[c.first_call + i];
        if (call.called == pair) {
            OA_CHECK(call.arguments[0].buffer == table);
            const bool raw = c.font_base == 1 && (c.style & 0x10) && (i == 1 || i == 2);
            if (raw) {
                OA_CHECK(static_cast<uint8_t>(call.arguments[1].offset) == c.line_codes[i - 1]);
                OA_CHECK(static_cast<uint8_t>(call.arguments[2].offset) == c.line_codes[i]);
            }
            OA_CHECK(call.result.offset == (raw ? 4 : 2));
            continue;
        }
        OA_CHECK(call.arguments[0].buffer == image);
        Blit args{};
        for (size_t j = 0; j < args.size(); ++j)
            args[j] = static_cast<int32_t>(call.arguments[j + 1].offset);
        expected.push_back(args);
    }
    OA_CHECK(fixture.drawn == expected);
}

} // namespace

int main() {
    for (const auto& c : measure_cases)
        check_measurement(c);
    for (const auto& c : caption_cases)
        check_caption(c, caption_calls, caption_calls_pair, caption_table, caption_image);
    for (const auto& c : line_break_cases)
        check_line_break(c);
    for (const auto& c : pair_placement_cases)
        check_caption(
            c,
            pair_placement_calls,
            pair_placement_calls_pair,
            pair_placement_table,
            pair_placement_image
        );
    return oa::test::check_exit_status();
}
