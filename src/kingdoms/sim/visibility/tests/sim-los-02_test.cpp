// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight cells, the sight queue, shroud quads and seen markers.

#include "oa/kingdoms/sim/visibility.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace vis = oa::kingdoms::sim::visibility;

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;

void store_bits(float& slot, uint32_t bits) {
    std::memcpy(&slot, &bits, sizeof bits);
}

uint32_t bits_of(float slot) {
    uint32_t bits = 0;
    std::memcpy(&bits, &slot, sizeof bits);
    return bits;
}

void copy_sight_record(void* dest, const void* src) {
    std::memcpy(dest, src, sizeof(vis::SightStamp));
}

vis::SightStamp read_stamp(const KingdomsUnit& unit) {
    vis::SightStamp stamp;
    copy_sight_record(&stamp, &unit.sight);
    return stamp;
}

void write_stamp(KingdomsUnit& unit, const vis::SightStamp& stamp) {
    copy_sight_record(&unit.sight, &stamp);
}

struct SightFix {
    const KingdomsUnitDef* def = nullptr;
    oa_ref32 def_slot = 0;
    int team_result = 0;
    int team_calls = 0;
    uint8_t team_seat = 0;
    int stamps = 0;
    uint8_t last_apply = 0xff;
    uint8_t last_extra = 0xff;
    vis::SightRefreshObject objects[3]{};
    int made = 0;
    int armed = -1;
    int finished = -1;
    const char* word = "";
    int word_calls = 0;
    std::vector<std::string> compared;
    int refresh_after_make = -1;
    int32_t refresh_a = -1;
    int32_t refresh_b = -1;

    vis::SightHooks hooks() {
        vis::SightHooks out;
        out.context = this;
        out.definition = &SightFix::definition;
        out.team_byte = &SightFix::team_byte;
        out.stamp = &SightFix::stamp;
        out.make_object = &SightFix::make_object;
        out.arm_object = &SightFix::arm_object;
        out.finish_object = &SightFix::finish_object;
        out.refresh_settings = &SightFix::refresh_settings;
        out.command_word = &SightFix::command_word;
        out.compare_text = &SightFix::compare_text;
        return out;
    }

    static const KingdomsUnitDef* definition(void* context, oa_ref32 slot) {
        auto* fix = static_cast<SightFix*>(context);
        fix->def_slot = slot;
        return fix->def;
    }

    static uint8_t team_byte(void* context, const KingdomsPlayer&, uint8_t seat_byte) {
        auto* fix = static_cast<SightFix*>(context);
        fix->team_calls += 1;
        fix->team_seat = seat_byte;
        return static_cast<uint8_t>(fix->team_result);
    }

    static void stamp(void* context, vis::SightStamp& sight, uint8_t apply, uint8_t extra) {
        auto* fix = static_cast<SightFix*>(context);
        fix->stamps += 1;
        fix->last_apply = apply;
        fix->last_extra = extra;
        if (sight.live == 0 && apply == 0)
            return;
        if (sight.live != 0 && apply != 0)
            return;
        sight.live = apply;
    }

    static vis::SightRefreshObject* make_object(void* context) {
        auto* fix = static_cast<SightFix*>(context);
        const int slot = fix->made % 3;
        fix->made += 1;
        return &fix->objects[slot];
    }

    static void arm_object(void* context, vis::SightRefreshObject& object) {
        auto* fix = static_cast<SightFix*>(context);
        fix->armed = static_cast<int>(&object - fix->objects);
    }

    static void finish_object(void* context, vis::SightRefreshObject& object) {
        auto* fix = static_cast<SightFix*>(context);
        fix->finished = static_cast<int>(&object - fix->objects);
    }

    static void refresh_settings(void* context, int32_t first, int32_t second) {
        auto* fix = static_cast<SightFix*>(context);
        fix->refresh_after_make = fix->made;
        fix->refresh_a = first;
        fix->refresh_b = second;
    }

    static const char* command_word(void* context, int32_t index, const char* fallback) {
        auto* fix = static_cast<SightFix*>(context);
        fix->word_calls += 1;
        OA_CHECK(index == 1);
        OA_CHECK(std::strcmp(fallback, "") == 0);
        return fix->word;
    }

    static int compare_text(void* context, const char* text, const char* expected) {
        auto* fix = static_cast<SightFix*>(context);
        fix->compared.emplace_back(expected);
        return std::strcmp(text, expected) == 0 ? 0 : 1;
    }
};

struct Dev {
    int query_result = 0;
    int32_t query_arg = -1;
    int enters = 0;
    std::vector<int> left;
    int kind = -1;
    std::vector<int> kinds;

    struct Quad {
        int kind{};
        uint32_t picture{};
        vis::ShroudCorner corners[4]{};
    };

    std::vector<Quad> quads;
    int creates = 0;
    int32_t create_kind = -1;
    int32_t create_w = -1;
    int32_t create_h = -1;
    int32_t create_extra = -1;
    uint32_t* bound = nullptr;
    int textures = 0;
    oa_ref32 side_slot = 0;
    uint8_t side = 0;

