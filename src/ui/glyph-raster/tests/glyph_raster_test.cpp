// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The 1-bit raster over records it was not written against. The narrow frame
// keeps its pixels first; the wide frame keeps its stride first, at different
// offsets, and the wide font's fields do not sit where a caller's other font
// keeps them.
#include "oa/ui/glyph_raster.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {

namespace raster = oa::ui::glyph_raster;

constexpr uint8_t kFg = 9;
constexpr uint8_t kBg = 2;
constexpr uint8_t kSkip = 0;
constexpr uint8_t kSentinel = 0x5A;

// Height, signed baseline, first code, glyph offsets, then a stride of two.
constexpr raster::FontFields kPacked{0, 2, 3, 4, 2};

struct Narrow {
    uint8_t* pixels{};
    int32_t pitch{};
};

#pragma pack(push, 1)

struct Wide {
    uint8_t lead[3]{};
    int32_t pitch{};
    uint8_t gap[5]{};
    uint8_t* pixels{};
    uint32_t tail{};
};

#pragma pack(pop)

static_assert(offsetof(Wide, pitch) == 3);
static_assert(offsetof(Wide, pixels) == 12);
static_assert(offsetof(Narrow, pixels) != offsetof(Wide, pixels));
static_assert(offsetof(Narrow, pitch) != offsetof(Wide, pitch));
static_assert(sizeof(Narrow) != sizeof(Wide));

raster::FrameFields narrow_fields() {
    return raster::FrameFields{
        static_cast<uint16_t>(offsetof(Narrow, pixels)),
        static_cast<uint16_t>(offsetof(Narrow, pitch)),
    };
}

raster::FrameFields wide_fields() {
    return raster::FrameFields{
        static_cast<uint16_t>(offsetof(Wide, pixels)),
        static_cast<uint16_t>(offsetof(Wide, pitch)),
    };
}

void wipe(uint8_t* pixels, std::size_t size) {
    std::memset(pixels, kSentinel, size);
}

uint8_t at(const uint8_t* pixels, int32_t pitch, int32_t x, int32_t y) {
    return pixels
        [static_cast<std::size_t>(y) * static_cast<std::size_t>(pitch) +
         static_cast<std::size_t>(x)];
}

bool all_sentinel(const uint8_t* pixels, std::size_t size) {
    for (std::size_t i = 0; i < size; ++i) {
        if (pixels[i] != kSentinel) {
            return false;
        }
    }
    return true;
}

void draw_narrow(
    uint8_t* pixels,
    int32_t pitch,
    const uint8_t* font,
    raster::FontFields fields,
    const char* text,
    int32_t x,
    int32_t y,
    uint32_t empty_rows,
    uint8_t fg = kFg,
    uint8_t bg = kBg,
    uint8_t transparent = kSkip
) {
    Narrow frame{pixels, pitch};
    raster::draw(
        reinterpret_cast<uint8_t*>(&frame),
        static_cast<uint32_t>(sizeof(frame)),
        narrow_fields(),
        font,
        fields,
        text,
        x,
        y,
        fg,
        bg,
        transparent,
        empty_rows
    );
}

// Height 2, baseline 0, first code 'A', one glyph of width 3: bits 101 then 010.
void expect_sample(const uint8_t* pixels, int32_t pitch, int32_t x, int32_t y) {
    OA_CHECK(at(pixels, pitch, x, y) == kFg);
    OA_CHECK(at(pixels, pitch, x + 1, y) == kBg);
    OA_CHECK(at(pixels, pitch, x + 2, y) == kFg);
    OA_CHECK(at(pixels, pitch, x, y + 1) == kBg);
    OA_CHECK(at(pixels, pitch, x + 1, y + 1) == kFg);
    OA_CHECK(at(pixels, pitch, x + 2, y + 1) == kBg);
}

void test_packed_font_on_narrow_frame() {
    const uint8_t font[] = {2, 0, 0, 'A', 6, 0, 3, 0xA8, 0x00};
    uint8_t pixels[8 * 4];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 8, font, kPacked, "A", 1, 1, 50);
    expect_sample(pixels, 8, 1, 1);
    OA_CHECK(pixels[0] == kSentinel);
    OA_CHECK(at(pixels, 8, 1, 3) == kSentinel);
}

