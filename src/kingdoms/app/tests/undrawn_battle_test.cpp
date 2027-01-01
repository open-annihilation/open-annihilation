// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a battle does whether or not anyone watches it: the draws a burning
// feature makes from the match's two random streams, the near end of a
// lightning bolt, which each picture moves to the caster's weapon, and the
// explosions of a weapon that is never fired.

#include "match_setup.hpp"
#include "match_state.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/present/effects/flames_and_spray.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using match_calls::Setup;

/// A match with nothing loaded.
struct Battle {
    oa::AssetStore artwork{std::filesystem::path{"."}};
    std::unique_ptr<MatchState> state = std::make_unique<MatchState>();
    std::unique_ptr<Setup> setup = std::make_unique<Setup>(artwork, *state);
};

/// A tree set alight draws how long it burns from the match's own generator.
void test_a_fire_draws_its_time_from_the_match_generator() {
    constexpr uint16_t spark_time = 20;
    constexpr uint32_t seed = 9001;
    Battle battle;
    auto& match = *battle.setup;
    static oa::formats::gaf::Sequence flames{};
    flames.frames.resize(1);
    std::array<sim::map::MapPlot, 1> plots{};
    std::array<KingdomsFeature, 1> trees{};
    trees[0].flags = OA_KINGDOMS_FEATURE_PICTURE | OA_KINGDOMS_FEATURE_FLAMABLE;
    trees[0].seq_name_burn = 1;
    trees[0].spark_time = spark_time;
    std::vector<sim::features::FeatureAnimation> animations(2);
    animations[0].next = animations[1].next = -1;
    match.game.map_tiles_x = match.game.map_tiles_y = 1;
    match.game.feature_index = -1;
    match.feature_objects.plots = plots;
    match.feature_objects.definitions = trees;
    match.feature_objects.animations = animations;
    match.feature_events.sequence = [](void*, oa_ref32) -> const oa::formats::gaf::Sequence* {
        return &flames;
    };
    match.clock.generator = seed;
    match.runtime_seed = seed;
    sim::features::net_send_map_tile_action(match.feature_events, 0, 0, 1);

    uint32_t stepped = seed;
    const auto drawn = oa::base::game_math::random_bounded(stepped, spark_time / 2);
    OA_CHECK(sim::features::burning_feature(match.feature_objects, plots[0]) == &animations[0]);
    OA_CHECK(animations[0].burn_timer == spark_time / 2 + drawn);
    OA_CHECK(match.clock.generator == stepped);
    OA_CHECK(match.runtime_seed == seed);
}

/// A burning tree's smoke holds ten puffs, and each one draws once as it starts.
void test_a_burning_feature_smokes() {
    constexpr uint32_t puffs = 10;
    Battle battle;
    auto& match = *battle.setup;
    auto& smoke =
        match.feature_smoke[0].emplace(static_cast<oa_ref32>(match_calls::feature_smoke_base + 1));
    std::array<oa::formats::gaf::Sequence, 1> pictures{};
    pictures[0].frames.resize(8);
    match.game.fx_bigsmoke = 1;
    uint32_t seed = 1;
    for (uint32_t puff = 1; puff <= puffs + 1; ++puff) {
        const auto before = seed;
        present::effects::render_spawn_smoke(
            smoke.storage.slot.emitter,
            smoke.emitters.puffs,
            match.game,
            pictures,
            seed,
            1,
            {},
            0,
            0,
            0
        );
        OA_CHECK(smoke.storage.slot.emitter.count == std::min(puff, puffs));
        OA_CHECK((seed != before) == (puff <= puffs));
    }
}

/// Reads the near end a bolt is drawn from.
sim::map::CellPoint near_end(const KingdomsShot& shot) {
    sim::map::CellPoint point{};
    std::memcpy(&point, shot.block_after_live, sizeof point);
    return point;
}

/// A frame with no picture still moves each lightning bolt's near end to its
/// caster's weapon. A bolt that waits for its tick, a burst that has shots to
/// come and any other kind of spell keep what they hold.
void test_bolts_start_at_their_casters_weapon() {
    using data::defs_units::BehaviorKind;
    constexpr oa_ref32 lightning = 1, thrown = 2;
    constexpr oa_ref32 first_unit = 1;
    Battle battle;
    auto& match = *battle.setup;
    match.types.weapons.resize(2);
    match.types.weapons[lightning - 1].assets.kind = BehaviorKind::lightning;
    match.types.weapons[thrown - 1].assets.kind = BehaviorKind::ballistic;
    std::array<KingdomsWeapon, 3> spells{};
    spells[lightning].behavior = lightning;
    spells[thrown].behavior = thrown;
    std::array<KingdomsUnit, 1> casters{};
    casters[0].pos_x = 100 << 16;
    casters[0].pos_y = 20 << 16;
    casters[0].pos_z = 300 << 16;
    match.game.sim_tick = 50;
    match.shot_env.game = &match.game;
    match.shot_env.pool = &match.shots;
    match.shot_env.weapons = {spells.data(), static_cast<int32_t>(spells.size())};
    match.shot_env.units.begin = match.shot_env.units.end = casters.data();
    match.announcements.calls.pieces = [](void*, const KingdomsUnit&) {
        return sim::script::calls::PieceTable{};
    };
    match.announcements.scripts.query_script =
        [](void*, oa_ref32, const char*, int32_t*, int32_t*, int32_t*, int32_t*) { return 0; };

    enum : size_t { flying, waiting, bursting, other, shots };

    match.shots.count = shots;
    for (size_t i = 0; i < shots; ++i) {
        auto& shot = match.shots.shots[i];
        shot.owner = first_unit;
        shot.weapon = i == other ? thrown : lightning;
        shot.ready_tick = i == waiting ? 51 : 50;
        shot.burst_left = i == bursting ? 1 : 0;
    }
    match_calls::step_viewed_shots(match);
    const auto start = near_end(match.shots.shots[flying]);
    OA_CHECK(start.x == casters[0].pos_x);
    OA_CHECK(start.y == casters[0].pos_y);
    OA_CHECK(start.z == casters[0].pos_z);
    for (const auto kept : {waiting, bursting, other}) {
        const auto point = near_end(match.shots.shots[kept]);
        OA_CHECK(point.x == 0 && point.y == 0 && point.z == 0);
    }
}