    vis::ShroudDevice device() {
        vis::ShroudDevice out;
        out.context = this;
        out.enter = &Dev::enter;
        out.open = &Dev::open;
        out.leave = &Dev::leave;
        out.query = &Dev::query;
        out.create_texture = &Dev::create_texture;
        out.bind = &Dev::bind;
        out.set_primitive = &Dev::set_primitive;
        out.draw = &Dev::draw;
        out.draw_texture = &Dev::draw_texture;
        out.side_index = &Dev::side_index;
        return out;
    }

    static void* enter(void* context) {
        auto* dev = static_cast<Dev*>(context);
        dev->enters += 1;
        return reinterpret_cast<void*>(static_cast<uintptr_t>(dev->enters));
    }

    static void* open(void*, void* token) { return token; }

    static void leave(void* context, void* token) {
        auto* dev = static_cast<Dev*>(context);
        dev->left.push_back(static_cast<int>(reinterpret_cast<uintptr_t>(token)));
    }

    static int query(void* context, void*, int32_t arg) {
        auto* dev = static_cast<Dev*>(context);
        dev->query_arg = arg;
        return dev->query_result;
    }

    static uint32_t create_texture(
        void* context,
        void*,
        int32_t kind,
        int32_t width,
        int32_t height,
        vis::Shroud&,
        int32_t extra
    ) {
        auto* dev = static_cast<Dev*>(context);
        dev->creates += 1;
        dev->create_kind = kind;
        dev->create_w = width;
        dev->create_h = height;
        dev->create_extra = extra;
        return 0x51;
    }

    static void bind(void* context, void*, uint32_t* handle) {
        static_cast<Dev*>(context)->bound = handle;
    }

    static void set_primitive(void* context, void*, int32_t kind) {
        auto* dev = static_cast<Dev*>(context);
        dev->kind = kind;
        dev->kinds.push_back(kind);
    }

    static void draw(void* context, void*, uint32_t picture, const vis::ShroudCorner* corners) {
        auto* dev = static_cast<Dev*>(context);
        Quad quad;
        quad.kind = dev->kind;
        quad.picture = picture;
        std::memcpy(quad.corners, corners, sizeof quad.corners);
        dev->quads.push_back(quad);
    }

    static void draw_texture(void* context, vis::Shroud&) {
        static_cast<Dev*>(context)->textures += 1;
    }

    static uint8_t side_index(void* context, oa_ref32 player_info) {
        auto* dev = static_cast<Dev*>(context);
        dev->side_slot = player_info;
        return dev->side;
    }
};

struct Marks {
    std::vector<uint32_t> seconds;
    std::vector<int32_t> marker_x;
    std::vector<int32_t> marker_y;
    std::vector<uint32_t> marker_context;
    uint32_t marker_lookup = 0;

    struct Span {
        const vis::SeenSpan* span{};
        int32_t x{};
        int32_t y{};
        int32_t x1{};
        int32_t y1{};
        uint32_t extra{};
        bool with_object{};
    };

    std::vector<Span> spans;

    vis::MarkerHooks hooks() {
        vis::MarkerHooks out;
        out.context = this;
        out.lookup = &Marks::lookup;
        out.draw_marker = &Marks::draw_marker;
        out.draw_span = &Marks::draw_span;
        return out;
    }

    static uint32_t lookup(void* context, uint32_t, uint32_t second) {
        auto* marks = static_cast<Marks*>(context);
        marks->seconds.push_back(second);
        return 42;
    }

    static void
    draw_marker(void* context, uint32_t draw_context, uint32_t found, int32_t x, int32_t y) {
        auto* marks = static_cast<Marks*>(context);
        marks->marker_context.push_back(draw_context);
        marks->marker_lookup = found;
        marks->marker_x.push_back(x);
        marks->marker_y.push_back(y);
    }

    static void draw_span(
        void* context,
        const vis::SeenSpan* span,
        uint32_t,
        int32_t x,
        int32_t y,
        int32_t x1,
        int32_t y1,
        uint32_t extra,
        bool with_object
    ) {
        auto* marks = static_cast<Marks*>(context);
        marks->spans.push_back(Span{span, x, y, x1, y1, extra, with_object});
    }
};

struct Effects {
    std::vector<int32_t> screens;
    int heights = 0;
    int prepares = 0;

    struct Draw {
        int sprite{};
        int32_t x{};
        int32_t y{};
        int32_t a{};
        int32_t b{};
        int32_t c{};
    };

    std::vector<Draw> sprites;

    struct Frame {
        int32_t x{};
        int32_t y{};
        int32_t half_value{};
        int32_t half_scaled{};
        int32_t kind{};
    };

    std::vector<Frame> frames;
    int links = 0;
    uint32_t link_key = 0;
    uint32_t link_value = 0;
    uint32_t link_id = 0;

    vis::EffectHooks hooks() {
        vis::EffectHooks out;
        out.context = this;
        out.prepare = &Effects::prepare;
        out.on_screen = &Effects::on_screen;
        out.height = &Effects::height;
        out.sprite = &Effects::sprite;
        out.sprite_key = &Effects::sprite_key;
        out.draw_sprite = &Effects::draw_sprite;
        out.draw_frame = &Effects::draw_frame;
        out.linked_draw = &Effects::linked_draw;
        return out;
    }

    static void prepare(void* context) { static_cast<Effects*>(context)->prepares += 1; }

    static int on_screen(void* context, const vis::MapPoint& point) {
        static_cast<Effects*>(context)->screens.push_back(point.y);
        return 2;
    }

