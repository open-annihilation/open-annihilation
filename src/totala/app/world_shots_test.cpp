// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// World shots: the ticks that take a picture, the scale a small, a large and
// an over-large map is pictured at, the reduction of drawn map pixels into
// the picture, and the files' names and index lines.

#include "oa/app/world_shots.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

namespace shots = oa::app;

void a_tick_on_the_spacing_takes_a_picture() {
    OA_CHECK(shots::world_shot_due(18000, 18000));
    OA_CHECK(shots::world_shot_due(36000, 18000));
    OA_CHECK(!shots::world_shot_due(17999, 18000));
    // Tick 0 is before the first tick played, and no spacing takes none.
    OA_CHECK(!shots::world_shot_due(0, 18000));
    OA_CHECK(!shots::world_shot_due(18000, 0));
}

void a_map_within_the_longest_side_keeps_the_scale_asked() {
    OA_CHECK(shots::world_shot_scale_allowed(1));
    OA_CHECK(shots::world_shot_scale_allowed(8));
    OA_CHECK(!shots::world_shot_scale_allowed(0));
    OA_CHECK(!shots::world_shot_scale_allowed(3));
    OA_CHECK(!shots::world_shot_scale_allowed(16));
    OA_CHECK(shots::world_shot_fitted_scale(4096, 2048, 1) == 1);
    OA_CHECK(shots::world_shot_fitted_scale(4096, 2048, 2) == 2);
    OA_CHECK(shots::world_shot_fitted_scale(8192, 8192, 1) == 1);
    OA_CHECK(shots::world_shot_side(4096, 2) == 2048);
    // A last pixel that fewer map pixels are left for is counted.
    OA_CHECK(shots::world_shot_side(4100, 8) == 513);
    OA_CHECK(shots::world_shot_side(0, 2) == 0);
    OA_CHECK(shots::world_shot_side(16, 0) == 0);
}

void a_large_map_is_pictured_at_a_larger_scale() {
    // One map pixel past the longest side at scale 1 doubles the scale.
    OA_CHECK(shots::world_shot_fitted_scale(8193, 1024, 1) == 2);
    OA_CHECK(shots::world_shot_fitted_scale(1024, 16384, 1) == 2);
    OA_CHECK(shots::world_shot_fitted_scale(32768, 32768, 2) == 4);
    OA_CHECK(shots::world_shot_fitted_scale(65536, 65536, 1) == 8);
    // No scale brings this map within the longest side.
    OA_CHECK(shots::world_shot_fitted_scale(65537, 16, 8) == 0);
    OA_CHECK(shots::world_shot_fitted_scale(0, 1024, 2) == 0);
    OA_CHECK(shots::world_shot_fitted_scale(1024, 1024, 3) == 0);
}

