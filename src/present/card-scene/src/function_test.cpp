// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The function test a renderer passes before the card draws a battle on it.
#include "oa/present/card_scene/function_test.hpp"

#include "oa/present/card_scene/battle_stage.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace oa::app::card_scene {

namespace {

/// The edge of the page the Full function test draws, and of the target,
/// which holds the test's four batches: the page's level 0 at the top
/// left, the blended quad right of it, the page's level 1 enlarged below
/// it and the triangle over the rest.
constexpr uint32_t test_page_edge = 8;
constexpr uint32_t test_target_edge = 64;
/// Most a channel of the function test's blended quad may differ from the
/// blend computed exactly, and a channel of its level 1 drawn LINEAR from
/// the enlargement computed exactly: the renderer rounds its own way.
constexpr int test_blend_most_difference = 2;
/// The colour the function test clears its target to, and the alpha of the
/// quad it blends over it.
constexpr card::Colour test_clear_colour{0.2F, 0.4F, 0.6F, 1.0F};
constexpr float test_blend_alpha = 0.5F;
/// The corners of the function test's triangle, on whole pixels past the
/// page's and the blended quad's squares, with red at the first, green at
/// the second and blue at the third. The pixel at (test_centroid_x,
/// test_centroid_y) holds their centroid and is to show their mean, a
/// third of full in every channel, within test_centroid_most_difference:
/// the pixel's centre lies a sixth of a pixel from the centroid, so the
/// triangle's legs are long enough, 56 pixels, that the colours change by
/// under 2 levels over that, and a renderer that keeps whole levels, as
/// SDL's software renderer does, truncates one more at most.
constexpr std::array<std::array<float, 2>, 3> test_triangle{
    {{8.0F, 8.0F}, {64.0F, 8.0F}, {8.0F, 64.0F}}
};
constexpr uint32_t test_centroid_x = 26;
constexpr uint32_t test_centroid_y = 26;
constexpr int test_centroid_mean = 85;
constexpr int test_centroid_most_difference = 4;
/// Levels of the test page: level 0 and its exact box, level 1.
constexpr uint8_t test_page_levels = 2;
/// Channels of a texel the read-back compares: red, green and blue.
constexpr std::size_t compared_channels = 3;

/// Appends an untextured triangle, each corner in its own colour.
///
/// @param[in,out] frame the frame
/// @param corners the corners, in pixels of the target
/// @param colours the corners' colours
void append_triangle(
    card::CardFrame& frame,
    const std::array<std::array<float, 2>, 3>& corners,
    const std::array<card::Colour, 3>& colours
) {
    const auto first = static_cast<card::Index>(frame.vertices.size());
    for (std::size_t corner = 0; corner < corners.size(); ++corner)
        frame.vertices.push_back(
            {corners[corner][0], corners[corner][1], colours[corner], 0.0F, 0.0F}
        );
    frame.indices.push_back(first);
    frame.indices.push_back(first + 1);
    frame.indices.push_back(first + 2);
}

/// Returns a channel of a small picture enlarged twice as the card's LINEAR
/// sampling enlarges it: the pixel's centre lands a quarter of a texel
/// before the texel's centre or after it, and the two texels around it are
/// weighted by that quarter, clamped at the edge, rounded to the nearest.
///
/// @param texels the picture, texel_bytes a texel, row by row
/// @param edge the picture's texels a side
/// @param x the pixel's column in the enlargement, below 2 * edge
/// @param y the pixel's row in the enlargement
/// @param channel the channel
/// @return the level
[[nodiscard]] int enlarged_twice_linear(
    const uint8_t* texels, uint32_t edge, uint32_t x, uint32_t y, std::size_t channel
) {
    const auto last = static_cast<double>(edge - 1U);
    const auto axis = [&](uint32_t pixel, uint32_t& first, uint32_t& second, double& toward) {
        const double sample = std::clamp(static_cast<double>(pixel) / 2.0 - 0.25, 0.0, last);
        first = static_cast<uint32_t>(std::floor(sample));
        second = std::min(first + 1U, edge - 1U);
        toward = sample - static_cast<double>(first);
    };
    uint32_t x0 = 0;
    uint32_t x1 = 0;
    uint32_t y0 = 0;
    uint32_t y1 = 0;
    double fx = 0.0;
    double fy = 0.0;
    axis(x, x0, x1, fx);
    axis(y, y0, y1, fy);
    const auto at = [&](uint32_t tx, uint32_t ty) {
        return static_cast<double>(texels[(ty * edge + tx) * card::texel_bytes + channel]);
    };
    const double top = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * fx;
    const double bottom = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * fx;
    return static_cast<int>(std::lround(top + (bottom - top) * fy));
}

} // namespace

