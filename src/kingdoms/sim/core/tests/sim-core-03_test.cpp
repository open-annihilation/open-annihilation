// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Clock behaviour: the autostop switch, one wind sample, the iteration
// count, one simulation step, one frame, the ten seats, and match start.

#include "oa/kingdoms/sim/core.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "mission_fixture.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"
#include <memory>
#include <filesystem>
#include <vector>
#include <utility>

#include "oa/base/game_math.hpp"
#include "oa/base/geometry.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstring>
#include <ctime>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::sim::core::tick::CounterParts;
using oa::kingdoms::sim::core::tick::EffectSlot;
using oa::kingdoms::sim::core::tick::InputHold;
using oa::kingdoms::sim::core::tick::MatchClock;
using oa::kingdoms::sim::core::tick::MatchStartArgs;
using oa::kingdoms::sim::core::commands::GameSpeed;
using oa::kingdoms::sim::core::tick::TickHooks;
using oa::kingdoms::sim::core::tick::TickRecords;
using oa::kingdoms::sim::core::units::UnitEnv;
using oa::kingdoms::sim::core::walk::WalkHooks;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsMatchSettings;

constexpr int k_log_cap = 192;

struct World {
    std::string_view load_failure{};
    uint32_t sampled_ticks[k_log_cap]{};
    int before{};
    int samples{};
    const char* names[k_log_cap]{};
    int args[k_log_cap][4]{};
    int count{0};
    KingdomsGame* game{};
    EffectSlot effect{};
    int32_t now{0};
    int32_t clocks[6]{};
    int clock_n{0};
    int clock_i{0};
    uint64_t cycles{0};
    int32_t status_original[8]{};
    int32_t status_remaining[8]{};
    int status_n{0};
    int seat_mode[12]{};
    int seat_n{0};
    int sleep_arg[4]{};
    int sleep_n{0};
    bool arm_ready_on_sleep{false};
    int32_t session{0};
    int32_t between{1};
    uint32_t ready_byte{1};
    int pending_ones{0};
    uint32_t progress_byte{0};
    bool saw_progress{false};
    uint32_t host_seat_value{0};
    int32_t resolved{1};
    int32_t host_id_value{0};
    char account[32]{};
    char first_account[32]{};
    char key[32]{};
    char looked_up[32]{};
    uint32_t pending_values[4]{};
    int pending_value_n{0};
    int pending_value_i{0};
    int32_t anim_saw_changed{-1};
    int32_t chase_saw_changed{-1};
    char picture_dir[64]{};
    char picture_prefix[8]{};
    char built_dir[16]{};
    char built_suffix[8]{};
    int32_t desktop_a{0};
    int32_t desktop_b{0};
    char timing[1200]{};
    char timing_name[32]{};
    char timing_mode[8]{};
    uint32_t timing_count{0};
    bool timing_called{false};
    double second_at[2]{1.5, 3.25};
    int second_i{0};
    oa::kingdoms::sim::visibility::SightHooks sight{};
};

namespace sim = oa::kingdoms::sim;
using sim::core::tick::MissionFixture;

struct Fixture {
    std::unique_ptr<MissionFixture> mission{};
    KingdomsGame game{};
    KingdomsMatchSettings settings{};
    oa::kingdoms::sim::visibility::SightBuffers buffers{};
    oa::kingdoms::sim::visibility::SightQueue queue{};
    UnitEnv units{};
    WalkHooks walk{};
    uint32_t runtime_seed{1};
    oa::kingdoms::data::defs_movement::MovementClass classes[32]{};
    oa::kingdoms::sim::movement::PathGridHooks path{};
};

Fixture& fixture() {
    static Fixture storage;
    return storage;
}

World& world_of(void* context) {
    return *static_cast<World*>(context);
}

// The unit step's calls take no context; they log to the world of the case
// being run.
World* walking_world = nullptr;

void add(World& world, const char* name, int a = 0, int b = 0, int c = 0, int d = 0) {
    if (world.count >= k_log_cap) {
        std::fprintf(stderr, "not implemented: hook log\n");
        std::abort();
    }
    world.names[world.count] = name;
    world.args[world.count][0] = a;
    world.args[world.count][1] = b;
    world.args[world.count][2] = c;
    world.args[world.count][3] = d;
    world.count += 1;
}

int named(const World& world, const char* name) {
    int count = 0;
    for (int i = 0; i < world.count; ++i) {
        if (std::strcmp(world.names[i], name) == 0)
            count += 1;
    }
    return count;
}

void wipe(Fixture& held, World& world) {
    held = Fixture{};
    world = World{};
    world.game = &held.game;
    walking_world = &world;
    held.units.game = &held.game;
    world.ready_byte = 1;
    world.resolved = 1;
    world.between = 1;
    world.second_at[0] = 1.5;
    world.second_at[1] = 3.25;
}

int32_t milliseconds(void* context) {
    World& world = world_of(context);
    add(world, "video_scale_display_clock");
    if (world.clock_i < world.clock_n) {
        const int32_t sample = world.clocks[world.clock_i];
        world.clock_i += 1;
        return sample;
    }
    return world.now;
}

void counter(void* context, CounterParts& parts) {
    add(world_of(context), "performance counter");
    parts.low = 0x10;
    parts.high = 0x20;
}

double seconds(void* context) {
    World& world = world_of(context);
    add(world, "win_get_high_res_time");
    const int index = world.second_i;
    if (world.second_i < 2)
        world.second_i += 1;
    if (index == 0)
        return world.second_at[0];
    return world.second_at[1];
}

bool append_timing(
    void* context, const char* name, const char* mode, const char* bytes, uint32_t count
) {
    World& world = world_of(context);
    std::snprintf(world.timing_name, sizeof world.timing_name, "%s", name);
    std::snprintf(world.timing_mode, sizeof world.timing_mode, "%s", mode);
    add(world, "timing file", static_cast<int>(count));
    world.timing_called = true;
    world.timing_count = count;
    if (count < sizeof world.timing) {
        std::memcpy(world.timing, bytes, count);
        world.timing[count] = '\0';
    }
    return false;
}

void sleep_for(void* context, uint32_t milliseconds_count) {
    World& world = world_of(context);
    add(world, "sleep", static_cast<int>(milliseconds_count));
    if (world.sleep_n < 4) {
        world.sleep_arg[world.sleep_n] = static_cast<int>(milliseconds_count);
        world.sleep_n += 1;
    }
    if (world.arm_ready_on_sleep && world.game != nullptr) {
        world.game->loaded_gate =
            static_cast<uint8_t>(world.game->loaded_gate | static_cast<uint8_t>(0x08));
    }
}

uint64_t read_cycles(void* context) {
    World& world = world_of(context);
    add(world, "sim_accumulate_phase_cycles");
    world.cycles += 1;
    return world.cycles;
}

void log_only(void* context, const char* name) {
    add(world_of(context), name);
}

void dispatch_records(void* context) {
    log_only(context, "net_dispatch_records");
}

void scan_units(void* context) {
    log_only(context, "sim_scan_live_units");
}

void step_shots(void* context) {
    log_only(context, "sim_step_shot_records");
}

void destroy_fixed(void* context) {
    log_only(context, "cpp_destroy_object");
}

void tick_map(void* context) {
    log_only(context, "net_tick_map_features");
}

void tick_anim(void* context) {
    log_only(context, "render_tick_anim_plays");
    World& world = world_of(context);
    world.anim_saw_changed = world.game->wind_changed;
}

void chase(void* context) {
    log_only(context, "render_chase_focus");
    World& world = world_of(context);
    world.chase_saw_changed = world.game->wind_changed;
}

void prune(void* context) {
    log_only(context, "render_forward_effect_prune");
}

void smoke(void* context) {
    log_only(context, "render_step_smoke_emitter");
}

void advance(void* context) {
    log_only(context, "render_advance_effect_nodes");
}

void virtual_slot(void* context) {
    log_only(context, "cpp_noop_virt");
}

void walk_phase_mark(void*, oa::kingdoms::KingdomsPhaseTimer&, int32_t slot) {
    add(*walking_world, "walk_phase_mark", slot);
}

namespace visibility = oa::kingdoms::sim::visibility;

void expire_sights(
    visibility::SightQueue& queue, const KingdomsGame& game, const visibility::SightHooks& sight
) {
    OA_CHECK(&game == world_of(sight.context).game);
    if (queue.count != 0) {
        OA_CHECK(queue.count == 1);
        OA_CHECK(queue.entries[0].deadline == 49);
        OA_CHECK(game.sim_tick == 50);
        log_only(sight.context, "expire_sight_queue");
        queue.count = 0;
    }
}

void advance_messages(void* context) {
    log_only(context, "net_advance_message_ring");
}

void dispatch_keys(void* context) {
    log_only(context, "console_dispatch_key");
}

void edge_scroll(void* context) {
    log_only(context, "render_edge_scroll_view");
}

void list_units(void* context) {
    log_only(context, "render_list_playfield_units");
}

void send_ping(void* context) {
    log_only(context, "net_send_ping");
}

void step_countdown(void* context) {
    log_only(context, "core_step_countdown_timer");
}

void load_controllers(void* context, uint32_t) {
    log_only(context, "net_load_seat_controllers");
}

void spawn_units(void* context) {
    log_only(context, "sim_spawn_mission_units");
}

void camera_start(void* context) {
    log_only(context, "render_set_camera_to_start_entry");
}

void load_campaign(void* context, uint32_t) {
    log_only(context, "campaign_load_session_state");
}

void free_account(void* context, uint32_t) {
    log_only(context, "defs_free_hapibank");
}

void release_script(void* context, uint32_t) {
    log_only(context, "release_script");
}

void tick_player_status(void* context, int32_t original, int32_t remaining) {
    World& world = world_of(context);
    add(world, "net_tick_player_status", original, remaining);
    if (world.status_n < 8) {
        world.status_original[world.status_n] = original;
        world.status_remaining[world.status_n] = remaining;
        world.status_n += 1;
    }
}

void sync_object(void* context, int32_t argument) {
    add(world_of(context), "sync_object", argument);
}

EffectSlot* effect_slot(void* context) {
    World& world = world_of(context);
    add(world, "render_effect_singleton");
    return &world.effect;
}

void plot_visible(void* context, EffectSlot&) {
    log_only(context, "match_plot_visible_units");
}

void refresh_desktop(void* context, int32_t first, int32_t second) {
    World& world = world_of(context);
    add(world, "ui_hud_refresh_ingame_desktop", first, second);
    world.desktop_a = first;
    world.desktop_b = second;
}

void write_picture(void* context, const char* directory, const char* prefix) {
    World& world = world_of(context);
    add(world, "write_picture");
    if (directory != nullptr)
        std::snprintf(world.picture_dir, sizeof world.picture_dir, "%s", directory);
    if (prefix != nullptr)
        std::snprintf(world.picture_prefix, sizeof world.picture_prefix, "%s", prefix);
}

void init_seat(void* context, int32_t seat, int32_t mode, int32_t marker, int32_t extra) {
    World& world = world_of(context);
    add(world, "net_init_named_seat", seat, mode, marker, extra);
    if (world.seat_n < 12)
        world.seat_mode[world.seat_n] = mode;
    if (world.seat_n < 12)
        world.seat_n += 1;
}

void open_account(void* context, uint32_t, const char* name) {
    World& world = world_of(context);
    if (name != nullptr && named(world, "open_account") == 0)
        std::snprintf(world.first_account, sizeof world.first_account, "%s", name);
    add(world, "open_account");
    if (name != nullptr)
        std::snprintf(world.account, sizeof world.account, "%s", name);
}

int32_t section_has_key(void* context, uint32_t, const char* key) {
    World& world = world_of(context);
    add(world, "section_has_key");
    if (key != nullptr)
        std::snprintf(world.key, sizeof world.key, "%s", key);
    if (key != nullptr && std::strcmp(key, "BetweenMissions") == 0)
        return world.between;
    return 1;
}

int32_t session_kind(void* context, uint32_t mission) {
    add(world_of(context), "sim_mission_first_dword", static_cast<int>(mission));
    return world_of(context).session;
}

const char* mission_name(void* context, uint32_t) {
    log_only(context, "mission_name");
    return "isle";
}

uint32_t mission_ready(void* context, uint32_t, const char*) {
    log_only(context, "mission_ready");
    return world_of(context).ready_byte;
}

void build_path(
    void* context, int32_t, char*, const char* directory, const char*, const char* suffix
) {
    World& world = world_of(context);
    add(world, "vfs_build_variant_path");
    if (directory != nullptr)
        std::snprintf(world.built_dir, sizeof world.built_dir, "%s", directory);
    if (suffix != nullptr)
        std::snprintf(world.built_suffix, sizeof world.built_suffix, "%s", suffix);
}

uint32_t host_seat(void* context) {
    log_only(context, "net_find_host_seat");
    return world_of(context).host_seat_value;
}

void request_file(void* context, char*, oa::kingdoms::KingdomsPlayer&) {
    log_only(context, "net_alloc_file_request_slot");
}

uint32_t file_pending(void* context) {
    World& world = world_of(context);
    add(world, "net_any_file_slot_pending");
    if (world.game != nullptr &&
        world.game->start_percent == static_cast<uint8_t>(world.progress_byte)) {
        world.saw_progress = true;
    }
    if (world.pending_value_i < world.pending_value_n) {
        const uint32_t value = world.pending_values[world.pending_value_i];
        world.pending_value_i += 1;
        return value;
    }
    if (world.pending_ones > 0) {
        world.pending_ones -= 1;
        return 1u;
    }
    return 0u;
}

uint32_t file_progress(void* context) {
    log_only(context, "net_lowest_file_slot_progress");
    return world_of(context).progress_byte;
}

int32_t resolve_mission(void* context, uint32_t, const char*) {
    log_only(context, "defs_resolve_mission");
    return world_of(context).resolved;
}

const char* lookup_text(void* context, const char* key) {
    World& world = world_of(context);
    add(world, "lookup_text");
    std::snprintf(world.looked_up, sizeof world.looked_up, "%s", key);
    std::fprintf(stderr, "text %s\n", key);
    return "missing";
}

void report_failure(void* context, const char*) {
    log_only(context, "report_failure");
}

int32_t host_id(void* context) {
    log_only(context, "host_id");
    return world_of(context).host_id_value;
}

void refresh_class(void* context, oa::kingdoms::data::defs_movement::MovementClass*) {
    add(world_of(context), "refresh_move_class");
}

void bind(TickHooks& hooks, World& world) {
    hooks.context = &world;
    hooks.milliseconds = milliseconds;
    hooks.counter = counter;
    hooks.seconds = seconds;
    hooks.append_timing = append_timing;
    hooks.sleep = sleep_for;
    hooks.phase.context = &world;
    hooks.phase.read_cycles = read_cycles;
    hooks.dispatch_records = dispatch_records;
    hooks.sample_tick = [](void* context) {
        auto& observed = world_of(context);
        OA_CHECK(observed.samples == named(observed, "sim_scan_live_units"));
        if (observed.samples < k_log_cap)
            observed.sampled_ticks[observed.samples++] = observed.game->sim_tick;
    };
    hooks.scan_units = scan_units;
    hooks.step_shots = step_shots;
    hooks.destroy_fixed = destroy_fixed;
    hooks.tick_player_status = tick_player_status;
    hooks.tick_map_features = tick_map;
    hooks.tick_anim_plays = tick_anim;
    hooks.chase_focus = chase;
    hooks.prune_effects = prune;
    hooks.step_smoke = smoke;
    hooks.advance_effects = advance;
    hooks.effect_slot = effect_slot;
    hooks.virtual_slot = virtual_slot;
    hooks.sync_object = sync_object;
    hooks.advance_messages = advance_messages;
    hooks.plot_visible = plot_visible;
    hooks.dispatch_keys = dispatch_keys;
    hooks.edge_scroll = edge_scroll;
    hooks.list_units = list_units;
    hooks.refresh_desktop = refresh_desktop;
    hooks.write_picture = write_picture;
    hooks.send_ping = send_ping;
    hooks.step_countdown = step_countdown;
    hooks.init_seat = init_seat;
    hooks.open_account = open_account;
    hooks.section_has_key = section_has_key;
    hooks.load_controllers = load_controllers;
    hooks.session_kind = session_kind;
    hooks.mission_name = mission_name;
    hooks.mission_ready = mission_ready;
    hooks.build_path = build_path;
    hooks.host_seat = host_seat;
    hooks.request_file = request_file;
    hooks.file_pending = file_pending;
    hooks.file_progress = file_progress;
    hooks.resolve_mission = resolve_mission;
    hooks.lookup_text = lookup_text;
    hooks.report_failure = report_failure;
    hooks.spawn_units = spawn_units;
    hooks.camera_start = camera_start;
    hooks.load_campaign = load_campaign;
    hooks.free_account = free_account;
    hooks.release_script = release_script;
    hooks.host_id = host_id;
    world.sight.context = &world;
    world.sight.expire = expire_sights;
}

