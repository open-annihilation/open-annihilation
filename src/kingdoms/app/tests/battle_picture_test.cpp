// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "input_script.hpp"
#include "match_keys.hpp"
#include "terrain.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <iostream>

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
