// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This module's meteor shower: its own records, weapon check and map, run by
// the shared storm.
#include "oa/sim/world_environment/meteor.hpp"

namespace oa::sim::world_environment {
namespace {

struct MeteorBinding {
    const World* world{};
    const MeteorHost* host{};
};

/// Draws one rand() value from the host, or 0 when the host has none.
int32_t host_random(void* context) noexcept {
    const auto* binding = static_cast<const MeteorBinding*>(context);
    const MeteorHost& host = *binding->host;
    return host.lcg_random != nullptr ? host.lcg_random(host.context) : 0;
}

/// Looks up a weapon name through the host, or 0 when the host has no lookup.
uint32_t host_find_weapon(void* context, const char* name) noexcept {
    const auto* binding = static_cast<const MeteorBinding*>(context);
    const MeteorHost& host = *binding->host;
    if (host.find_weapon == nullptr)
        return 0;
    return host.find_weapon(host.context, name);
}

/// Tells whether the weapon definition carries the meteor flag.
bool host_weapon_is_meteor(void* context, uint32_t weapon) noexcept {
    const auto* binding = static_cast<const MeteorBinding*>(context);
    const auto* definition = world_weapon_def(binding->world, weapon);
    return definition != nullptr && (definition->flags & OA_WEAPON_FLAG_METEOR) != 0;
}

/// Spawns one projectile through the host.
void host_spawn(
    void* context,
    uint32_t weapon,
    const oa::sim::meteor::MeteorVec3* position,
    const oa::sim::meteor::MeteorVec3* velocity
) noexcept {
    const auto* binding = static_cast<const MeteorBinding*>(context);
    const MeteorHost& host = *binding->host;
    if (host.spawn_projectile == nullptr || position == nullptr || velocity == nullptr)
        return;
    const FixedVec3 fixed_position{position->x, position->y, position->z};
    const FixedVec3 fixed_velocity{velocity->x, velocity->y, velocity->z};
    host.spawn_projectile(host.context, weapon, &fixed_position, &fixed_velocity);
}

/// Binds the shared callbacks to this module's world and host.
oa::sim::meteor::MeteorServices services_for(MeteorBinding& binding) noexcept {
    oa::sim::meteor::MeteorServices services{};
    services.context = &binding;
    services.random = host_random;
    services.find_weapon = host_find_weapon;
    services.weapon_is_meteor = host_weapon_is_meteor;
    services.missing_weapon = oa_ref_from_index(0);
    services.spawn = host_spawn;
    return services;
}

/// Members of this module's storm record.
constexpr oa::sim::meteor::StormFields<MeteorState> meteor_fields() noexcept {
    return {
        .next_strike_tick = &MeteorState::next_strike_tick,
        .weapon_name = &MeteorState::weapon_name,
        .radius = &MeteorState::radius,
        .hit_interval = &MeteorState::hit_interval,
        .active = &MeteorState::active,
        .strike_end_tick = &MeteorState::strike_end_tick,
        .origin_x = &MeteorState::origin_x,
        .origin_z = &MeteorState::origin_z,
        .duration = &MeteorState::duration,
        .weapon = &MeteorState::weapon,
        .enabled = &MeteorState::enabled,
        .next_hit_tick = &MeteorState::next_hit_tick,
        .target_x = &MeteorState::target_x,
        .target_z = &MeteorState::target_z,
        .strike_interval = &MeteorState::strike_interval,
    };
}

/// Members of this module's meteor settings.
constexpr oa::sim::meteor::StormSettings<MeteorSettings> meteor_keys() noexcept {
    return {
        .weapon = &MeteorSettings::weapon,
        .radius = &MeteorSettings::radius,
        .density = &MeteorSettings::density,
        .duration = &MeteorSettings::duration,
        .interval = &MeteorSettings::interval,
    };
}

} // namespace

void configure_meteors(MeteorState& state, const MeteorSettings& settings) noexcept {
    oa::sim::meteor::configure_meteors(state, meteor_fields(), settings, meteor_keys());
}

void enable_meteors(MeteorState& state) noexcept {
    oa::sim::meteor::enable_meteors(state, &MeteorState::enabled);
}

void disable_meteors(MeteorState& state) noexcept {
    oa::sim::meteor::disable_meteors(state, &MeteorState::enabled);
}

void reset_meteors(MeteorState& state, const World& world, const MeteorHost& host) noexcept {
    MeteorBinding binding{&world, &host};
    oa::sim::meteor::reset_meteors(state, meteor_fields(), services_for(binding));
}

void start_meteor_strike(MeteorState& state, const World& world, const MeteorHost& host) noexcept {
    MeteorBinding binding{&world, &host};
    oa::sim::meteor::start_meteor_strike(
        state,
        meteor_fields(),
        world.game.tick,
        world.game.map_width,
        world.game.map_height,
        services_for(binding)
    );
}

void step_meteors(MeteorState& state, const World& world, const MeteorHost& host) noexcept {
    MeteorBinding binding{&world, &host};
    oa::sim::meteor::step_meteors(
        state,
        meteor_fields(),
        world.game.tick,
        world.game.map_width,
        world.game.map_height,
        services_for(binding)
    );
}

} // namespace oa::sim::world_environment
