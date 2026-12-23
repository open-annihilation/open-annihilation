// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A battle that draws no picture still turns the models of the units in view.
// A shot aims at its target's points as they were last posed, so a model left
// at an old heading sends the shot somewhere else.

#include "match_setup.hpp"
#include "match_state.hpp"

#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using match_calls::Setup;
namespace model = present::model;

constexpr int32_t one = 1 << 16;
constexpr int32_t reach = 100 * one;
constexpr uint16_t quarter_turn = 0x4000;
constexpr oa_ref32 node_key = 1, vertex_key = 2;
/// The drawn rows start 32 above the view, so these reach four rows into it.
constexpr int32_t drawn_rows = 36;

/// Slot 0 is no unit.
enum : size_t { none, viewed, out_of_view, below_view, dead, without_script, unit_count };

/// Five units turned a quarter since their one-point models were last posed.
struct Models {
    std::array<model::ModelState, unit_count> states{};
    KingdomsModelNode node{};
    KingdomsPoint ahead{0, 0, reach};

    [[nodiscard]] const KingdomsPoint& point(size_t unit) const {
        return states.at(unit).points.at(vertex_key)[0];
    }
};

void test_units_in_view_are_posed() {
    oa::AssetStore artwork{std::filesystem::path{"."}};
    auto state = std::make_unique<MatchState>();
    auto setup = std::make_unique<Setup>(artwork, *state);
    auto& match = *setup;
    Models models{};
    models.node.vertex_count = 1;
    models.node.vertices = vertex_key;
    match.slots.resize(unit_count);
    match.game.sort_rows = drawn_rows;
    for (size_t i = viewed; i < unit_count; ++i) {
        auto& unit = match.slots[i];
        unit.flags = i == dead ? 0u : OA_KINGDOMS_UNIT_ALIVE;
        unit.script = i == without_script ? 0u : 1u;
        unit.script_machine = static_cast<oa_ref32>(i + 1);
        unit.heading = quarter_turn;
        unit.pos_z = i == below_view ? reach : 0;
        auto& shown = models.states.at(i);
        shown.reference = unit.script_machine;
        shown.object.root_piece = shown.reference + sizeof(KingdomsModelObject);
        shown.pieces.resize(1);
        shown.pieces[0].model = node_key;
        shown.pieces[0].vertices = vertex_key;
        shown.pieces[0].transform_stamp = 1;
        shown.points[vertex_key] = std::make_unique<KingdomsPoint[]>(1);
        shown.points[vertex_key][0] = models.ahead;
    }
    match.hot = {viewed, below_view, dead, without_script};
    match.game.hot_index = static_cast<int32_t>(match.hot.size());
    match.scene.context = &models;
    match.scene.model = [](void* owner, oa_ref32 ref) -> model::SceneModel {
        auto& shown = *static_cast<Models*>(owner);
        model::PieceHooks geometry{};
        geometry.context = owner;
        geometry.node = [](void* context, oa_ref32) -> const KingdomsModelNode& {
            return static_cast<Models*>(context)->node;
        };
        geometry.vertices = [](void* context, oa_ref32) -> const KingdomsPoint* {
            return &static_cast<Models*>(context)->ahead;
        };
        return {model::ModelView{shown.states.at(ref - 1)}, geometry};
    };

    match_calls::pose_viewed_units(match);

    // A quarter turn takes the point from straight ahead to straight sideways.
    const auto& turned = models.point(viewed);
    OA_CHECK(std::abs(std::abs(turned.x) - reach) < one);
    OA_CHECK(std::abs(turned.z) < one);
    for (const size_t still : {out_of_view, below_view, dead, without_script}) {
        OA_CHECK(models.point(still).x == 0);
        OA_CHECK(models.point(still).z == reach);
    }
}

} // namespace

int main() {
    test_units_in_view_are_posed();
    return oa::test::check_exit_status();
}