void test_pitch_is_read() {
    const uint8_t font[] = {2, 0, 0, 'A', 6, 0, 1, 0xC0};
    uint8_t pixels[5 * 3];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 5, font, kPacked, "A", 0, 0, 0);
    OA_CHECK(pixels[0] == kFg);
    OA_CHECK(pixels[5] == kFg);
    OA_CHECK(pixels[1] == kSentinel);
}

void test_wide_font_and_wide_frame() {
    // The packed positions hold values that would skip or draw nothing.
    // Height sits at 1, the baseline at 6, the first code at 7, and the
    // glyph offsets at 10 with a stride of 4. 'B' is the second entry.
    uint8_t font[300]{};
    font[1] = 1;
    font[7] = 'A';
    font[10] = 16;
    font[14] = 20;
    font[16] = 2;
    font[17] = 0xC0;
    font[20] = 2;
    font[21] = 0x80;
    const raster::FontFields fields{1, 6, 7, 10, 4};

    uint8_t narrow_pixels[8 * 2];
    wipe(narrow_pixels, sizeof(narrow_pixels));
    draw_narrow(narrow_pixels, 8, font, fields, "AB", 0, 0, 0);
    OA_CHECK(narrow_pixels[0] == kFg);
    OA_CHECK(narrow_pixels[1] == kFg);
    OA_CHECK(narrow_pixels[2] == kFg);
    OA_CHECK(narrow_pixels[3] == kBg);

    uint8_t wide_pixels[6 * 2];
    wipe(wide_pixels, sizeof(wide_pixels));
    Wide frame{};
    frame.lead[0] = 0xAB;
    frame.tail = 0xA5A5A5A5;
    const int32_t pitch = 6;
    uint8_t* stored = wide_pixels;
    auto* raw = reinterpret_cast<uint8_t*>(&frame);
    std::memcpy(raw + offsetof(Wide, pitch), &pitch, sizeof(pitch));
    std::memcpy(raw + offsetof(Wide, pixels), &stored, sizeof(stored));
    raster::draw(
        raw,
        static_cast<uint32_t>(sizeof(frame)),
        wide_fields(),
        font,
        fields,
        "AB",
        0,
        0,
        kFg,
        kBg,
        kSkip,
        0
    );
    OA_CHECK(wide_pixels[0] == kFg);
    OA_CHECK(wide_pixels[1] == kFg);
    OA_CHECK(wide_pixels[2] == kFg);
    OA_CHECK(wide_pixels[3] == kBg);
    OA_CHECK(frame.lead[0] == 0xAB);
    OA_CHECK(frame.tail == 0xA5A5A5A5);

    const uint8_t sample[] = {2, 0, 0, 'A', 6, 0, 3, 0xA8, 0x00};
    uint8_t rows[11 * 2];
    wipe(rows, sizeof(rows));
    const int32_t row_pitch = 11;
    uint8_t* row_pixels = rows;
    std::memcpy(raw + offsetof(Wide, pitch), &row_pitch, sizeof(row_pitch));
    std::memcpy(raw + offsetof(Wide, pixels), &row_pixels, sizeof(row_pixels));
    raster::draw(
        raw,
        static_cast<uint32_t>(sizeof(frame)),
        wide_fields(),
        sample,
        kPacked,
        "A",
        0,
        0,
        kFg,
        kBg,
        kSkip,
        0
    );
    expect_sample(rows, row_pitch, 0, 0);
    OA_CHECK(rows[3] == kSentinel);
}

void test_signed_baseline_field() {
    // The baseline byte is not the one a packed font uses. A read of that
    // other byte would paint the row under y, not two rows under it.
    uint8_t font[] = {1, 0, 0, 'A', 10, 0, static_cast<uint8_t>(-1), 0, 0, 0, 1, 0x80};
    const raster::FontFields fields{0, 6, 3, 4, 2};
    uint8_t pixels[4 * 4];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 4, font, fields, "A", 0, 1, 0);
    OA_CHECK(at(pixels, 4, 0, 1) == kSentinel);
    OA_CHECK(at(pixels, 4, 0, 2) == kFg);
}

void test_stops_at_newline_and_nul() {
    const uint8_t font[] = {1, 0, 0, 'A', 8, 0, 12, 0, 2, 0xC0, 0, 0, 2, 0xC0};
    uint8_t pixels[8];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 8, font, kPacked, "A\nB", 0, 0, 0);
    OA_CHECK(pixels[0] == kFg);
    OA_CHECK(pixels[1] == kFg);
    OA_CHECK(pixels[2] == kSentinel);

    wipe(pixels, sizeof(pixels));
    const char text[] = {'A', '\0', 'B', '\0'};
    draw_narrow(pixels, 8, font, kPacked, text, 0, 0, 0);
    OA_CHECK(pixels[0] == kFg);
    OA_CHECK(pixels[2] == kSentinel);
}

