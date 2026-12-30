// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle setup, from clearing the order cursor to releasing the restart latch.
#include "oa/kingdoms/sim/core/mission_init.hpp"

#include "oa/data/mission_bind.hpp"
#include "oa/kingdoms/sim/core.hpp"

namespace oa::kingdoms::sim::core::tick {
namespace {

constexpr uint8_t default_order_mode = 1;
constexpr uint32_t latched_command = 0x40;
constexpr uint32_t placement_result = 0x80;
constexpr uint16_t no_feature = 0xffff;
constexpr int32_t campaign = 1;
constexpr uint8_t reading_features = 1;
constexpr uint8_t preparing_samples = 5;
constexpr uint8_t preparing_effects = 10;
constexpr uint8_t reading_explosions = 15;
constexpr uint8_t reading_sounds = 20;
constexpr uint8_t preparing_shots = 80;
constexpr uint8_t tables_ready = 100;
constexpr int32_t initial_wind_divisor = 5000;
constexpr uint16_t link_dialog_open = 0x10u;
constexpr uint16_t link_restart_mask =
    OA_KINGDOMS_LINK_LOCAL_LOST | OA_KINGDOMS_LINK_CLEARED | link_dialog_open;
constexpr uint8_t startup_complete = 0xff;

template <class T>
T required(T value, std::string_view name) noexcept {
    if (!value)
        not_implemented(name);
    return value;
}

void reserve_points(KingdomsGame& game, const MissionSetup& setup) noexcept {
    // One fixed set of working arrays per match, in bytes.
    constexpr uint32_t transformed = 2400;
    constexpr uint32_t projected = 1600;
    constexpr uint32_t assembled = 160;
    constexpr uint32_t total = transformed + projected + assembled;
    if (setup.points.size() < total || !setup.point_base ||
        setup.point_base > UINT32_MAX - (total - 1))
        not_implemented("model point storage");
    game.temp_xform_pts = setup.point_base;
    game.temp_projected_pts = setup.point_base + transformed;
    game.assem_pts = setup.point_base + transformed + projected;
}

} // namespace

bool MatchStartArgs::run(
    void (*operation)(void*), void* context, std::string_view name
) const noexcept {
    if (!operation && missing_service) {
        *missing_service = name;
        return false;
    }
    required(operation, name)(context);
    return !missing_service || missing_service->empty();
}

void core_init_mission_state(
    KingdomsGame& game, MatchClock& clock, const MatchStartArgs& start, const TickHooks& hooks
) noexcept {
    auto& setup = *required(start.mission, "mission setup");
    const auto& services = setup.services;
    void* context = services.context;
    if (start.missing_service)
        *start.missing_service = {};
    const auto run = [&](void (*operation)(void*), std::string_view name) {
        return start.run(operation, context, name);
    };
    if (!run(services.clear_messages, "clear_message_ring"))
        return;
    game.order_mode = default_order_mode;
    game.order_def = 0;
    game.command_flags &= ~(latched_command | placement_result);
    game.hover_unit = 0;
    game.hover_feature = no_feature;

    const auto header = setup.schema.header;
    const int32_t kind = oa::data::mission_bind::campaign_kind(&header);
    const auto& settings = *required(start.settings, "match settings");
    const uint8_t disabled = kind == campaign ? 0 : settings.disable_map_script;
    scenario::sim_open_map_script(
        setup.script,
        game,
        setup.gods,
        setup.schema,
        disabled,
        setup.test_multiscript,
        setup.script_hooks
    );
    if (!run(services.load_textures, "render_load_logo_textures"))
        return;
    game.load_percent = reading_features;
    if (!run(services.open_features, "net_list_feature_files"))
        return;
    game.load_percent = preparing_samples;
    combat::sim_enable_meteors(setup.cleanup_pending);
    if (!run(services.latch_samples, "sim_latch_sample_heads"))
        return;
    game.load_percent = preparing_effects;
    if (!run(services.create_emitters, "create_smoke_and_spray_emitters"))
        return;
    scenario::mission_state::sim_alloc_seat_objects(game, setup.seats);
    if (!run(services.clear_effects, "render_clear_effects_while_loading"))
        return;
    game.load_percent = reading_explosions;
    if (!run(services.load_explosions, "load_explosion_classes"))
        return;
    game.load_percent = reading_sounds;
    if (!run(services.load_sounds, "load_sound_classes"))
        return;
    game.load_percent = preparing_shots;
    combat::sim_alloc_weapon_array(setup.shots);
    game.load_percent = tables_ready;
    if (!run(services.load_terrain, "load_match_terrain"))
        return;
    setup.reset_camera(game);
    if (!run(services.load_movement, "tdf_load_moveinfo_and_canbuild"))
        return;
    auto& units = *required(start.units, "sim_allocate_unit_pool");
    pool::sim_allocate_unit_pool(units, settings.unit_modulus, setup.storage, setup.order);
    uint8_t progress = game.wreck_load_percent;
    features::sim_link_feature_wrecks(setup.features, progress, setup.pending_wrecks, setup.wreck);
    game.wreck_load_percent = progress;
    if (!run(services.close_features, "release_feature_files"))
        return;
    std::span<data::defs_movement::MovementClass, data::defs_movement::move_class_count> classes(
        required(start.classes, "movement classes"), data::defs_movement::move_class_count
    );
    movement::sim_build_class_paths(
        game,
        classes,
        setup.starts,
        setup.sites,
        *required(start.path_hooks, "sim_build_class_paths")
    );

    game.wind_strength_divisor = initial_wind_divisor;
    game.wind_next = 0;
    sim_step_wind(game, clock);
    reserve_points(game, setup);
    game.last_clock = static_cast<uint32_t>(
        required(hooks.milliseconds, "video_scale_display_clock")(hooks.context)
    );
    game.sim_tick = 0;
    commands::sim_snap_game_speed(setup.speed, game, kind);
    auto* radar = required(hooks.effect_slot, "render_effect_singleton")(hooks.context);
    required(services.load_blips, "render_load_radar_blips")(
        context, *required(radar, "render_effect_singleton")
    );
    if (start.missing_service && !start.missing_service->empty())
        return;
    economy::pool::sim_alloc_seat_resources(
        game,
        setup.pools,
        setup.grids,
        setup.grid_hooks,
        setup.profile,
        *required(setup.init_grids, "sim_init_seat_grids")
    );
    remote::sim_mark_allied_team_bytes(game, setup.allies);
    if (!run(services.create_search, "sim_alloc_ai_search"))
        return;
    if (!run(services.create_manager, "render_create_effect_manager"))
        return;
    if (!run(services.register_commands, "register_unit_commands"))
        return;
    if (!run(services.register_startup, "core_register_startup_hooks"))
        return;
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat)
        game.players[seat].units_built = 0;
    game.restart = 0;
    game.link_flags &= static_cast<uint16_t>(~link_restart_mask);
    game.startup_done = startup_complete;
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::core::tick
