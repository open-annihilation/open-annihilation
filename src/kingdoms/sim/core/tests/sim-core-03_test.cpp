// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Clock behaviour: the autostop switch, one wind sample, the iteration
// count, one simulation step, one frame, the ten seats, and match start.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/geometry.hpp"
#include "oa/test/check.hpp"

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
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;

constexpr int k_log_cap = 192;

struct World {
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
    char key[32]{};
    char picture_dir[64]{};
    char picture_prefix[8]{};
    char built_dir[16]{};
    char built_suffix[8]{};
    int32_t desktop_a{0};
    int32_t desktop_b{0};
    char timing[1200]{};
    uint32_t timing_count{0};
    bool timing_called{false};
    double second_at[2]{1.5, 3.25};
    int second_i{0};
    oa::kingdoms::sim::visibility::SightRefreshObject objects[3]{};
    int sight_i{0};
    oa::kingdoms::sim::visibility::SightHooks sight{};
};

struct Fixture {
    KingdomsGame game{};
    KingdomsMatchSettings settings{};
    oa::kingdoms::sim::visibility::SightBuffers buffers{};
    oa::kingdoms::sim::visibility::SightQueue queue{};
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

bool append_timing(void* context, const char* bytes, uint32_t count) {
    World& world = world_of(context);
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

void step_units(void* context) {
    log_only(context, "sim_step_units_and_send_state");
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
}

void chase(void* context) {
    log_only(context, "render_chase_focus");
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

void tail_first(void* context) {
    log_only(context, "tick_tail_first");
}

void tail_second(void* context) {
    log_only(context, "tick_tail_second");
}

void tail_third(void* context) {
    log_only(context, "tick_tail_third");
}

void walk_occupied(void* context) {
    log_only(context, "walk_occupied");
}

void flush_sights(void* context) {
    log_only(context, "sim_flush_due_sights");
}

void advance_messages(void* context) {
    log_only(context, "net_advance_message_ring");
}

void send_first(void* context) {
    log_only(context, "send_frame_first");
}

void send_second(void* context) {
    log_only(context, "send_frame_second");
}

void send_third(void* context) {
    log_only(context, "send_frame_third");
}

void send_fourth(void* context) {
    log_only(context, "send_frame_fourth");
}

void frame_mark(void* context) {
    log_only(context, "frame_mark");
}

void frame_close(void* context) {
    log_only(context, "frame_close");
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

void reload_definitions(void* context) {
    log_only(context, "defs_reload_unit_fbi");
}

void load_controllers(void* context, uint32_t) {
    log_only(context, "net_load_seat_controllers");
}

void select_units(void* context) {
    log_only(context, "defs_select_mission_units");
}

void init_mission(void* context) {
    log_only(context, "core_init_mission_state");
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

void step_effect(void* context, EffectSlot& slot) {
    add(world_of(context), "step_effect");
    if (slot.countdown > 0) {
        slot.countdown -= 1;
        return;
    }
    slot.countdown = 7;
    slot.toggle = static_cast<uint8_t>(slot.toggle ^ static_cast<uint8_t>(1));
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

const char* lookup_text(void* context, const char*) {
    log_only(context, "lookup_text");
    return "missing";
}

void report_failure(void* context, const char*) {
    log_only(context, "report_failure");
}

int32_t host_id(void* context) {
    log_only(context, "host_id");
    return world_of(context).host_id_value;
}

oa::kingdoms::sim::visibility::SightRefreshObject* make_sight(void* context) {
    World& world = world_of(context);
    add(world, "sight object");
    if (world.sight_i >= 3)
        return &world.objects[2];
    oa::kingdoms::sim::visibility::SightRefreshObject* object = &world.objects[world.sight_i];
    world.sight_i += 1;
    return object;
}

void arm_sight(void* context, oa::kingdoms::sim::visibility::SightRefreshObject&) {
    log_only(context, "arm sight object");
}

void finish_sight(void* context, oa::kingdoms::sim::visibility::SightRefreshObject&) {
    log_only(context, "finish sight object");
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
    hooks.scan_units = scan_units;
    hooks.step_units = step_units;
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
    hooks.step_effect = step_effect;
    hooks.virtual_slot = virtual_slot;
    hooks.sync_object = sync_object;
    hooks.tick_tail_first = tail_first;
    hooks.tick_tail_second = tail_second;
    hooks.tick_tail_third = tail_third;
    hooks.walk_occupied = walk_occupied;
    hooks.flush_sights = flush_sights;
    hooks.advance_messages = advance_messages;
    hooks.plot_visible = plot_visible;
    hooks.send_frame_first = send_first;
    hooks.send_frame_second = send_second;
    hooks.send_frame_third = send_third;
    hooks.send_frame_fourth = send_fourth;
    hooks.frame_mark = frame_mark;
    hooks.frame_close = frame_close;
    hooks.dispatch_keys = dispatch_keys;
    hooks.edge_scroll = edge_scroll;
    hooks.list_units = list_units;
    hooks.refresh_desktop = refresh_desktop;
    hooks.write_picture = write_picture;
    hooks.send_ping = send_ping;
    hooks.step_countdown = step_countdown;
    hooks.init_seat = init_seat;
    hooks.reload_definitions = reload_definitions;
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
    hooks.select_units = select_units;
    hooks.init_mission = init_mission;
    hooks.spawn_units = spawn_units;
    hooks.camera_start = camera_start;
    hooks.load_campaign = load_campaign;
    hooks.free_account = free_account;
    hooks.release_script = release_script;
    hooks.host_id = host_id;
    world.sight.context = &world;
    world.sight.make_object = make_sight;
    world.sight.arm_object = arm_sight;
    world.sight.finish_object = finish_sight;
}

void bind_start(MatchStartArgs& args, Fixture& held, World& world) {
    args.settings = &held.settings;
    args.units_begin = nullptr;
    args.units_end = nullptr;
    args.sight = &held.buffers;
    args.sight_queue = &held.queue;
    args.sight_hooks = &world.sight;
    args.classes = held.classes;
    args.path_hooks = &held.path;
    held.path.context = &world;
    held.path.refresh_move_class = refresh_class;
}

MatchClock open_clock() {
    MatchClock clock{};
    clock.command_line = "";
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

void check_empty() {
    const auto names = oa::kingdoms::sim::core::tick::not_implemented_routines();
    OA_CHECK(names.size() == 0u);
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
}

void check_autostop() {
    MatchClock clock{};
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
}

void check_wind() {
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    KingdomsGame& game = held.game;
    MatchClock clock = open_clock();
    clock.generator = 1;
    clock.crt_seed = 1;
    game.min_wind = 3;
    game.max_wind = 13;
    game.sim_tick = 1000;
    game.wind_next = 0;
    game.wind_dir = 0;
    game.wind_changed = 0x0100;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_speed == 10);
    OA_CHECK(game.wind_dir == 6897);
    OA_CHECK(game.wind_x == 6);
    OA_CHECK(game.wind_y == 8);
    OA_CHECK(game.wind_next == 1090u);
    OA_CHECK(game.wind_changed == 0x0101);
    OA_CHECK(clock.generator == 282475249u);
    OA_CHECK(clock.crt_seed == 0x29e2c0u);

    wipe(held, world);
    clock = open_clock();
    clock.generator = 1;
    clock.crt_seed = 1;
    game.min_wind = 0;
    game.max_wind = 0;
    game.sim_tick = 1000;
    game.wind_dir = 5;
    game.wind_changed = 0;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_speed == 0);
    OA_CHECK(game.wind_dir == 5);
    OA_CHECK(game.wind_x == 0 && game.wind_y == 0);
    OA_CHECK(game.wind_next == 1150u);
    OA_CHECK(clock.generator == 1u);
    OA_CHECK(clock.crt_seed == 0x29e2c0u);
    OA_CHECK(game.wind_changed == 1);

    wipe(held, world);
    clock = open_clock();
    clock.generator = 9;
    clock.crt_seed = 3;
    game.sim_tick = 0;
    game.wind_next = 0xffffffffu;
    game.wind_changed = 0x0101;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_changed == 0x0100);
    OA_CHECK(game.wind_next == 0xffffffffu);
    OA_CHECK(clock.generator == 9u);
    OA_CHECK(clock.crt_seed == 3u);

    wipe(held, world);
    clock = open_clock();
    clock.generator = 1;
    clock.crt_seed = 1;
    game.min_wind = 0;
    game.max_wind = 0;
    game.sim_tick = 0x80000000u;
    game.wind_next = 1;
    game.wind_changed = 0;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_next == 0x80000000u + 150u);
    OA_CHECK(game.wind_changed == 1);

    wipe(held, world);
    clock = open_clock();
    clock.generator = 1;
    game.min_wind = 5;
    game.max_wind = 1;
    game.sim_tick = 20;
    game.wind_dir = 0;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_speed == 5);
    OA_CHECK(clock.generator == 16807u);
    OA_CHECK(game.wind_dir == static_cast<int16_t>(-7769));

    wipe(held, world);
    clock = open_clock();
    clock.generator = 1;
    clock.crt_seed = 0xde02f641u;
    game.min_wind = 3;
    game.max_wind = 13;
    game.sim_tick = 1000;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_x == 6 && game.wind_y == 8);
    OA_CHECK(game.wind_next == 1090u);

    wipe(held, world);
    clock = open_clock();
    clock.generator = 1;
    clock.crt_seed = 0xb18ff641u;
    game.min_wind = 0;
    game.max_wind = 0;
    game.sim_tick = 1000;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_speed == 0);
    OA_CHECK(game.wind_next == 1150u);

