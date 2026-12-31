// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The render corpus's rules (render_corpus_rules.hpp) over made-up
// frames: what each class of pixel is, what counts against each limit and
// ceiling, and the manifest's rows. The scenes themselves are drawn by the
// game (native-render-corpus).

#include "render_corpus_rules.hpp"

#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace corpus = oa::app::render_corpus;
using oa::app::WorldDrawKind;
using oa::ui::frontend_renderer::Surface;
using Colour = std::array<uint8_t, 3>;

constexpr int32_t kSide = 64;
constexpr corpus::FrameArea kField{0, 0, kSide, kSide};
constexpr Colour kGround{100, 100, 100};
constexpr Colour kLineColour{0, 255, 0};

/// Returns a square frame of one colour.
///
/// @param colour its colour
/// @return a kSide by kSide frame
[[nodiscard]] Surface frame_of(const Colour& colour) {
    Surface frame{kSide, kSide, {}};
    for (int32_t i = 0; i < kSide * kSide; ++i)
        frame.rgb.insert(frame.rgb.end(), colour.begin(), colour.end());
    return frame;
}

/// Returns a pixel's place in a frame or its flags, row by row.
///
/// @param x column
/// @param y row
/// @return the place
[[nodiscard]] constexpr std::size_t at(int32_t x, int32_t y) {
    return static_cast<std::size_t>(y) * kSide + static_cast<std::size_t>(x);
}

/// Sets a pixel of a frame.
///
/// @param[in,out] frame the frame
/// @param x column
/// @param y row
/// @param colour its colour
void put(Surface& frame, int32_t x, int32_t y, const Colour& colour) {
    for (std::size_t channel = 0; channel < colour.size(); ++channel)
        frame.rgb[at(x, y) * 3U + channel] = colour[channel];
}