void test_skips_without_advancing() {
    const uint8_t below[] = {1, 0, 0, 'B', 6, 0, 2, 0xC0};
    uint8_t pixels[4];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 4, below, kPacked, "AB", 0, 0, 0);
    OA_CHECK(pixels[0] == kFg);
    OA_CHECK(pixels[1] == kFg);

    // 'A' has a zero glyph offset, so 'B' starts in the same column.
    const uint8_t missing[] = {1, 0, 0, 'A', 0, 0, 8, 0, 2, 0xC0};
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 4, missing, kPacked, "AB", 0, 0, 0);
    OA_CHECK(pixels[0] == kFg);
    OA_CHECK(pixels[1] == kFg);
}

void test_transparent_colours() {
    const uint8_t font[] = {1, 0, 0, 'A', 6, 0, 3, 0xA0};
    uint8_t pixels[4];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 4, font, kPacked, "A", 0, 0, 0, kFg, kBg, kBg);
    OA_CHECK(pixels[0] == kFg);
    OA_CHECK(pixels[1] == kSentinel);
    OA_CHECK(pixels[2] == kFg);

    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 4, font, kPacked, "A", 0, 0, 0, kFg, kBg, kFg);
    OA_CHECK(pixels[0] == kSentinel);
    OA_CHECK(pixels[1] == kBg);
    OA_CHECK(pixels[2] == kSentinel);
}

void test_ninth_column_uses_the_next_byte() {
    const uint8_t font[] = {1, 0, 0, 'A', 6, 0, 9, 0xFF, 0x00};
    uint8_t pixels[12];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 12, font, kPacked, "A", 0, 0, 0);
    OA_CHECK(pixels[0] == kFg);
    OA_CHECK(pixels[7] == kFg);
    OA_CHECK(pixels[8] == kBg);
}

void test_zero_width() {
    uint8_t font[48]{};
    font[0] = 1;
    font[3] = 'A';
    font[4] = 10;
    font[6] = 43;
    font[10] = 0;
    font[11] = 0x80;
    font[42] = 0x01;
    font[43] = 1;
    font[44] = 0x00;
    uint8_t pixels[300];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 300, font, kPacked, "AB", 0, 0, 0);
    OA_CHECK(pixels[0] == kBg);
    OA_CHECK(pixels[255] == kFg);
    OA_CHECK(pixels[256] == kSentinel);
}

void test_zero_width_next_row() {
    uint8_t font[80]{};
    font[0] = 2;
    font[3] = 'A';
    font[4] = 10;
    font[10] = 0;
    font[11] = 0x80;
    font[42] = 0x01;
    font[43] = 0x80;
    uint8_t pixels[900];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 300, font, kPacked, "A", 0, 0, 0);
    OA_CHECK(at(pixels, 300, 0, 0) == kFg);
    OA_CHECK(at(pixels, 300, 255, 0) == kFg);
    OA_CHECK(at(pixels, 300, 0, 1) == kSentinel);
    OA_CHECK(at(pixels, 300, 256, 1) == kFg);
}

void test_zero_height_is_the_callers_count() {
    const uint8_t font[] = {0, 0, 0, 'A', 6, 0, 1, 0xE0};
    uint8_t pixels[4 * 260];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 4, font, kPacked, "A", 0, 0, 0);
    OA_CHECK(all_sentinel(pixels, sizeof(pixels)));

    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 4, font, kPacked, "A", 0, 0, 3);
    OA_CHECK(at(pixels, 4, 0, 0) == kFg);
    OA_CHECK(at(pixels, 4, 0, 1) == kFg);
    OA_CHECK(at(pixels, 4, 0, 2) == kFg);
    OA_CHECK(at(pixels, 4, 0, 3) == kSentinel);

    const uint8_t pair[] = {0, 0, 0, 'A', 10, 0, 14, 0, 0, 0, 3, 0xE0, 0, 0, 3, 0x80};
    uint8_t row[8];
    wipe(row, sizeof(row));
    draw_narrow(row, 8, pair, kPacked, "AB", 0, 0, 1);
    OA_CHECK(row[0] == kFg);
    OA_CHECK(row[1] == kFg);
    OA_CHECK(row[2] == kFg);
    OA_CHECK(row[3] == kFg);
    OA_CHECK(row[4] == kBg);
    OA_CHECK(row[5] == kBg);
}