    wipe(held, world);
    clock = open_clock();
    clock.generator = 1;
    clock.crt_seed = 0xe170f641u;
    game.min_wind = 3;
    game.max_wind = 13;
    game.sim_tick = 1000;
    oa::kingdoms::sim::core::tick::sim_step_wind(game, clock);
    OA_CHECK(game.wind_x == 6 && game.wind_y == 8);
    OA_CHECK(game.wind_next == 1180u);
}

void prepare_at(
    KingdomsGame& game, MatchClock& clock, GameSpeed& speed, World& world, int32_t now
) {
    world.now = now;
    TickHooks hooks{};
    bind(hooks, world);
    oa::kingdoms::sim::core::tick::sim_prepare_tick(game, clock, speed, hooks);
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
}

void run_tick(KingdomsGame& game, MatchClock& clock, int32_t network, World& world) {
    TickHooks hooks{};
    bind(hooks, world);
    oa::kingdoms::sim::core::tick::sim_tick(game, clock, network, hooks);
}

void check_one_trace(const World& world) {
    const char* names[] = {
        "net_dispatch_records",
        "sim_accumulate_phase_cycles",
        "sim_scan_live_units",
        "sim_accumulate_phase_cycles",
        "sim_step_units_and_send_state",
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
        "step_effect",
        "sim_accumulate_phase_cycles",
        "cpp_noop_virt",
        "sim_accumulate_phase_cycles",
        "sync_object",
        "sim_accumulate_phase_cycles",
        "tick_tail_first",
        "tick_tail_second",
        "tick_tail_third",
        "sim_accumulate_phase_cycles",
        "walk_occupied",
        "sim_flush_due_sights",
        "sim_accumulate_phase_cycles",
        "net_advance_message_ring",
        "sim_accumulate_phase_cycles",
        "render_effect_singleton",
        "match_plot_visible_units",
        "sim_accumulate_phase_cycles",
    };
    OA_CHECK(world.count == 39);
    for (int i = 0; i < 39 && i < world.count; ++i)
        OA_CHECK(std::strcmp(world.names[i], names[i]) == 0);
    OA_CHECK(world.status_n == 1);
    OA_CHECK(world.status_original[0] == 1 && world.status_remaining[0] == 0);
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
    OA_CHECK(named(world, "tick_tail_first") == 1);
    OA_CHECK(named(world, "tick_tail_second") == 1);
    OA_CHECK(named(world, "tick_tail_third") == 1);
    OA_CHECK(named(world, "walk_occupied") == 1);
    OA_CHECK(named(world, "render_effect_singleton") == 1);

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
    OA_CHECK(world.status_n == 3);
    OA_CHECK(world.status_original[0] == 3 && world.status_remaining[0] == 2);
    OA_CHECK(world.status_original[1] == 3 && world.status_remaining[1] == 1);
    OA_CHECK(world.status_original[2] == 3 && world.status_remaining[2] == 0);
    OA_CHECK(named(world, "net_dispatch_records") == 3);
    OA_CHECK(named(world, "tick_tail_first") == 1);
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
    clock.crt_seed = 5;
    game.tick_iterations = 1;
    game.sim_tick = 2;
    game.wind_next = 0xffffffffu;
    run_tick(game, clock, 0, world);
    OA_CHECK(clock.generator == 0x66e291a1u);
    OA_CHECK(clock.crt_seed == 1234u);
}