    static int height(void* context, const vis::MapPoint&) {
        static_cast<Effects*>(context)->heights += 1;
        return 64;
    }

    static int sprite(void*, const vis::EffectNode&) { return 80; }

    static int sprite_key(void*, uint32_t key) { return key == 6 ? 71 : 70; }

    static void
    draw_sprite(void* context, int sprite, int32_t x, int32_t y, int32_t a, int32_t b, int32_t c) {
        static_cast<Effects*>(context)->sprites.push_back(Draw{sprite, x, y, a, b, c});
    }

    static void draw_frame(
        void* context, int32_t x, int32_t y, int32_t half_value, int32_t half_scaled, int32_t kind
    ) {
        static_cast<Effects*>(context)->frames.push_back(
            Frame{x, y, half_value, half_scaled, kind}
        );
    }

    static void linked_draw(
        void* context,
        const vis::MapPoint&,
        uint32_t linked,
        uint32_t extra_key,
        uint32_t extra_value
    ) {
        auto* effects = static_cast<Effects*>(context);
        effects->links += 1;
        effects->link_id = linked;
        effects->link_key = extra_key;
        effects->link_value = extra_value;
    }
};

std::unique_ptr<KingdomsGame> match() {
    return std::make_unique<KingdomsGame>();
}

void check_not_implemented() {
    const auto names = vis::not_implemented();
    OA_CHECK(names.empty());
}

#ifndef _WIN32
void expect_abort(const char* text, void (*call)()) {
    int pipe_ends[2] = {-1, -1};
    OA_CHECK(pipe(pipe_ends) == 0);
    std::fflush(stdout);
    const pid_t child = fork();
    OA_CHECK(child >= 0);
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1)
            call();
        _exit(1);
    }
    close(pipe_ends[1]);
    char got[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof got) {
        const ssize_t n = read(pipe_ends[0], got + filled, sizeof got - 1 - filled);
        if (n <= 0)
            break;
        filled += static_cast<std::size_t>(n);
    }
    close(pipe_ends[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(got, text) != nullptr);
}

void abort_named() {
    vis::not_implemented("visibility");
}

void abort_unset_hook() {
    auto game = match();
    KingdomsMatchSettings settings{};
    vis::SightBuffers buffers;
    vis::SightQueue queue;
    vis::SightHooks hooks;
    vis::refill_sight(*game, settings, nullptr, nullptr, buffers, queue, hooks);
}
#endif

void check_cells() {
    KingdomsPlayer seat{};
    seat.los_pitch = 4;
    seat.los_rows = 4;
    uint16_t grid[16] = {};
    uint8_t los[16] = {};
    grid[1] = 1;
    vis::MapPoint point;
    point.x = 32 << 16;
    point.y = 0;
    point.z = 0;
    OA_CHECK(vis::seat_sees_point(seat, point, grid, 0) == 1);
    point.x = (-1) << 16;
    OA_CHECK(vis::seat_sees_point(seat, point, grid, 0) == 0);
    point.x = 128 << 16;
    OA_CHECK(vis::seat_sees_point(seat, point, grid, 0) == 0);
    point.x = 32 << 16;
    point.z = 32 << 16;
    OA_CHECK(vis::seat_sees_point(seat, point, grid, 0) == 0);
    point.y = 2 << 16;
    OA_CHECK(vis::seat_sees_point(seat, point, grid, 0) == 1);
    point.y = 0;
    point.z = 0;
    grid[1] = 0;
    OA_CHECK(vis::seat_sees_point(seat, point, grid, 0) == 0);
    grid[1] = 0x20;
    OA_CHECK(vis::seat_sees_point(seat, point, grid, 5) == 1);

    KingdomsMatchSettings settings{};
    grid[1] = 1;
    los[1] = 0;
    settings.los_on = 0;
    OA_CHECK(vis::local_seat_sees_point(seat, point, settings, grid, los, 0));
    grid[1] = 0;
    los[1] = 0x7f;
    settings.los_on = 1;
    OA_CHECK(vis::local_seat_sees_point(seat, point, settings, grid, los, 0));
    los[1] = 0;
    grid[1] = 1;
    OA_CHECK(!vis::local_seat_sees_point(seat, point, settings, grid, los, 0));
    settings.los_on = 2;
    los[1] = 1;
    OA_CHECK(vis::local_seat_sees_point(seat, point, settings, grid, los, 0));
}