TickRecords records_of(Fixture& held, World& world) {
    held.walk.phase_mark = walk_phase_mark;
    held.units.game = &held.game;
    held.units.calls.context = &world;
    TickRecords records{};
    records.units = &held.units;
    records.walk = &held.walk;
    records.sight_queue = &held.queue;
    records.sight_hooks = &world.sight;
    return records;
}

void bind_start(MatchStartArgs& args, Fixture& held, World& world) {
    args.settings = &held.settings;
    held.mission = std::make_unique<MissionFixture>(
        held.game, oa::kingdoms::present::view::render_zero_camera_block
    );
    auto& m = *held.mission;
    auto& setup = m.setup;
    args.mission = &setup;
    held.settings.unit_modulus = 1;
    held.game.unit_def_count = 1;
    m.schema.header.kind = world.session;
    m.mission.header.kind = world.session;
    m.seats.available = 19;
    m.speed.target = 7;
    m.shots.count = 13;
    setup.order.context = &world;
    setup.order.order_mode = [](void* c) { return world_of(c).session; };
    setup.script_hooks.context = &m;
    setup.script_hooks.file_length = [](void*, const char*) { return 0; };
    setup.script_hooks.init_seat = [](void*, uint8_t, uint8_t, int8_t, const char*) {};
    setup.script_hooks.player_info = [](void* c, const KingdomsPlayer&) -> KingdomsPlayerInfo& {
        return static_cast<MissionFixture*>(c)->info;
    };
    setup.profile.context = &m;
    setup.profile.mission_string = [](void* c, oa_ref32, int32_t slot) {
        return sim::scenario::mission_units::sim_mission_string(
            static_cast<MissionFixture*>(c)->mission, slot
        );
    };
    setup.profile.load_file = [](void*, const char*, int32_t& n) -> const char* {
        n = -1;
        return nullptr;
    };
    setup.profile.apply_limits = setup.profile.apply_weights = [](void*, uint32_t) {};
    setup.grid_hooks.context = &world;
    setup.init_grids = [](KingdomsPlayer& player,
                          const KingdomsGame& game,
                          uint8_t*,
                          uint32_t,
                          const sim::orders::SeatGridHooks& calls) {
        OA_CHECK(player.occupied == 1 && game.sim_tick == 0);
        log_only(calls.context, "sim_init_seat_grids");
    };
    m.lobby.role = OA_KINGDOMS_NET_ROLE_NO_LOBBY;
    setup.allies.context = &m;
    setup.allies.setup_for = [](void* c, KingdomsGame&, int32_t) {
        return &static_cast<MissionFixture*>(c)->lobby;
    };
    auto& services = setup.services;
    services.context = &world;
    services.clear_messages = [](void* c) {
        auto& game = *world_of(c).game;
        game.ring_write = game.ring_read = 0;
        log_only(c, "clear_message_ring");
    };
    auto empty = +[](void*) {};
    services.load_textures = services.open_features = services.latch_samples = empty;
    services.create_emitters = services.clear_effects = services.load_explosions = empty;
    services.load_sounds = services.load_terrain = services.load_movement = empty;
    services.close_features = services.create_search = services.create_manager = empty;
    services.register_commands = services.register_startup = empty;
    services.load_blips = [](void* c, EffectSlot& slot) { OA_CHECK(&slot == &world_of(c).effect); };
    held.path.start_position = [](void*, uint32_t, sim::movement::PathStartPosition*, int32_t) {
        return 0;
    };
    held.path.clear_sample = [](void*, sim::movement::PathShoreSample* sample) {
        std::memset(static_cast<void*>(sample), 255, sizeof(*sample));
        sample->live = 0;
    };
    held.path.allocate_path_grid =
        [](void*, oa::kingdoms::data::defs_movement::MovementClass*, int32_t, int32_t) {};
    held.path.fill_path_grid = [](void*, oa::kingdoms::data::defs_movement::MovementClass*) {};
    world.sight.make_object = [](void*) { return &fixture().mission->refresh; };
    world.sight.arm_object = [](void*, visibility::SightRefreshObject& radar) {
        OA_CHECK(radar.mark == 1);
    };
    world.sight.finish_object = [](void* c, visibility::SightRefreshObject&) {
        log_only(c, "refill_sight");
    };
    args.sight = &held.buffers;
    args.sight_queue = &held.queue;
    args.sight_hooks = &world.sight;
    args.classes = held.classes;
    args.path_hooks = &held.path;
    held.path.context = &world;
    held.path.refresh_move_class = refresh_class;
    held.units.game = &held.game;
    held.units.calls.context = &world;
    args.units = &held.units;
}

MatchClock open_clock() {
    MatchClock clock{};
    clock.command_line = "";
    clock.runtime_seed = &fixture().runtime_seed;
    return clock;
}

void qualify(KingdomsGame& game, int index, uint32_t body) {
    oa::kingdoms::KingdomsPlayer& player = game.players[index];
    player.occupied = 1;
    player.status = 3;
    player.unit_limit = 1;
    player.body_tick = body;
}

uint32_t accum_bits(float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

void check_services() {
    const auto names = oa::kingdoms::sim::core::tick::not_implemented_routines();
    OA_CHECK(names.empty());
}

void check_shared() {
    uint32_t seeded = 0;
    oa::base::game_math::seed_random(seeded, 0);
    OA_CHECK(seeded == 0x66e29573u);
    seeded = 0;
    oa::base::game_math::seed_random(seeded, 1234);
    OA_CHECK(seeded == 0x66e291a1u);
    seeded = 0;
    oa::base::game_math::seed_random(seeded, 0x30);
    OA_CHECK(seeded == 0x66e29543u);

    uint32_t state = 1;
    OA_CHECK(oa::base::game_math::random_bounded(state, 10) == 7u);
    OA_CHECK(state == 16807u);
    OA_CHECK(oa::base::game_math::random_bounded(state, 0x4000) == 15089u);
    OA_CHECK(state == 282475249u);
    const uint32_t held = state;
    OA_CHECK(oa::base::game_math::random_bounded(state, 0) == 0u);
    OA_CHECK(state == held);
    OA_CHECK(oa::base::game_math::random_bounded(state, 1) == 0u);
    OA_CHECK(state == held);

    OA_CHECK(oa::base::game_math::sine_scaled(0, 10) == 0);
    OA_CHECK(oa::base::game_math::sine_scaled(0x4000, 10) == 10);
    OA_CHECK(oa::base::game_math::sine_scaled(6897, 10) == 6);
    OA_CHECK(oa::base::game_math::cosine_scaled(6897, 10) == 8);
    OA_CHECK(oa::base::game_math::sine_scaled(0xffff, 5) == 0);
    OA_CHECK(oa::base::game_math::sine_scaled(0x8000, -3) == 0);

    OA_CHECK(oa::base::game_math::direction(1, 0) == 16384);
    OA_CHECK(oa::base::game_math::direction(0, 1) == 0);
    OA_CHECK(oa::base::game_math::direction(0, -1) == 32768);
    OA_CHECK(oa::base::game_math::direction(-1, 0) == 49152);
    OA_CHECK(oa::base::game_math::direction(1, 1) == 8192);

    int32_t x = 1000;
    int32_t z = 0;
    oa::base::game_math::rotate_xz(0x4000, &x, &z);
    OA_CHECK(x == 0 && z == 1000);
    oa::base::game_math::rotate_xz(0, &x, &z);
    OA_CHECK(x == 0 && z == 1000);
    x = 1000;
    z = 0;
    oa::base::game_math::rotate_xz(-0x4000, &x, &z);
    OA_CHECK(x == 0 && z == -1000);

    OA_CHECK(oa::base::geometry::trig_sin(0) == 0);
    OA_CHECK(oa::base::geometry::trig_sin(0x4000) == 8192);
    OA_CHECK(oa::base::geometry::trig_cos(0) == 8192);
    OA_CHECK(oa::base::geometry::mul_high32(100000, 100000) == 2);
    OA_CHECK(oa::base::geometry::mul_high32(-2, 3) == -1);
    OA_CHECK(oa::base::geometry::mul_div(100, 3, 7) == 42);
    OA_CHECK(oa::base::geometry::mul_div(1, 1, 0) == 0);
    OA_CHECK(oa::base::geometry::mul_div(-5, 3, 2) == -7);

    oa::base::geometry::RotationMatrix matrix{};
    oa::base::geometry::rotation_matrix_build(&matrix, 0, 0, 0);
    OA_CHECK(matrix.m[0][0] == 8192);
    OA_CHECK(matrix.m[1][1] == 8192);
    OA_CHECK(matrix.m[2][2] == 8192);
    OA_CHECK(matrix.m[0][1] == 0 && matrix.m[0][2] == 0);
    OA_CHECK(matrix.m[1][0] == 0 && matrix.m[1][2] == 0);
    OA_CHECK(matrix.m[2][0] == 0 && matrix.m[2][1] == 0);
    const int32_t in[3] = {3, 4, 5};
    int32_t out[3] = {};
    oa::base::geometry::rotation_matrix_apply(&matrix, in, out);
    OA_CHECK(out[0] == 3 && out[1] == 4 && out[2] == 5);

    const oa::base::geometry::Vec3f crossed = oa::base::geometry::vec3f_cross(
        oa::base::geometry::Vec3f{1.f, 2.f, 3.f}, oa::base::geometry::Vec3f{4.f, 5.f, 6.f}
    );
    OA_CHECK(crossed.x == -3.f && crossed.y == 6.f && crossed.z == -3.f);

    // Program values with every angle and component distinct.
    oa::base::geometry::rotation_matrix_build(&matrix, 0x6c19, 0xa51f, 0xe29d);
    const int32_t first_rows[3][3] = {
        {-3776, 2504, -6825}, {-3338, -7430, -880}, {-6458, 2377, 4445}
    };
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column)
            OA_CHECK(matrix.m[row][column] == first_rows[row][column]);
    }
    const int32_t first_in[3] = {0, -3573, 1};
    oa::base::geometry::rotation_matrix_apply(&matrix, first_in, out);
    OA_CHECK(out[0] == 1454 && out[1] == 3240 && out[2] == 383);
    oa::base::geometry::rotation_matrix_build(&matrix, 0xeec9, 0x6a4d, 0x323f);
    const int32_t second_rows[3][3] = {
        {-2368, 6421, -4502}, {6617, 4161, 2455}, {4212, -2925, -6389}
    };
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column)
            OA_CHECK(matrix.m[row][column] == second_rows[row][column]);
    }
    const int32_t second_in[3] = {2, 2, 0};
    oa::base::geometry::rotation_matrix_apply(&matrix, second_in, out);
    OA_CHECK(out[0] == 0 && out[1] == 2 && out[2] == -2);

    OA_CHECK(oa::base::game_math::direction(-12, 131) == 0xfc47);
    OA_CHECK(oa::base::game_math::direction(3, 4) == 0x1a38);
    OA_CHECK(oa::base::game_math::direction(1, -1000) == 0x7ff6);

    x = 1989;
    z = 2721;
    oa::base::game_math::rotate_xz(static_cast<int16_t>(0xd4e9), &x, &z);
    OA_CHECK(x == 3347 && z == -397);
    x = 546;
    z = -2346;
    oa::base::game_math::rotate_xz(0x4000, &x, &z);
    OA_CHECK(x == 2346 && z == 546);

    const oa::base::geometry::Vec3f left{
        std::bit_cast<float>(0xc1e80000u),
        std::bit_cast<float>(0x42080000u),
        std::bit_cast<float>(0x4478f680u)
    };
    const oa::base::geometry::Vec3f right{
        std::bit_cast<float>(0x43abaedbu),
        std::bit_cast<float>(0x41300000u),
        std::bit_cast<float>(0x00000000u)
    };
    const oa::base::geometry::Vec3f product = oa::base::geometry::vec3f_cross(left, right);
    OA_CHECK(std::bit_cast<uint32_t>(product.x) == 0xc62b2978u);
    OA_CHECK(std::bit_cast<uint32_t>(product.y) == 0x48a6f6b4u);
    OA_CHECK(std::bit_cast<uint32_t>(product.z) == 0xc63b65c9u);
}

// The autostop switch as the original program read it, for these command
// lines, in the order of the cases below.
const char* const autostop_lines[] = {
    "-AutoStop=\n4",
    "-AutoStop=\v6",
    "-AutoStop=\f7",
    "-AutoStop=\r8",
    "-AutoStop=\t9",
    " -AutoStop= \t\r\n 11",
    "-AutoStop=",
    "-AutoStop=-",
    "-AutoStop=+",
    "-AutoStop=4294967296",
    "-AutoStop=-0",
    "-AutoStop=12ab",
    "-AutoStop=\x1f"
    "5",
    "-AutoStop=\xa0"
    "5",
};

// clang-format off
// Reference cases, generated: set qrppkpjwtt, 14 cases. Do not edit by hand.
enum AutostopSwitchBuffer : int8_t { autostop_switch_text, autostop_switch_ptd };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AutostopSwitchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AutostopSwitchCase {
    const char* name{};
    uint32_t result{};
    bool command_line_import_written{};
    uint32_t command_line_import_after{};
    bool seen_written{};
    uint8_t seen_after{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into autostop_switch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AutostopSwitchCase autostop_switch_cases[] = {
    {"'-AutoStop=\\n4'", 4u, false, 0, true, 1u, true, 4u, 0, 1},
    {"'-AutoStop=\\x0b6'", 6u, false, 0, true, 1u, true, 6u, 1, 1},
    {"'-AutoStop=\\x0c7'", 7u, false, 0, true, 1u, true, 7u, 2, 1},
    {"'-AutoStop=\\r8'", 8u, false, 0, true, 1u, true, 8u, 3, 1},
    {"'-AutoStop=\\t9'", 9u, false, 0, true, 1u, true, 9u, 4, 1},
    {"' -AutoStop= \\t\\r\\n 11'", 11u, false, 0, true, 1u, true, 11u, 5, 1},
    {"'-AutoStop=\\x0012'", 60u, false, 0, true, 1u, true, 60u, 6, 1},
    {"'-AutoStop=-'", 60u, false, 0, true, 1u, true, 60u, 7, 1},
    {"'-AutoStop=+'", 60u, false, 0, true, 1u, true, 60u, 8, 1},
    {"'-AutoStop=4294967296'", 0u, false, 0, true, 1u, false, 0, 9, 1},
    {"'-AutoStop=-0'", 0u, false, 0, true, 1u, false, 0, 10, 1},
    {"'-AutoStop=12ab'", 12u, false, 0, true, 1u, true, 12u, 11, 1},
    {"'-AutoStop=\\x1f5'", 60u, false, 0, true, 1u, true, 60u, 12, 1},
    {"'-AutoStop=\\xa05'", 60u, false, 0, true, 1u, true, 60u, 13, 1},
};
enum AutostopSwitchCalled : uint8_t { autostop_switch_calls_command_line, autostop_switch_calls_thread_record };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AutostopSwitchCall {
    AutostopSwitchCalled called{};
    uint8_t argument_count{};
    AutostopSwitchRef arguments[1]{};
    AutostopSwitchRef result{};
};
inline constexpr AutostopSwitchCall autostop_switch_calls[] = {
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
    {autostop_switch_calls_command_line, 0, {}, {autostop_switch_text, 0}},
};
// End of reference cases qrppkpjwtt.
// clang-format on

void check_autostop_cases() {
    OA_CHECK(
        sizeof autostop_lines / sizeof autostop_lines[0] ==
        sizeof autostop_switch_cases / sizeof autostop_switch_cases[0]
    );
    int index = 0;
    for (const AutostopSwitchCase& one : autostop_switch_cases) {
        MatchClock clock{};
        clock.command_line = autostop_lines[index];
        index += 1;
        OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == one.result);
        OA_CHECK(clock.autostop_seen == one.seen_after);
        OA_CHECK(clock.autostop_count == (one.count_written ? one.count_after : 0u));
        OA_CHECK(one.call_count == 1u);
        OA_CHECK(
            autostop_switch_calls[one.first_call].called == autostop_switch_calls_command_line
        );
    }
}

void check_autostop() {
    MatchClock clock{};
    // The sync gate starts set; the original only ever clears it.
    OA_CHECK(clock.sync_gate == 1);
    clock.command_line = "kingdoms.exe";
    OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 0u);
    OA_CHECK(clock.autostop_seen == 1);
    clock.command_line = "-AutoStop=99";
    OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 0u);

    clock = MatchClock{};
    clock.command_line = "play -AutoStop now";
    OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 60u);

    clock = MatchClock{};
    clock.command_line = "-AutoStop=12";
    OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 12u);
    clock.command_line = "-AutoStop=99";
    OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 12u);
    clock.command_line = nullptr;
    OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 12u);

    clock = MatchClock{};
    clock.command_line = "-AutoStop=0";
    OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 0u);
    OA_CHECK(clock.autostop_seen == 1);

    clock = MatchClock{};
    clock.command_line = "-AutoStop=no";
    OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 60u);

    clock = MatchClock{};
    clock.command_line = "-AutoStop=";
    OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 60u);

    clock = MatchClock{};
    clock.command_line = "xx-AutoStop=4";
    OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 4u);

    // Program values: the number wraps at 32 bits.
    struct Line {
        const char* text;
        uint32_t count;
    };

    const Line lines[] = {
        {"-AutoStop=4294967295", 4294967295u},
        {"-AutoStop=2147483648", 2147483648u},
        {"-AutoStop=-2147483649", 2147483647u},
        {"-AutoStop=99999999999", 1215752191u},
        {"-AutoStop=99999999999999999999999", 4135583743u},
        {"-AutoStop=-7", 4294967289u},
        {"-AutoStop=+3", 3u},
        {"-AutoStop= 5", 5u},
        {"-AutoStop=\t9", 9u},
        {"-AutoStop=0x10", 0u},
        {"-AutoStop=1e3", 1u},
        {"-AutoStop-AutoStop=5", 60u},
        {"-AutoStop =5", 60u},
        {"-autostop=5", 0u},
    };
    for (const Line& line : lines) {
        clock = MatchClock{};
        clock.command_line = line.text;
        OA_CHECK(oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == line.count);
    }
}