/// Each weapon knows its explosions from the start of the match, fired or not.
/// A unit's death blast is never fired, and its explosion draws from the match's
/// random stream, so a missing one changes the rest of the battle.
void test_every_weapon_knows_its_explosions_before_a_shot() {
    constexpr oa_ref32 blast = 1, silent = 2;
    constexpr std::array names{"SMALL_BLAST", "DEATH_BLAST", "SPLASH"};
    Battle battle;
    auto& match = *battle.setup;
    auto& classes = match.explosions;
    classes.count = static_cast<int32_t>(names.size());
    classes.rows = std::make_unique<KingdomsExplosionClass[]>(names.size());
    for (size_t i = 0; i < names.size(); ++i) {
        const auto key = static_cast<oa_ref32>(i + 1);
        const auto bytes = std::strlen(names[i]) + 1;
        auto name = std::make_unique<char[]>(bytes);
        std::memcpy(name.get(), names[i], bytes);
        classes.rows[i].name = key;
        classes.names.emplace(key, std::move(name));
    }
    match.types.weapons.resize(2);
    match.types.weapons[blast - 1].assets.explosion_class = "death_blast";
    match.types.weapons[blast - 1].assets.water_or_lava_class = "splash";
    std::array<KingdomsWeapon, 3> weapons{};
    match.weapons = {weapons.begin(), weapons.end()};
    match_calls::bind_weapon_explosions(match);
    OA_CHECK(match.weapons[blast].explosion_class == 1);
    OA_CHECK(match.weapons[blast].water_or_lava_class == 2);
    OA_CHECK(match.weapons[silent].explosion_class == OA_KINGDOMS_NO_EXPLOSION);
    OA_CHECK(match.weapons[silent].water_or_lava_class == OA_KINGDOMS_NO_EXPLOSION);
}

/// The picture store may still name a flying piece whose storage newer ones
/// have taken. It takes that picture's room and the battle goes on.
void test_a_picture_outlives_its_flying_piece() {
    namespace cache = sim::core::cache;
    constexpr oa_ref32 block = 64;
    constexpr int32_t picture_bytes = 512, store_bytes = picture_bytes * 2;
    constexpr auto machine =
        static_cast<oa_ref32>(offsetof(sim::script::calls::FlyingBlock, machine));
    constexpr oa_ref32 name =
        match_calls::flying_picture_base + block + machine +
        static_cast<oa_ref32>(
            offsetof(KingdomsModelObject, first_surface) + offsetof(KingdomsModelLayer, picture)
        );
    Battle battle;
    auto& match = *battle.setup;
    auto& manager = match.world_effects.manager;
    manager = std::make_unique<present::effects::EffectStorage>();
    manager->cache_base = 1;
    manager->pool.slots[0] = block;
    auto& picture = manager->flying_block(1 + block + machine).machine.first_surface.picture;
    OA_CHECK(match_calls::model_picture_slot(match, name) == &picture);

    std::vector<uint8_t> bytes(store_bytes);
    const cache::CacheBlock whole{0, store_bytes};
    std::memcpy(bytes.data(), &whole, sizeof whole);
    cache::ObjectCache store{store_bytes, bytes.data()};
    store.context = &match;
    store.resolve_slot = [](void* owner, oa_ref32 link) noexcept {
        return match_calls::model_picture_slot(*static_cast<Setup*>(owner), link);
    };
    OA_CHECK(cache::sim_carve_cache_block(store, picture, name, picture_bytes) == 1);
    OA_CHECK(picture != 0);
    const auto take_all = [&] {
        constexpr oa_ref32 other = match_calls::flying_picture_base;
        oa_ref32 taken = 0;
        OA_CHECK(
            cache::sim_carve_cache_block(
                store, taken, other, store_bytes - int32_t{sizeof(cache::CacheBlock)}
            ) == 1
        );
        OA_CHECK(taken != 0);
    };

    // A newer piece lies over the old one, so the name falls inside it at no
    // layer's picture, and its own pictures stay as they are.
    constexpr oa_ref32 newer = block - 4;
    constexpr oa_ref32 kept = 77;
    manager->pool.slots[0] = newer;
    auto& object = manager->flying_block(1 + newer + machine).machine;
    object.second_surface.picture = kept;
    OA_CHECK(*match_calls::model_picture_slot(match, name) == 0);
    take_all();
    OA_CHECK(object.second_surface.picture == kept);

    // No piece lies there at all.
    manager->pool.slots[0] = 0;
    OA_CHECK(*match_calls::model_picture_slot(match, name) == 0);
    take_all();
}

} // namespace

int main() {
    test_a_picture_outlives_its_flying_piece();
    test_a_fire_draws_its_time_from_the_match_generator();
    test_a_burning_feature_smokes();
    test_bolts_start_at_their_casters_weapon();
    test_every_weapon_knows_its_explosions_before_a_shot();
    return oa::test::check_exit_status();
}
