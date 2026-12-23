// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Runs the recorded fires, hits and ends of features over cells, forms and
// records of this test's own, so that nothing but the shared steps decides
// the result.
#include "oa/sim/features_shared/burning.hpp"

#include "burning_scenes.hpp"
#include "oa/test/check.hpp"
#include "scene_map.hpp"

#include <cstdio>

namespace {

namespace shared = oa::sim::features_shared;
namespace scenes = oa::sim::features_shared::scenes;
using shared::scene_map::Cell;
using shared::scene_map::Form;
using shared::scene_map::pool_size;
using shared::scene_map::Record;
using shared::scene_map::three;

constexpr int32_t burning = 1;
constexpr int32_t reclaimed = 2;
constexpr int32_t has_shadow = 4;
constexpr int32_t lit_elsewhere = 8;
constexpr int32_t reclaim_pictures = 0x10;
constexpr int32_t cell_shift = 20;

/// The placement map with what a fire, a hit and an end ask of a game.
struct FireMap : shared::scene_map::Map {
    struct Hit {
        uint16_t amount{};
        bool fire{};
        int32_t weapon{};
    };

    const scenes::FireScene* scene{};

    /// The recorded type a form was made from.
    const scenes::FireForm& type(const Form& form) const {
        return scenes::fire_forms[&form - forms.data()];
    }

    bool is_flammable(const Form& form) const { return type(form).flammable; }

    const uint32_t* pictures(const Form& form, shared::Pictures kind) const {
        switch (kind) {
        case shared::Pictures::burning:
            return type(form).burning;
        case shared::Pictures::dying:
            return type(form).dying;
        case shared::Pictures::reclaimed:
            break;
        }
        return type(form).reclaimed;
    }

    bool has_pictures(const Form& form, shared::Pictures kind) const {
        return pictures(form, kind)[0] != 0;
    }

    static void begin_pictures(Record& record, uint16_t word, int32_t x, int32_t z) {
        record.form = word;
        record.x = x;
        record.z = z;
    }

    void start_pictures(Record& record, const Form& form, shared::Pictures kind) {
        const auto* started = pictures(form, kind);
        const auto slot = static_cast<int32_t>(&record - records.data());
        calls.push_back({scenes::Called::picture, {slot, static_cast<int32_t>(started[0])}});
        record.picture = started[0];
        record.state &= ~has_shadow;
        if (started[1] == 0)
            return;
        calls.push_back({scenes::Called::shadow, {slot, static_cast<int32_t>(started[1])}});
        record.shadow = started[1];
        record.state |= has_shadow;
    }

    static void set_burning(Record& record, uint8_t wait, bool remote) {
        record.wait = wait;
        record.state = ((record.state | burning) & ~lit_elsewhere) | (remote ? lit_elsewhere : 0);
    }

    static void set_ending(Record& record, bool reclaim) {
        record.state = (record.state & ~(burning | reclaimed | reclaim_pictures)) |
                       (reclaim ? reclaimed | reclaim_pictures : 0);
    }

    static bool start_own_reclaim(const Cell&, int32_t, int32_t) { return false; }

    /// Gives the value the scene recorded for this draw.
    uint32_t draw(uint32_t limit) {
        int32_t value = 0;
        const auto made = static_cast<int32_t>(calls.size());
        if (made < scene->calls.count) {
            const auto& recorded = scenes::fire_calls[scene->calls.first + made];
            if (recorded.call == scenes::Called::draw)
                value = recorded.values[1];
        }
        calls.push_back({scenes::Called::draw, {static_cast<int32_t>(limit), value}});
        return static_cast<uint32_t>(value);
    }

    int32_t wind_x() const { return scene->wind[0]; }

    int32_t wind_z() const { return scene->wind[1]; }

    void burn(const Form& form, const Point& at) {
        calls.push_back(
            {scenes::Called::burn, {at[0], at[1], at[2], static_cast<int32_t>(form.burn_weapon)}}
        );
    }

    void fire_lit(int32_t x, int32_t z) {
        calls.push_back({scenes::Called::sound, {x << cell_shift, z << cell_shift}});
    }

    void announce_fire(int32_t x, int32_t z) { calls.push_back({scenes::Called::lit, {x, z}}); }

    void announce_destroyed(int32_t x, int32_t z) {
        if (scene->network != scenes::Network::alone)
            calls.push_back({scenes::Called::destroyed, {x, z}});
    }

    bool features_take_damage() const { return scene->mortal; }

    bool settled_elsewhere(const Hit& hit, int32_t x, int32_t z) {
        if (scene->network != scenes::Network::guest)
            return false;
        calls.push_back({scenes::Called::request, {hit.weapon, x, z}});
        return true;
    }

    static uint16_t amount(const Hit& hit) { return hit.amount; }

    static bool starts_fire(const Hit& hit) { return hit.fire; }

    static shared::CellAt anchor_of(const Record& record) { return {record.x, record.z}; }

    static uint16_t form_of(const Record& record) { return static_cast<uint16_t>(record.form); }

    static uint16_t damage(const Record& record) { return static_cast<uint16_t>(record.damage); }

