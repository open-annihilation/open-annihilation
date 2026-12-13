// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Palette tables: a file of the wrong size changes nothing, a version-5
// picture yields its colour map, and the underwater stand-in is the colour
// shifted toward blue.

#include "oa/formats/palette_sets.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace {

using oa::formats::palette_sets::Palette;
using oa::formats::palette_sets::TableFiles;
using oa::formats::palette_sets::TableKind;
using oa::formats::palette_sets::alpha_bytes;
using oa::formats::palette_sets::blue_bytes;
using oa::formats::palette_sets::build_tables;
using oa::formats::palette_sets::color_count;
using oa::formats::palette_sets::gray_bytes;
using oa::formats::palette_sets::light_bytes;
using oa::formats::palette_sets::load_tables;
using oa::formats::palette_sets::palette_bytes;
using oa::formats::palette_sets::palette_from_picture;
using oa::formats::palette_sets::shade_bytes;
using oa::formats::palette_sets::table_bytes;

bool same(std::span<const uint8_t> left, std::span<const uint8_t> right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin());
}

void sizes() {
    OA_CHECK(table_bytes(TableKind::alpha) == alpha_bytes);
    OA_CHECK(table_bytes(TableKind::shade) == shade_bytes);
    OA_CHECK(table_bytes(TableKind::light) == light_bytes);
    OA_CHECK(table_bytes(TableKind::gray) == gray_bytes);
    OA_CHECK(table_bytes(TableKind::blue) == blue_bytes);
}

void empty_files_leave_every_table_absent() {
    const auto loaded = load_tables({});
    OA_CHECK(loaded.ok());
    OA_CHECK(loaded.value->alpha.empty());
    OA_CHECK(loaded.value->shade.empty());
    OA_CHECK(loaded.value->light.empty());
    OA_CHECK(loaded.value->gray.empty());
    OA_CHECK(loaded.value->blue.empty());
}

void one_wrong_size_copies_nothing() {
    const std::array<uint8_t, gray_bytes> gray{};
    const std::vector<uint8_t> short_blue(blue_bytes - 1, 1);
    TableFiles files;
    files.gray = gray;
    files.blue = short_blue;
    const auto loaded = load_tables(files);
    OA_CHECK(!loaded.ok());
    OA_CHECK(loaded.error.code == oa::base::bytes::DecodeCode::malformed);
    OA_CHECK(!loaded.value.has_value());
}

void exact_files_are_copied() {
    std::vector<uint8_t> gray(gray_bytes);
    std::vector<uint8_t> blue(blue_bytes);
    for (std::size_t index = 0; index < gray_bytes; ++index)
        gray[index] = static_cast<uint8_t>(index);
    for (std::size_t index = 0; index < blue_bytes; ++index)
        blue[index] = static_cast<uint8_t>(255 - index);
    TableFiles files;
    files.gray = gray;
    files.blue = blue;
    const auto loaded = load_tables(files);
    OA_CHECK(loaded.ok());
    OA_CHECK(loaded.value->alpha.empty());
    OA_CHECK(same(loaded.value->gray, gray));
    OA_CHECK(same(loaded.value->blue, blue));
}

void picture_rejections() {
    const std::vector<uint8_t> short_header(100, 0);
    const auto truncated = palette_from_picture(short_header);
    OA_CHECK(!truncated.ok());
    OA_CHECK(truncated.error.code == oa::base::bytes::DecodeCode::truncated);

    std::vector<uint8_t> marked(768, 0);
    marked[0] = 0x0B;
    marked[1] = 5;
    const auto signature = palette_from_picture(marked);
    OA_CHECK(!signature.ok());
    OA_CHECK(signature.error.code == oa::base::bytes::DecodeCode::bad_signature);

    marked[0] = 0x0A;
    marked[1] = 4;
    const auto version = palette_from_picture(marked);
    OA_CHECK(!version.ok());
    OA_CHECK(version.error.code == oa::base::bytes::DecodeCode::unsupported_version);

    std::vector<uint8_t> no_map(200, 0);
    no_map[0] = 0x0A;
    no_map[1] = 5;
    const auto map = palette_from_picture(no_map);
    OA_CHECK(!map.ok());
    OA_CHECK(map.error.code == oa::base::bytes::DecodeCode::truncated);
}

void picture_keeps_the_trailing_colours() {
    std::vector<uint8_t> picture(900, 0x11);
    picture[0] = 0x0A;
    picture[1] = 5;
    uint8_t* map = picture.data() + picture.size() - 768;
    for (std::size_t index = 0; index < color_count; ++index) {
        map[index * 3] = static_cast<uint8_t>(index);
        map[index * 3 + 1] = static_cast<uint8_t>(index / 2);
        map[index * 3 + 2] = 9;
    }
    const auto palette = palette_from_picture(picture);
    OA_CHECK(palette.ok());
    OA_CHECK(palette.value->at(0) == 0);
    OA_CHECK(palette.value->at(1) == 0);
    OA_CHECK(palette.value->at(2) == 9);
    OA_CHECK(palette.value->at(3) == 0);
    OA_CHECK(palette.value->at(4) == 1);
    OA_CHECK(palette.value->at(palette_bytes - 2) == 9);
    OA_CHECK(palette.value->at(palette_bytes - 1) == 0);
}

void wrong_palette_is_rejected() {
    const std::array<uint8_t, 16> short_palette{};
    const auto built = build_tables(short_palette);
    OA_CHECK(!built.ok());
    OA_CHECK(built.error.code == oa::base::bytes::DecodeCode::malformed);
}

void fourth_byte_and_blend_diagonal() {
    Palette palette{};
    palette[0] = 12;
    palette[1] = 28;
    palette[2] = 63;
    palette[4] = 10;
    palette[5] = 10;
    palette[6] = 80;
    palette[7] = 0xAB;
    for (std::size_t index = 2; index < color_count; ++index) {
        palette[index * 4] = 255;
        palette[index * 4 + 1] = 255;
        palette[index * 4 + 2] = 255;
    }
    const auto built = build_tables(palette);
    OA_CHECK(built.ok());
    OA_CHECK(built.value->blue[1] == 0);
    for (std::size_t index = 0; index < color_count; ++index)
        OA_CHECK(built.value->alpha[index * color_count + index] == index);

    Palette ignored = palette;
    for (std::size_t index = 0; index < color_count; ++index)
        ignored[index * 4 + 3] = static_cast<uint8_t>(index);
    const auto again = build_tables(ignored);
    OA_CHECK(again.ok());
    OA_CHECK(same(again.value->gray, built.value->gray));
    OA_CHECK(same(again.value->blue, built.value->blue));
    OA_CHECK(same(again.value->shade, built.value->shade));
}

} // namespace

int main() {
    sizes();
    empty_files_leave_every_table_absent();
    one_wrong_size_copies_nothing();
    exact_files_are_copied();
    picture_rejections();
    picture_keeps_the_trailing_colours();
    wrong_palette_is_rejected();
    fourth_byte_and_blend_diagonal();
    return oa::test::check_exit_status();
}