/// Tells whether a call throws.
///
/// @param call the call
/// @return true when it throws a std::exception
[[nodiscard]] bool throws(const std::function<void()>& call) {
    try {
        call();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

/// Each class of pixel is marked where its draw lies, and not beside it.
void test_pixel_classes() {
    // One body pixel with its shadow to the right, over the key colour.
    constexpr Colour key{1, 2, 3};
    Surface bodies = frame_of(key);
    put(bodies, 10, 10, kGround);
    Surface with_shadows = bodies;
    put(with_shadows, 14, 10, {0, 0, 0});
    const auto models = corpus::mark_models(bodies, with_shadows, key);
    OA_CHECK(models[at(10, 10)] == corpus::kPixelMesh);
    OA_CHECK(models[at(12, 12)] == corpus::kPixelMesh);
    OA_CHECK(models[at(10, 13)] == corpus::kPixelOpaque);
    OA_CHECK(models[at(13, 11)] == corpus::kPixelBlend);
    OA_CHECK(models[at(16, 10)] == corpus::kPixelOpaque);

    oa::formats::gaf::RenderedFrame image;
    image.width = 4;
    image.height = 4;
    oa::app::WorldDrawList draws;
    const auto add_sprite = [&](WorldDrawKind kind, int32_t x, int32_t y, bool filtered) {
        oa::app::SpriteDraw sprite;
        sprite.frame = &image;
        sprite.place = {x, y};
        sprite.soft_effect = filtered;
        draws.sprites.push_back(sprite);
        oa::app::add_world_draw(draws, kind, draws.sprites.size() - 1);
    };
    add_sprite(WorldDrawKind::sprite, 20, 2, false);
    add_sprite(WorldDrawKind::sprite, 30, 2, true);
    add_sprite(WorldDrawKind::blended_sprite, 40, 2, false);
    add_sprite(WorldDrawKind::sprite, 4, 36, false); // meets the fog cell below
    oa::app::add_world_line(draws, {50, 20, 58, 22, kLineColour});
    draws.lenses.push_back({40, 40});
    oa::app::add_world_draw(draws, WorldDrawKind::lens, 0);
    // One fog cell partly out of sight, its tile on rows 47 to 63.
    oa::present::world_renderer::FogGrid fog;
    fog.width = 1;
    fog.height = 1;
    fog.offset_z = 40;
    fog.tiles.assign(1, {});
    fog.tiles[0].unseen = 0x5U;

    const auto flags = corpus::classify_battlefield_pixels(draws, fog, kField, models);
    OA_CHECK(flags[at(10, 10)] == corpus::kPixelMesh);
    OA_CHECK(flags[at(21, 3)] == corpus::kPixelOpaque);
    OA_CHECK(flags[at(31, 3)] == corpus::kPixelBlend);
    OA_CHECK(flags[at(41, 3)] == corpus::kPixelBlend);
    OA_CHECK(flags[at(5, 36)] == corpus::kPixelBlend);
    OA_CHECK(flags[at(5, 50)] == corpus::kPixelBlend);
    OA_CHECK(flags[at(50, 20)] == corpus::kPixelLine);
    OA_CHECK(flags[at(58, 22)] == corpus::kPixelLine);
    OA_CHECK(flags[at(50, 23)] == corpus::kPixelOpaque);
    OA_CHECK(flags[at(40, 40)] == corpus::kPixelMesh);
    OA_CHECK(throws([&] {
        static_cast<void>(corpus::classify_battlefield_pixels(draws, fog, kField, {}));
    }));
}

/// Each class of pixel is counted by its own rule, 2 levels within it and 3 over.
void test_counts() {
    Surface software = frame_of(kGround);
    Surface full = software;
    std::vector<uint8_t> flags(at(0, kSide), corpus::kPixelOpaque);
    const auto differ = [&](int32_t x, int32_t y, uint8_t kind, uint8_t levels) {
        flags[at(x, y)] = kind;
        put(software, x, y, {100, 100, static_cast<uint8_t>(100 + levels)});
    };
    // With the camera at column 16, columns 15 and 16 lie on a tile seam.
    put(software, 5, 5, {101, 100, 100});
    differ(16, 5, corpus::kPixelOpaque, 1);
    differ(5, 8, corpus::kPixelMesh, 2);
    differ(5, 11, corpus::kPixelMesh, 3);
    differ(15, 11, corpus::kPixelMesh, 3);
    // Moved one pixel: still over the limit, and only the reported figure says so.
    differ(5, 14, corpus::kPixelMesh, 50);
    put(full, 6, 14, {100, 100, 150});
    flags[at(6, 14)] = corpus::kPixelMesh;
    differ(5, 20, corpus::kPixelBlend, 2);
    // 103 is a palette entry that 101 or more rounds to; 140 is no such entry.
    differ(5, 23, corpus::kPixelBlend, 3);
    differ(5, 26, corpus::kPixelBlend, 40);
    // 140 is the entry nearest to 122, 3 levels from 119, and to nothing nearer.
    differ(5, 36, corpus::kPixelBlend, 40);
    put(full, 5, 36, {100, 100, 119});
    // A line moved one pixel, one the Full 3D frame lacks, and one hidden in
    // both frames by a picture that differs.
    flags[at(5, 40)] = corpus::kPixelLine;
    put(software, 5, 40, kLineColour);
    put(full, 6, 40, kLineColour);
    flags[at(5, 44)] = corpus::kPixelLine;
    put(software, 5, 44, kLineColour);
    differ(5, 48, corpus::kPixelLine, 3);

    oa::PaletteBytes palette{};
    constexpr std::array<uint8_t, 4> blues{100, 103, 140, 250};
    for (std::size_t entry = 0; entry < palette.size() / 4U; ++entry) {
        palette[entry * 4U] = 100;
        palette[entry * 4U + 1U] = 100;
        palette[entry * 4U + 2U] = blues[entry % blues.size()];
    }
    const std::array<Colour, 1> lines{kLineColour};
    const auto compare = [&](std::span<const uint8_t> kinds, int most_levels) {
        return corpus::compare_corpus_frames(
            software, full, kField, 16, 0, kinds, palette, lines, most_levels
        );
    };
    const auto found = compare(flags, corpus::kMaxChannelDiff);
    OA_CHECK(found.max_channel_diff == corpus::kMaxChannelDiff);
    OA_CHECK(found.opaque_mismatches == 3U);
    OA_CHECK(found.seam_mismatches == 1U);
    OA_CHECK(found.mesh_over == 4U);
    OA_CHECK(found.mesh_seam_over == 1U);
    OA_CHECK(found.mesh_over_outside_one_px == 2U);
    OA_CHECK(found.mesh_share() == 4.0 / 4096.0);
    OA_CHECK(found.blend_over == 3U);
    OA_CHECK(found.blend_unmatched == 2U);
    OA_CHECK(found.line_over == 3U);
    OA_CHECK(found.line_uncovered == 1U);
    OA_CHECK(throws([&] { static_cast<void>(compare({}, corpus::kMaxChannelDiff)); }));

    // A card's frame may be 3 levels away. Pixels further off still count, and
    // so does every opaque pixel that differs at all.
    differ(5, 30, corpus::kPixelMesh, 4);
    differ(5, 33, corpus::kPixelBlend, 4);
    const auto card = compare(flags, corpus::kMaxCardChannelDiff);
    OA_CHECK(card.max_channel_diff == corpus::kMaxCardChannelDiff);
    OA_CHECK(card.opaque_mismatches == 3U && card.seam_mismatches == 1U);
    OA_CHECK(card.mesh_over == 3U && card.mesh_seam_over == 0U);
    OA_CHECK(card.blend_over == 3U);
    OA_CHECK(card.blend_unmatched == 2U);
    OA_CHECK(card.line_over == 3U && card.line_uncovered == 1U);
}

/// SSIM is 1 for equal frames and, for two flat greys, its luminance term alone.
void test_ssim() {
    const Surface dark = frame_of({10, 10, 10});
    const Surface light = frame_of({20, 20, 20});
    OA_CHECK(corpus::luminance_ssim(dark, dark, kField) == 1.0);
    // (2 * 10 * 20 + 6.5025) / (10 * 10 + 20 * 20 + 6.5025)
    const double flat = corpus::luminance_ssim(dark, light, kField);
    OA_CHECK(flat > 0.80256 && flat < 0.80257);
    // Stripes across against stripes down share no structure.
    Surface across = dark;
    Surface down = dark;
    for (int32_t y = 0; y < kSide; ++y)
        for (int32_t x = 0; x < kSide; ++x) {
            put(across, x, y, y % 2 != 0 ? kGround : Colour{});
            put(down, x, y, x % 2 != 0 ? kGround : Colour{});
        }
    OA_CHECK(corpus::luminance_ssim(across, down, kField) < 0.02);
}

/// Every limit and every ceiling fails alone, one past what it allows.
void test_limits() {
    corpus::SceneCeilings ceilings;
    ceilings.mesh_over = 50;
    ceilings.mesh_seam_over = 6;
    ceilings.blend_over = 7;
    ceilings.blend_unmatched = 3;
    ceilings.line_over = 4;
    corpus::FrameComparison good;
    good.battlefield_pixels = 10000;
    good.mesh_over = 50; // 0.5% of the battlefield
    good.mesh_seam_over = 6;
    good.blend_over = 7;
    good.blend_unmatched = 3;
    good.line_over = 4;
    good.battlefield_ssim = 0.985;
    good.whole_frame_ssim = 0.985;
    OA_CHECK(corpus::check_limits(good, ceilings).empty());

    const auto fails = [&](const std::function<void(corpus::FrameComparison&)>& change,
                           std::string_view reason) {
        corpus::FrameComparison changed = good;
        change(changed);
        const auto failures = corpus::check_limits(changed, ceilings);
        return failures.size() == 1U && failures.front().starts_with(reason);
    };
    OA_CHECK(fails([](auto& c) { c.opaque_mismatches = 1; }, "terrain and opaque sprites that"));
    OA_CHECK(fails([](auto& c) { c.seam_mismatches = 1; }, "terrain and opaque sprites that"));
    OA_CHECK(fails([](auto& c) { c.line_uncovered = 1; }, "lines not covered"));
    OA_CHECK(fails([](auto& c) { c.line_over = 5; }, "lines over 2 levels"));
    OA_CHECK(fails([](auto& c) { c.mesh_seam_over = 7; }, "meshes over 2 levels on a tile seam"));
    OA_CHECK(fails([](auto& c) { c.blend_over = 8; }, "blends over 2 levels"));
    OA_CHECK(fails([](auto& c) { c.blend_unmatched = 4; }, "blends over 2 levels and not"));
    OA_CHECK(fails([](auto& c) { c.battlefield_ssim = 0.9849; }, "battlefield luminance"));
    OA_CHECK(fails([](auto& c) { c.whole_frame_ssim = 0.9849; }, "whole-frame luminance"));

    // The reason names the levels the frame was held to.
    corpus::FrameComparison card = good;
    card.max_channel_diff = corpus::kMaxCardChannelDiff;
    card.mesh_seam_over = 7;
    const auto card_failures = corpus::check_limits(card, ceilings);
    OA_CHECK(
        card_failures.size() == 1U && card_failures.front().starts_with("meshes over 3 levels")
    );

    // One mesh pixel more passes the ceiling and the share, whose ceiling
    // cannot be raised past it without saying so.
    corpus::FrameComparison more = good;
    more.mesh_over = 51;
    OA_CHECK(corpus::check_limits(more, ceilings).size() == 2U);
    ceilings.mesh_over = 51;
    OA_CHECK(corpus::check_limits(more, ceilings).size() == 1U);
    ceilings.mesh_share_over = true;
    OA_CHECK(corpus::check_limits(more, ceilings).empty());
}

/// The manifest gives back the row written, and refuses rows it cannot read.
///
/// @param folder a scratch folder
void test_manifest(const std::filesystem::path& folder) {
    const std::filesystem::path file = folder / "scenes.tsv";
    const auto load = [&](const std::string& rows) {
        std::ofstream(file, std::ios::binary)
            << "# comment\n\nscene" << std::string(12, '\t') << "\n"
            << rows << "\n";
        return corpus::load_pinned_scenes(file);
    };
    const std::string text = "shore\t640\t480\t35\t0123\tab\tcd\t9\tover\t8\t7\t6\t5";
    const auto rows = load(text);
    OA_CHECK(rows.size() == 1U);
    if (rows.size() == 1U) {
        const auto& row = rows.front();
        OA_CHECK(row.scene == "shore" && row.width == 640 && row.height == 480 && row.tick == 35U);
        OA_CHECK(row.world_hash == "0123" && row.software_sha256 == "ab");
        OA_CHECK(row.full_software_sha256 == "cd");
        OA_CHECK(row.ceilings.mesh_over == 9U && row.ceilings.mesh_share_over);
        OA_CHECK(row.ceilings.mesh_seam_over == 8U);
        OA_CHECK(row.ceilings.blend_over == 7U && row.ceilings.blend_unmatched == 6U);
        OA_CHECK(row.ceilings.line_over == 5U);
        OA_CHECK(corpus::manifest_row(row) == text);
    }
    OA_CHECK(throws([&] { static_cast<void>(load("shore\t640")); }));
    OA_CHECK(throws([&] {
        static_cast<void>(load("shore\t640\t480\t35x\t0123\tab\tcd\t9\tover\t8\t7\t6\t5"));
    }));
    OA_CHECK(throws([&] {
        static_cast<void>(load("shore\t640\t480\t35\t0123\tab\tcd\t9\tmaybe\t8\t7\t6\t5"));
    }));
    OA_CHECK(throws([&] {
        static_cast<void>(corpus::load_pinned_scenes(folder / "missing.tsv"));
    }));
}

} // namespace

int main() {
    test_pixel_classes();
    test_counts();
    test_ssim();
    test_limits();
    const std::filesystem::path folder = oa::test::make_scratch_directory("render-corpus");
    test_manifest(folder);
    std::filesystem::remove_all(folder);
    return oa::test::check_exit_status();
}