void check_fill_and_queue() {
    auto game = match();
    game->local_seat = 0;
    KingdomsUnit unit{};
    unit.pos_x = 0x11110000;
    unit.pos_y = 0x22220000;
    unit.pos_z = 0x33330000;
    unit.seat = 0x44;
    unit.seat_byte = 3;
    KingdomsUnitDef def{};
    def.sight_distance = 0x1234;
    def.extent_or_model = 0x00ab0000;
    SightFix fix;
    fix.def = &def;
    auto hooks = fix.hooks();
    vis::fill_sight_record(unit, def, *game, hooks);
    vis::SightStamp stamp = read_stamp(unit);
    OA_CHECK(stamp.selected_seat == 0x44);
    OA_CHECK(stamp.deadline == 0);
    OA_CHECK(stamp.pos_x == 0x11110000);
    OA_CHECK(stamp.pos_y == 0x22220000);
    OA_CHECK(stamp.pos_z == 0x33330000);
    OA_CHECK(stamp.mark_a == 65535);
    OA_CHECK(stamp.mark_b == 65535);
    OA_CHECK(stamp.mark_tail == 0);
    OA_CHECK(stamp.sight_distance == 0x1234);
    OA_CHECK(stamp.extent == 0xab);
    OA_CHECK(stamp.live == 0);
    OA_CHECK(fix.team_calls == 0);

    game->local_seat = 3;
    game->players[3].team_seat[3] = 1;
    vis::fill_sight_record(unit, def, *game, hooks);
    OA_CHECK(read_stamp(unit).selected_seat == 0x80000003u);

    unit.seat_byte = 10;
    fix.team_result = 0;
    vis::fill_sight_record(unit, def, *game, hooks);
    OA_CHECK(fix.team_calls == 1);
    OA_CHECK(fix.team_seat == 10);
    OA_CHECK(read_stamp(unit).selected_seat == 0x44);
    fix.team_result = 1;
    vis::fill_sight_record(unit, def, *game, hooks);
    OA_CHECK(read_stamp(unit).selected_seat == 0x80000003u);

    vis::SightQueue queue;
    queue.count = 7;
    queue.entries[0].selected_seat = 0x44;
    vis::clear_pending_sights(queue);
    OA_CHECK(queue.count == 0);
    OA_CHECK(queue.entries[0].selected_seat == 0x44);

    KingdomsMatchSettings settings{};
    settings.los_on = 1;
    game->sim_tick = 100;
    stamp = read_stamp(unit);
    stamp.live = 1;
    write_stamp(unit, stamp);
    vis::queue_sight_stamp(unit, 9, *game, settings, queue, hooks);
    OA_CHECK(queue.count == 1);
    OA_CHECK(queue.entries[0].deadline == 109);
    OA_CHECK(queue.entries[0].live == 1);
    OA_CHECK(read_stamp(unit).live == 0);
    OA_CHECK(fix.stamps == 0);

    settings.los_on = 0;
    queue.count = 3;
    vis::queue_sight_stamp(unit, 9, *game, settings, queue, hooks);
    OA_CHECK(queue.count == 3);

    settings.los_on = 1;
    queue.count = 0;
    for (int i = 0; i < 20; ++i)
        vis::queue_sight_stamp(unit, 9, *game, settings, queue, hooks);
    OA_CHECK(queue.count == 20);
    OA_CHECK(fix.stamps == 0);
    OA_CHECK(queue.entries[19].deadline == 109);
    vis::queue_sight_stamp(unit, 9, *game, settings, queue, hooks);
    OA_CHECK(queue.count == 20);
    OA_CHECK(fix.stamps == 1);
    OA_CHECK(fix.last_apply == 0);
    OA_CHECK(fix.last_extra == 0);

    game->sim_tick = 0xfffffff0u;
    queue.count = 0;
    vis::queue_sight_stamp(unit, 32, *game, settings, queue, hooks);
    OA_CHECK(queue.entries[0].deadline == 0x10u);

    queue.count = 3;
    queue.entries[0].selected_seat = 0xa0;
    queue.entries[1].selected_seat = 0xa1;
    queue.entries[2].selected_seat = 0xa2;
    queue.entries[0].deadline = 50;
    queue.entries[1].deadline = 10;
    queue.entries[2].deadline = 30;
    queue.entries[0].live = 1;
    queue.entries[1].live = 1;
    queue.entries[2].live = 0;
    game->sim_tick = 20;
    fix.stamps = 0;
    vis::expire_sight_queue(queue, *game, hooks);
    OA_CHECK(fix.stamps == 1);
    OA_CHECK(queue.count == 2);
    OA_CHECK(queue.entries[0].selected_seat == 0xa0);
    OA_CHECK(queue.entries[0].deadline == 50);
    OA_CHECK(queue.entries[1].selected_seat == 0xa2);
    OA_CHECK(queue.entries[1].deadline == 30);

    queue.entries[0].live = 0;
    vis::retarget_sight(queue.entries[0], 0x55, hooks);
    OA_CHECK(queue.entries[0].selected_seat == 0x55);
    OA_CHECK(fix.stamps == 1);
    queue.entries[0].live = 1;
    vis::retarget_sight(queue.entries[0], 0x66, hooks);
    OA_CHECK(fix.stamps == 2);
    OA_CHECK(queue.entries[0].live == 0);
    OA_CHECK(queue.entries[0].selected_seat == 0x66);
}

