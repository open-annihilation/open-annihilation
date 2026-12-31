// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// pathing.tadr in a running match: groups of 1, 12, 100 and 250 units cross
// open ground, go through a narrow gap and meet another group. With the rule
// on as many get there, or nine in ten, no later than with 3.1c's searches by
// more than a tenth, the same match plays the same way twice, and nothing
// stays booked. With it off the match keeps none of its state.
// With --measure the program prints what the searches cost, off and on.
#include "combat_fixture.hpp"

#include "oa/data/enhanced_mode.hpp"
#include "oa/sim/state_hash.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <iostream>
#include <memory>
#include <string_view>
#include <vector>

namespace {
using namespace combat_fixture;
namespace runtime = oa::sim::match_runtime;
namespace ground = oa::sim::ground_orders;
namespace enhanced = oa::data::enhanced_mode;

constexpr int32_t pixel = 65536;
constexpr uint32_t map_side = 256;
constexpr uint8_t land_height = 60, sea_level = 30;
constexpr uint8_t ground_layer = 1;
constexpr int32_t top_speed = 0x18000;
constexpr uint32_t row = 16, apart = 48; // a group's rows, and world units between its units

constexpr int32_t way_length = 2688;

enum class Ground : uint8_t { open, gap, meeting };
constexpr std::array<const char*, 3> ground_names{"open", "gap", "meeting"};

/// A match on flat land, for `gap` with a channel of water across it that one
/// ford eight cells wide crosses.
struct Scene {
    Fixture fixture;
    std::array<uint8_t, 4> yard{4, 4, 4, 4};
    std::vector<uint16_t> units;
    std::vector<ground::Point> goals;

    Scene(Ground kind, uint32_t count, bool group_searches, bool enhanced_mode = false) {
        fixture.match.reset();
        fixture.map.attribute_width = fixture.map.attribute_height = map_side;
        fixture.map.sea_level = sea_level;
        constexpr size_t cells = size_t{map_side} * map_side;
        fixture.map.attributes.resize(cells);
        fixture.terrain_values.resize(cells);
        fixture.collision_plots.resize(cells);
        fixture.altitude_cells.resize(cells / 4);
        for (uint32_t z = 0; z < map_side; ++z)
            for (uint32_t x = 0; x < map_side; ++x) {
                const bool water =
                    kind == Ground::gap && x >= 126 && x <= 129 && (z < 124 || z > 131);
                const auto height = water ? uint8_t{0} : land_height;
                fixture.map.attributes[size_t{z} * map_side + x].height = height;
                auto& plot = fixture.collision_plots[size_t{z} * map_side + x];
                plot.low_height = plot.high_height = height;
            }
        fixture.types[1].footprint_x = fixture.types[1].footprint_z = 2;
        fixture.loaded[1].type = fixture.types[1];
        fixture.fields[1].movement_class = 1;
        fixture.fields[1].yard_mask = yard;
        fixture.metadata.footprint_x = fixture.metadata.footprint_z = 2;
        fixture.metadata.min_water_depth = -10000;
        fixture.metadata.max_water_depth = 0;
        fixture.metadata.max_slope = fixture.metadata.bad_slope = 255;
        fixture.metadata.max_water_slope = fixture.metadata.bad_water_slope = 255;
        fixture.def.max_velocity_fixed = top_speed;
        fixture.def.acceleration_fixed = fixture.def.brake_rate_fixed = 6553;
        fixture.def.turn_rate = 1120;
        constexpr uint16_t unit_limit = 260;
        runtime::OfflineInputs inputs{
            fixture.map,
            fixture.loaded,
            fixture.types,
            fixture.fields,
            fixture.weapons,
            fixture.terrain_values,
            fixture.masks,
            int32_t{map_side / 2},
            int32_t{map_side / 2},
            unit_limit,
            2,
            0,
            sea_level,
            1,
            &fixture.scenario,
            {},
            fixture.collision_plots,
            oa::sim::visibility_state::AltitudeSightData{
                int32_t{map_side / 2},
                int32_t{map_side / 2},
                fixture.altitude_cells,
                fixture.altitude_patterns
            }
        };
        inputs.rules.pathing.tadr.enabled = group_searches;
        if (enhanced_mode) {
            enhanced::store_choice(
                inputs.rules.setup.enhanced_mode,
                enhanced::Choice{1, enhanced::revision_features(1)}
            );
            inputs.unit_player_mask = 3;
        }
        fixture.match = std::make_unique<runtime::Match>(inputs, fixture.services);
        CHECK(match().fault() == nullptr);
        match().configure_strategic_environment({0, 0.5F, 0});
        for (uint8_t owner = 0; owner < 2; ++owner) {
            match().simulation().players[owner].present = true;
            match().simulation().players[owner].status = 1;
            std::array<uint8_t, OA_PLAYER_COUNT> allies{};
            allies[owner] = 1;
            match().configure_player_alliances(owner, allies);
            if (owner == 0)
                match().configure_outcomes(owner, allies, false);
        }
        auto& sight = match().sight_mutable().player_bits;
        std::fill(sight.begin(), sight.end(), uint16_t{3});
        const auto west = kind == Ground::meeting ? (count + 1) / 2 : count;
        for (uint32_t at = 0; at < count; ++at) {
            const bool eastward = at < west;
            const auto place = eastward ? at : at - west;
            // The group keeps its formation, so no unit stops in another's way.
            const auto west_x = static_cast<int32_t>(320 + place / row * apart);
            const auto east_x = west_x + way_length;
            const auto z = static_cast<int32_t>(1664 + place % row * apart);
            const auto from = eastward ? west_x : east_x, to = eastward ? east_x : west_x;
            auto& unit = fixture.spawn(0, static_cast<uint32_t>(from), static_cast<uint32_t>(z));
            match().place_unit_at(
                unit.unit_index, from * pixel, land_height * pixel, z * pixel, ground_layer
            );
            units.push_back(unit.unit_index);
            goals.push_back({to * pixel, 0, z * pixel});
        }
    }

