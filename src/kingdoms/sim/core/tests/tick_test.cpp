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
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstdint>
#include <cstring>
#include <ctime>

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

// What the autostop switch gives for these command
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
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/core/tests/cases/tick_test.txt"};

enum AutostopSwitchBuffer : int8_t { autostop_switch_text, autostop_switch_ptd };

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

enum AutostopSwitchCalled : uint8_t { autostop_switch_calls_command_line, autostop_switch_calls_thread_record };

inline const auto& autostop_switch_cases = reference_file.cases<AutostopSwitchCase, 14>("autostop_switch");
inline const auto& autostop_switch_calls = reference_file.calls<AutostopSwitchCalled, 1, 14>("autostop_switch");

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

// The wind step, against the cases below. The
// shared generator starts at 1 in every case.
// clang-format off
enum WindStepBuffer : int8_t { wind_step_game, wind_step_ptd };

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

enum WindStepCalled : uint8_t { wind_step_calls_thread_record };

inline const auto& wind_step_cases = reference_file.cases<WindStepCase, 51>("wind_step");
inline const auto& wind_step_changes = reference_file.changes<429>("wind_step");
inline const auto& wind_step_calls = reference_file.calls<WindStepCalled, 1, 24>("wind_step");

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
            const oa::test::Change& change = wind_step_changes[i];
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

// One clock sample, against the cases below.
// No seat is occupied, the lock byte is clear and the lock ratio is 2.
// clang-format off
enum PrepareStepBuffer : int8_t { prepare_step_game, prepare_step_speed, prepare_step_app, prepare_step_ptd };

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
    oa::test::Ref app_speed{};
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

enum PrepareStepCalled : uint8_t { prepare_step_calls_milliseconds, prepare_step_calls_thread_record };
using PrepareStepCall = oa::test::Call<PrepareStepCalled, 1>;

inline const auto& prepare_step_cases = reference_file.cases<PrepareStepCase, 7>("prepare_step");
inline const auto& prepare_step_changes = reference_file.changes<48>("prepare_step");
inline const auto& prepare_step_calls = reference_file.calls<PrepareStepCalled, 1, 7>("prepare_step");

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
            const oa::test::Change& change = prepare_step_changes[i];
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

void check_aborts() {
    oa::test::expect_not_implemented("net_list_feature_files", [] {
        start_with_missing_store(4160, 1, false);
    });
    oa::test::expect_not_implemented("model point storage", [] {
        start_with_missing_store(4159, 1, true);
    });
    oa::test::expect_not_implemented("model point storage", [] {
        start_with_missing_store(4160, 0, true);
    });
    oa::test::expect_not_implemented("model point storage", [] {
        start_with_missing_store(4160, UINT32_MAX - 4158, true);
    });
    oa::test::expect_not_implemented("video_scale_display_clock", abort_on_clock);
    oa::test::expect_not_implemented("command line", abort_on_command);
    oa::test::expect_not_implemented("movie rate", abort_on_movie);
    oa::test::expect_abort("text FAILED_DOWNLOAD\n", abort_on_download);
    oa::test::expect_not_implemented("runtime generator", abort_on_runtime_generator);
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