    static void set_damage(Record& record, uint16_t taken) { record.damage = taken; }
};

/// Sets up a scene's forms, cells and pool.
void start(FireMap& map, const scenes::FireScene& scene) {
    map.scene = &scene;
    for (const auto& type : scenes::fire_forms) {
        auto& made = map.forms.emplace_back();
        made.footprint_x = type.placed.width;
        made.footprint_z = type.placed.depth;
        made.dead_feature = type.placed.dead;
        made.scene = &type.placed;
        made.burnt_feature = type.burnt;
        made.burn_weapon = type.burn_weapon;
        made.spread_chance = static_cast<uint8_t>(type.spread_chance);
        made.spark_time = static_cast<uint16_t>(type.spark_time);
        made.damage = static_cast<uint16_t>(type.hit_points);
    }
    oa::sim::feature_lists::initialize_free_list<pool_size>(map.records.data());
    for (int32_t slot = 0; slot < scene.taken; ++slot)
        (void)map.take_record();
    for (int32_t i = 0; i < scene.records.count; ++i) {
        const auto& from = scenes::fire_records[scene.records.first + i];
        auto& to = map.records[static_cast<std::size_t>(from.slot)];
        to.form = from.form;
        to.x = from.x;
        to.z = from.z;
        to.damage = from.damage;
        to.wait = from.wait;
        to.state = from.state;
        to.picture = from.picture;
        to.shadow = from.shadow;
        to.model = from.model;
        to.position = three(from.position);
        to.angles = three(from.angles);
    }
    for (int32_t i = 0; i < scene.cells.count; ++i) {
        const auto& from = scenes::fire_cells[scene.cells.first + i];
        map.cells[static_cast<std::size_t>(from.index)] = {from.flags, from.slot, from.feature};
    }
}

/// Runs the scene's step.
void run(FireMap& map, const scenes::FireScene& scene) {
    const auto [x, z] = scene.at;
    switch (scene.step) {
    case scenes::FireStep::light:
        shared::light(map, x, z, scene.flag != 0);
        return;
    case scenes::FireStep::spread:
        shared::spread_fire(map, map.forms[static_cast<std::size_t>(scene.form)], x, z);
        return;
    case scenes::FireStep::burn_out:
        shared::burn_out(map, map.records[static_cast<std::size_t>(scene.slot)]);
        return;
    case scenes::FireStep::end:
        shared::start_ending(map, x, z, scene.flag != 0);
        return;
    case scenes::FireStep::damage:
        shared::damage(
            map,
            scene.cell,
            x,
            z,
            {static_cast<uint16_t>(scene.amount), scene.fire != 0, scene.weapon}
        );
        return;
    }
}

/// Compares every cell, the recorded records, the list heads and the calls.
void check(const FireMap& map, const scenes::FireScene& scene) {
    int32_t next = scene.cells_after.first;
    const int32_t end = next + scene.cells_after.count;
    for (int32_t index = 0; index < std::ssize(map.cells); ++index) {
        const auto& cell = map.cells[static_cast<std::size_t>(index)];
        scenes::CellState expected{index, shared::no_feature, 0, 0};
        if (next < end && scenes::fire_cells[next].index == index)
            expected = scenes::fire_cells[next++];
        OA_CHECK(cell.feature == expected.feature);
        OA_CHECK(cell.slot == expected.slot);
        OA_CHECK(cell.flags == expected.flags);
    }
    OA_CHECK(next == end);
    OA_CHECK(map.heads == three(scene.heads));
    for (int32_t i = 0; i < scene.records_after.count; ++i) {
        const auto& expected = scenes::fire_records[scene.records_after.first + i];
        const auto& record = map.records[static_cast<std::size_t>(expected.slot)];
        OA_CHECK(record.next == expected.next && record.prev == expected.prev);
        OA_CHECK(record.form == expected.form);
        OA_CHECK(record.x == expected.x && record.z == expected.z);
        OA_CHECK(record.damage == expected.damage);
        OA_CHECK(record.wait == expected.wait);
        OA_CHECK(record.state == expected.state);
        const auto form = static_cast<std::size_t>(expected.form);
        if (form < std::size(scenes::fire_forms) && scenes::fire_forms[form].placed.picture) {
            OA_CHECK(record.picture == expected.picture);
            OA_CHECK(record.shadow == expected.shadow);
        } else {
            OA_CHECK(record.model == expected.model);
            OA_CHECK(record.position == three(expected.position));
            OA_CHECK(record.angles == three(expected.angles));
        }
    }
    OA_CHECK(std::ssize(map.calls) == scene.calls.count);
    for (int32_t i = 0; i < scene.calls.count && i < std::ssize(map.calls); ++i)
        OA_CHECK(
            map.calls[static_cast<std::size_t>(i)] == scenes::fire_calls[scene.calls.first + i]
        );
}

} // namespace

int main() {
    for (const auto& scene : scenes::fire_scenes) {
        const int before = oa::test::failed_checks();
        FireMap map;
        start(map, scene);
        run(map, scene);
        check(map, scene);
        if (oa::test::failed_checks() != before)
            std::fprintf(stderr, "in scene: %s\n", scene.name);
    }
    return oa::test::check_exit_status();
}