    runtime::Match& match() { return *fixture.match; }

    void run(uint32_t ticks) {
        for (uint32_t tick = 0; tick < ticks; ++tick) {
            ++match().simulation().tick;
            match().tick();
            if (const auto* fault = match().fault())
                throw std::runtime_error(fault);
        }
    }

    void order() {
        for (size_t at = 0; at < units.size(); ++at)
            CHECK(!match().order_refused(match().issue_ground_move(units[at], goals[at], false)));
    }

    /// Units within two cells of where they were sent.
    uint32_t arrived() {
        uint32_t count = 0;
        for (size_t at = 0; at < units.size(); ++at) {
            const auto& position = match().spawn_slot(units[at]).unit->position;
            const auto dx = static_cast<int32_t>(position[0]) - goals[at][0];
            const auto dz = static_cast<int32_t>(position[2]) - goals[at][2];
            count += std::abs(dx) <= 32 * pixel && std::abs(dz) <= 32 * pixel;
        }
        return count;
    }

    uint64_t digest() {
        return oa::sim::trace::match_state_hash(
            match(), oa::base::game_loop::Timing{}, 0, 0, nullptr
        );
    }

    uint64_t booked() {
        const auto crowd = match().group_searches()->crowd(0);
        uint64_t sum = 0;
        for (int32_t at = 0; at < crowd.columns * crowd.rows * int32_t{ground::crowd_directions};
             ++at)
            sum += crowd.counts[at];
        return sum;
    }
};

/// How one group fared.
struct Outcome {
    uint32_t arrival_tick{};      ///< when nine units in ten were there, 0 for never
    uint32_t arrived{};           ///< units there at the end
    uint32_t expanded{};          ///< cells the group searches expanded
    uint32_t most_begun{};        ///< the most searches begun in a tick
    double mean_us{}, worst_us{}; ///< processor time of a tick
};

Outcome play(Scene& scene, uint32_t ticks) {
    Outcome outcome;
    scene.order();
    const auto enough = (static_cast<uint32_t>(scene.units.size()) * 9 + 9) / 10;
    for (uint32_t tick = 1; tick <= ticks; ++tick) {
        const auto before = std::clock();
        scene.run(1);
        const auto taken = static_cast<double>(std::clock() - before) * 1e6 / CLOCKS_PER_SEC;
        outcome.mean_us += taken / ticks;
        outcome.worst_us = std::max(outcome.worst_us, taken);
        if (const auto* searches = scene.match().group_searches()) {
            outcome.expanded += searches->counts().expanded;
            outcome.most_begun = std::max(outcome.most_begun, searches->counts().begun);
            CHECK(searches->counts().begun <= ground::group_search_limit);
        }
        if (outcome.arrival_tick == 0 && scene.arrived() >= enough)
            outcome.arrival_tick = tick;
    }
    outcome.arrived = scene.arrived();
    return outcome;
}

constexpr uint32_t journey_ticks = 6000;

/// Every group gets there, no later than with 3.1c's searches but for a
/// margin, and leaves nothing booked.
void groups_arrive(bool measure) {
    for (const auto kind : {Ground::open, Ground::gap, Ground::meeting})
        for (const uint32_t count : {1u, 12u, 100u, 250u}) {
            Scene off(kind, count, false), on(kind, count, true);
            CHECK(off.match().group_searches() == nullptr);
            const auto was = play(off, journey_ticks), is = play(on, journey_ticks);
            if (measure)
                std::printf(
                    "%-8s %3u units: 90%% there at tick %u (off %u), arrived %u (off %u), tick "
                    "mean %.1f us (off %.1f), worst %.0f us (off %.0f), expanded %u, most begun "
                    "%u\n",
                    ground_names[static_cast<size_t>(kind)],
                    count,
                    is.arrival_tick,
                    was.arrival_tick,
                    is.arrived,
                    was.arrived,
                    is.mean_us,
                    was.mean_us,
                    is.worst_us,
                    was.worst_us,
                    is.expanded,
                    is.most_begun
                );
            CHECK(is.arrival_tick != 0 || was.arrival_tick == 0);
            CHECK(is.arrived >= was.arrived || is.arrived * 10 >= count * 9);
            CHECK(was.arrival_tick == 0 || is.arrival_tick * 10 <= was.arrival_tick * 11);
            if (is.arrived == count)
                CHECK(on.booked() == 0);
        }
}

/// The same match plays the same way twice, and another way with the rule off.
void a_match_repeats() {
    std::array<uint64_t, 3> digests{};
    for (size_t at = 0; at < digests.size(); ++at) {
        Scene scene(Ground::meeting, 100, at < 2);
        (void)play(scene, 600);
        digests[at] = scene.digest();
    }
    CHECK(digests[0] == digests[1] && digests[0] != digests[2]);
}

/// The rule adds its two tables to a save, and none when it is off.
void a_save_keeps_the_searches() {
    Scene off(Ground::open, 1, false), on(Ground::open, 12, true);
    CHECK(runtime::find_rule_state(off.match().rule_state(), "group-search-routes") == nullptr);
    const auto* routes = runtime::find_rule_state(on.match().rule_state(), "group-search-routes");
    const auto* turns = runtime::find_rule_state(on.match().rule_state(), "group-search-turns");
    CHECK(routes != nullptr && turns != nullptr && !routes->digest && !turns->digest);
    on.order();
    on.run(20);
    CHECK(on.booked() != 0);
    const auto booked = on.booked();
    const auto bytes = routes->bytes(routes->context);
    const std::vector<uint8_t> saved(bytes.begin(), bytes.end());
    on.run(200);
    CHECK(on.booked() != booked);
    CHECK(routes->restore(routes->context, saved) && on.booked() == booked);
}

/// With Enhanced Mode the group searches serve in place of its shared routes.
void enhanced_mode_plays_too() {
    Scene scene(Ground::gap, 100, true, true);
    const auto outcome = play(scene, journey_ticks);
    std::printf(
        "Enhanced Mode, gap, 100 units: %u there, most begun %u\n",
        outcome.arrived,
        outcome.most_begun
    );
    CHECK(outcome.arrived >= 80 && outcome.most_begun == ground::group_search_limit);
}

} // namespace

int main(int argc, char** argv) try {
    const bool measure = argc > 1 && std::string_view(argv[1]) == "--measure";
    a_save_keeps_the_searches();
    a_match_repeats();
    groups_arrive(measure);
    enhanced_mode_plays_too();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