void a_piece_is_reduced_to_the_mean_of_its_map_pixels() {
    // A piece of 5 by 3 map pixels at scale 2, placed 2 map pixels across
    // and 2 down a picture of 4 by 3: three picture pixels across, the last
    // of one map column, and two down, the last of one map row.
    constexpr int32_t piece_width = 5;
    constexpr int32_t piece_height = 3;
    std::vector<uint8_t> piece(static_cast<std::size_t>(piece_width * piece_height) * 3);
    for (int32_t row = 0; row < piece_height; ++row)
        for (int32_t column = 0; column < piece_width; ++column) {
            const std::size_t at = static_cast<std::size_t>(row * piece_width + column) * 3;
            piece[at] = static_cast<uint8_t>(10 * column);
            piece[at + 1] = static_cast<uint8_t>(100 * row);
            piece[at + 2] = static_cast<uint8_t>(column == 0 && row == 0 ? 3 : 0);
        }
    constexpr int32_t picture_width = 4;
    constexpr int32_t picture_height = 3;
    std::vector<uint8_t> picture(static_cast<std::size_t>(picture_width * picture_height) * 3, 255);
    OA_CHECK(
        shots::reduce_world_shot_piece(
            piece, piece_width, piece_height, 2, 2, 2, picture, picture_width, picture_height
        )
    );
    const auto pixel = [&picture](int32_t x, int32_t y) {
        const std::size_t at = static_cast<std::size_t>(y * picture_width + x) * 3;
        return std::array<int, 3>{picture[at], picture[at + 1], picture[at + 2]};
    };
    // Outside the piece the picture is left as it was.
    OA_CHECK((pixel(0, 0) == std::array<int, 3>{255, 255, 255}));
    OA_CHECK((pixel(0, 1) == std::array<int, 3>{255, 255, 255}));
    OA_CHECK((pixel(1, 0) == std::array<int, 3>{255, 255, 255}));
    // Columns 0 and 1 of rows 0 and 1: red (0+10+0+10)/4 = 5, green
    // (0+0+100+100)/4 = 50, blue 3/4 rounded to 1.
    OA_CHECK((pixel(1, 1) == std::array<int, 3>{5, 50, 1}));
    OA_CHECK((pixel(2, 1) == std::array<int, 3>{25, 50, 0}));
    // The last column alone, and the last row alone.
    OA_CHECK((pixel(3, 1) == std::array<int, 3>{40, 50, 0}));
    OA_CHECK((pixel(1, 2) == std::array<int, 3>{5, 200, 0}));
    OA_CHECK((pixel(3, 2) == std::array<int, 3>{40, 200, 0}));

    // Scale 1 copies the piece.
    std::vector<uint8_t> whole(piece.size(), 0);
    OA_CHECK(
        shots::reduce_world_shot_piece(
            piece, piece_width, piece_height, 0, 0, 1, whole, piece_width, piece_height
        )
    );
    OA_CHECK(whole == piece);
}

void a_piece_that_does_not_fit_is_refused() {
    std::vector<uint8_t> piece(4 * 4 * 3, 9);
    std::vector<uint8_t> picture(2 * 2 * 3, 7);
    const std::vector<uint8_t> untouched = picture;
    // Off a picture pixel, past the picture, and a buffer of another size.
    OA_CHECK(!shots::reduce_world_shot_piece(piece, 4, 4, 1, 0, 2, picture, 2, 2));
    OA_CHECK(!shots::reduce_world_shot_piece(piece, 4, 4, 2, 0, 2, picture, 2, 2));
    OA_CHECK(!shots::reduce_world_shot_piece(piece, 4, 3, 0, 0, 2, picture, 2, 2));
    OA_CHECK(!shots::reduce_world_shot_piece(piece, 4, 4, 0, 0, 2, picture, 2, 3));
    OA_CHECK(!shots::reduce_world_shot_piece(piece, 4, 4, 0, 0, 0, picture, 2, 2));
    OA_CHECK(picture == untouched);
    OA_CHECK(shots::reduce_world_shot_piece(piece, 4, 4, 0, 0, 2, picture, 2, 2));
    OA_CHECK(picture == std::vector<uint8_t>(2 * 2 * 3, 9));
}

void a_picture_is_named_by_its_tick_and_indexed() {
    OA_CHECK(shots::world_shot_file_name(18000) == "world-000018000.png");
    OA_CHECK(shots::world_shot_file_name(0) == "world-000000000.png");
    OA_CHECK(shots::world_shot_file_name(4294967295U) == "world-4294967295.png");
    OA_CHECK(shots::world_shot_index_name == "world-shots.jsonl");
    shots::WorldShot shot;
    shot.tick = 18000;
    shot.width = 2048;
    shot.height = 1024;
    shot.scale = 2;
    shot.map_x = 0;
    shot.map_z = 0;
    shot.map_width = 4096;
    shot.map_height = 2048;
    OA_CHECK(
        shots::world_shot_index_line(shot) ==
        "{\"tick\":18000,\"file\":\"world-000018000.png\",\"width\":2048,\"height\":1024,"
        "\"scale\":2,\"world\":{\"x\":0,\"z\":0,\"width\":4096,\"height\":2048}}"
    );
}

} // namespace

int main() {
    a_tick_on_the_spacing_takes_a_picture();
    a_map_within_the_longest_side_keeps_the_scale_asked();
    a_large_map_is_pictured_at_a_larger_scale();
    a_piece_is_reduced_to_the_mean_of_its_map_pixels();
    a_piece_that_does_not_fit_is_refused();
    a_picture_is_named_by_its_tick_and_indexed();
    return oa::test::check_exit_status();
}