void check_refill_and_command() {
    auto game = match();
    game->map_tiles_x = 4;
    game->map_tiles_y = 4;
    game->local_seat = 0;
    uint8_t grid[16];
    std::memset(grid, 0x5a, sizeof grid);
    uint8_t los_kept[8];
    uint8_t los_third[8];
    uint8_t los_bad_status[8];
    uint8_t los_absent[8];
    uint8_t los_last[8];
    uint8_t los_second[8];
    std::memset(los_kept, 0x5a, sizeof los_kept);
    std::memset(los_third, 0x5a, sizeof los_third);
    std::memset(los_bad_status, 0x5a, sizeof los_bad_status);
    std::memset(los_absent, 0x5a, sizeof los_absent);
    std::memset(los_last, 0x5a, sizeof los_last);
    std::memset(los_second, 0x5a, sizeof los_second);

    auto keep = [](KingdomsPlayer& player, uint32_t bytes) {
        player.occupied = 1;
        player.status = 1;
        player.index = 0;
        player.los_size = bytes;
    };
    keep(game->players[1], 5);
    game->players[3].occupied = 1;
    game->players[3].status = 3;
    game->players[3].index = 1;
    game->players[3].los_size = 3;
    game->players[2].occupied = 1;
    game->players[2].status = 4;
    game->players[2].index = 0;
    game->players[2].los_size = 4;
    game->players[4].occupied = 1;
    game->players[4].status = 1;
    game->players[4].index = 10;
    game->players[4].los_size = 4;
    keep(game->players[9], 2);
    game->players[5].occupied = 1;
    game->players[5].status = 2;
    game->players[5].index = 0;
    game->players[5].los_size = 2;

    vis::SightBuffers buffers;
    buffers.grid = reinterpret_cast<uint16_t*>(grid);
    buffers.los[1] = los_kept;
    buffers.los[2] = los_bad_status;
    buffers.los[3] = los_third;
    buffers.los[4] = los_absent;
    buffers.los[9] = los_last;
    buffers.los[5] = los_second;

    KingdomsUnit units[3]{};
    std::memset(&units[0].sight, 0xab, sizeof units[0].sight);
    std::memset(&units[1].sight, 0xab, sizeof units[1].sight);
    std::memset(&units[2].sight, 0xab, sizeof units[2].sight);
    units[0].flags = 0x01000000;
    units[2].flags = 0x01000000;
    units[2].pos_x = 0x10;
    units[2].pos_y = 0x20;
    units[2].pos_z = 0x30;
    units[2].seat = 0x77;
    units[2].def = 7;
    KingdomsUnitDef def{};
    def.sight_distance = 40;
    def.extent_or_model = 0x5cu << 16;

    SightFix fix;
    fix.def = &def;
    auto hooks = fix.hooks();
    KingdomsMatchSettings settings{};
    settings.los_on = 0;
    settings.mapping_on = 0;
    vis::SightQueue queue;
    queue.count = 9;
    vis::refill_sight(*game, settings, units, units + 2, buffers, queue, hooks);
    OA_CHECK(std::memcmp(grid, "\xff\xff\xff\xff\xff\xff\xff\xff\x5a", 9) == 0);
    OA_CHECK(std::memcmp(los_kept, "\x01\x01\x01\x01\x01\x5a", 6) == 0);
    OA_CHECK(std::memcmp(los_third, "\x01\x01\x01\x5a", 4) == 0);
    OA_CHECK(los_bad_status[0] == 0x5a);
    OA_CHECK(los_absent[0] == 0x5a);
    OA_CHECK(std::memcmp(los_last, "\x01\x01\x5a", 3) == 0);
    OA_CHECK(std::memcmp(los_second, "\x01\x01\x5a", 3) == 0);
    OA_CHECK(std::memcmp(&units[0].sight, "\xab\xab\xab\xab", 4) == 0);
    OA_CHECK(std::memcmp(&units[1].sight, "\xab\xab\xab\xab", 4) == 0);
    vis::SightStamp filled = read_stamp(units[2]);
    OA_CHECK(filled.selected_seat == 0x77);
    OA_CHECK(filled.pos_x == 0x10);
    OA_CHECK(filled.sight_distance == 40);
    OA_CHECK(filled.extent == 0x5c);
    OA_CHECK(filled.mark_a == 65535);
    OA_CHECK(filled.live == 0);
    OA_CHECK(fix.def_slot == 7);
    OA_CHECK(queue.count == 0);
    OA_CHECK(fix.made == 3);
    OA_CHECK(fix.objects[0].mark == 1);
    OA_CHECK(fix.armed == 1);
    OA_CHECK(fix.finished == 2);

    std::memset(grid, 0x5a, sizeof grid);
    std::memset(los_kept, 0x5a, sizeof los_kept);
    settings.mapping_on = 1;
    settings.los_on = 1;
    fix.made = 0;
    vis::refill_sight(*game, settings, nullptr, nullptr, buffers, queue, hooks);
    OA_CHECK(std::memcmp(grid, "\x00\x00\x00\x00\x00\x00\x00\x00\x5a", 9) == 0);
    OA_CHECK(std::memcmp(los_kept, "\x00\x00\x00\x00\x00\x5a", 6) == 0);

    settings.los_on = 2;
    fix.word_calls = 0;
    fix.made = 0;
    vis::apply_los_setting(1, *game, settings, nullptr, nullptr, buffers, queue, hooks);
    OA_CHECK(settings.los_on == 0);
    OA_CHECK(fix.word_calls == 0);
    OA_CHECK(fix.refresh_after_make == 3);
    OA_CHECK(fix.refresh_a == 0);
    OA_CHECK(fix.refresh_b == 0);

    settings.los_on = 0;
    vis::apply_los_setting(1, *game, settings, nullptr, nullptr, buffers, queue, hooks);
    OA_CHECK(settings.los_on == 1);

    fix.word = "Off";
    fix.word_calls = 0;
    fix.compared.clear();
    settings.los_on = 1;
    vis::apply_los_setting(0, *game, settings, nullptr, nullptr, buffers, queue, hooks);
    OA_CHECK(settings.los_on == 0);
    OA_CHECK(fix.word_calls == 1);
    OA_CHECK(fix.compared.size() == 1);
    OA_CHECK(fix.compared[0] == "Off");

    fix.word = "On";
    fix.word_calls = 0;
    fix.compared.clear();
    settings.los_on = 0;
    vis::apply_los_setting(2, *game, settings, nullptr, nullptr, buffers, queue, hooks);
    OA_CHECK(settings.los_on == 1);
    OA_CHECK(fix.word_calls == 2);
    OA_CHECK(fix.compared.size() == 2);
    OA_CHECK(fix.compared[0] == "Off");
    OA_CHECK(fix.compared[1] == "On");

    fix.word = "Maybe";
    fix.compared.clear();
    settings.los_on = 7;
    vis::apply_los_setting(0, *game, settings, nullptr, nullptr, buffers, queue, hooks);
    OA_CHECK(settings.los_on == 7);

    fix.word = "";
    settings.los_on = 7;
    vis::apply_los_setting(0, *game, settings, nullptr, nullptr, buffers, queue, hooks);
    OA_CHECK(settings.los_on == 7);
}

