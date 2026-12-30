// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A shot aims at its target's points as they were last posed. The battle poses
// the units in its own view, so neither where the player looks nor what is
// drawn for them sends a shot somewhere else. Nor does the size of the window
// the battle starts in.

#include "match_setup.hpp"
#include "match_state.hpp"

#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/kingdoms/sim/scenario/map_script.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using match_calls::MatchModel;
using match_calls::Setup;
namespace model = present::model;

constexpr int32_t one = 1 << 16;
constexpr int32_t reach = 100 * one;
constexpr uint16_t quarter_turn = 0x4000;
/// Where the player looks, well clear of the battle's own view.
constexpr int32_t player_view = 4000;

/// Slot 0 is no unit.
enum : size_t { none, viewed, seen_by_player, dead, without_script, unit_count };

/// Four units turned a quarter since their models were last posed.
struct Battle {
    oa::AssetStore artwork{std::filesystem::path{"."}};
    std::unique_ptr<MatchState> state = std::make_unique<MatchState>();
    std::unique_ptr<Setup> setup = std::make_unique<Setup>(artwork, *state);
    model::LoadedGeometry geometry{};
    oa_ref32 vertices{};

    Battle();

    [[nodiscard]] MatchModel& model_of(size_t unit) { return setup->models.at(unit); }

    /// The point a shot aims by.
    [[nodiscard]] KingdomsPoint aim(size_t unit) {
        const auto links = model_of(unit).table().links;
        return links.vertices(links.context, vertices)[0];
    }

    /// The point a picture shows.
    [[nodiscard]] KingdomsPoint drawn(size_t unit) {
        const auto links = model_of(unit).drawn_table().links;
        return links.vertices(links.context, vertices)[0];
    }
};

Battle::Battle() {
    auto& match = *setup;
    geometry.root = 1;
    vertices = geometry.root + static_cast<oa_ref32>(sizeof(KingdomsModelNode));
    KingdomsModelNode node{};
    node.vertex_count = 2;
    node.vertices = vertices;
    const KingdomsPoint ahead{0, 0, reach};
    geometry.bytes.resize(sizeof node + node.vertex_count * sizeof ahead);
    std::memcpy(geometry.bytes.data(), &node, sizeof node);
    std::memcpy(geometry.bytes.data() + sizeof node, &ahead, sizeof ahead);

    match.slots.resize(unit_count);
    match.hot.resize(unit_count);
    match.models.resize(unit_count);
    match.definitions.resize(1);
    match.game.unit_array_begin = sizeof(KingdomsUnit);
    match.game.unit_array_end = match.game.unit_array_begin +
                                static_cast<oa_ref32>((unit_count - 1) * sizeof(KingdomsUnit));
    match.game.screen_div_x = match.game.screen_div_y = 2 * player_view;
    match.game.view_x = player_view;
    match.game.map_x = FixedView::columns;
    match.game.map_y = FixedView::rows;
    constexpr uint32_t airborne = 1;
    for (size_t i = viewed; i < unit_count; ++i) {
        auto& unit = match.slots[i];
        unit.slot_index = static_cast<uint16_t>(i);
        unit.flags = airborne | (i == dead ? 0u : OA_KINGDOMS_UNIT_ALIVE);
        unit.script = i == without_script ? 0u : 1u;
        unit.script_machine = static_cast<oa_ref32>(i + 1);
        unit.heading = quarter_turn;
        unit.pos_x = ((i == seen_by_player ? player_view : 0) + 100) * one;
        unit.pos_z = 100 * one;
        auto& shown = model_of(i);
        shown.geometry = &geometry;
        shown.state = std::make_unique<model::ModelState>();
        shown.state->reference = unit.script_machine;
        shown.state->object.root_piece =
            unit.script_machine + static_cast<oa_ref32>(sizeof(KingdomsModelObject));
        shown.state->pieces.resize(1);
        shown.state->pieces[0].model = geometry.root;
        shown.state->pieces[0].vertices = vertices;
        shown.state->points[vertices] = std::make_unique<KingdomsPoint[]>(node.vertex_count);
        shown.state->points[vertices][0] = ahead;
    }
}

bool straight_ahead(const KingdomsPoint& point) {
    return point.x == 0 && point.z == reach;
}

/// A quarter turn takes the point from straight ahead to straight sideways.
bool turned(const KingdomsPoint& point) {
    return std::abs(std::abs(point.x) - reach) < one && std::abs(point.z) < one;
}

void test_shots_aim_by_the_battles_own_view() {
    Battle battle;
    match_calls::look_fixed_view(*battle.setup);
    OA_CHECK(turned(battle.aim(viewed)));
    for (const size_t still : {seen_by_player, dead, without_script})
        OA_CHECK(straight_ahead(battle.aim(still)));
    OA_CHECK(battle.setup->game.view_x == player_view);
}

