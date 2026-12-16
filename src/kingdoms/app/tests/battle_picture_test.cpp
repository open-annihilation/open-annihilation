// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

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
