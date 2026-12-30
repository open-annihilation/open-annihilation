// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Repeat and Pause buttons made from a Cloak button, and the picture each
// state shows.

#include "factory_button_art.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string_view>
#include <vector>

namespace {

namespace gaf = oa::formats::gaf;
using oa::app::factory_button_picture;

// Palette entries: the face, the word, the rim, and a lamp in its three lights.
enum Ink : uint8_t { clear, face, word, rim, dark, lit, dim };

constexpr uint16_t cloak_width = 40;
constexpr uint16_t button_width = 24;
constexpr uint16_t rows = 9;
constexpr int first_lamp = 30;
constexpr int second_lamp = 34;
constexpr int right_edge = 38;

std::vector<uint8_t> palette() {
    std::vector<uint8_t> bytes(1024);
    const auto grey = [&](Ink ink, uint8_t level) {
        for (std::size_t i = 0; i < 3; ++i)
            bytes[std::size_t{ink} * 4 + i] = level;
    };
    grey(face, 60);
    grey(word, 230);
    grey(rim, 20);
    grey(dark, 10);
    grey(lit, 180);
    grey(dim, 90);
    return bytes;
}

// A 40 by 9 toggle: a word at its left, and two lamps with a rim round each.
gaf::Frame toggle(bool worded, Ink left, Ink right) {
    gaf::Frame frame;
    frame.width = cloak_width;
    frame.height = rows;
    frame.transparency_index = clear;
    frame.pixels.assign(std::size_t{cloak_width} * rows, face);
    frame.coverage.assign(frame.pixels.size(), 1);
    const auto paint = [&](int x, int y, Ink ink) {
        frame.pixels[static_cast<std::size_t>(y) * cloak_width + x] = ink;
    };
    for (int y = 0; y < rows; ++y) {
        for (int x = first_lamp - 2; x < right_edge; ++x)
            paint(x, y, rim);
        for (int x = 0; x < 2; ++x) {
            paint(first_lamp + x, y, left);
            paint(second_lamp + x, y, right);
        }
    }
    if (worded)
        for (int x = 5; x < 9; ++x)
            paint(x, 4, word);
    return frame;
}

gaf::Sequence cloak() {
    gaf::Sequence sequence;
    sequence.name = "ARMCLOAK";
    sequence.frames = {
        toggle(true, lit, dark),
        toggle(true, dark, lit),
        toggle(true, dim, dim),
        toggle(false, dark, dark)
    };
    return sequence;
}

std::optional<oa::present::CaptionLine> bar(std::string_view, int32_t) {
    return oa::present::CaptionLine{6, 3, std::vector<uint8_t>(18, 1)};
}

uint8_t pixel(const gaf::Frame& frame, int x, int y) {
    return frame.pixels[static_cast<std::size_t>(y) * frame.width + x];
}

void a_button_is_a_worded_face_with_one_lamp() {
    const auto colours = palette();
    const auto made =
        oa::app::make_factory_button("ARMREPEAT", cloak(), colours, button_width, "REPEAT", bar);
    OA_CHECK(made.has_value());
    OA_CHECK(made->name == "ARMREPEAT");
    OA_CHECK(made->frames.size() == oa::app::factory_button_pictures);
    // The face is 16 columns, the lamp 4 with its rim, the edge 4.
    constexpr int lamp = 18;
    const std::array<Ink, 3> lamps{dark, lit, dim};
    for (std::size_t state = 0; state < lamps.size(); ++state) {
        const auto& frame = made->frames[state * 2];
        OA_CHECK(frame.width == button_width && frame.height == rows);
        OA_CHECK(pixel(frame, lamp, 4) == lamps[state] && pixel(frame, lamp - 1, 4) == rim);
        OA_CHECK(pixel(frame, 9, 4) == word && pixel(frame, 0, 0) == face);
        OA_CHECK(made->frames[state * 2 + 1].pixels == frame.pixels);
    }
}

void art_drawn_another_way_makes_no_button() {
    const auto colours = palette();
    auto one_lamp = cloak();
    one_lamp.frames[1] = one_lamp.frames[0];
    OA_CHECK(!oa::app::make_factory_button("A", one_lamp, colours, button_width, "REPEAT", bar));
    auto short_art = cloak();
    short_art.frames.resize(3);
    OA_CHECK(!oa::app::make_factory_button("A", short_art, colours, button_width, "REPEAT", bar));
    OA_CHECK(!oa::app::make_factory_button("A", cloak(), colours, cloak_width, "REPEAT", bar));
}

void a_word_loses_repeated_rows_and_gains_gaps() {
    oa::formats::fnt::Font font;
    auto& glyph = font.glyphs['I'].emplace();
    glyph.width = 2;
    glyph.height = 13;
    glyph.coverage.assign(26, 0);
    for (std::size_t y = 1; y < 12; ++y)
        glyph.coverage[y * 2 + 1] = 1;
    const auto line = oa::app::button_line(font, "II");
    OA_CHECK(line && line->width == 6 && line->height == 9);
    OA_CHECK(line && line->alpha[0] == 0 && line->alpha[1] == 1 && line->alpha[2] == 0);
    OA_CHECK(!oa::app::button_line(font, "IX") && !oa::app::button_line(font, "\xC9"));
}

void each_state_has_its_picture_and_a_held_twin() {
    OA_CHECK(factory_button_picture(0, false, 6) == 0 && factory_button_picture(0, true, 6) == 1);
    OA_CHECK(factory_button_picture(1, false, 6) == 2 && factory_button_picture(2, true, 6) == 5);
    OA_CHECK(factory_button_picture(1, false, 2) == 1 && factory_button_picture(2, false, 3) == 2);
    OA_CHECK(factory_button_picture(2, false, 1) == 0);
}

} // namespace

int main() {
    a_button_is_a_worded_face_with_one_lamp();
    art_drawn_another_way_makes_no_button();
    a_word_loses_repeated_rows_and_gains_gaps();
    each_state_has_its_picture_and_a_held_twin();
    std::cout << "factory buttons checked\n";
    return oa::test::check_exit_status();
}