/// Both engine flame requests pose the visible piece without drawing a sprite.
void test_engine_flames() {
    for (const int32_t code : {0, 1}) {
        Battle battle;
        auto& match = *battle.setup;
        auto& unit = match.slots[viewed];
        match.game.periodic_seat = 0;
        match.game.players[0].index = 0;
        unit.seat = 1;
        match.sight.context = &match;
        match.sight.definition = [](void* context, oa_ref32) -> const KingdomsUnitDef* {
            return &static_cast<Setup*>(context)->definitions.front();
        };
        const auto sprites = match.sprite_nodes.size();
        const auto seed = match.runtime_seed;
        match_calls::script_effect(&match, unit, 0, code);
        OA_CHECK(turned(battle.aim(viewed)));
        OA_CHECK(match.sprite_nodes.size() == sprites);
        OA_CHECK(match.runtime_seed == seed);
    }
}

void test_a_picture_leaves_the_aim_alone() {
    Battle battle;
    auto& shown = battle.model_of(seen_by_player);
    model::render_build_object_rotation(
        *shown.state, battle.setup->slots[seen_by_player], battle.geometry.pieces()
    );
    OA_CHECK(turned(battle.drawn(seen_by_player)));
    OA_CHECK(straight_ahead(battle.aim(seen_by_player)));
}

/// A blast shakes both views, and the player's camera spends none of the
/// battle's rolls however it is set.
void test_a_shake_rolls_alike_for_every_player() {
    constexpr int32_t strength = 20, ticks = 4;
    const auto rolls_after = [](int32_t view, uint8_t no_shake) {
        Battle battle;
        auto& match = *battle.setup;
        match.game.view_x = view;
        match.console_settings.no_shake = no_shake;
        match.fixed_view.blast = {100 * one, 0, 100 * one};
        match_calls::shake_views(match, strength, ticks);
        OA_CHECK(match.fixed_view.shake_amplitude == strength);
        OA_CHECK(
            match.game.shake_amplitude == (no_shake              ? 0
                                           : view == player_view ? strength / 2
                                                                 : strength)
        );
        for (int32_t i = 0; i < ticks; ++i)
            match_calls::chase_fixed_view(match);
        return match.runtime_seed;
    };
    const auto rolls = rolls_after(0, 0);
    OA_CHECK(rolls != Battle{}.setup->runtime_seed);
    OA_CHECK(rolls_after(player_view, 0) == rolls);
    OA_CHECK(rolls_after(0, 1) == rolls);
}

/// A map script puts the battle's view around the player's start in every
/// window, also when the start is a whole or a half window from the map's
/// corner. Without a start both views are at that corner.
void test_a_battle_starts_at_one_view_in_every_window() {
    namespace map_script = sim::scenario::map_script;

    struct Place {
        int32_t x, y;
    };

    constexpr int32_t map_size = 8000, roster = 1, start_marker = 1;
    constexpr Place small{FixedView::columns, FixedView::rows}, large{896, 720};
    const auto view_from = [](Place window, const Place* start) {
        Battle battle;
        auto& match = *battle.setup;
        // A battle has its units before its session.
        match.env.units = match.slots.data();
        match.env.unit_count = unit_count;
        match_calls::bind_session(match);
        // These units have no pool to give back when the battle ends.
        match.env.units = nullptr;
        match.env.unit_count = 0;
        match.view_radar = {nullptr, [](void*, const KingdomsGame&) {}};
        match.game.screen_div_x = match.game.screen_div_y = map_size;
        match.game.map_x = std::bit_cast<float>(window.x);
        match.game.map_y = std::bit_cast<float>(window.y);
        match.game.players[match.game.local_seat].roster_flag = roster;
        if (start) {
            auto& marker = match.markers.emplace_back();
            marker.kind = start_marker;
            marker.id = roster;
            marker.x = static_cast<int16_t>(start->x);
            marker.z = static_cast<int16_t>(start->y);
        }
        auto script = match.load.script_hooks.owner;
        script.invoke = [](void*,
                           map_script::MapScript&,
                           const char*,
                           int32_t,
                           int32_t,
                           int32_t,
                           int32_t,
                           int32_t,
                           int32_t,
                           int32_t) {};
        map_script::MapScriptHolder holder{};
        map_script::sim_script_map_start(holder, match.game, script);
        return Place{match.fixed_view.x, match.fixed_view.y};
    };
    for (const auto window : {small, large}) {
        for (const auto start : {large, Place{large.x / 2, large.y / 2}}) {
            const auto view = view_from(window, &start);
            OA_CHECK(view.x == start.x - FixedView::columns / 2);
            OA_CHECK(view.y == start.y - FixedView::rows / 2);
        }
        const auto corner = view_from(window, nullptr);
        OA_CHECK(corner.x == 0 && corner.y == 0);
    }
}

} // namespace

int main() {
    test_shots_aim_by_the_battles_own_view();
    test_engine_flames();
    test_a_picture_leaves_the_aim_alone();
    test_a_shake_rolls_alike_for_every_player();
    test_a_battle_starts_at_one_view_in_every_window();
    return oa::test::check_exit_status();
}