void test_nonzero_height_ignores_the_count() {
    const uint8_t font[] = {2, 0, 0, 'A', 6, 0, 1, 0xC0};
    uint8_t pixels[4 * 48];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 4, font, kPacked, "A", 0, 0, 40);
    OA_CHECK(at(pixels, 4, 0, 0) == kFg);
    OA_CHECK(at(pixels, 4, 0, 1) == kFg);
    OA_CHECK(at(pixels, 4, 0, 2) == kSentinel);
    OA_CHECK(at(pixels, 4, 0, 39) == kSentinel);
}

void test_glyph_offset_high_byte() {
    uint8_t font[300]{};
    font[0] = 1;
    font[3] = 'A';
    font[4] = 0x00;
    font[5] = 0x01;
    font[256] = 1;
    font[257] = 0x80;
    uint8_t pixels[4];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 4, font, kPacked, "A", 0, 0, 0);
    OA_CHECK(pixels[0] == kFg);
}

void test_short_stride_skips() {
    const uint8_t font[] = {2, 0, 0, 'A', 6, 0, 3, 0xA8, 0x00};
    const raster::FontFields fields{0, 2, 3, 4, 1};
    uint8_t pixels[8 * 3];
    wipe(pixels, sizeof(pixels));
    draw_narrow(pixels, 8, font, fields, "A", 0, 0, 0);
    OA_CHECK(all_sentinel(pixels, sizeof(pixels)));
}

void test_short_or_empty_frame_draws_nothing() {
    const uint8_t font[] = {1, 0, 0, 'A', 6, 0, 1, 0x80};
    uint8_t pixels[8];
    wipe(pixels, sizeof(pixels));
    Narrow frame{pixels, 8};
    auto* raw = reinterpret_cast<uint8_t*>(&frame);
    const auto fields = narrow_fields();
    raster::draw(
        nullptr,
        static_cast<uint32_t>(sizeof(frame)),
        fields,
        font,
        kPacked,
        "A",
        0,
        0,
        kFg,
        kBg,
        kSkip,
        0
    );
    raster::draw(
        raw,
        static_cast<uint32_t>(sizeof(frame)),
        fields,
        nullptr,
        kPacked,
        "A",
        0,
        0,
        kFg,
        kBg,
        kSkip,
        0
    );
    raster::draw(
        raw,
        static_cast<uint32_t>(sizeof(frame)),
        fields,
        font,
        kPacked,
        nullptr,
        0,
        0,
        kFg,
        kBg,
        kSkip,
        0
    );
    const uint32_t short_pointer =
        static_cast<uint32_t>(offsetof(Narrow, pixels) + sizeof(void*) - 1);
    raster::draw(raw, short_pointer, fields, font, kPacked, "A", 0, 0, kFg, kBg, kSkip, 0);
    const uint32_t short_pitch = static_cast<uint32_t>(offsetof(Narrow, pitch) + 3);
    raster::draw(raw, short_pitch, fields, font, kPacked, "A", 0, 0, kFg, kBg, kSkip, 0);
    OA_CHECK(all_sentinel(pixels, sizeof(pixels)));

    raster::draw(
        raw,
        static_cast<uint32_t>(sizeof(frame)),
        fields,
        font,
        kPacked,
        "A",
        0,
        0,
        kFg,
        kBg,
        kSkip,
        0
    );
    OA_CHECK(pixels[0] == kFg);
}

} // namespace

int main() {
    test_packed_font_on_narrow_frame();
    test_pitch_is_read();
    test_wide_font_and_wide_frame();
    test_signed_baseline_field();
    test_stops_at_newline_and_nul();
    test_skips_without_advancing();
    test_transparent_colours();
    test_ninth_column_uses_the_next_byte();
    test_zero_width();
    test_zero_width_next_row();
    test_zero_height_is_the_callers_count();
    test_nonzero_height_ignores_the_count();
    test_glyph_offset_high_byte();
    test_short_stride_skips();
    test_short_or_empty_frame_draws_nothing();
    return oa::test::check_exit_status();
}