// The wind step as the original program computed it, for the cases below. The
// shared generator starts at 1 in every case.
// clang-format off
// Reference cases, generated: set kmgwzjxtnz, 51 cases. Do not edit by hand.
enum WindStepBuffer : int8_t { wind_step_game, wind_step_ptd };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindStepRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WindStepCase {
    const char* name{};
    int32_t game_min_wind{};
    int32_t game_max_wind{};
    uint32_t game_sim_tick{};
    uint32_t game_wind_next{};
    int32_t game_wind_x{};
    int32_t game_wind_y{};
    int32_t game_wind_speed{};
    uint16_t game_wind_dir{};
    uint16_t game_wind_changed{};
    uint32_t ptd_runtime_seed{};
    bool generator_written{};
    uint32_t generator_after{};
    /// Index into wind_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wind_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr WindStepCase wind_step_cases[] = {
    {"held at the deadline", 0, 0, 1000u, 1000u, 0, 0, 0, 0u, 257u, 3u, false, 0, 0, 1, 0, 0},
    {"still air", 0, 0, 1000u, 0u, 0, 0, 0, 5u, 0u, 6009u, false, 0, 1, 7, 0, 1},
    {"wide draw", 3, 13, 1000u, 0u, 0, 0, 0, 0u, 256u, 23402u, true, 282475249u, 8, 12, 1, 1},
    {"span below the minimum", 5, 1, 20u, 0u, 0, 0, 0, 0u, 0u, 1u, true, 16807u, 20, 13, 2, 1},
    {"wrapped step", 0, 0, 2147483648u, 1u, 0, 0, 0, 0u, 0u, 1u, false, 0, 33, 6, 3, 1},
    {"narrow draw", 20, 60, 5000u, 10u, 0, 0, 0, 40000u, 65534u, 3735928559u, true, 282475249u, 39, 18, 4, 1},
    {"east wind 0", 1000, 1000, 3000u, 5u, 0, 0, 0, 16384u, 0u, 12345u, true, 16807u, 57, 15, 5, 1},
    {"east wind 1", 1000, 1000, 3000u, 5u, 0, 0, 0, 16384u, 0u, 99999u, true, 16807u, 72, 15, 6, 1},
    {"east wind 2", 1000, 1000, 3000u, 5u, 0, 0, 0, 16384u, 0u, 3000000000u, true, 16807u, 87, 15, 7, 1},
    {"east wind 3", 1000, 1000, 3000u, 5u, 0, 0, 0, 16384u, 0u, 4026531839u, true, 16807u, 102, 15, 8, 1},
    {"east wind 4", 1000, 1000, 3000u, 5u, 0, 0, 0, 16384u, 0u, 777u, true, 16807u, 117, 15, 9, 1},
    {"seed 2026121303 case 0", 754, 2135, 2147483649u, 562035064u, -2035334107, -376, 360, 65014u, 169u, 392u, true, 282475249u, 132, 20, 10, 1},
    {"seed 2026121303 case 1", 4212, 7758, 3u, 1751309185u, -1569306079, 422956398, 513817690, 65132u, 2u, 4294966747u, false, 0, 152, 0, 11, 0},
    {"seed 2026121303 case 2", 2355, 1569, 4128693431u, 1263786452u, -321, -1249613045, -180, 2u, 45u, 255u, true, 16807u, 152, 20, 11, 1},
    {"seed 2026121303 case 3", 4073, 5935, 2508167181u, 453748629u, 65536, 516, -346, 26606u, 35950u, 80u, true, 282475249u, 172, 23, 12, 1},
    {"seed 2026121303 case 4", 830, 6319, 4u, 65536u, -1073741824, 311, 1105298277, 65535u, 36775u, 3u, false, 0, 195, 1, 13, 0},
    {"seed 2026121303 case 5", 2239, 281, 192u, 1174249955u, -111, 256, 1798846839, 8u, 65322u, 1528427540u, false, 0, 196, 0, 13, 0},
    {"seed 2026121303 case 6", 4205, 6623, 213u, 215u, 975172421, 65536, 1614983572, 65534u, 65076u, 2370006695u, false, 0, 196, 0, 13, 0},
    {"seed 2026121303 case 7", 4179, 582, 103u, 540u, 256, 256, 1073741823, 20706u, 10222u, 65535u, false, 0, 196, 0, 13, 0},
    {"seed 2026121303 case 8", 2742, 6302, 1011898517u, 2147483648u, -2064596897, -1724529165, -1750521820, 54172u, 29886u, 252984187u, false, 0, 196, 0, 13, 0},
    {"seed 2026121303 case 9", 1048, 2750, 3316228220u, 4294967295u, -403, -1151966866, -1623274652, 395u, 20037u, 4294966835u, false, 0, 196, 1, 13, 0},
    {"seed 2026121303 case 10", 1479, 1467, 1524322039u, 2532916837u, 1913799351, -1153410918, 50, 65250u, 53175u, 35u, false, 0, 197, 1, 13, 0},
    {"seed 2026121303 case 11", 3201, 7064, 4294966954u, 243u, -399599306, -466824008, -217131109, 59443u, 65465u, 32768u, true, 282475249u, 198, 22, 13, 1},
    {"seed 2026121303 case 12", 2449, 8213, 12u, 332u, -300, 6, 426, 635u, 110u, 4294966834u, false, 0, 220, 0, 14, 0},
    {"seed 2026121303 case 13", 3154, 7856, 522u, 1284665068u, 1242466334, 1330778261, -1295310635, 46986u, 34862u, 32768u, false, 0, 220, 0, 14, 0},
    {"seed 2026121303 case 14", 2720, 579, 25562971u, 3833671477u, 405, 7, 1599877556, 421u, 22915u, 190797712u, false, 0, 220, 1, 14, 0},
    {"seed 2026121303 case 15", 808, 1862, 4294967294u, 546750338u, 887815555, 1073741823, -367408827, 1u, 161u, 270u, true, 282475249u, 221, 22, 14, 1},
    {"seed 2026121303 case 16", 845, 6473, 256u, 1407687533u, -20, 610419999, -1651794722, 59283u, 65173u, 3126091457u, false, 0, 243, 1, 15, 0},
    {"seed 2026121303 case 17", 928, 4293, 562u, 493919603u, -515812358, 699303934, 3, 39334u, 32768u, 32767u, false, 0, 244, 0, 15, 0},
    {"seed 2026121303 case 18", 3381, 4689, 766170382u, 534006846u, -381, -109, 469, 65208u, 6354u, 255u, true, 282475249u, 244, 21, 15, 1},
    {"seed 2026121303 case 19", 4899, 2443, 2528387040u, 3055823175u, 2147483647, 271, 1073741823, 59063u, 3u, 32767u, false, 0, 265, 1, 16, 0},
    {"seed 2026121303 case 20", 1482, 2833, 3838922229u, 4294967267u, 530, 62320968, 1073741823, 57950u, 10540u, 298082954u, false, 0, 266, 0, 16, 0},
    {"seed 2026121303 case 21", 2681, 4370, 4294967294u, 151u, -1528939910, 1620097461, -15, 65535u, 65315u, 4106935792u, true, 282475249u, 266, 19, 16, 1},
    {"seed 2026121303 case 22", 3498, 5414, 322u, 431332269u, 4, -338, 2147483647, 25333u, 32768u, 32767u, false, 0, 285, 0, 17, 0},
    {"seed 2026121303 case 23", 528, 1692, 252464919u, 4294966782u, 4, 4, -385727077, 1u, 36585u, 2147483648u, false, 0, 285, 1, 17, 0},
    {"seed 2026121303 case 24", 663, 4103, 137u, 4294966926u, 1073741824, -1154995202, 969895616, 372u, 255u, 233u, false, 0, 286, 1, 17, 0},
    {"seed 2026121303 case 25", 4018, 5900, 3137269438u, 4294967282u, -1486272085, 427020800, 256, 9481u, 65407u, 896711653u, false, 0, 287, 1, 17, 0},
    {"seed 2026121303 case 26", 2963, 6853, 4294967295u, 2505334280u, -167, -506296336, -758433833, 65423u, 255u, 3852773401u, true, 282475249u, 288, 22, 17, 1},
    {"seed 2026121303 case 27", 4532, 1842, 1073741824u, 1329019844u, 255, 2046873440, 256, 64963u, 1u, 2937344144u, false, 0, 310, 1, 18, 0},
    {"seed 2026121303 case 28", 185, 5544, 224u, 4294967044u, -169, 65535, -224394120, 24043u, 65224u, 4294966955u, false, 0, 311, 0, 18, 0},
    {"seed 2026121303 case 29", 836, 7849, 2147483649u, 2871128684u, 1758662658, -2000333386, -386708190, 65535u, 4u, 4294967295u, false, 0, 311, 0, 18, 0},
    {"seed 2026121303 case 30", 1109, 6644, 485u, 345u, -1, -1834855907, 1161985368, 65292u, 35292u, 3131446590u, true, 282475249u, 311, 20, 18, 1},
    {"seed 2026121303 case 31", 2109, 5773, 965855263u, 1073741824u, -1816034184, 1073741823, 2147483647, 14333u, 256u, 1838109611u, false, 0, 331, 0, 19, 0},
    {"seed 2026121303 case 32", 665, 5695, 208u, 2776601468u, 2139884124, -562, -164, 64587u, 55002u, 65536u, false, 0, 331, 0, 19, 0},
    {"seed 2026121303 case 33", 4525, 1385, 4294966817u, 40u, -2026434114, -1968233823, -595, 22597u, 19125u, 4u, true, 16807u, 331, 19, 19, 1},
    {"seed 2026121303 case 34", 3579, 4552, 517u, 60730354u, 1575977683, 32768, 171, 53708u, 32768u, 3749065275u, false, 0, 350, 0, 20, 0},
    {"seed 2026121303 case 35", 741, 4211, 2049545695u, 1230536824u, (-2147483647 - 1), 1805229769, 0, 51023u, 191u, 2954690150u, true, 282475249u, 350, 20, 20, 1},
    {"seed 2026121303 case 36", 2867, 2447, 2719300088u, 256u, -360275590, 721807424, -1168404410, 8721u, 65246u, 1474743302u, true, 16807u, 370, 23, 21, 1},
    {"seed 2026121303 case 37", 1161, 59, 460828703u, 4294967149u, -212717433, -252, -93, 14454u, 44990u, 4294966864u, false, 0, 393, 0, 22, 0},
    {"seed 2026121303 case 38", 3760, 3334, 850641887u, 91u, 1767802846, 2, -554249611, 65534u, 451u, 1384808297u, true, 16807u, 393, 20, 22, 1},
    {"seed 2026121303 case 39", 34, 2783, 4294967144u, 468u, 1073741824, -967067783, 429, 584u, 48220u, 4111183092u, true, 282475249u, 413, 16, 23, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WindStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WindStepChange wind_step_changes[] = {
    {wind_step_game, 106354, 0x00},
    {wind_step_game, 106328, 0x32},
    {wind_step_game, 106329, 0x05},
    {wind_step_game, 106354, 0x01},
    {wind_step_ptd, 20, 0x58},
    {wind_step_ptd, 21, 0x7c},
    {wind_step_ptd, 22, 0xcd},
    {wind_step_ptd, 23, 0x4c},
    {wind_step_game, 106328, 0x7e},
    {wind_step_game, 106329, 0x04},
    {wind_step_game, 106336, 0x06},
    {wind_step_game, 106344, 0x08},
    {wind_step_game, 106348, 0x0a},
    {wind_step_game, 106352, 0xf1},
    {wind_step_game, 106353, 0x1a},
    {wind_step_game, 106354, 0x01},
    {wind_step_ptd, 20, 0x85},
    {wind_step_ptd, 21, 0xb4},
    {wind_step_ptd, 22, 0xab},
    {wind_step_ptd, 23, 0x2a},
    {wind_step_game, 106328, 0x6e},
    {wind_step_game, 106336, 0xfd},
    {wind_step_game, 106337, 0xff},
    {wind_step_game, 106338, 0xff},
    {wind_step_game, 106339, 0xff},
    {wind_step_game, 106344, 0x04},
    {wind_step_game, 106348, 0x05},
    {wind_step_game, 106352, 0xa7},
    {wind_step_game, 106353, 0xe1},
    {wind_step_game, 106354, 0x01},
    {wind_step_ptd, 20, 0xc0},
    {wind_step_ptd, 21, 0xe2},
    {wind_step_ptd, 22, 0x29},
    {wind_step_game, 106328, 0x96},
    {wind_step_game, 106331, 0x80},
    {wind_step_game, 106354, 0x01},
    {wind_step_ptd, 20, 0xc0},
    {wind_step_ptd, 21, 0xe2},
    {wind_step_ptd, 22, 0x29},
    {wind_step_game, 106328, 0x3c},
    {wind_step_game, 106329, 0x14},
    {wind_step_game, 106336, 0xe6},
    {wind_step_game, 106337, 0xff},
    {wind_step_game, 106338, 0xff},
    {wind_step_game, 106339, 0xff},
    {wind_step_game, 106344, 0xfa},
    {wind_step_game, 106345, 0xff},
    {wind_step_game, 106346, 0xff},
    {wind_step_game, 106347, 0xff},
    {wind_step_game, 106348, 0x1b},
    {wind_step_game, 106352, 0x31},
    {wind_step_game, 106353, 0xb7},
    {wind_step_game, 106354, 0xff},
    {wind_step_ptd, 20, 0xf6},
    {wind_step_ptd, 21, 0xdd},
    {wind_step_ptd, 22, 0xa1},
    {wind_step_ptd, 23, 0xc7},
    {wind_step_game, 106328, 0x8a},
    {wind_step_game, 106329, 0x0c},
    {wind_step_game, 106336, 0xdd},
    {wind_step_game, 106337, 0x02},
    {wind_step_game, 106344, 0xa9},
    {wind_step_game, 106345, 0x02},
    {wind_step_game, 106348, 0xe8},
    {wind_step_game, 106349, 0x03},
    {wind_step_game, 106352, 0xa7},
    {wind_step_game, 106353, 0x21},
    {wind_step_game, 106354, 0x01},
    {wind_step_ptd, 20, 0x18},
    {wind_step_ptd, 21, 0x32},
    {wind_step_ptd, 22, 0xa0},
    {wind_step_ptd, 23, 0x9d},
    {wind_step_game, 106328, 0x5c},
    {wind_step_game, 106329, 0x0d},
    {wind_step_game, 106336, 0xdd},
    {wind_step_game, 106337, 0x02},
    {wind_step_game, 106344, 0xa9},
    {wind_step_game, 106345, 0x02},
    {wind_step_game, 106348, 0xe8},
    {wind_step_game, 106349, 0x03},
    {wind_step_game, 106352, 0xa7},
    {wind_step_game, 106353, 0x21},
    {wind_step_game, 106354, 0x01},
    {wind_step_ptd, 20, 0xe6},
    {wind_step_ptd, 21, 0x46},
    {wind_step_ptd, 22, 0xc1},
    {wind_step_ptd, 23, 0xfb},
    {wind_step_game, 106328, 0x20},
    {wind_step_game, 106329, 0x0d},
    {wind_step_game, 106336, 0xdd},
    {wind_step_game, 106337, 0x02},
    {wind_step_game, 106344, 0xa9},
    {wind_step_game, 106345, 0x02},
    {wind_step_game, 106348, 0xe8},
    {wind_step_game, 106349, 0x03},
    {wind_step_game, 106352, 0xa7},
    {wind_step_game, 106353, 0x21},
    {wind_step_game, 106354, 0x01},
    {wind_step_ptd, 20, 0xc3},
    {wind_step_ptd, 21, 0x84},
    {wind_step_ptd, 22, 0xad},
    {wind_step_ptd, 23, 0x5a},
    {wind_step_game, 106328, 0xa8},
    {wind_step_game, 106329, 0x0c},
    {wind_step_game, 106336, 0xdd},
    {wind_step_game, 106337, 0x02},
    {wind_step_game, 106344, 0xa9},
    {wind_step_game, 106345, 0x02},
    {wind_step_game, 106348, 0xe8},
    {wind_step_game, 106349, 0x03},
    {wind_step_game, 106352, 0xa7},
    {wind_step_game, 106353, 0x21},
    {wind_step_game, 106354, 0x01},
    {wind_step_ptd, 20, 0xc6},
    {wind_step_ptd, 21, 0x5a},
    {wind_step_ptd, 22, 0x23},
    {wind_step_ptd, 23, 0x30},
    {wind_step_game, 106328, 0x4e},
    {wind_step_game, 106329, 0x0c},
    {wind_step_game, 106336, 0xdd},
    {wind_step_game, 106337, 0x02},
    {wind_step_game, 106344, 0xa9},
    {wind_step_game, 106345, 0x02},
    {wind_step_game, 106348, 0xe8},
    {wind_step_game, 106349, 0x03},
    {wind_step_game, 106352, 0xa7},
    {wind_step_game, 106353, 0x21},
    {wind_step_game, 106354, 0x01},
    {wind_step_ptd, 20, 0xa8},
    {wind_step_ptd, 21, 0xf9},
    {wind_step_ptd, 22, 0x0f},
    {wind_step_ptd, 23, 0x0a},
    {wind_step_game, 106328, 0x5b},
    {wind_step_game, 106329, 0x00},
    {wind_step_game, 106330, 0x00},
    {wind_step_game, 106331, 0x80},
    {wind_step_game, 106336, 0x39},
    {wind_step_game, 106337, 0x02},
    {wind_step_game, 106338, 0x00},
    {wind_step_game, 106339, 0x00},
    {wind_step_game, 106344, 0x29},
    {wind_step_game, 106345, 0x03},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0xdd},
    {wind_step_game, 106349, 0x03},
    {wind_step_game, 106352, 0xe7},
    {wind_step_game, 106353, 0x18},
    {wind_step_ptd, 20, 0x2b},
    {wind_step_ptd, 21, 0xba},
    {wind_step_ptd, 22, 0x26},
    {wind_step_ptd, 23, 0x05},
    {wind_step_game, 106328, 0x11},
    {wind_step_game, 106329, 0xdd},
    {wind_step_game, 106330, 0x16},
    {wind_step_game, 106331, 0xf6},
    {wind_step_game, 106336, 0xbd},
    {wind_step_game, 106337, 0xf9},
    {wind_step_game, 106344, 0xbd},
    {wind_step_game, 106345, 0x06},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0x33},
    {wind_step_game, 106349, 0x09},
    {wind_step_game, 106350, 0x00},
    {wind_step_game, 106351, 0x00},
    {wind_step_game, 106352, 0xa9},
    {wind_step_game, 106353, 0xe1},
    {wind_step_ptd, 20, 0xc6},
    {wind_step_ptd, 21, 0x57},
    {wind_step_ptd, 22, 0x67},
    {wind_step_ptd, 23, 0x03},
    {wind_step_game, 106328, 0x67},
    {wind_step_game, 106329, 0x98},
    {wind_step_game, 106330, 0x7f},
    {wind_step_game, 106331, 0x95},
    {wind_step_game, 106336, 0x03},
    {wind_step_game, 106337, 0xff},
    {wind_step_game, 106338, 0xff},
    {wind_step_game, 106339, 0xff},
    {wind_step_game, 106344, 0xee},
    {wind_step_game, 106345, 0xef},
    {wind_step_game, 106346, 0xff},
    {wind_step_game, 106347, 0xff},
    {wind_step_game, 106348, 0x1a},
    {wind_step_game, 106349, 0x10},
    {wind_step_game, 106350, 0x00},
    {wind_step_game, 106351, 0x00},
    {wind_step_game, 106352, 0xdf},
    {wind_step_game, 106353, 0x82},
    {wind_step_game, 106354, 0x6f},
    {wind_step_ptd, 20, 0xd3},
    {wind_step_ptd, 21, 0xdd},
    {wind_step_ptd, 22, 0x2b},
    {wind_step_ptd, 23, 0x01},
    {wind_step_game, 106354, 0xa6},
    {wind_step_game, 106354, 0x44},
    {wind_step_game, 106354, 0xb6},
    {wind_step_game, 106328, 0x22},
    {wind_step_game, 106329, 0xff},
    {wind_step_game, 106330, 0xff},
    {wind_step_game, 106331, 0xff},
    {wind_step_game, 106336, 0x4f},
    {wind_step_game, 106337, 0x01},
    {wind_step_game, 106338, 0x00},
    {wind_step_game, 106339, 0x00},
    {wind_step_game, 106344, 0xc0},
    {wind_step_game, 106345, 0x11},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0xcc},
    {wind_step_game, 106349, 0x11},
    {wind_step_game, 106350, 0x00},
    {wind_step_game, 106351, 0x00},
    {wind_step_game, 106352, 0x24},
    {wind_step_game, 106353, 0x03},
    {wind_step_ptd, 20, 0xc3},
    {wind_step_ptd, 21, 0x1e},
    {wind_step_ptd, 22, 0x25},
    {wind_step_ptd, 23, 0xa2},
    {wind_step_game, 106354, 0x82},
    {wind_step_game, 106328, 0x58},
    {wind_step_game, 106329, 0x00},
    {wind_step_game, 106330, 0x00},
    {wind_step_game, 106331, 0x00},
    {wind_step_game, 106336, 0x56},
    {wind_step_game, 106337, 0x04},
    {wind_step_game, 106338, 0x00},
    {wind_step_game, 106339, 0x00},
    {wind_step_game, 106344, 0x8f},
    {wind_step_game, 106345, 0x05},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0x0d},
    {wind_step_game, 106349, 0x07},
    {wind_step_game, 106350, 0x00},
    {wind_step_game, 106351, 0x00},
    {wind_step_game, 106352, 0xf2},
    {wind_step_game, 106353, 0x1a},
    {wind_step_ptd, 20, 0x99},
    {wind_step_ptd, 21, 0x53},
    {wind_step_ptd, 22, 0x98},
    {wind_step_ptd, 23, 0x03},
    {wind_step_game, 106354, 0x94},
    {wind_step_game, 106328, 0x68},
    {wind_step_game, 106329, 0xd5},
    {wind_step_game, 106330, 0xaa},
    {wind_step_game, 106331, 0x2d},
    {wind_step_game, 106336, 0x47},
    {wind_step_game, 106337, 0x0a},
    {wind_step_game, 106338, 0x00},
    {wind_step_game, 106339, 0x00},
    {wind_step_game, 106344, 0x38},
    {wind_step_game, 106345, 0x0e},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0x8c},
    {wind_step_game, 106349, 0x11},
    {wind_step_game, 106352, 0xa9},
    {wind_step_game, 106353, 0x19},
    {wind_step_game, 106354, 0xd3},
    {wind_step_ptd, 20, 0xc6},
    {wind_step_ptd, 21, 0x57},
    {wind_step_ptd, 22, 0x67},
    {wind_step_ptd, 23, 0x03},
    {wind_step_game, 106354, 0x02},
    {wind_step_game, 106328, 0x76},
    {wind_step_game, 106336, 0x4e},
    {wind_step_game, 106337, 0x0a},
    {wind_step_game, 106338, 0x00},
    {wind_step_game, 106339, 0x00},
    {wind_step_game, 106344, 0x34},
    {wind_step_game, 106345, 0x0d},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0xbf},
    {wind_step_game, 106349, 0x10},
    {wind_step_game, 106350, 0x00},
    {wind_step_game, 106351, 0x00},
    {wind_step_game, 106352, 0xf0},
    {wind_step_game, 106353, 0x1a},
    {wind_step_ptd, 20, 0xf3},
    {wind_step_ptd, 21, 0xc4},
    {wind_step_ptd, 22, 0x89},
    {wind_step_ptd, 23, 0x9e},
    {wind_step_game, 106354, 0xe8},
    {wind_step_game, 106354, 0xfe},
    {wind_step_game, 106354, 0x7e},
    {wind_step_game, 106328, 0x59},
    {wind_step_game, 106329, 0x00},
    {wind_step_game, 106330, 0x00},
    {wind_step_game, 106331, 0x00},
    {wind_step_game, 106336, 0xf5},
    {wind_step_game, 106337, 0x09},
    {wind_step_game, 106338, 0x00},
    {wind_step_game, 106339, 0x00},
    {wind_step_game, 106344, 0x16},
    {wind_step_game, 106345, 0x0d},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0x72},
    {wind_step_game, 106349, 0x10},
    {wind_step_game, 106350, 0x00},
    {wind_step_game, 106351, 0x00},
    {wind_step_game, 106352, 0x80},
    {wind_step_game, 106353, 0x1a},
    {wind_step_ptd, 20, 0x78},
    {wind_step_ptd, 21, 0x4a},
    {wind_step_ptd, 22, 0x2a},
    {wind_step_ptd, 23, 0x04},
    {wind_step_game, 106354, 0x00},
    {wind_step_game, 106328, 0x7b},
    {wind_step_game, 106329, 0x02},
    {wind_step_game, 106336, 0x0d},
    {wind_step_game, 106337, 0x03},
    {wind_step_game, 106338, 0x00},
    {wind_step_game, 106339, 0x00},
    {wind_step_game, 106345, 0x04},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0x1f},
    {wind_step_game, 106349, 0x05},
    {wind_step_game, 106350, 0x00},
    {wind_step_game, 106351, 0x00},
    {wind_step_game, 106352, 0xfd},
    {wind_step_game, 106353, 0x19},
    {wind_step_game, 106354, 0xdd},
    {wind_step_ptd, 20, 0x09},
    {wind_step_ptd, 21, 0xd7},
    {wind_step_ptd, 22, 0x92},
    {wind_step_ptd, 23, 0x2d},
    {wind_step_game, 106328, 0xb7},
    {wind_step_game, 106329, 0xfe},
    {wind_step_game, 106330, 0xff},
    {wind_step_game, 106331, 0xff},
    {wind_step_game, 106336, 0x7c},
    {wind_step_game, 106338, 0x00},
    {wind_step_game, 106339, 0x00},
    {wind_step_game, 106344, 0x98},
    {wind_step_game, 106345, 0x02},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106349, 0x11},
    {wind_step_game, 106350, 0x00},
    {wind_step_game, 106351, 0x00},
    {wind_step_game, 106352, 0xec},
    {wind_step_game, 106353, 0x39},
    {wind_step_ptd, 20, 0xb7},
    {wind_step_ptd, 21, 0xae},
    {wind_step_ptd, 22, 0x33},
    {wind_step_game, 106328, 0x57},
    {wind_step_game, 106329, 0x96},
    {wind_step_game, 106330, 0x29},
    {wind_step_game, 106331, 0x7a},
    {wind_step_game, 106336, 0x61},
    {wind_step_game, 106337, 0xf6},
    {wind_step_game, 106338, 0xff},
    {wind_step_game, 106339, 0xff},
    {wind_step_game, 106344, 0x9e},
    {wind_step_game, 106345, 0x0a},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0x54},
    {wind_step_game, 106349, 0x0e},
    {wind_step_game, 106352, 0x40},
    {wind_step_game, 106353, 0xe2},
    {wind_step_ptd, 20, 0x91},
    {wind_step_ptd, 21, 0xbb},
    {wind_step_ptd, 22, 0x94},
    {wind_step_ptd, 23, 0x9e},
    {wind_step_game, 106328, 0x8e},
    {wind_step_game, 106329, 0x3a},
    {wind_step_game, 106330, 0x15},
    {wind_step_game, 106331, 0xa2},
    {wind_step_game, 106336, 0xf6},
    {wind_step_game, 106337, 0x00},
    {wind_step_game, 106338, 0x00},
    {wind_step_game, 106339, 0x00},
    {wind_step_game, 106344, 0x29},
    {wind_step_game, 106345, 0x0b},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0x33},
    {wind_step_game, 106349, 0x0b},
    {wind_step_game, 106350, 0x00},
    {wind_step_game, 106351, 0x00},
    {wind_step_game, 106352, 0xb8},
    {wind_step_game, 106353, 0x03},
    {wind_step_game, 106354, 0xdf},
    {wind_step_ptd, 20, 0xb1},
    {wind_step_ptd, 21, 0xd2},
    {wind_step_ptd, 22, 0xb5},
    {wind_step_ptd, 23, 0xaa},
    {wind_step_game, 106328, 0x93},
    {wind_step_game, 106329, 0xc4},
    {wind_step_game, 106330, 0xb3},
    {wind_step_game, 106331, 0x32},
    {wind_step_game, 106336, 0x01},
    {wind_step_game, 106337, 0xf6},
    {wind_step_game, 106338, 0xff},
    {wind_step_game, 106339, 0xff},
    {wind_step_game, 106344, 0xc3},
    {wind_step_game, 106345, 0x0a},
    {wind_step_game, 106348, 0xb0},
    {wind_step_game, 106349, 0x0e},
    {wind_step_game, 106350, 0x00},
    {wind_step_game, 106351, 0x00},
    {wind_step_game, 106352, 0xa5},
    {wind_step_game, 106353, 0xe1},
    {wind_step_ptd, 20, 0x88},
    {wind_step_ptd, 21, 0x04},
    {wind_step_ptd, 22, 0x9a},
    {wind_step_ptd, 23, 0x50},
    {wind_step_game, 106328, 0x1c},
    {wind_step_game, 106329, 0x00},
    {wind_step_game, 106336, 0xe3},
    {wind_step_game, 106339, 0x00},
    {wind_step_game, 106344, 0x07},
    {wind_step_game, 106345, 0x01},
    {wind_step_game, 106346, 0x00},
    {wind_step_game, 106347, 0x00},
    {wind_step_game, 106348, 0x5b},
    {wind_step_game, 106352, 0x39},
    {wind_step_game, 106353, 0x1d},
    {wind_step_game, 106354, 0x5d},
    {wind_step_ptd, 20, 0xe7},
    {wind_step_ptd, 21, 0x67},
    {wind_step_ptd, 22, 0xd0},
    {wind_step_ptd, 23, 0x41},
};
enum WindStepCalled : uint8_t { wind_step_calls_thread_record };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WindStepCall {
    WindStepCalled called{};
    uint8_t argument_count{};
    WindStepRef arguments[1]{};
    WindStepRef result{};
};
inline constexpr WindStepCall wind_step_calls[] = {
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
    {wind_step_calls_thread_record, 0, {}, {wind_step_ptd, 0}},
};
// End of reference cases kmgwzjxtnz.
// clang-format on

