// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/weapon_execution/projectile_pool.hpp"

#include "oa/core/weapon_def.h"
#include "oa/sim/projectiles_shared/shot_pool.hpp"
#include "oa/sim/weapon_execution/interceptor.hpp"

#include <algorithm>
#include <limits>

namespace oa::sim::weapon_execution {

namespace shared = projectiles_shared;

bool ProjectilePool::followed(const Shot& shot) const noexcept {
    if (world.projectiles == nullptr || &shot < world.projectiles ||
        &shot >= world.projectiles + world_projectile_capacity(&world))
        return false;
    return world.game.follow_target ==
           oa_ref_from_index(static_cast<uint32_t>(&shot - world.projectiles));
}

void ProjectilePool::hold(const Shot& shot) const noexcept {
    world.game.follow_point = shot.position;
    const WeaponDef* def = world_weapon_def(&world, shot.def);
    world.game.follow_point_ticks = def != nullptr ? def->hold_time : int16_t{};
    world.game.follow_target = 0;
}

void ProjectilePool::retire(Shot& shot) const noexcept {
    retire_projectile(world, shot);
}

void ProjectilePool::compact() const noexcept {
    compact_projectiles(world, places);
}

Projectile* allocate_projectile(World& world, ProjectilePoolUsage* usage) noexcept {
    ProjectilePool pool{world};
    Projectile* record = shared::claim(pool);
    if (usage == nullptr)
        return record;
    const int32_t count = pool.count();
    if (record != nullptr)
        usage->high_water = std::max(usage->high_water, static_cast<uint32_t>(count));
    else if (
        world.projectiles != nullptr && count >= 0 &&
        usage->allocation_failures != std::numeric_limits<uint64_t>::max()
    )
        ++usage->allocation_failures;
    return record;
}

Projectile* spawn_free_projectile(
    World& world,
    oa_ref32 weapon_def,
    const FixedVec3& position,
    const FixedVec3& velocity,
    ProjectilePoolUsage* usage
) noexcept {
    Projectile* shot = allocate_projectile(world, usage);
    if (shot == nullptr)
        return nullptr;
    init_projectile_record(
        world, *shot, weapon_def, position, nullptr, world.game.tick, nullptr, 0
    );
    shot->velocity = velocity;
    return shot;
}

void retire_projectile(World& world, Projectile& shot) noexcept {
    ProjectilePool pool{world};
    shared::retire(pool, shot);
}

void compact_projectiles(World& world, std::span<int16_t> scratch) noexcept {
    ProjectilePool pool{world};
    shared::compact(pool, scratch);
}

void cancel_burst_spawners(World& world, oa_ref32 source, std::span<int16_t> scratch) noexcept {
    ProjectilePool pool{world, scratch};
    // The normal mode compacts after each spawner, as the game does. A match
    // with scratch for every record retires them all first.
    const bool scratch_covers =
        !scratch.empty() && static_cast<int64_t>(scratch.size()) >= pool.count();
    const auto rule = scratch_covers ? shared::Compaction::if_any : shared::Compaction::each;
    shared::cancel_shots(pool, rule, [source](const Projectile& shot) {
        return shot.burst_remaining != 0 && shot.source == source;
    });
}

} // namespace oa::sim::weapon_execution
