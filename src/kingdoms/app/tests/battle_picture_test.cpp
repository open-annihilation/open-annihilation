// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "input_script.hpp"
#include "match_keys.hpp"
#include "terrain.hpp"
#include "oa/base/bytes.hpp"
#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <iostream>
#include <string_view>

namespace {

/// At the end of this move a mixed sight cell crosses the upper right of the
/// commander's rectangular picture, clear of the actual posed faces.
void inspect_battle(
    void* context, const oa::app::GroundView& view, std::span<uint32_t> pixels, std::ostream&
) {
    *static_cast<bool*>(context) = true;
    view.software(view.context, pixels);
    std::vector<uint32_t> page(pixels.size());
    std::vector<oa::app::GroundMaterial> materials;
    view.finish(view.context, page, {.standing = &materials});
    size_t corners = 0, standing = 0;
    bool textured = false;
    for (const auto& m : materials) {
        OA_CHECK(m.pixels.size() == static_cast<size_t>(m.width) * m.height);
        OA_CHECK(m.triangles.size() % 3 == 0);
        if (m.triangles.empty()) {
            ++standing;
            continue;
        }
        corners += m.triangles.size();
        textured |= m.pixels.size() > 1;
        for (const auto& v : m.triangles) {
            OA_CHECK(v.u >= 0 && v.u < static_cast<float>(m.width));
            OA_CHECK(v.v >= 0 && v.v < static_cast<float>(m.height));
            const float y = v.z - v.elevation * 0.5F;
            OA_CHECK(v.x >= 0 && v.x < static_cast<float>(view.window->width));
            OA_CHECK(y >= 0 && y < static_cast<float>(view.window->height));
        }
    }
    OA_CHECK(standing == 3);
    OA_CHECK(corners == 241 * 3);
    OA_CHECK(textured);
    OA_CHECK(std::any_of(materials.begin(), materials.end(), [](const auto& m) {
        return !m.triangles.empty() &&
               std::any_of(m.pixels.begin(), m.pixels.end(), [](uint32_t colour) {
                   return (colour >> 24) != 0;
               });
    }));
}

/// Hash the displayed samples in BGRA order on every host.
void check_colours(std::span<const uint32_t> pixels, std::string_view expected) {
    std::vector<uint8_t> samples(pixels.size_bytes());
    for (size_t i = 0; i < pixels.size(); ++i)
        oa::base::bytes::store_le32(samples.data() + i * sizeof(uint32_t), pixels[i]);
    OA_CHECK(oa::base::sha256::digest_of(samples) == oa::base::sha256::parse_hex(expected));
}

/// Inspect the flight and fire layers before the two unit plates.
template <bool burning>
void inspect_gate(
    void* context, const oa::app::GroundView& view, std::span<uint32_t> pixels, std::ostream&
) {
    *static_cast<bool*>(context) = true;
    view.software(view.context, pixels);
    std::vector<uint32_t> page(pixels.size());
    std::vector<oa::app::GroundMaterial> materials;
    std::vector<oa::app::GroundLabel> labels;
    view.finish(view.context, page, {.standing = &materials, .labels = &labels});
    OA_CHECK(labels.size() == 4);
    if (labels.size() != 4)
        return;
    const auto check_layer = [&](size_t index,
                                 int x,
                                 int elevation,
                                 int z,
                                 int left,
                                 int top,
                                 unsigned width,
                                 unsigned height,
                                 int covered,
                                 unsigned alpha = 255) {
        const auto& label = labels[index];
        OA_CHECK(label.x == x && label.elevation == elevation && label.z == z);
        const auto& m = label.picture;
        OA_CHECK(m.left == left && m.top == top && m.width == width && m.height == height);
        OA_CHECK(std::count_if(m.pixels.begin(), m.pixels.end(), [](auto c) {
                     return c != 0;
                 }) == covered);
        OA_CHECK(std::all_of(m.pixels.begin(), m.pixels.end(), [alpha](auto c) {
            return !c || (c >> 24) == alpha;
        }));
    };
    // Check the full software frame, the ground draws isolated on black,
    // then the sight-shaded pictures in submission order. Equal coverage
    // alone would miss a flame blended twice or a damaged bar still green.
    constexpr std::string_view flight[]{
        "790f8eb12f9992e58d5a8fe96c994a776f0f5f3ab89daf04a5865d13602edb24",
        "08bc02a1dfd8c428818f5b022c5737723b33deb7a5c84c3b8eb480df379e60a1",
        "c0f9686bf95218946ad78ed8cc7123572044a7b7f9643afcef30ad3dc6cdf12d",
        "cc7861fdfa20d12c14e20d7efc92b2f5b15d66d5c3ae23749e1bf6e7dd116326",
        "390f74760e1888db72f6c64d87939b2aec23b0b644de1279626eae4b4abc85e8",
        "ffb7ad5bb5fefa4b74a25ae01d3cb157025a21e9c30e6b4f8316cef6aabe6ff3"
    };
    constexpr std::string_view fire[]{
        "cdf43a9e2fbf37e05c2b1755d19150027dc81420655175b6aea8900807707cf7",
        "8f9fa03be0b450ee8c734a758933ad4e558e62f7c8447fdab36dc9c649b410a5",
        "6a434327ff37ac7965c4d6d251ea2b0fc4085350f745f3deef9b7ecbfdef565a",
        "3e68d72ed3df1bb7fdce4f5cf8cdcb823fd51c473bd2d1921e1520121a7abc27",
        "390f74760e1888db72f6c64d87939b2aec23b0b644de1279626eae4b4abc85e8",
        "720bbe478f3d71e5adebefe318310bb63af79c0fefca51d542e4b137081425d3"
    };
    const auto& colours = burning ? fire : flight;
    check_colours(pixels, colours[0]);
    check_colours(page, colours[1]);
    for (size_t i = 0; i < labels.size(); ++i)
        check_colours(labels[i].picture.pixels, colours[i + 2]);
    if constexpr (burning) {
        // Each tower has a separate half-blended flame.
        check_layer(0, 2163, 161, 558, 153, 99, 19, 56, 575, 128);
        check_layer(1, 2354, 184, 570, 350, 116, 10, 36, 198, 128);
    } else {
        // The flight picture and glow share a world point.
        check_layer(0, 2181, 82, 583, 163, 195, 37, 38, 251);
        check_layer(1, 2181, 82, 583, 171, 193, 21, 30, 318);
    }
    check_layer(2, 2391, 63, 575, 375, 224, 32, 5, 160);
    check_layer(3, 2256, 63, 576, 240, 225, 32, 5, 160);
}

} // namespace