void check_window(const vis::ShroudCorner* corners, float x0, float y0, float x1, float y1) {
    OA_CHECK(corners[0].x == x0 && corners[0].y == y0);
    OA_CHECK(corners[1].x == x1 && corners[1].y == y0);
    OA_CHECK(corners[2].x == x1 && corners[2].y == y1);
    OA_CHECK(corners[3].x == x0 && corners[3].y == y1);
    OA_CHECK(corners[0].z == 0.f && corners[0].w == 1.f);
    OA_CHECK(corners[0].s == 0.f && corners[0].t == 0.f);
    OA_CHECK(corners[1].s == 1.f && corners[1].t == 0.f);
    OA_CHECK(corners[2].s == 1.f && corners[2].t == 1.f);
    OA_CHECK(corners[3].s == 0.f && corners[3].t == 1.f);
}

void check_shroud() {
    auto game = match();
    game->periodic_seat = 1;
    game->players[1].player_info = 0x99;
    game->sides[2].fog_color = 0xffabcdefu;
    Dev dev;
    dev.side = 2;
    dev.query_result = 1;
    vis::Shroud shroud{};
    shroud.flag_first = 9;
    vis::prepare_shroud(shroud, *game, dev.device());
    OA_CHECK(shroud.flag_first == 0);
    OA_CHECK(shroud.flag_second == 1);
    OA_CHECK(shroud.flag_third == 1);
    OA_CHECK(bits_of(shroud.spread) == 0x41200000u);
    OA_CHECK(bits_of(shroud.half) == 0x3f000000u);
    OA_CHECK(bits_of(shroud.lift) == 0xbecccccdu);
    OA_CHECK(bits_of(shroud.across) == 0x3e2e147bu);
    OA_CHECK(bits_of(shroud.down) == 0x3de147aeu);
    OA_CHECK(bits_of(shroud.rise) == 0x3e9eb852u);
    OA_CHECK(shroud.red == 0xab);
    OA_CHECK(shroud.green == 0xcd);
    OA_CHECK(shroud.blue == 0xef);
    OA_CHECK(dev.side_slot == 0x99);
    OA_CHECK(dev.query_arg == 4);
    OA_CHECK(dev.creates == 1);
    OA_CHECK(dev.create_kind == 3);
    OA_CHECK(dev.create_w == 128);
    OA_CHECK(dev.create_h == 128);
    OA_CHECK(dev.create_extra == 0);
    OA_CHECK(shroud.texture == 0x51);
    OA_CHECK(dev.left.size() == 1);
    OA_CHECK(dev.left[0] == 2);

    dev.query_result = 0;
    dev.creates = 0;
    vis::prepare_shroud(shroud, *game, dev.device());
    OA_CHECK(shroud.texture == 0);
    OA_CHECK(dev.creates == 0);

    vis::set_shroud_tint(shroud, 0x11, 0x22, 0x33);
    OA_CHECK(shroud.red == 0x11 && shroud.green == 0x22 && shroud.blue == 0x33);
    vis::set_shroud_tint_packed(shroud, 0xaabbccddu);
    OA_CHECK(shroud.red == 0xbb && shroud.green == 0xcc && shroud.blue == 0xdd);

    shroud.texture = 0;
    dev.enters = 0;
    dev.left.clear();
    vis::bind_shroud_texture(shroud, dev.device());
    OA_CHECK(dev.enters == 0);
    shroud.texture = 5;
    vis::bind_shroud_texture(shroud, dev.device());
    OA_CHECK(dev.bound == &shroud.texture);
    OA_CHECK(dev.left.back() == dev.enters);

    game->map_tiles_x = 16;
    game->map_tiles_y = 16;
    game->view_x = 16;
    game->view_y = 0;
    store_bits(game->map_x, 0);
    store_bits(game->map_y, 0);
    game->periodic_seat = 0;
    KingdomsPlayer seat{};
    seat.los_pitch = 10;
    uint16_t words[64] = {};
    uint8_t bytes[64];
    std::memset(bytes, 0xff, sizeof bytes);
    KingdomsMatchSettings settings{};
    vis::ShroudFrame frame;
    frame.picture = 0x1234;
    frame.origin_x = 0;
    frame.origin_y = 0;
    dev.kinds.clear();
    dev.quads.clear();
    dev.textures = 0;
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    OA_CHECK(dev.quads[0].kind == 4);
    OA_CHECK(dev.quads[0].picture == 0x1234);
    OA_CHECK(dev.quads[0].corners[0].color == 0xff000000u);
    check_window(dev.quads[0].corners, 0.f, -16.f, 32.f, 16.f);
    OA_CHECK(dev.kinds.front() == 7);
    OA_CHECK(dev.kinds.back() == 4);

    words[8] = 1;
    words[9] = 1;
    words[16] = 1;
    words[17] = 1;
    bytes[10] = 0;
    bytes[11] = 0;
    bytes[20] = 0;
    bytes[21] = 0;
    settings.los_on = 1;
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    OA_CHECK(dev.quads[0].kind == 5);
    OA_CHECK(dev.quads[0].corners[0].color == 0x78000000u);

    settings.los_on = 0;
    std::memset(bytes, 0, sizeof bytes);
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.empty());

    settings.los_on = 1;
    words[9] = 0;
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    OA_CHECK(dev.quads[0].kind == 6);
    OA_CHECK(dev.quads[0].corners[0].color == 0x78000000u);
    OA_CHECK(dev.quads[0].corners[1].color == 0xff000000u);
    bytes[10] = 1;
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    OA_CHECK(dev.quads[0].corners[0].color == 0);

    std::memset(words, 0, sizeof words);
    store_bits(game->map_x, 64);
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    OA_CHECK(dev.quads[0].kind == 4);
    check_window(dev.quads[0].corners, 0.f, -16.f, 96.f, 16.f);

    store_bits(game->map_x, 32);
    words[10] = 1;
    words[18] = 1;
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 2);
    check_window(dev.quads[0].corners, 0.f, -16.f, 32.f, 16.f);
    OA_CHECK(dev.quads[1].corners[0].x == 32.f);
    OA_CHECK(dev.quads[1].corners[1].x == 64.f);

    game->map_tiles_x = 8;
    game->view_x = 0;
    store_bits(game->map_x, 144);
    std::memset(words, 0, sizeof words);
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    OA_CHECK(dev.quads[0].corners[0].x == -16.f);
    OA_CHECK(dev.quads[0].corners[1].x == 112.f);

    game->map_tiles_x = 4;
    game->map_tiles_y = 4;
    game->view_x = 0;
    game->view_y = -64;
    store_bits(game->map_x, 0);
    store_bits(game->map_y, 0);
    dev.quads.clear();
    dev.kinds.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.empty());
    OA_CHECK(dev.kinds.size() == 2);
    OA_CHECK(dev.kinds[0] == 7);
    OA_CHECK(dev.kinds[1] == 4);

    game->map_tiles_x = 16;
    game->map_tiles_y = 16;
    game->view_x = 16;
    store_bits(game->map_x, 0);
    store_bits(game->map_y, 32);
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    OA_CHECK(dev.quads[0].corners[0].y == -16.f);

    dev.textures = 0;
    dev.quads.clear();
    dev.query_result = 7;
    vis::draw_shroud(shroud, *game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.textures == 1);
    OA_CHECK(dev.quads.empty());
    dev.query_result = 0;
    dev.textures = 0;
    vis::draw_shroud(shroud, *game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.textures == 0);
    OA_CHECK(!dev.quads.empty());
}