std::string
run_full_function_test(card::Executor& executor, SDL_Renderer* renderer, bool software_renderer) {
    card::PageDescription description;
    description.width = test_page_edge;
    description.height = test_page_edge;
    description.level_count = test_page_levels;
    const card::PageHandle page = executor.create_page(description);
    if (page == card::PageHandle{})
        return "the test page: " + executor.error();
    const card::TargetHandle target = executor.create_target(test_target_edge, test_target_edge, 1);
    if (target == card::TargetHandle{}) {
        executor.destroy_page(page);
        return "the test target: " + executor.error();
    }
    const auto finish = [&](std::string failure) {
        executor.destroy_target(target);
        executor.destroy_page(page);
        return failure;
    };
    // Level 0: a pattern of channels that differ in every texel; level 1 its
    // exact box.
    std::array<uint8_t, test_page_edge * test_page_edge * card::texel_bytes> level_0{};
    for (uint32_t y = 0; y < test_page_edge; ++y)
        for (uint32_t x = 0; x < test_page_edge; ++x) {
            uint8_t* texel = &level_0[(y * test_page_edge + x) * card::texel_bytes];
            texel[0] = static_cast<uint8_t>(x * 32U);
            texel[1] = static_cast<uint8_t>(y * 32U);
            texel[2] = static_cast<uint8_t>((x ^ y) * 16U + 8U);
            texel[3] = 255;
        }
    constexpr uint32_t half_edge = test_page_edge / 2;
    std::array<uint8_t, half_edge * half_edge * card::texel_bytes> level_1{};
    for (uint32_t y = 0; y < half_edge; ++y)
        for (uint32_t x = 0; x < half_edge; ++x)
            for (uint32_t channel = 0; channel < card::texel_bytes; ++channel) {
                const auto at = [&](uint32_t dx, uint32_t dy) {
                    return static_cast<uint32_t>(
                        level_0
                            [((2U * y + dy) * test_page_edge + 2U * x + dx) * card::texel_bytes +
                             channel]
                    );
                };
                level_1[(y * half_edge + x) * card::texel_bytes + channel] =
                    static_cast<uint8_t>((at(0, 0) + at(1, 0) + at(0, 1) + at(1, 1) + 2U) / 4U);
            }
    if (!executor.update_page(
            page, 0, nullptr, level_0.data(), test_page_edge * card::texel_bytes
        ) ||
        !executor.update_page(page, 1, nullptr, level_1.data(), half_edge * card::texel_bytes))
        return finish("filling the test page: " + executor.error());
    card::CardFrame frame;
    card::Batch clear;
    clear.operation = card::Operation::clear;
    clear.target = target;
    clear.colour = test_clear_colour;
    frame.batches.push_back(clear);
    // (i) The page 1:1 NEAREST, at the top left.
    card::Batch quad;
    quad.target = target;
    quad.page = page;
    quad.level = 0;
    quad.sampling = card::Sampling::nearest;
    quad.first_index = 0;
    card::append_quad(
        frame,
        0.0F,
        0.0F,
        static_cast<float>(test_page_edge),
        static_cast<float>(test_page_edge),
        0.0F,
        0.0F,
        1.0F,
        1.0F,
        card::Colour{}
    );
    quad.index_count = static_cast<uint32_t>(frame.indices.size());
    frame.batches.push_back(quad);
    // (iii) The blended quad, at the top right.
    card::Batch blended;
    blended.target = target;
    blended.blend = card::Blend::alpha;
    blended.first_index = static_cast<card::Index>(frame.indices.size());
    card::append_quad(
        frame,
        static_cast<float>(test_page_edge),
        0.0F,
        static_cast<float>(test_page_edge),
        static_cast<float>(test_page_edge),
        0.0F,
        0.0F,
        0.0F,
        0.0F,
        card::Colour{1.0F, 1.0F, 1.0F, test_blend_alpha}
    );
    blended.index_count = static_cast<uint32_t>(frame.indices.size()) - blended.first_index;
    frame.batches.push_back(blended);
    // (ii) Level 1 twice its size LINEAR, at the bottom left.
    card::Batch enlarged;
    enlarged.target = target;
    enlarged.page = page;
    enlarged.level = 1;
    enlarged.sampling = card::Sampling::linear;
    enlarged.first_index = static_cast<card::Index>(frame.indices.size());
    card::append_quad(
        frame,
        0.0F,
        static_cast<float>(test_page_edge),
        static_cast<float>(test_page_edge),
        static_cast<float>(test_page_edge),
        0.0F,
        0.0F,
        1.0F,
        1.0F,
        card::Colour{}
    );
    enlarged.index_count = static_cast<uint32_t>(frame.indices.size()) - enlarged.first_index;
    frame.batches.push_back(enlarged);
    // (iv) The triangle, over the rest of the target.
    card::Batch triangle;
    triangle.target = target;
    triangle.first_index = static_cast<card::Index>(frame.indices.size());
    append_triangle(
        frame,
        test_triangle,
        {card::Colour{1.0F, 0.0F, 0.0F, 1.0F},
         card::Colour{0.0F, 1.0F, 0.0F, 1.0F},
         card::Colour{0.0F, 0.0F, 1.0F, 1.0F}}
    );
    triangle.index_count = static_cast<uint32_t>(frame.indices.size()) - triangle.first_index;
    frame.batches.push_back(triangle);
    if (!executor.execute(frame, nullptr))
        return finish("the test frame: " + executor.error());
    // The target read back once: the page's texels, the enlargement, the
    // blend and the centroid.
    SDL_Texture* texture = executor.target_texture(target);
    if (texture == nullptr || !SDL_SetRenderTarget(renderer, texture))
        return finish(std::string("SDL_SetRenderTarget of the test target: ") + SDL_GetError());
    SDL_Surface* read = SDL_RenderReadPixels(renderer, nullptr);
    const bool back = SDL_SetRenderTarget(renderer, nullptr);
    SDL_Surface* pixels =
        read != nullptr ? SDL_ConvertSurface(read, SDL_PIXELFORMAT_RGBA32) : nullptr;
    SDL_DestroySurface(read);
    if (pixels == nullptr || !back) {
        SDL_DestroySurface(pixels);
        return finish(std::string("reading the test target back: ") + SDL_GetError());
    }
    std::string failure;
    const auto pixel = [&](uint32_t x, uint32_t y) {
        return static_cast<const uint8_t*>(pixels->pixels) +
               static_cast<std::ptrdiff_t>(y) * pixels->pitch +
               static_cast<std::ptrdiff_t>(x) * card::texel_bytes;
    };
    for (uint32_t y = 0; y < test_page_edge && failure.empty(); ++y)
        for (uint32_t x = 0; x < test_page_edge && failure.empty(); ++x)
            if (std::memcmp(
                    pixel(x, y),
                    &level_0[(y * test_page_edge + x) * card::texel_bytes],
                    compared_channels
                ) != 0)
                failure = "the page drawn 1:1 did not read back as its texels";
    // The enlargement: LINEAR within the tolerance, or NEAREST exactly where
    // the software renderer samples geometry so.
    bool linear_within = true;
    bool nearest_exact = true;
    for (uint32_t y = 0; y < test_page_edge; ++y)
        for (uint32_t x = 0; x < test_page_edge; ++x) {
            const uint8_t* shown = pixel(x, test_page_edge + y);
            const uint8_t* nearest = &level_1[((y / 2U) * half_edge + x / 2U) * card::texel_bytes];
            if (std::memcmp(shown, nearest, compared_channels) != 0)
                nearest_exact = false;
            for (std::size_t channel = 0; channel < compared_channels; ++channel)
                if (std::abs(
                        int{shown[channel]} -
                        enlarged_twice_linear(level_1.data(), half_edge, x, y, channel)
                    ) > test_blend_most_difference)
                    linear_within = false;
        }
    if (failure.empty() && !linear_within && !(software_renderer && nearest_exact))
        failure = "the page's level 1 drawn twice its size LINEAR did not read back as the "
                  "enlargement";
    const std::array<float, compared_channels> cleared{
        test_clear_colour.red, test_clear_colour.green, test_clear_colour.blue
    };
    for (uint32_t y = 0; y < test_page_edge && failure.empty(); ++y)
        for (uint32_t x = test_page_edge; x < 2U * test_page_edge && failure.empty(); ++x)
            for (std::size_t channel = 0; channel < compared_channels; ++channel) {
                const double expected =
                    255.0 * (test_blend_alpha + (1.0 - test_blend_alpha) * cleared[channel]);
                if (std::abs(static_cast<double>(pixel(x, y)[channel]) - expected) >
                    test_blend_most_difference) {
                    failure = "the quad at alpha one half did not read back as the blend";
                    break;
                }
            }
    if (failure.empty()) {
        const uint8_t* centroid = pixel(test_centroid_x, test_centroid_y);
        for (std::size_t channel = 0; channel < compared_channels; ++channel)
            if (std::abs(int{centroid[channel]} - test_centroid_mean) >
                test_centroid_most_difference) {
                failure = "the triangle's centroid pixel is not the mean of its corners' "
                          "colours: it read back " +
                          std::to_string(centroid[0]) + ", " + std::to_string(centroid[1]) + ", " +
                          std::to_string(centroid[2]);
                break;
            }
    }
    SDL_DestroySurface(pixels);
    return finish(failure);
}

} // namespace oa::app::card_scene