alignas(KingdomsGame) unsigned char wind_expected[sizeof(KingdomsGame)];

void check_wind() {
    for (const WindStepCase& one : wind_step_cases) {
        Fixture& held = fixture();
        World world{};
        wipe(held, world);
        KingdomsGame& game = held.game;
        MatchClock clock = open_clock();
        clock.generator = 1;
        held.runtime_seed = one.ptd_runtime_seed;
        game.min_wind = one.game_min_wind;
        game.max_wind = one.game_max_wind;
        game.sim_tick = one.game_sim_tick;
        game.wind_next = one.game_wind_next;
        game.wind_x = one.game_wind_x;
        game.wind_y = one.game_wind_y;
        game.wind_speed = one.game_wind_speed;
        game.wind_dir = static_cast<int16_t>(one.game_wind_dir);
        game.wind_changed = one.game_wind_changed;
        std::memcpy(wind_expected, &game, sizeof game);
        unsigned char thread[116] = {};
        std::memcpy(thread + 20, &one.ptd_runtime_seed, sizeof one.ptd_runtime_seed);
        for (uint32_t i = one.first_change; i < one.first_change + one.change_count; ++i) {
            const WindStepChange& change = wind_step_changes[i];
            if (change.buffer == wind_step_game)
                wind_expected[change.offset] = change.value;
            else
                thread[change.offset] = change.value;
        }
        oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
        OA_CHECK(std::memcmp(wind_expected, &game, sizeof game) == 0);
        uint32_t seed_after = 0;
        std::memcpy(&seed_after, thread + 20, sizeof seed_after);
        OA_CHECK(held.runtime_seed == seed_after);
        OA_CHECK(clock.generator == (one.generator_written ? one.generator_after : 1u));
        const bool drew = (game.wind_changed & 1u) != 0;
        OA_CHECK(one.call_count == (drew ? 1u : 0u));
        if (one.call_count == 1u)
            OA_CHECK(wind_step_calls[one.first_call].called == wind_step_calls_thread_record);
    }

    // Program values: a deadline equal to the step holds; the runtime draw
    // keeps fifteen bits.
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    KingdomsGame& game = held.game;
    MatchClock clock = open_clock();
    clock.generator = 9;
    held.runtime_seed = 3;
    game.sim_tick = 1000;
    game.wind_next = 1000;
    game.wind_changed = 0x0101;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_changed == 0x0100);
    OA_CHECK(game.wind_next == 1000u);
    OA_CHECK(clock.generator == 9u);
    OA_CHECK(held.runtime_seed == 3u);
    OA_CHECK(game.wind_speed == 0 && game.wind_dir == 0);
    OA_CHECK(game.wind_x == 0 && game.wind_y == 0);

    wipe(held, world);
    clock = open_clock();
    clock.generator = 1;
    held.runtime_seed = 6009;
    game.sim_tick = 1000;
    game.wind_dir = 5;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_next == 1330u);
    OA_CHECK(held.runtime_seed == 0x4ccd7c58u);

    wipe(held, world);
    clock = open_clock();
    clock.generator = 1;
    held.runtime_seed = 23402;
    game.min_wind = 3;
    game.max_wind = 13;
    game.sim_tick = 1000;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_x == 6 && game.wind_y == 8);
    OA_CHECK(game.wind_next == 1150u);
    OA_CHECK(held.runtime_seed == 0x2aabb485u);
}