void check_markers_and_effects() {
    auto game = match();
    game->periodic_seat = 0;
    game->view_x = 10;
    game->view_y = 4;
    KingdomsPlayer seat{};
    seat.los_pitch = 4;
    seat.los_rows = 4;
    uint16_t grid[16] = {};
    grid[5] = 1;
    uint8_t los[16] = {};
    KingdomsMatchSettings settings{};
    vis::EffectNode node{};
    node.point.x = 40 << 16;
    node.point.y = 8 << 16;
    node.point.z = 50 << 16;
    node.started = 50;
    node.frame_index = 1;
    node.animated = 1;
    node.sprite_ready = 1;
    game->sim_tick = 150;
    const int32_t triples[] = {1, 0, 0, 10, 0, 20};
    vis::EffectFrames frames;
    frames.triples = triples;
    Effects effects;
    vis::draw_los_culled_effects(&node, frames, *game, settings, seat, grid, los, effects.hooks());
    OA_CHECK(effects.prepares == 1);
    OA_CHECK(effects.frames.size() == 1);
    OA_CHECK(effects.frames[0].x == 30);
    OA_CHECK(effects.frames[0].y == 42);
    OA_CHECK(effects.frames[0].half_value == 100);
    OA_CHECK(effects.frames[0].half_scaled == 75);
    OA_CHECK(effects.frames[0].kind == 196);
    OA_CHECK(effects.sprites.size() == 1);
    OA_CHECK(effects.sprites[0].sprite == 80);
    OA_CHECK(effects.sprites[0].a == 0 && effects.sprites[0].b == 0 && effects.sprites[0].c == 0);

    node.animated = 0;
    effects.frames.clear();
    effects.sprites.clear();
    vis::draw_visible_effects(&node, frames, *game, settings, seat, grid, los, effects.hooks());
    OA_CHECK(effects.frames.empty());
    OA_CHECK(effects.sprites.size() == 1);

    seat.los_rows = 1024;
    seat.los_pitch = 1;
    std::vector<uint16_t> tall(1024);
    tall[1023] = 1;
    vis::SeenMarker marker;
    marker.key = 7;
    marker.wide_key = 8;
    marker.near_key = 9;
    marker.x = 0;
    marker.height = 2;
    marker.z = 32767;
    Marks marks;
    vis::draw_seen_marker(
        marker, 11, 0, -1, *game, settings, seat, tall.data(), los, marks.hooks()
    );
    vis::draw_seen_marker_wide(
        marker, 11, 0, -1, *game, settings, seat, tall.data(), los, marks.hooks()
    );
    vis::draw_seen_marker_near(
        marker, 11, 0, -1, *game, settings, seat, tall.data(), los, marks.hooks()
    );
    OA_CHECK(marks.seconds.size() == 3);
    OA_CHECK(marks.seconds[0] == 8);
    OA_CHECK(marks.seconds[1] == 8);
    OA_CHECK(marks.seconds[2] == 9);
    OA_CHECK(marks.marker_y.size() == 3);
    OA_CHECK(marks.marker_y[0] == 32767);
    OA_CHECK(marks.marker_lookup == 42);
    OA_CHECK(marks.marker_context[0] == 11);

    vis::SeenSpan span;
    span.x = 0;
    span.height = 2;
    span.z = 32767;
    span.extra = 15;
    vis::draw_seen_span(span, 11, 0, -1, *game, settings, seat, tall.data(), los, marks.hooks());
    vis::draw_seen_span_wide(
        span, 11, 0, -1, *game, settings, seat, tall.data(), los, marks.hooks()
    );
    OA_CHECK(marks.spans.size() == 2);
    OA_CHECK(marks.spans[0].y == -32769);
    OA_CHECK(marks.spans[1].y == -32769);
    OA_CHECK(marks.spans[0].y1 == -32768);
    OA_CHECK(marks.spans[0].with_object);
    OA_CHECK(marks.spans[0].span == &span);
    OA_CHECK(marks.spans[0].extra == 15);
    OA_CHECK(!marks.spans[1].with_object);
    OA_CHECK(marks.spans[1].span == nullptr);

    vis::TimedEffect timed{};
    timed.pos_z = 32 << 16;
    timed.raised_sprite = 6;
    timed.ground_sprite = 5;
    timed.linked = 9;
    timed.extra_key = 3;
    timed.extra_value = 4;
    vis::EffectDef pictures;
    pictures.raised_picture = 1;
    pictures.ground_picture = 1;
    seat.los_pitch = 4;
    seat.los_rows = 4;
    grid[0] = 1;
    grid[4] = 1;
    game->view_x = 0;
    game->view_y = 0;
    Effects raised;
    vis::draw_timed_effect(timed, pictures, *game, settings, seat, grid, los, raised.hooks());
    OA_CHECK(raised.heights == 2);
    OA_CHECK(raised.screens.size() == 2);
    OA_CHECK(raised.screens[0] == (64 << 16));
    OA_CHECK(raised.screens[1] == 0);
    OA_CHECK(raised.sprites.size() == 2);
    OA_CHECK(raised.sprites[0].sprite == 71);
    OA_CHECK(raised.sprites[0].y == 0);
    OA_CHECK(raised.sprites[0].a == 1 && raised.sprites[0].b == 0 && raised.sprites[0].c == 0);
    OA_CHECK(raised.sprites[1].sprite == 70);
    OA_CHECK(raised.sprites[1].y == 32);
    OA_CHECK(raised.sprites[1].a == 0);
    OA_CHECK(raised.links == 1);
    OA_CHECK(raised.link_id == 9);
    OA_CHECK(raised.link_key == 3);
    OA_CHECK(raised.link_value == 4);

    grid[0] = 0;
    Effects missed;
    vis::draw_timed_effect(timed, pictures, *game, settings, seat, grid, los, missed.hooks());
    OA_CHECK(missed.heights == 1);
    OA_CHECK(missed.sprites.size() == 1);
    OA_CHECK(missed.sprites[0].a == 0);

    timed.due_tick = 10;
    timed.linked = 0;
    game->sim_tick = 9;
    grid[0] = 1;
    Effects early;
    vis::draw_due_effect(timed, pictures, *game, settings, seat, grid, los, early.hooks());
    OA_CHECK(early.screens.empty());
    game->sim_tick = 0;
    timed.due_tick = 0xffffffffu;
    vis::draw_due_effect(timed, pictures, *game, settings, seat, grid, los, early.hooks());
    OA_CHECK(early.screens.empty());
    game->sim_tick = 10;
    timed.due_tick = 10;
    Effects due;
    vis::draw_due_effect(timed, pictures, *game, settings, seat, grid, los, due.hooks());
    OA_CHECK(due.heights == 1);
    OA_CHECK(due.screens.size() == 1);
    OA_CHECK(due.sprites.size() == 2);
    OA_CHECK(due.links == 0);
}

} // namespace

int main() {
    check_not_implemented();
#ifndef _WIN32
    expect_abort("not implemented: visibility", abort_named);
    expect_abort("not implemented: sight object", abort_unset_hook);
#endif
    check_cells();
    check_fill_and_queue();
    check_refill_and_command();
    check_shroud();
    check_markers_and_effects();
    return oa::test::check_exit_status();
}