int main() {
    using namespace oa::kingdoms;
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("battle picture"));
    store.discover(oa::kingdoms_discovery_plan());
    app::BattleKeyboard keyboard{};
    bool inspected = false, completed = false;
    app::GroundPicture picture{{&inspected, inspect_battle, true}};
    std::optional<present::surface::Frame> frame{std::in_place, 640, 480};
    std::string report;
    const auto problem = app::check_terrain(
        keyboard,
        store,
        "Alkhest Quadrille",
        true,
        100,
        frame,
        report,
        completed,
        7,
        {},
        nullptr,
        true,
        &picture
    );
    if (!problem.empty())
        std::cerr << problem << '\n';
    OA_CHECK(problem.empty());
    OA_CHECK(completed && inspected);
    OA_CHECK(report.find("Mixed shroud cells: 58.") != std::string::npos);
    OA_CHECK(frame && frame->width() == 640 && frame->height() == 480);

    const app::MatchMove orders[]{
        {1, 54, 154, 164},
        {1280, 54, 154, 135},
        {1610, 54, 162, 131},
        {1770, 54, 162, 36},
        {2810, 54, 151, 36},
        {2960, 54, 141, 36, "ARANGATE"}
    };
    picture.moves = orders;
    picture.view_unit = 75;
    picture.show_damage = true;
    for (const bool burning : {false, true}) {
        inspected = completed = false;
        picture.presenter.draw = burning ? inspect_gate<true> : inspect_gate<false>;
        frame.emplace(640, 480);
        const auto siege = app::check_terrain(
            keyboard,
            store,
            "Inner Circle",
            true,
            burning ? 4750 : 4500,
            frame,
            report,
            completed,
            7,
            {},
            nullptr,
            false,
            &picture
        );
        if (!siege.empty())
            std::cerr << siege << '\n';
        OA_CHECK(siege.empty());
        OA_CHECK(completed && inspected);
    }

    // Without a resolution the larger map view has no desktop. The loading
    // dialog must not silently select its own smaller battle layout.
    frame.reset();
    completed = false;
    const auto start = app::check_terrain(
        keyboard, store, "Abnar's Terrace", true, 0, frame, report, completed, 7
    );
    if (!start.empty())
        std::cerr << start << '\n';
    OA_CHECK(start.empty() && !completed);
    OA_CHECK(report.find("Pending: refresh_ingame_desktop") != std::string::npos);
    OA_CHECK(report.find("Ground textures only. Battle view not drawn.") != std::string::npos);
    OA_CHECK(frame && frame->width() == 1280 && frame->height() == 960);
    OA_CHECK(report.find("Play area: 1152x912 pixels.") != std::string::npos);
    return oa::test::check_exit_status();
}