void prepare_at(
    KingdomsGame& game, MatchClock& clock, GameSpeed& speed, World& world, int32_t now
) {
    world.now = now;
    TickHooks hooks{};
    bind(hooks, world);
    oa::kingdoms::sim::core::tick::sim_prepare_tick(game, clock, speed, hooks);
}

// One clock sample as the original program computed it, for the cases below.
// No seat is occupied, the lock byte is clear and the lock ratio is 2.
// clang-format off
// Reference cases, generated: set vjgqhthmnj, 7 cases. Do not edit by hand.
enum PrepareStepBuffer : int8_t { prepare_step_game, prepare_step_speed, prepare_step_app, prepare_step_ptd };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PrepareStepRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PrepareStepCase {
    const char* name{};
    uint32_t game_last_clock{};
    int32_t game_tick_iterations{};
    int32_t game_clock_step{};
    /// Bit pattern.
    uint32_t game_clock_accum{};
    uint32_t game_sim_tick{};
    int16_t game_frame_streak{};
    uint16_t game_pause_bit{};
    uint32_t game_behind_seat{};
    int32_t game_tick_lag{};
    int32_t speed_target{};
    int32_t speed_live{};
    PrepareStepRef app_speed{};
    bool lock_step_written{};
    uint8_t lock_step_after{};
    bool lock_ratio_written{};
    uint32_t lock_ratio_after{};
    /// Index into prepare_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into prepare_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PrepareStepCase prepare_step_cases[] = {
    {"one tenth", 0u, 0, 0, 0x00000000u, 0u, 0, 0u, 0u, 0, 10, 10, {prepare_step_speed, 0}, false, 0, false, 0, 0, 5, 0, 1},
    {"clamp", 0u, 0, 0, 0x00000000u, 0u, 0, 0u, 0u, 0, 10, 10, {prepare_step_speed, 0}, false, 0, false, 0, 5, 4, 1, 1},
    {"clamp with fraction", 0u, 0, 0, 0x3e800000u, 0u, 0, 0u, 0u, 0, 10, 10, {prepare_step_speed, 0}, false, 0, false, 0, 9, 4, 2, 1},
    {"whole past 32 bits", 0u, 0, 0, 0x00000000u, 0u, 0, 0u, 0u, 0, 30, 30, {prepare_step_speed, 0}, false, 0, false, 0, 13, 10, 3, 1},
    {"whole past 32 bits, negative low half", 0u, 0, 0, 0x3f000000u, 0u, 0, 0u, 0u, 0, 30, 30, {prepare_step_speed, 0}, false, 0, false, 0, 23, 4, 4, 1},
    {"whole past 32 bits, small low half", 0u, 0, 0, 0x00000000u, 0u, 0, 0u, 0u, 0, 30, 30, {prepare_step_speed, 0}, false, 0, false, 0, 27, 11, 5, 1},
    {"whole past 32 bits, live 25", 100u, 0, 0, 0x3f400000u, 0u, 0, 0u, 0u, 0, 25, 25, {prepare_step_speed, 0}, false, 0, false, 0, 38, 10, 6, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PrepareStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PrepareStepChange prepare_step_changes[] = {
    {prepare_step_game, 106292, 0x03},
    {prepare_step_game, 106296, 0x03},
    {prepare_step_game, 106300, 0x03},
    {prepare_step_game, 106312, 0xff},
    {prepare_step_game, 106313, 0xff},
    {prepare_step_game, 106292, 0x06},
    {prepare_step_game, 106296, 0x05},
    {prepare_step_game, 106300, 0x06},
    {prepare_step_game, 106312, 0x01},
    {prepare_step_game, 106292, 0x09},
    {prepare_step_game, 106296, 0x05},
    {prepare_step_game, 106300, 0x09},
    {prepare_step_game, 106312, 0x01},
    {prepare_step_game, 106292, 0xff},
    {prepare_step_game, 106293, 0xff},
    {prepare_step_game, 106294, 0xff},
    {prepare_step_game, 106295, 0x7f},
    {prepare_step_game, 106296, 0x05},
    {prepare_step_game, 106300, 0xff},
    {prepare_step_game, 106301, 0xff},
    {prepare_step_game, 106302, 0xff},
    {prepare_step_game, 106303, 0x7f},
    {prepare_step_game, 106312, 0x01},
    {prepare_step_game, 106295, 0x40},
    {prepare_step_game, 106303, 0x40},
    {prepare_step_game, 106312, 0xff},
    {prepare_step_game, 106313, 0xff},
    {prepare_step_game, 106292, 0x56},
    {prepare_step_game, 106293, 0x55},
    {prepare_step_game, 106294, 0x55},
    {prepare_step_game, 106295, 0x55},
    {prepare_step_game, 106296, 0x02},
    {prepare_step_game, 106300, 0x56},
    {prepare_step_game, 106301, 0x55},
    {prepare_step_game, 106302, 0x55},
    {prepare_step_game, 106303, 0x55},
    {prepare_step_game, 106312, 0xff},
    {prepare_step_game, 106313, 0xff},
    {prepare_step_game, 106292, 0xf0},
    {prepare_step_game, 106293, 0xff},
    {prepare_step_game, 106294, 0xff},
    {prepare_step_game, 106295, 0x7f},
    {prepare_step_game, 106296, 0x05},
    {prepare_step_game, 106300, 0x8c},
    {prepare_step_game, 106301, 0xff},
    {prepare_step_game, 106302, 0xff},
    {prepare_step_game, 106303, 0x7f},
    {prepare_step_game, 106312, 0x01},
};
enum PrepareStepCalled : uint8_t { prepare_step_calls_milliseconds, prepare_step_calls_thread_record };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PrepareStepCall {
    PrepareStepCalled called{};
    uint8_t argument_count{};
    PrepareStepRef arguments[1]{};
    PrepareStepRef result{};
};
inline constexpr PrepareStepCall prepare_step_calls[] = {
    {prepare_step_calls_milliseconds, 0, {}, {-1, 3}},
    {prepare_step_calls_milliseconds, 0, {}, {-1, 6}},
    {prepare_step_calls_milliseconds, 0, {}, {-1, 9}},
    {prepare_step_calls_milliseconds, 0, {}, {-1, 2147483647}},
    {prepare_step_calls_milliseconds, 0, {}, {-1, 1073741824}},
    {prepare_step_calls_milliseconds, 0, {}, {-1, 1431655766}},
    {prepare_step_calls_milliseconds, 0, {}, {-1, 2147483632}},
};
// End of reference cases vjgqhthmnj.
// clang-format on

void check_prepare_cases() {
    for (const PrepareStepCase& one : prepare_step_cases) {
        Fixture& held = fixture();
        World world{};
        wipe(held, world);
        KingdomsGame& game = held.game;
        MatchClock clock = open_clock();
        GameSpeed speed{};
        speed.target = one.speed_target;
        speed.live = one.speed_live;
        game.last_clock = one.game_last_clock;
        game.tick_iterations = one.game_tick_iterations;
        game.clock_step = one.game_clock_step;
        game.clock_accum = std::bit_cast<float>(one.game_clock_accum);
        game.sim_tick = one.game_sim_tick;
        game.frame_streak = one.game_frame_streak;
        game.pause_bit = one.game_pause_bit;
        game.behind_seat = one.game_behind_seat;
        game.tick_lag = one.game_tick_lag;
        std::memcpy(wind_expected, &game, sizeof game);
        unsigned char speed_expected[sizeof(GameSpeed)];
        std::memcpy(speed_expected, &speed, sizeof speed);
        for (uint32_t i = one.first_change; i < one.first_change + one.change_count; ++i) {
            const PrepareStepChange& change = prepare_step_changes[i];
            if (change.buffer == prepare_step_game)
                wind_expected[change.offset] = change.value;
            else if (change.buffer == prepare_step_speed)
                speed_expected[change.offset] = change.value;
            else
                OA_CHECK(false);
        }
        OA_CHECK(one.call_count == 1u);
        const PrepareStepCall& sample = prepare_step_calls[one.first_call];
        OA_CHECK(sample.called == prepare_step_calls_milliseconds);
        prepare_at(game, clock, speed, world, static_cast<int32_t>(sample.result.offset));
        OA_CHECK(std::memcmp(wind_expected, &game, sizeof game) == 0);
        OA_CHECK(std::memcmp(speed_expected, &speed, sizeof speed) == 0);
        OA_CHECK(named(world, "video_scale_display_clock") == 1);
    }
}

void check_prepare() {
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    KingdomsGame& game = held.game;
    MatchClock clock = open_clock();
    GameSpeed speed{};
    speed.live = 10;
    speed.target = 20;
    game.pause_bit = 0xffff;
    game.sim_tick = 1000;
    prepare_at(game, clock, speed, world, 0);
    OA_CHECK(game.pause_bit == 0xfff9);
    OA_CHECK(game.behind_seat == 0u);
    OA_CHECK(game.tick_lag == 0);
    OA_CHECK(speed.live == 10);

    wipe(held, world);
    clock = open_clock();
    speed = GameSpeed{};
    speed.live = 10;
    speed.target = 10;
    game.pause_bit = 0xffff;
    game.sim_tick = 1000;
    qualify(game, 0, 1000 - 0x77);
    prepare_at(game, clock, speed, world, 0);
    OA_CHECK(game.tick_lag == 0x77);
    OA_CHECK(game.pause_bit == 0xfff1);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 1000;
    qualify(game, 0, 1000 - 0x78);
    prepare_at(game, clock, speed, world, 0);
    OA_CHECK(game.tick_lag == 0x78);
    OA_CHECK(game.pause_bit == 0x0002);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 20;
    game.sim_tick = 5000;
    qualify(game, 0, 5000 - 0x1c1);
    prepare_at(game, clock, speed, world, 0);
    OA_CHECK(game.tick_lag == 0x1c1);
    OA_CHECK(game.pause_bit == 0x000a);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 20;
    game.sim_tick = 5000;
    qualify(game, 0, 5000 - 0x1c2);
    prepare_at(game, clock, speed, world, 0);
    OA_CHECK(game.tick_lag == 0x1c2);
    OA_CHECK(game.pause_bit == 0x000e);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.last_clock = 0;
    game.clock_accum = 0;
    prepare_at(game, clock, speed, world, 5);
    OA_CHECK(game.clock_step == 5);
    OA_CHECK(game.tick_iterations == 5);
    OA_CHECK(game.frame_streak == -1);
    OA_CHECK(speed.live == 10);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.frame_streak = 0;
    prepare_at(game, clock, speed, world, 6);
    OA_CHECK(game.tick_iterations == 5);
    OA_CHECK(game.frame_streak == 1);
    OA_CHECK(speed.live == 10);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.frame_streak = 10;
    prepare_at(game, clock, speed, world, 6);
    OA_CHECK(game.tick_iterations == 5);
    OA_CHECK(game.frame_streak == 0);
    OA_CHECK(speed.live == 9);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.frame_streak = 9;
    prepare_at(game, clock, speed, world, 6);
    OA_CHECK(game.frame_streak == 10);
    OA_CHECK(speed.live == 10);

    wipe(held, world);
    clock = open_clock();
    speed.live = 4;
    speed.target = 9;
    game.frame_streak = -100;
    prepare_at(game, clock, speed, world, 3);
    OA_CHECK(game.tick_iterations == 1);
    OA_CHECK(game.frame_streak == 0);
    OA_CHECK(speed.live == 5);

    wipe(held, world);
    clock = open_clock();
    speed.live = 4;
    speed.target = 9;
    game.frame_streak = -99;
    prepare_at(game, clock, speed, world, 3);
    OA_CHECK(game.tick_iterations == 1);
    OA_CHECK(game.frame_streak == -100);
    OA_CHECK(speed.live == 4);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.pause_bit = 1;
    game.frame_streak = 4;
    prepare_at(game, clock, speed, world, 6);
    OA_CHECK(game.tick_iterations == 0);
    OA_CHECK(game.frame_streak == 4);
    OA_CHECK(speed.live == 10);

    wipe(held, world);
    clock = open_clock();
    speed.live = 5;
    speed.target = 9;
    game.last_clock = 5;
    prepare_at(game, clock, speed, world, 0);
    OA_CHECK(game.clock_step == -5);
    OA_CHECK(game.tick_iterations == 0);
    OA_CHECK(game.clock_accum == 0.5f);
    OA_CHECK(game.frame_streak == -1);

    wipe(held, world);
    clock = open_clock();
    clock.lock_step = 0;
    clock.lock_ratio = 7;
    speed.live = 10;
    speed.target = 10;
    game.last_clock = 100;
    prepare_at(game, clock, speed, world, 130);
    OA_CHECK(game.clock_step == 30);
    OA_CHECK(game.last_clock == 130u);

    wipe(held, world);
    clock = open_clock();
    clock.lock_step = 1;
    clock.lock_ratio = 0;
    speed.live = 10;
    speed.target = 10;
    game.last_clock = 100;
    prepare_at(game, clock, speed, world, 130);
    OA_CHECK(game.clock_step == 30);

    wipe(held, world);
    clock = open_clock();
    clock.lock_step = 1;
    clock.lock_ratio = 7;
    speed.live = 10;
    speed.target = 10;
    game.last_clock = 100;
    prepare_at(game, clock, speed, world, 130);
    OA_CHECK(game.clock_step == 7);
    OA_CHECK(game.last_clock == 130u);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 100;
    qualify(game, 0, 90);
    prepare_at(game, clock, speed, world, 100);
    OA_CHECK(game.behind_seat == 0x2404u);
    OA_CHECK(game.tick_lag == 10);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 100;
    qualify(game, 0, 90);
    qualify(game, 1, 80);
    qualify(game, 2, 80);
    prepare_at(game, clock, speed, world, 100);
    OA_CHECK(game.behind_seat == 0x2514u);
    OA_CHECK(game.tick_lag == 20);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 50;
    qualify(game, 9, 10);
    prepare_at(game, clock, speed, world, 50);
    OA_CHECK(game.behind_seat == 0x2d94u);
    OA_CHECK(game.tick_lag == 40);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 50;
    qualify(game, 10, 1);
    prepare_at(game, clock, speed, world, 50);
    OA_CHECK(game.behind_seat == 0u);
    OA_CHECK(game.tick_lag == 0);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 50;
    qualify(game, 0, 10);
    game.players[0].unit_limit = 0;
    prepare_at(game, clock, speed, world, 50);
    OA_CHECK(game.behind_seat == 0u);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 50;
    qualify(game, 0, 10);
    game.players[0].status = 2;
    prepare_at(game, clock, speed, world, 50);
    OA_CHECK(game.behind_seat == 0u);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 50;
    qualify(game, 0, 10);
    game.players[0].occupied = 0;
    prepare_at(game, clock, speed, world, 50);
    OA_CHECK(game.behind_seat == 0u);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 5;
    qualify(game, 0, 0xffffffffu);
    prepare_at(game, clock, speed, world, 5);
    OA_CHECK(game.behind_seat == 0x2404u);
    OA_CHECK(game.tick_lag == 6);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 8000;
    qualify(game, 0, 8000 - 3600);
    game.clock_accum = 0;
    prepare_at(game, clock, speed, world, 100);
    OA_CHECK(game.tick_lag == 3600);
    OA_CHECK(game.tick_iterations == 1);
    OA_CHECK((game.pause_bit & 0x0006) == 0x0006);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 20000;
    qualify(game, 0, 20000 - 3445);
    game.clock_accum = 0.25f;
    prepare_at(game, clock, speed, world, 174);
    OA_CHECK(game.tick_lag == 3445);
    OA_CHECK(game.tick_iterations == 2);
    OA_CHECK(accum_bits(game.clock_accum) == 0x27c00000u);
    OA_CHECK(game.pause_bit == 0x0006);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.sim_tick = 20000;
    qualify(game, 0, 20000 - 3446);
    game.clock_accum = 0;
    prepare_at(game, clock, speed, world, 100);
    OA_CHECK(game.tick_lag == 3446);
    OA_CHECK(game.tick_iterations == 1);
    OA_CHECK(game.clock_accum == 0.0f);

    wipe(held, world);
    clock = open_clock();
    speed.live = 1;
    speed.target = 1;
    game.frame_streak = 10;
    prepare_at(game, clock, speed, world, 200);
    OA_CHECK(game.tick_iterations == 5);
    OA_CHECK(game.frame_streak == 0);
    OA_CHECK(speed.live == 0);

    // Program values: the speed factor is exactly one tenth, and the fraction
    // is taken before the clamp to five.
    const struct {
        int32_t sample;
        float fraction;
        int32_t count;
        uint32_t fraction_bits;
        int16_t streak;
    } samples[] = {
        {3, 0.0f, 3, 0x00000000u, -1},
        {6, 0.0f, 5, 0x00000000u, 1},
        {9, 0.25f, 5, 0x3e800000u, 1},
    };

    for (const auto& one : samples) {
        wipe(held, world);
        clock = open_clock();
        speed = GameSpeed{};
        speed.live = 10;
        speed.target = 10;
        game.last_clock = 0;
        game.clock_accum = one.fraction;
        prepare_at(game, clock, speed, world, one.sample);
        OA_CHECK(game.tick_iterations == one.count);
        OA_CHECK(accum_bits(game.clock_accum) == one.fraction_bits);
        OA_CHECK(game.frame_streak == one.streak);
    }
}

void run_tick(KingdomsGame& game, MatchClock& clock, int32_t network, World& world) {
    TickHooks hooks{};
    bind(hooks, world);
    const TickRecords records = records_of(fixture(), world);
    fixture().units.phase = hooks.phase;
    oa::kingdoms::sim::core::tick::sim_tick(game, clock, network, records, hooks);
}

void check_one_trace(const World& world) {
    const char* names[] = {
        "net_dispatch_records",
        "sim_accumulate_phase_cycles",
        "sim_scan_live_units",
        "sim_accumulate_phase_cycles",
        "walk_phase_mark",
        "walk_phase_mark",
        "sim_accumulate_phase_cycles",
        "sim_step_shot_records",
        "sim_accumulate_phase_cycles",
        "cpp_destroy_object",
        "sim_accumulate_phase_cycles",
        "net_tick_player_status",
        "sim_accumulate_phase_cycles",
        "net_tick_map_features",
        "render_tick_anim_plays",
        "render_chase_focus",
        "sim_accumulate_phase_cycles",
        "render_forward_effect_prune",
        "render_step_smoke_emitter",
        "render_advance_effect_nodes",
        "sim_accumulate_phase_cycles",
        "render_effect_singleton",
        "sim_accumulate_phase_cycles",
        "cpp_noop_virt",
        "sim_accumulate_phase_cycles",
        "sync_object",
        "sim_accumulate_phase_cycles",
        "sim_accumulate_phase_cycles",
        "sim_accumulate_phase_cycles",
        "net_advance_message_ring",
        "sim_accumulate_phase_cycles",
        "render_effect_singleton",
        "match_plot_visible_units",
        "sim_accumulate_phase_cycles",
    };
    constexpr int expected = static_cast<int>(sizeof names / sizeof names[0]);
    OA_CHECK(world.count == expected);
    for (int i = 0; i < expected && i < world.count; ++i)
        OA_CHECK(std::strcmp(world.names[i], names[i]) == 0);
    OA_CHECK(world.status_n == 1);
    OA_CHECK(world.status_original[0] == 1 && world.status_remaining[0] == 0);
    OA_CHECK(world.args[4][0] == 1 && world.args[5][0] == 0x1c);
    OA_CHECK(world.args[25][0] == 0);
}

void check_phase_counts(const KingdomsGame& game) {
    const uint32_t expect[][2] = {
        {0, 2},
        {1, 1},
        {2, 1},
        {3, 0},
        {0x12, 1},
        {0x13, 1},
        {0x14, 1},
        {0x15, 4},
        {0x18, 2},
        {0x1b, 1},
        {0x1f, 1},
    };
    for (const uint32_t (&row)[2] : expect) {
        OA_CHECK(game.phase_timer.accum[row[0]].low == row[1]);
        OA_CHECK(game.phase_timer.accum[row[0]].high == 0u);
    }
    OA_CHECK(game.phase_timer.sample_lo == 15u);
    OA_CHECK(game.phase_timer.sample_hi == 0u);
}

void check_tick() {
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    KingdomsGame& game = held.game;
    MatchClock clock = open_clock();
    game.tick_iterations = 0;
    game.sim_tick = 4;
    game.wind_next = 0xffffffffu;
    run_tick(game, clock, 1, world);
    OA_CHECK(game.sim_tick == 4u);
    OA_CHECK(named(world, "net_dispatch_records") == 0);
    OA_CHECK(named(world, "sim_scan_live_units") == 0);
    OA_CHECK(world.samples == 0);
    OA_CHECK(named(world, "render_effect_singleton") == 1);
    OA_CHECK(world.count == 3);

    wipe(held, world);
    clock = open_clock();
    game.tick_iterations = 1;
    game.sim_tick = 5;
    game.wind_next = 0xffffffffu;
    game.phase_timer.phase_marks = 1;
    game.phase_timer.sampling = 1;
    clock.sync_gate = 1;
    world.effect.countdown = 0;
    world.effect.toggle = 0;
    run_tick(game, clock, 1, world);
    check_one_trace(world);
    check_phase_counts(game);
    OA_CHECK(game.sim_tick == 6u);
    OA_CHECK(world.effect.countdown == 7);
    OA_CHECK(world.effect.toggle == 1);

    wipe(held, world);
    clock = open_clock();
    game.tick_iterations = 3;
    game.sim_tick = 1;
    game.wind_next = 0xffffffffu;
    run_tick(game, clock, 1, world);
    OA_CHECK(world.samples == 3);
    OA_CHECK(world.sampled_ticks[0] == 2);
    OA_CHECK(world.sampled_ticks[1] == 3);
    OA_CHECK(world.sampled_ticks[2] == 4);
    OA_CHECK(world.status_n == 3);
    OA_CHECK(world.status_original[0] == 3 && world.status_remaining[0] == 2);
    OA_CHECK(world.status_original[1] == 3 && world.status_remaining[1] == 1);
    OA_CHECK(world.status_original[2] == 3 && world.status_remaining[2] == 0);
    OA_CHECK(named(world, "net_dispatch_records") == 3);
    OA_CHECK(named(world, "match_plot_visible_units") == 1);
    OA_CHECK(game.sim_tick == 4u);

    wipe(held, world);
    clock = open_clock();
    game.tick_iterations = 1;
    game.sim_tick = 1;
    game.wind_next = 0xffffffffu;
    clock.sync_gate = 1;
    game.phase_timer.phase_marks = 1;
    game.phase_timer.sampling = 1;
    run_tick(game, clock, 0, world);
    OA_CHECK(named(world, "net_dispatch_records") == 0);
    OA_CHECK(named(world, "sync_object") == 0);
    OA_CHECK(named(world, "sim_accumulate_phase_cycles") == 13);
    OA_CHECK(game.phase_timer.accum[0].low == 0u);
    OA_CHECK(game.phase_timer.accum[0x15].low == 4u);
    OA_CHECK(game.phase_timer.sample_lo == 13u);
    OA_CHECK(world.status_original[0] == 1 && world.status_remaining[0] == 0);

    wipe(held, world);
    clock = open_clock();
    game.tick_iterations = 1;
    game.sim_tick = 1;
    game.wind_next = 0xffffffffu;
    game.phase_timer.phase_marks = 0;
    game.phase_timer.sampling = 1;
    run_tick(game, clock, 1, world);
    OA_CHECK(named(world, "sim_accumulate_phase_cycles") == 0);
    OA_CHECK(game.phase_timer.sample_lo == 0u);
    OA_CHECK(named(world, "sim_scan_live_units") == 1);

    wipe(held, world);
    clock = open_clock();
    clock.autostop_seen = 1;
    clock.autostop_count = 60;
    clock.generator = 99;
    held.runtime_seed = 5;
    game.tick_iterations = 1;
    game.sim_tick = 2;
    game.wind_next = 0xffffffffu;
    run_tick(game, clock, 0, world);
    OA_CHECK(clock.generator == 0x66e291a1u);
    OA_CHECK(held.runtime_seed == 1234u);

    // The effect countdown, once per step.
    const struct {
        int32_t countdown;
        uint8_t toggle;
        int32_t countdown_after;
        uint8_t toggle_after;
    } effects[] = {{3, 0, 2, 0}, {0, 0, 7, 1}, {-5, 9, 7, 0}};

    for (const auto& one : effects) {
        wipe(held, world);
        clock = open_clock();
        game.tick_iterations = 1;
        game.wind_next = 0xffffffffu;
        world.effect.countdown = one.countdown;
        world.effect.toggle = one.toggle;
        run_tick(game, clock, 0, world);
        OA_CHECK(world.effect.countdown == one.countdown_after);
        OA_CHECK(world.effect.toggle == one.toggle_after);
    }

    // A networked step with the sync gate clear makes no sync call and takes
    // no sample 0 after it.
    wipe(held, world);
    clock = open_clock();
    clock.sync_gate = 0;
    game.tick_iterations = 1;
    game.wind_next = 0xffffffffu;
    game.phase_timer.phase_marks = 1;
    game.phase_timer.sampling = 1;
    run_tick(game, clock, 1, world);
    OA_CHECK(named(world, "sync_object") == 0);
    OA_CHECK(game.phase_timer.accum[0].low == 1u);

    // The wind is stepped after the animation plays and before the camera.
    wipe(held, world);
    clock = open_clock();
    game.tick_iterations = 1;
    game.sim_tick = 100;
    game.wind_next = 0;
    game.wind_changed = 0;
    run_tick(game, clock, 0, world);
    OA_CHECK(world.anim_saw_changed == 0);
    OA_CHECK(world.chase_saw_changed == 1);

    // After the loop: the seat walk, then the sight expiry, then sample 0x1b.
    wipe(held, world);
    clock = open_clock();
    game.tick_iterations = 0;
    game.sim_tick = 50;
    game.phase_timer.phase_marks = 1;
    game.phase_timer.sampling = 1;
    game.players[0].occupied = 1;
    game.players[0].status = 1;
    game.players[0].index = 0;
    game.players[0].units_begin = 1;
    game.players[0].units_end = 0;
    held.queue.count = 1;
    held.queue.entries[0].deadline = 49;
    run_tick(game, clock, 0, world);
    const char* tail[] = {
        "sim_accumulate_phase_cycles",
        "sim_accumulate_phase_cycles",
        "expire_sight_queue",
        "sim_accumulate_phase_cycles",
        "net_advance_message_ring",
        "sim_accumulate_phase_cycles",
        "render_effect_singleton",
        "match_plot_visible_units",
        "sim_accumulate_phase_cycles",
    };
    constexpr int tail_count = static_cast<int>(sizeof tail / sizeof tail[0]);
    OA_CHECK(world.count == tail_count);
    for (int i = 0; i < tail_count && i < world.count; ++i)
        OA_CHECK(std::strcmp(world.names[i], tail[i]) == 0);
    OA_CHECK(game.phase_timer.accum[0x1b].low == 2u);
    OA_CHECK(held.queue.count == 0);
}

void run_pump(
    KingdomsGame& game, MatchClock& clock, GameSpeed& speed, InputHold& input, World& world
) {
    TickHooks hooks{};
    bind(hooks, world);
    const TickRecords records = records_of(fixture(), world);
    fixture().units.phase = hooks.phase;
    oa::kingdoms::sim::core::tick::sim_pump_frame(game, clock, speed, input, records, hooks);
}

/// A bounded replay uses the frame pump even when the display clock stands still.
void check_local_frames() {
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    auto& game = held.game;
    auto clock = open_clock();
    clock.lock_ratio = 7;
    GameSpeed speed{};
    speed.live = speed.target = 10;
    TickHooks hooks{};
    bind(hooks, world);
    hooks.before_tick = [](void* context) {
        auto& observed = world_of(context);
        OA_CHECK(
            observed.before == observed.samples &&
            observed.game->sim_tick == static_cast<uint32_t>(observed.before)
        );
        // The second step of a frame comes before that frame's sight pass.
        OA_CHECK(named(observed, "match_plot_visible_units") == observed.before / 2);
        ++observed.before;
    };
    const auto records = records_of(held, world);
    held.units.phase = hooks.phase;
    game.wind_next = 0xffffffffu;
    game.loaded_gate = 1;
    using sim::core::tick::ReplayOutput;
    const auto run = [&](std::size_t count, ReplayOutput output = ReplayOutput::desktop) {
        return sim::core::tick::pump_match_ticks(
            game, clock, speed, records, hooks, count, output, sim::core::tick::ReplaySession::local
        );
    };
    OA_CHECK(run(3) == 0 && world.samples == 0);
    game.loaded_gate = 3;
    game.send_enable = 1;
    OA_CHECK(run(1) == 0);
    game.send_enable = 0;
    game.pause_bit = 1;
    OA_CHECK(run(1) == 0);
    game.pause_bit = 0;
    speed.live = 20;
    OA_CHECK(run(2) == 0);
    speed.live = 10;
    OA_CHECK(run(0) == 0 && game.sim_tick == 0);
    OA_CHECK(run(3) == 3 && game.sim_tick == 3 && world.before == 3);
    hooks.before_tick = nullptr;
    OA_CHECK(world.samples == 3 && world.sampled_ticks[0] == 1 && world.sampled_ticks[2] == 3);
    OA_CHECK(named(world, "net_dispatch_records") == 0);
    OA_CHECK(named(world, "console_dispatch_key") == 0);
    // Two steps, then one. The desktop follows the frame, not the step.
    OA_CHECK(named(world, "render_list_playfield_units") == 2);
    OA_CHECK(named(world, "ui_hud_refresh_ingame_desktop") == 2);
    OA_CHECK(run(1, ReplayOutput::simulation) == 1 && game.sim_tick == 4);
    OA_CHECK(world.samples == 4);
    OA_CHECK(named(world, "render_list_playfield_units") == 3);
    OA_CHECK(named(world, "match_plot_visible_units") == 3);
    OA_CHECK(named(world, "ui_hud_refresh_ingame_desktop") == 2);
    game.movie_index = 1;
    game.movie_due = 9;
    OA_CHECK(run(1, ReplayOutput::simulation) == 1 && game.sim_tick == 5);
    OA_CHECK(named(world, "ui_hud_refresh_ingame_desktop") == 3);
    OA_CHECK(clock.lock_step == 0 && clock.lock_ratio == 7);
    game.movie_index = 0;
    game.send_enable = OA_KINGDOMS_SEND_ENABLE;
    OA_CHECK(
        sim::core::tick::pump_match_ticks(
            game,
            clock,
            speed,
            records,
            hooks,
            2,
            ReplayOutput::simulation,
            sim::core::tick::ReplaySession::network
        ) == 2
    );
    OA_CHECK(game.sim_tick == 7 && named(world, "net_dispatch_records") == 2);
    OA_CHECK(clock.lock_step == 0 && clock.lock_ratio == 7);
}

void check_pump() {
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    KingdomsGame& game = held.game;
    MatchClock clock = open_clock();
    GameSpeed speed{};
    speed.live = 10;
    speed.target = 10;
    InputHold input{};
    game.send_enable = 1;
    game.last_clock = 0;
    world.now = 1;
    game.wind_next = 0xffffffffu;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(game.sim_tick == 1u);
    OA_CHECK(named(world, "net_dispatch_records") == 1);
    OA_CHECK(named(world, "console_dispatch_key") == 1);
    OA_CHECK(named(world, "render_edge_scroll_view") == 1);
    OA_CHECK(world.desktop_a == 1 && world.desktop_b == 1);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.send_enable = 0;
    world.now = 1;
    game.wind_next = 0xffffffffu;
    input.quiet = 1;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(game.sim_tick == 1u);
    OA_CHECK(named(world, "net_dispatch_records") == 0);
    OA_CHECK(named(world, "console_dispatch_key") == 0);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.send_enable = 1;
    game.pause_bit = 1;
    game.frame_streak = 6;
    world.now = 8;
    clock.sync_gate = 0;
    clock.resend_due = 0;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(game.tick_iterations == 0);
    OA_CHECK(game.frame_streak == 6);
    OA_CHECK(named(world, "sim_scan_live_units") == 0);
    OA_CHECK(named(world, "sync_object") == 0);
    OA_CHECK(named(world, "net_dispatch_records") == 1);
    OA_CHECK(clock.resend_due == 68);
    OA_CHECK(named(world, "net_send_ping") == 1);
    OA_CHECK(named(world, "core_step_countdown_timer") == 1);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.send_enable = 1;
    game.pause_bit = 1;
    clock.sync_gate = 1;
    clock.resend_due = 0;
    world.now = 1000;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(clock.resend_due == 1060);
    OA_CHECK(named(world, "net_send_ping") == 1);
    OA_CHECK(named(world, "core_step_countdown_timer") == 1);
    OA_CHECK(named(world, "sync_object") == 1);
    OA_CHECK(named(world, "sim_scan_live_units") == 0);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.send_enable = 1;
    game.pause_bit = 1;
    clock.sync_gate = 1;
    clock.resend_due = 1000;
    world.now = 1000;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(clock.resend_due == 1000);
    OA_CHECK(named(world, "net_send_ping") == 0);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.last_clock = 80;
    world.now = 80;
    game.movie_index = 1;
    game.movie_due = 0;
    game.movie_rate = 1;
    game.sim_tick = 0;
    std::memcpy(game.movie_dir, "rec", 4);
    run_pump(game, clock, speed, input, world);
    OA_CHECK(std::strcmp(world.picture_dir, "rec") == 0);
    OA_CHECK(std::strcmp(world.picture_prefix, "FRAM") == 0);
    OA_CHECK(game.movie_due == 30u);
    OA_CHECK(game.last_clock == 80u);
    OA_CHECK(named(world, "sim_scan_live_units") == 0);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.last_clock = 80;
    world.now = 80;
    game.movie_index = 1;
    game.movie_due = 0;
    game.movie_rate = -3;
    std::memcpy(game.movie_dir, "rec", 4);
    run_pump(game, clock, speed, input, world);
    OA_CHECK(game.movie_due == 0xfffffff6u);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.last_clock = 80;
    world.now = 80;
    game.movie_index = 1;
    game.movie_due = 0xffffffffu;
    game.movie_rate = 1;
    game.sim_tick = 0;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(named(world, "write_picture") == 0);
    OA_CHECK(game.movie_due == 0xffffffffu);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.last_clock = 80;
    world.now = 80;
    game.movie_index = 0;
    game.movie_due = 0;
    game.movie_rate = 1;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(named(world, "write_picture") == 0);

    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.last_clock = 80;
    world.now = 80;
    game.movie_index = -1;
    game.movie_due = 0;
    game.movie_rate = 1;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(named(world, "write_picture") == 0);

    // Autostop reseeds both generators on entry, even when no step runs.
    wipe(held, world);
    clock = open_clock();
    clock.autostop_seen = 1;
    clock.autostop_count = 60;
    clock.generator = 99;
    held.runtime_seed = 5;
    speed.live = 10;
    speed.target = 10;
    game.send_enable = 0;
    game.last_clock = 80;
    world.now = 80;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(game.tick_iterations == 0);
    OA_CHECK(clock.generator == 0x66e291a1u);
    OA_CHECK(held.runtime_seed == 1234u);

    // A sending frame with no step and no pause does not take the stalled
    // branch.
    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.send_enable = 1;
    game.pause_bit = 0;
    game.last_clock = 80;
    world.now = 80;
    clock.resend_due = 0;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(named(world, "net_dispatch_records") == 0);
    OA_CHECK(named(world, "video_scale_display_clock") == 1);
    OA_CHECK(named(world, "net_send_ping") == 0);
    OA_CHECK(clock.resend_due == 0);

    // The stalled branch ends with sample 0.
    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.send_enable = 1;
    game.pause_bit = 1;
    game.phase_timer.phase_marks = 1;
    game.phase_timer.sampling = 1;
    world.now = 8;
    run_pump(game, clock, speed, input, world);
    OA_CHECK(game.phase_timer.accum[0].low == 1u);
    OA_CHECK(game.phase_timer.accum[1].low == 0u);

    // After a picture the stored clock is a fresh sample.
    wipe(held, world);
    clock = open_clock();
    speed.live = 10;
    speed.target = 10;
    game.last_clock = 5;
    world.clocks[0] = 5;
    world.clocks[1] = 77;
    world.clock_n = 2;
    game.movie_index = 1;
    game.movie_due = 0;
    game.movie_rate = 1;
    std::memcpy(game.movie_dir, "rec", 4);
    run_pump(game, clock, speed, input, world);
    OA_CHECK(named(world, "write_picture") == 1);
    OA_CHECK(game.last_clock == 77u);
}

void check_seats() {
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    KingdomsGame& game = held.game;
    game.players[0].status = 2;
    game.players[1].status = 1;
    game.players[2].status = 0;
    game.players[3].status = 5;
    game.players[7].status = 1;
    TickHooks hooks{};
    bind(hooks, world);
    oa::kingdoms::sim::core::tick::sim_apply_seat_modes(game, hooks);
    OA_CHECK(world.seat_n == 10);
    OA_CHECK(world.seat_mode[0] == 2);
    OA_CHECK(world.seat_mode[1] == 1);
    OA_CHECK(world.seat_mode[2] == 0);
    OA_CHECK(world.seat_mode[3] == 0);
    OA_CHECK(world.seat_mode[7] == 1);
    OA_CHECK(world.args[0][2] == -1 && world.args[0][3] == 0);
    OA_CHECK(game.local_seat == 7);
    OA_CHECK(game.periodic_seat == 7);

    wipe(held, world);
    game.local_seat = 4;
    game.periodic_seat = 4;
    game.players[10].status = 1;
    hooks = TickHooks{};
    bind(hooks, world);
    oa::kingdoms::sim::core::tick::sim_apply_seat_modes(game, hooks);
    OA_CHECK(world.seat_n == 10);
    OA_CHECK(game.local_seat == 4);
    OA_CHECK(game.periodic_seat == 4);
    OA_CHECK(world.seat_mode[0] == 0);
}

void check_mission_list() {
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    auto& game = held.game;
    game.loaded_gate = 8;
    game.mission = 11;
    world.session = 2;
    auto clock = open_clock();
    MatchStartArgs args{};
    TickHooks hooks{};
    bind(hooks, world);
    bind_start(args, held, world);

    oa::AssetStore files(std::filesystem::path("no-mission-files"));
    oa::MutatorLayerEntry entry{};
    entry.path = "allowed.tdf";
    entry.owner = "mission";
    entry.kind = oa::MutatorSourceKind::contents;
    constexpr char text[] = "[B]{}";
    entry.contents = std::make_shared<const std::vector<uint8_t>>(text, text + 5);
    oa::MutatorLayerSpec layer{};
    layer.label = "available units";
    layer.entries.push_back(std::move(entry));
    OA_CHECK(files.mount_mutator_layer(std::move(layer)));

    auto& m = *held.mission;
    std::memcpy(m.mission.strings[5], "allowed.tdf", sizeof("allowed.tdf"));
    oa::kingdoms::KingdomsUnitDef defs[2]{};
    defs[1].unitname[0] = 'B';
    game.unit_def_count = 2;
    m.definitions.definitions = defs;
    m.definitions.files = &files;
    auto& snapshots = m.definitions.snapshots;
    snapshots.context = &world;
    snapshots.discard = [](void* c, std::span<oa::kingdoms::KingdomsUnitDef> rows) {
        OA_CHECK(rows.size() == 2 && rows[1].trait_flags == 0);
        log_only(c, "discard_unit_snapshot");
    };
    snapshots.store = [](void* c, std::span<const oa::kingdoms::KingdomsUnitDef> rows) {
        OA_CHECK(rows.size() == 2 && rows[1].trait_flags == 8388608);
        log_only(c, "store_unit_snapshot");
    };

    oa::kingdoms::KingdomsFeature feature{};
    game.feature_def_count = 1;
    m.features.definitions = {&feature, 1};
    m.setup.wreck.select = [](void*, const oa::kingdoms::KingdomsFeature&) { return 1u; };
    m.setup.wreck.read = [](void*, oa_ref32, std::span<char> name, const char*, const char*) {
        name[0] = 0;
        return 0;
    };
    // A spare live record beyond the pool must never receive a sight update.
    oa::kingdoms::KingdomsUnit slots[13]{};
    m.setup.storage.units = slots;
    m.setup.services.register_startup = [](void*) {
        auto storage = fixture().mission->setup.storage.units;
        for (const int i : {10, 11}) {
            storage[i].flags |= OA_KINGDOMS_UNIT_ALIVE;
            storage[i].def = 1;
            storage[i].pos_x = 37;
        }
    };
    world.sight.definition = [](void*, oa_ref32 def) -> const oa::kingdoms::KingdomsUnitDef* {
        OA_CHECK(def == 1);
        return &fixture().mission->definitions.definitions[1];
    };
    m.setup.point_base = UINT32_MAX - 4159;
    sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
    OA_CHECK(m.definitions.filter.settings == &held.settings);
    OA_CHECK(named(world, "discard_unit_snapshot") == 1);
    OA_CHECK(named(world, "store_unit_snapshot") == 1);
    OA_CHECK(game.wreck_load_percent == 100);
    OA_CHECK(game.assem_pts == UINT32_MAX - 159);
    OA_CHECK(slots[10].sight.pos_copy[0] == slots[10].pos_x);
    OA_CHECK(slots[11].sight.pos_copy[0] == 0);
}

/// The caller can keep the setup screen open after an incomplete load.
void check_interrupted_load() {
    auto& held = fixture();
    World world{};
    wipe(held, world);
    auto& game = held.game;
    game.loaded_gate = 1;
    game.mission = 11;
    game.ring_read = 1;
    game.ring_write = 2;
    auto clock = open_clock();
    TickHooks hooks{};
    MatchStartArgs args{};
    bind(hooks, world);
    bind_start(args, held, world);
    std::string_view failure = "previous attempt";
    args.missing_service = &failure;
    args.seed = 1234;
    auto& services = held.mission->setup.services;
    services.load_textures = [](void* c) { log_only(c, "textures"); };
    services.open_features = [](void* c) { log_only(c, "features"); };
    services.latch_samples = [](void* c) { log_only(c, "samples"); };
    services.create_emitters = nullptr;
    services.clear_effects = [](void* c) { log_only(c, "effects"); };
    sim::core::tick::sim_time_match_load(game, clock, 0, args, hooks);
    OA_CHECK(failure == "create_smoke_and_spray_emitters");
    OA_CHECK(named(world, "win_get_high_res_time") == 2);
    OA_CHECK(clock.generator == 0x66e291a1u);
    OA_CHECK(held.runtime_seed == 1234u);
    OA_CHECK(game.ring_read == 0 && game.ring_write == 0);
    OA_CHECK(held.mission->script.kind == sim::scenario::MapScriptKind::plain);
    OA_CHECK(named(world, "textures") == 1);
    OA_CHECK(named(world, "features") == 1);
    OA_CHECK(named(world, "samples") == 1);
    OA_CHECK(named(world, "effects") == 0);
    OA_CHECK(game.load_percent == 10);
    OA_CHECK(game.loaded_gate == 1 && !game.startup_done);
    OA_CHECK(named(world, "refill_sight") == 0 && world.status_n == 0);
    OA_CHECK(named(world, "sleep") == 0);

    // A nested radar failure stops before the seat and visibility callbacks.
    wipe(held, world);
    game.loaded_gate = 1;
    game.mission = 11;
    clock = open_clock();
    bind(hooks, world);
    bind_start(args, held, world);
    args.missing_service = &world.load_failure;
    held.mission->setup.services.load_blips = [](void* c, EffectSlot&) {
        world_of(c).load_failure = "radar pictures";
    };
    sim::core::tick::sim_time_match_load(game, clock, 0, args, hooks);
    OA_CHECK(world.load_failure == "radar pictures");
    OA_CHECK(game.loaded_gate == 1 && !game.startup_done);
    OA_CHECK(named(world, "sim_init_seat_grids") == 0);
    OA_CHECK(named(world, "refill_sight") == 0 && world.status_n == 0);
}

void check_start() {
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    KingdomsGame& game = held.game;
    MatchClock clock = open_clock();
    game.loaded_gate = 0x08;
    game.mission = 11;
    game.sim_tick = 77;
    game.phase_timer.phase_marks = 1;
    game.players[0].occupied = 1;
    game.players[0].status = 2;
    game.players[0].units_begin = 1;
    game.players[0].units_end = 0;
    MatchStartArgs args{};
    TickHooks hooks{};
    bind(hooks, world);
    bind_start(args, held, world);
    const std::time_t before = std::time(nullptr);
    oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 42, args, hooks);
    const std::time_t after = std::time(nullptr);
    OA_CHECK(clock.generator == 0x66e29543u);
    OA_CHECK(held.runtime_seed >= static_cast<uint32_t>(before));
    OA_CHECK(held.runtime_seed <= static_cast<uint32_t>(after));
    OA_CHECK(game.sim_tick == 0u);
    OA_CHECK(named(world, "sim_accumulate_phase_cycles") == 0);
    OA_CHECK(game.start_percent == 100);
    OA_CHECK(game.loaded_gate == 0x0e);
    OA_CHECK(held.mission->definitions.initial_load == 0);
    OA_CHECK(held.mission->script.kind == sim::scenario::MapScriptKind::plain);
    OA_CHECK(held.mission->cleanup_pending == 1);
    OA_CHECK(held.mission->shots.count == 0);
    OA_CHECK(held.mission->speed.live == 7);
    OA_CHECK(held.mission->starts.count == 10);
    OA_CHECK(held.units.unit_count == 11);
    OA_CHECK(game.seat_objects == 19);
    OA_CHECK(game.players[9].float_object == 10);
    OA_CHECK(game.startup_done == 255);
    OA_CHECK(named(world, "sim_init_seat_grids") == 1);
    OA_CHECK(named(world, "refill_sight") == 1);
    OA_CHECK(named(world, "sim_spawn_mission_units") == 0);
    OA_CHECK(named(world, "net_init_named_seat") == 0);
    OA_CHECK(world.status_n == 1);
    OA_CHECK(world.status_original[0] == 1 && world.status_remaining[0] == 0);
    OA_CHECK(named(world, "sleep") == 0);
    OA_CHECK(named(world, "sim_mission_first_dword") == 2);

    for (const uint32_t seed : {0u, 1234u}) {
        wipe(held, world);
        clock = open_clock();
        game.loaded_gate = 0x08;
        game.mission = 11;
        hooks = TickHooks{};
        args = MatchStartArgs{};
        bind(hooks, world);
        world.session = 2;
        bind_start(args, held, world);
        args.seed = seed;
        oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
        OA_CHECK(clock.match_seed == seed);
        OA_CHECK(clock.generator == (seed == 0 ? 0x66e29573u : 0x66e291a1u));
        OA_CHECK(held.runtime_seed == seed);
        OA_CHECK(clock.autostop_count == 0u);
    }

    wipe(held, world);
    clock = open_clock();
    game.loaded_gate = 0x08;
    game.mission = 11;
    game.mission_script = 4;
    game.players[0].status = 1;
    game.local_seat = 6;
    world.session = 2;
    world.between = 1;
    hooks = TickHooks{};
    args = MatchStartArgs{};
    bind(hooks, world);
    bind_start(args, held, world);
    oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
    OA_CHECK(std::strcmp(world.first_account, "summary") == 0);
    OA_CHECK(std::strcmp(world.account, "summary") == 0);
    OA_CHECK(std::strcmp(world.key, "BetweenMissions") == 0);
    OA_CHECK(named(world, "net_load_seat_controllers") == 0);
    OA_CHECK(world.seat_n == 0);
    OA_CHECK(game.local_seat == 6);
    OA_CHECK(named(world, "sim_mission_first_dword") == 1);
    OA_CHECK(named(world, "sim_spawn_mission_units") == 1);
    OA_CHECK(named(world, "render_set_camera_to_start_entry") == 1);
    OA_CHECK(named(world, "campaign_load_session_state") == 0);
    OA_CHECK(named(world, "refresh_move_class") == 0);
    OA_CHECK(game.mission_script == 0u);
    OA_CHECK(named(world, "defs_free_hapibank") == 1);
    OA_CHECK(named(world, "release_script") == 1);
    OA_CHECK(game.loaded_gate == 0x0e);

    wipe(held, world);
    clock = open_clock();
    game.loaded_gate = 0x08;
    game.mission = 11;
    world.session = 1;
    hooks = TickHooks{};
    args = MatchStartArgs{};
    bind(hooks, world);
    bind_start(args, held, world);
    oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
    OA_CHECK(named(world, "sim_spawn_mission_units") == 1);
    OA_CHECK(named(world, "render_set_camera_to_start_entry") == 1);
    OA_CHECK(named(world, "net_init_named_seat") == 0);

    // A failed fresh load must stay behind the gate, even with a ready roster.
    for (const bool camera : {false, true}) {
        wipe(held, world);
        clock = open_clock();
        game.loaded_gate = 0x08;
        game.mission = 11;
        world.session = 1;
        hooks = TickHooks{};
        args = MatchStartArgs{};
        bind(hooks, world);
        bind_start(args, held, world);
        std::string_view stop;
        args.missing_service = &stop;
        if (camera)
            hooks.camera_start = nullptr;
        else
            hooks.spawn_units = nullptr;
        oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
        OA_CHECK(stop == (camera ? "render_set_camera_to_start_entry" : "sim_spawn_mission_units"));
        OA_CHECK(named(world, "sim_spawn_mission_units") == (camera ? 1 : 0));
        OA_CHECK(named(world, "render_set_camera_to_start_entry") == 0);
        OA_CHECK(world.status_n == 0);
        OA_CHECK(game.loaded_gate == 0x08);
    }

    wipe(held, world);
    clock = open_clock();
    game.loaded_gate = 0x08;
    game.mission = 11;
    game.mission_script = 4;
    world.session = 0;
    world.between = 0;
    held.classes[0].name = 1;
    hooks = TickHooks{};
    args = MatchStartArgs{};
    bind(hooks, world);
    bind_start(args, held, world);
    oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
    OA_CHECK(named(world, "net_load_seat_controllers") == 1);
    OA_CHECK(named(world, "campaign_load_session_state") == 1);
    OA_CHECK(named(world, "refresh_move_class") == 1);
    OA_CHECK(named(world, "sim_spawn_mission_units") == 0);

    // Without the key, the seat controllers load and session kind 2 sets up
    // the ten seats before the download test.
    wipe(held, world);
    clock = open_clock();
    game.loaded_gate = 0x08;
    game.mission = 11;
    game.mission_script = 4;
    game.players[3].status = 1;
    world.session = 2;
    world.between = 0;
    hooks = TickHooks{};
    args = MatchStartArgs{};
    bind(hooks, world);
    bind_start(args, held, world);
    oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
    OA_CHECK(named(world, "net_load_seat_controllers") == 1);
    OA_CHECK(world.seat_n == 10);
    OA_CHECK(game.local_seat == 3);
    OA_CHECK(named(world, "sim_mission_first_dword") == 2);
    OA_CHECK(std::strcmp(world.names[1], "open_account") == 0);
    OA_CHECK(std::strcmp(world.names[2], "section_has_key") == 0);
    OA_CHECK(std::strcmp(world.names[3], "net_load_seat_controllers") == 0);
    OA_CHECK(std::strcmp(world.names[4], "sim_mission_first_dword") == 0);
    OA_CHECK(std::strcmp(world.names[5], "net_init_named_seat") == 0);
    OA_CHECK(std::strcmp(world.names[15], "sim_mission_first_dword") == 0);
    OA_CHECK(std::strcmp(world.names[16], "clear_message_ring") == 0);

    wipe(held, world);
    clock = open_clock();
    game.loaded_gate = 0x08;
    game.mission = 11;
    world.session = 3;
    world.ready_byte = 0;
    world.pending_ones = 1;
    world.progress_byte = 40;
    world.host_seat_value = 0;
    world.resolved = 1;
    hooks = TickHooks{};
    args = MatchStartArgs{};
    bind(hooks, world);
    bind_start(args, held, world);
    oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
    OA_CHECK(world.sleep_n == 1);
    OA_CHECK(world.sleep_arg[0] == 1000);
    OA_CHECK(world.saw_progress);
    OA_CHECK(std::strcmp(world.built_dir, "MAPS") == 0);
    OA_CHECK(std::strcmp(world.built_suffix, "KMP") == 0);
    OA_CHECK(game.start_percent == 100);
    OA_CHECK(named(world, "report_failure") == 0);
    OA_CHECK(named(world, "sleep") == 1);

    wipe(held, world);
    clock = open_clock();
    game.loaded_gate = 0;
    game.mission = 11;
    world.session = 0;
    world.arm_ready_on_sleep = true;
    hooks = TickHooks{};
    args = MatchStartArgs{};
    bind(hooks, world);
    bind_start(args, held, world);
    oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
    OA_CHECK(world.sleep_n == 1);
    OA_CHECK(world.sleep_arg[0] == 50);
    OA_CHECK(game.loaded_gate == 0x0e);

    wipe(held, world);
    clock = open_clock();
    game.loaded_gate = 0;
    game.mission = 11;
    world.session = 3;
    world.ready_byte = 1;
    world.host_id_value = -1;
    world.resolved = 1;
    hooks = TickHooks{};
    args = MatchStartArgs{};
    bind(hooks, world);
    bind_start(args, held, world);
    oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
    OA_CHECK(named(world, "sleep") == 0);
    OA_CHECK(named(world, "host_id") == 1);
    OA_CHECK((game.loaded_gate & 0x02) == 0x02);
    OA_CHECK((game.loaded_gate & 0x04) == 0x04);

    wipe(held, world);
    clock = open_clock();
    clock.autostop_seen = 1;
    clock.autostop_count = 60;
    game.loaded_gate = 0x08;
    game.mission = 11;
    hooks = TickHooks{};
    args = MatchStartArgs{};
    bind(hooks, world);
    bind_start(args, held, world);
    oa::kingdoms::sim::core::tick::sim_time_match_load(game, clock, 42, args, hooks);
    OA_CHECK(named(world, "win_get_high_res_time") == 2);
    OA_CHECK(named(world, "performance counter") == 1);
    OA_CHECK(world.timing_called);
    OA_CHECK(
        std::strcmp(world.timing, "\n\nTook 1.750000 seconds to load game in new TAK.\n") == 0
    );
    OA_CHECK(world.timing_count == 49u);
    OA_CHECK(std::strcmp(world.timing_name, "c:\\TAKTimings.txt") == 0);
    OA_CHECK(std::strcmp(world.timing_mode, "a+") == 0);
    OA_CHECK(clock.generator == 0x66e291a1u);
    OA_CHECK(held.runtime_seed == 1234u);
    OA_CHECK(game.loaded_gate == 0x0e);

    // Only the low byte of the ready answer is read.
    const struct {
        uint32_t ready;
        int built;
    } answers[] = {{0x100u, 1}, {0xffffff00u, 1}, {0x1ffu, 0}};

    for (const auto& one : answers) {
        wipe(held, world);
        clock = open_clock();
        game.loaded_gate = 0x08;
        game.mission = 11;
        world.session = 3;
        world.ready_byte = one.ready;
        hooks = TickHooks{};
        args = MatchStartArgs{};
        bind(hooks, world);
        bind_start(args, held, world);
        oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
        OA_CHECK(named(world, "vfs_build_variant_path") == one.built);
        OA_CHECK(named(world, "net_alloc_file_request_slot") == one.built);
    }

    // Only a low byte of 1 keeps the download wait going.
    const struct {
        uint32_t values[4];
        int count;
        int sleeps;
    } waits[] = {
        {{0x101u, 0xab01u, 2u, 0u}, 3, 2},
        {{0x100u, 0u, 0u, 0u}, 1, 0},
        {{0xffu, 0u, 0u, 0u}, 1, 0},
    };

    for (const auto& one : waits) {
        wipe(held, world);
        clock = open_clock();
        game.loaded_gate = 0x08;
        game.mission = 11;
        world.session = 3;
        world.ready_byte = 0;
        for (int i = 0; i < one.count; ++i)
            world.pending_values[i] = one.values[i];
        world.pending_value_n = one.count;
        hooks = TickHooks{};
        args = MatchStartArgs{};
        bind(hooks, world);
        bind_start(args, held, world);
        oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
        OA_CHECK(named(world, "sleep") == one.sleeps);
        OA_CHECK(named(world, "net_any_file_slot_pending") == one.count);
    }
}

#ifndef _WIN32
void expect_abort(void (*call)(), const char* expected) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    OA_CHECK(child > 0);
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_on_clock() {
    KingdomsGame& game = fixture().game;
    std::memset(&game, 0, sizeof game);
    MatchClock clock{};
    GameSpeed speed{};
    TickHooks hooks{};
    oa::kingdoms::sim::core::tick::sim_prepare_tick(game, clock, speed, hooks);
}

void abort_on_command() {
    MatchClock clock{};
    if (oa::kingdoms::sim::core::tick::sim_read_autostop(clock) == 0)
        return;
}

void start_with_missing_store(size_t bytes, uint32_t base, bool bind_features) {
    auto& held = fixture();
    World world{};
    wipe(held, world);
    auto clock = open_clock();
    TickHooks hooks{};
    MatchStartArgs args{};
    bind(hooks, world);
    bind_start(args, held, world);
    auto& setup = held.mission->setup;
    setup.points = setup.points.first(bytes);
    setup.point_base = base;
    if (!bind_features)
        setup.services.open_features = nullptr;
    sim::core::tick::core_init_mission_state(held.game, clock, args, hooks);
}

void abort_on_download() {
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    MatchClock clock = open_clock();
    held.game.loaded_gate = 0x08;
    held.game.mission = 11;
    world.session = 3;
    world.ready_byte = 1;
    world.resolved = 0;
    TickHooks hooks{};
    MatchStartArgs args{};
    bind(hooks, world);
    bind_start(args, held, world);
    oa::kingdoms::sim::core::tick::sim_start_match(held.game, clock, 0, args, hooks);
}

void abort_on_runtime_generator() {
    KingdomsGame& game = fixture().game;
    std::memset(&game, 0, sizeof game);
    game.sim_tick = 10;
    MatchClock clock{};
    clock.command_line = "";
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
}

void abort_on_movie() {
    KingdomsGame& game = fixture().game;
    std::memset(&game, 0, sizeof game);
    game.movie_index = 1;
    game.movie_due = 0;
    game.movie_rate = 0;
    game.last_clock = 40;
    game.sim_tick = 0;
    std::memcpy(game.movie_dir, "rec", 4);
    World world{};
    world.now = 40;
    world.game = &game;
    MatchClock clock = open_clock();
    GameSpeed speed{};
    speed.live = 10;
    speed.target = 10;
    InputHold input{};
    input.quiet = 1;
    TickHooks hooks{};
    bind(hooks, world);
    const TickRecords records = records_of(fixture(), world);
    fixture().units.phase = hooks.phase;
    oa::kingdoms::sim::core::tick::sim_pump_frame(game, clock, speed, input, records, hooks);
}
#endif

void check_aborts() {
#ifndef _WIN32
    expect_abort(
        [] { start_with_missing_store(4160, 1, false); },
        "not implemented: net_list_feature_files\n"
    );
    expect_abort(
        [] { start_with_missing_store(4159, 1, true); }, "not implemented: model point storage\n"
    );
    expect_abort(
        [] { start_with_missing_store(4160, 0, true); }, "not implemented: model point storage\n"
    );
    expect_abort(
        [] { start_with_missing_store(4160, UINT32_MAX - 4158, true); },
        "not implemented: model point storage\n"
    );
    expect_abort(abort_on_clock, "not implemented: video_scale_display_clock\n");
    expect_abort(abort_on_command, "not implemented: command line\n");
    expect_abort(abort_on_movie, "not implemented: movie rate\n");
    expect_abort(abort_on_download, "text FAILED_DOWNLOAD\n");
    expect_abort(abort_on_runtime_generator, "not implemented: runtime generator\n");
#endif
}

} // namespace

void check_match_tick() {
    check_services();
    check_shared();
    check_autostop();
    check_autostop_cases();
    check_wind();
    check_prepare();
    check_prepare_cases();
    check_tick();
    check_pump();
    check_local_frames();
    check_seats();
    check_interrupted_load();
    check_start();
    check_mission_list();
    check_aborts();
}