void run_pump(
    KingdomsGame& game, MatchClock& clock, GameSpeed& speed, InputHold& input, World& world
) {
    TickHooks hooks{};
    bind(hooks, world);
    oa::kingdoms::sim::core::tick::sim_pump_frame(game, clock, speed, input, hooks);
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
    OA_CHECK(named(world, "send_frame_first") == 1);
    OA_CHECK(named(world, "send_frame_second") == 1);
    OA_CHECK(named(world, "send_frame_third") == 1);
    OA_CHECK(named(world, "send_frame_fourth") == 1);
    OA_CHECK(named(world, "frame_mark") == 2);
    OA_CHECK(named(world, "frame_close") == 2);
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
    OA_CHECK(named(world, "send_frame_first") == 0);
    OA_CHECK(named(world, "frame_mark") == 1);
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
    OA_CHECK(named(world, "frame_close") == 1);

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

void check_start() {
    Fixture& held = fixture();
    World world{};
    wipe(held, world);
    KingdomsGame& game = held.game;
    MatchClock clock = open_clock();
    game.loaded_gate = 0x08;
    game.mission = 11;
    MatchStartArgs args{};
    TickHooks hooks{};
    bind(hooks, world);
    bind_start(args, held, world);
    const std::time_t before = std::time(nullptr);
    oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 42, args, hooks);
    const std::time_t after = std::time(nullptr);
    OA_CHECK(clock.generator == 0x66e29543u);
    OA_CHECK(clock.crt_seed >= static_cast<uint32_t>(before));
    OA_CHECK(clock.crt_seed <= static_cast<uint32_t>(after));
    OA_CHECK(game.sim_tick == 0u);
    OA_CHECK(game.start_percent == 100);
    OA_CHECK(game.loaded_gate == 0x0e);
    OA_CHECK(named(world, "defs_reload_unit_fbi") == 1);
    OA_CHECK(named(world, "sight object") == 3);
    OA_CHECK(named(world, "arm sight object") == 1);
    OA_CHECK(named(world, "finish sight object") == 1);
    OA_CHECK(named(world, "sim_spawn_mission_units") == 0);
    OA_CHECK(named(world, "net_init_named_seat") == 0);
    OA_CHECK(world.status_n == 1);
    OA_CHECK(world.status_original[0] == 1 && world.status_remaining[0] == 0);
    OA_CHECK(named(world, "walk_occupied") == 1);
    OA_CHECK(named(world, "sleep") == 0);
    OA_CHECK(named(world, "sim_mission_first_dword") == 2);

    wipe(held, world);
    clock = open_clock();
    game.loaded_gate = 0x08;
    game.mission = 11;
    game.mission_script = 4;
    game.players[0].status = 1;
    world.session = 2;
    world.between = 1;
    hooks = TickHooks{};
    args = MatchStartArgs{};
    bind(hooks, world);
    bind_start(args, held, world);
    oa::kingdoms::sim::core::tick::sim_start_match(game, clock, 0, args, hooks);
    OA_CHECK(std::strcmp(world.account, "summary") == 0);
    OA_CHECK(std::strcmp(world.key, "BetweenMissions") == 0);
    OA_CHECK(named(world, "net_load_seat_controllers") == 0);
    OA_CHECK(world.seat_n == 10);
    OA_CHECK(world.seat_mode[0] == 1);
    OA_CHECK(game.local_seat == 0);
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
    OA_CHECK(clock.generator == 0x66e291a1u);
    OA_CHECK(clock.crt_seed == 1234u);
    OA_CHECK(game.loaded_gate == 0x0e);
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
    oa::kingdoms::sim::core::tick::sim_pump_frame(game, clock, speed, input, hooks);
}
#endif

void check_aborts() {
#ifndef _WIN32
    expect_abort(abort_on_clock, "not implemented: video_scale_display_clock\n");
    expect_abort(abort_on_command, "not implemented: command line\n");
    expect_abort(abort_on_movie, "not implemented: movie rate\n");
#endif
}

} // namespace

void check_match_tick() {
    check_empty();
    check_shared();
    check_autostop();
    check_wind();
    check_prepare();
    check_tick();
    check_pump();
    check_seats();
    check_start();
    check_aborts();
}
