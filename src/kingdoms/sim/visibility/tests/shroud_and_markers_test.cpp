// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight cells, the sight queue, shroud quads and drawn effects.

#include "oa/kingdoms/sim/visibility.hpp"

#include "oa/kingdoms/sim/core/effect_slot.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

namespace map = oa::kingdoms::sim::map;
namespace vis = oa::kingdoms::sim::visibility;

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsSight;
using oa::kingdoms::KingdomsShot;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::core::tick::EffectSlot;

static_assert(sizeof(KingdomsSight) == 32 && offsetof(KingdomsSight, deadline) == 4);
static_assert(sizeof(KingdomsSight::deadline) == 4);
static_assert(offsetof(KingdomsShot, live_x) == 4 && offsetof(KingdomsShot, ready_tick) == 0x60);
static_assert(
    offsetof(KingdomsShot, weapon_art_state) == 0x3c && sizeof(KingdomsShot::weapon_art_state) == 12
);
static_assert(
    offsetof(KingdomsShot, weapon_shadow_state) == 0x48 &&
    sizeof(KingdomsShot::weapon_shadow_state) == 12
);
static_assert(offsetof(KingdomsShot, model) == 0x93 && sizeof(KingdomsShot::model) == 4);
static_assert(
    offsetof(KingdomsWeapon, weapon_art) == 0x54 && sizeof(KingdomsWeapon::weapon_art) == 4
);
static_assert(offsetof(KingdomsWeapon, shadow) == 0x58 && sizeof(KingdomsWeapon::shadow) == 4);
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;

uint32_t bits_of(float slot) {
    uint32_t bits = 0;
    std::memcpy(&bits, &slot, sizeof bits);
    return bits;
}

struct SightFix {
    const KingdomsUnitDef* def = nullptr;
    oa_ref32 def_slot = 0;
    int team_result = 0;
    int team_calls = 0;
    uint8_t team_seat = 0;
    int stamps = 0;
    EffectSlot effect{};
    uint16_t grid[32]{};
    uint8_t heights[256]{};
    std::array<uint8_t, 128> coverage{};
    vis::SightRefreshObject radar{};
    int made = 0;
    int armed = -1;
    int finished = -1;
    const char* word = "";
    int word_calls = 0;
    int refills = 0;
    int refills_at_refresh = -1;
    uint8_t setting_at_refill = 0xff;
    int refresh_after_make = -1;
    int32_t refresh_a = -1;
    int32_t refresh_b = -1;

    vis::SightHooks hooks() {
        vis::SightHooks out;
        out.context = this;
        out.definition = &SightFix::definition;
        out.team_byte = &SightFix::team_byte;
        out.buffers.grid = grid;
        out.buffers.heights = heights;
        out.area_sight = {this, &SightFix::effect_object};
        out.make_object = &SightFix::make_object;
        out.arm_object = &SightFix::arm_object;
        out.finish_object = &SightFix::finish_object;
        out.refresh_settings = &SightFix::refresh_settings;
        out.command_word = &SightFix::command_word;
        out.refill = &SightFix::refill;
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

    static EffectSlot* effect_object(void* context) {
        auto& fix = *static_cast<SightFix*>(context);
        ++fix.stamps;
        return &fix.effect;
    }

    static vis::SightRefreshObject* make_object(void* context) {
        auto* fix = static_cast<SightFix*>(context);
        fix->made += 1;
        return &fix->radar;
    }

    static void arm_object(void* context, vis::SightRefreshObject& object) {
        auto* fix = static_cast<SightFix*>(context);
        OA_CHECK(&object == &fix->radar && object.mark == 1);
        fix->armed = fix->made;
        object.mark = 0;
    }

    static void finish_object(void* context, vis::SightRefreshObject& object) {
        auto* fix = static_cast<SightFix*>(context);
        OA_CHECK(&object == &fix->radar && object.mark == 0);
        fix->finished = fix->made;
    }

    static void refresh_settings(void* context, int32_t first, int32_t second) {
        auto* fix = static_cast<SightFix*>(context);
        fix->refresh_after_make = fix->made;
        fix->refills_at_refresh = fix->refills;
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

    static void refill(
        KingdomsGame&,
        const KingdomsMatchSettings& settings,
        KingdomsUnit*,
        KingdomsUnit*,
        const vis::SightBuffers&,
        vis::SightQueue&,
        const vis::SightHooks& hooks
    ) {
        auto& fix = *static_cast<SightFix*>(hooks.context);
        ++fix.refills;
        fix.setting_at_refill = settings.los_on;
    }
};

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/visibility/tests/cases/shroud_and_markers_test.txt"
};

enum TexturePassBuffer : int8_t {
    texture_pass_picture,
    texture_pass_game,
    texture_pass_root,
    texture_pass_settings,
    texture_pass_token,
    texture_pass_device,
    texture_pass_methods,
    texture_pass_grid,
    texture_pass_los
};

struct TexturePassCase {
    oa::test::Ref picture_ref{};
    uint32_t picture_texture{};
    /// Bit pattern.
    uint32_t picture_spread{};
    /// Bit pattern.
    uint32_t picture_half{};
    /// Bit pattern.
    uint32_t picture_lift{};
    /// Bit pattern.
    uint32_t picture_across{};
    /// Bit pattern.
    uint32_t picture_down{};
    /// Bit pattern.
    uint32_t picture_rise{};
    uint8_t picture_first{};
    uint8_t picture_second{};
    uint8_t picture_third{};
    uint8_t picture_red{};
    uint8_t picture_green{};
    uint8_t picture_blue{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    uint32_t game_map_x{};
    uint32_t game_map_y{};
    uint32_t game_tiles_x{};
    uint32_t game_tiles_y{};
    uint8_t game_seat{};
    oa::test::Ref game_grid{};
    oa::test::Ref game_los{};
    uint32_t game_pitch{};
    oa::test::Ref root_settings{};
    uint8_t settings_los_on{};
    oa::test::Ref device_methods{};
    oa::test::Ref match_ref{};
    oa::test::Ref root_ref{};
    /// Index into texture_pass_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into texture_pass_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TexturePassCalled : uint8_t {
    texture_pass_calls_enter,
    texture_pass_calls_open,
    texture_pass_calls_leave,
    texture_pass_calls_pass,
    texture_pass_calls_state,
    texture_pass_calls_bind,
    texture_pass_calls_draw,
    texture_pass_calls_frequency,
    texture_pass_calls_counter,
    texture_pass_calls_query
};

inline const auto& texture_pass_cases = reference_file.cases<TexturePassCase, 1>("texture_pass");
inline const auto& texture_pass_changes = reference_file.changes<33>("texture_pass");
inline const auto& texture_pass_calls =
    reference_file.calls<TexturePassCalled, 4, 61>("texture_pass");

struct Dev {
    struct Event {
        TexturePassCalled call{};
        int64_t first{};
        int64_t second{};
    };

    std::vector<Event> events;
    int textured_quads{};

    int query_result = 0;
    int32_t query_arg = -1;
    int managers = 0;
    int locks = 0;
    int unlocks = 0;
    int manager_state = 0;
    vis::ShroudPicture* created_from = nullptr;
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
    void* bound = nullptr;
    int textures = 0;
    oa_ref32 side_slot = 0;
    uint8_t side = 0;

    vis::ShroudDevice device() {
        vis::ShroudDevice out;
        out.context = this;
        out.manager = &Dev::manager;
        out.lock = &Dev::lock;
        out.unlock = &Dev::unlock;
        out.query = &Dev::query;
        out.create_texture = &Dev::create_texture;
        out.bind = &Dev::bind;
        out.set_primitive = &Dev::set_primitive;
        out.draw = &Dev::draw;
        out.side_index = &Dev::side_index;
        return out;
    }

    static void* manager(void* context) {
        auto& dev = *static_cast<Dev*>(context);
        dev.events.push_back({texture_pass_calls_enter});
        ++dev.managers;
        return &dev.manager_state;
    }

    static void* lock(void* context, void* manager) {
        auto& dev = *static_cast<Dev*>(context);
        OA_CHECK(manager == &dev.manager_state);
        dev.events.push_back({texture_pass_calls_open});
        ++dev.locks;
        ++dev.manager_state;
        return context;
    }

    static void unlock(void* context, void* manager) {
        auto& dev = *static_cast<Dev*>(context);
        OA_CHECK(manager == &dev.manager_state);
        OA_CHECK(dev.manager_state > 0);
        dev.events.push_back({texture_pass_calls_leave});
        ++dev.unlocks;
        --dev.manager_state;
    }

    static int query(void* context, void*, int32_t arg) {
        auto* dev = static_cast<Dev*>(context);
        dev->events.push_back({texture_pass_calls_query, arg});
        dev->query_arg = arg;
        return dev->query_result;
    }

    static uint32_t create_texture(
        void* context,
        void*,
        int32_t kind,
        int32_t width,
        int32_t height,
        vis::ShroudPicture& picture,
        int32_t extra
    ) {
        auto* dev = static_cast<Dev*>(context);
        dev->creates += 1;
        dev->created_from = &picture;
        dev->create_kind = kind;
        dev->create_w = width;
        dev->create_h = height;
        dev->create_extra = extra;
        return 0x51;
    }

    static void bind(void* context, void*, void* handle) {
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

    map::MinimapDevice minimap() {
        map::MinimapDevice out{};
        out.context = this;
        out.enter = manager;
        out.open = lock;
        out.leave = unlock;
        out.set_pass = [](void* p, void*, int32_t pass) {
            static_cast<Dev*>(p)->events.push_back({texture_pass_calls_pass, pass});
        };
        out.set_state = [](void* p, void*, int32_t state, int32_t value) {
            static_cast<Dev*>(p)->events.push_back({texture_pass_calls_state, state, value});
        };
        out.bind_texture = [](void* p, void*, uint32_t handle) {
            auto& dev = *static_cast<Dev*>(p);
            ++dev.textures;
            dev.events.push_back({texture_pass_calls_bind, handle});
        };
        out.time = [](void* p) {
            auto& dev = *static_cast<Dev*>(p);
            dev.events.push_back({texture_pass_calls_frequency});
            dev.events.push_back({texture_pass_calls_counter});
            return 2.75;
        };
        out.draw = [](void* p,
                      void* device,
                      int32_t kind,
                      const vis::ShroudCorner* corners,
                      int32_t count) {
            auto& dev = *static_cast<Dev*>(p);
            OA_CHECK(device == p && dev.manager_state == 2);
            OA_CHECK(corners != nullptr);
            ++dev.textured_quads;
            dev.events.push_back({texture_pass_calls_draw, kind, count});
        };
        return out;
    }

    static uint8_t side_index(void* context, oa_ref32 player_info) {
        auto* dev = static_cast<Dev*>(context);
        dev->side_slot = player_info;
        return dev->side;
    }
};

struct Effects {
    std::vector<int32_t> screens;
    int prepares = 0;
    const vis::EffectNode* nodes[2]{};
    std::vector<const std::byte*> lookups;
    const std::byte* linked_part = nullptr;
    map::MapPlot* changed_plot{};

    struct Draw {
        int sprite{};
        int32_t x{};
        int32_t y{};
        int32_t a{};
        int32_t b{};
        int32_t c{};
        int32_t elevation{};
    };

    std::vector<Draw> sprites;

    struct Frame {
        int32_t x{};
        int32_t y{};
        int32_t half_value{};
        int32_t half_scaled{};
        int32_t kind{};
        int32_t elevation{};
    };

    std::vector<Frame> frames;
    int links = 0;
    uint32_t link_value = 0;
    uint32_t link_id = 0;

    vis::EffectHooks hooks() {
        vis::EffectHooks out;
        out.context = this;
        out.prepare = &Effects::prepare;
        out.on_screen = &Effects::on_screen;
        out.sprite = &Effects::sprite;
        out.resolve = &Effects::resolve;
        out.draw_sprite = &Effects::draw_sprite;
        out.draw_frame = &Effects::draw_frame;
        out.linked_draw = &Effects::linked_draw;
        return out;
    }

    static void prepare(void* context, vis::EffectOwner&) {
        static_cast<Effects*>(context)->prepares += 1;
    }

    static const vis::EffectNode* resolve(void* context, oa_ref32 ref) {
        return ref >= 1 && ref <= 2 ? static_cast<Effects*>(context)->nodes[ref - 1] : nullptr;
    }

    static int on_screen(void* context, const vis::MapPoint& point) {
        auto& effects = *static_cast<Effects*>(context);
        if (effects.changed_plot)
            effects.changed_plot->height = 32;
        effects.screens.push_back(point.y);
        return 2;
    }

    static int sprite(void* context, std::span<const std::byte, 12> part) {
        auto& effects = *static_cast<Effects*>(context);
        effects.lookups.push_back(part.data());
        uint32_t ready;
        std::memcpy(&ready, part.data() + 8, sizeof ready);
        if (ready == 1)
            return 80;
        return ready == 6 ? 71 : 70;
    }

    static void draw_sprite(
        void* context,
        int sprite,
        int32_t x,
        int32_t y,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t elevation
    ) {
        static_cast<Effects*>(context)->sprites.push_back(Draw{sprite, x, y, a, b, c, elevation});
    }

    static void draw_frame(
        void* context,
        int32_t x,
        int32_t y,
        int32_t half_value,
        int32_t half_scaled,
        int32_t kind,
        int32_t elevation
    ) {
        static_cast<Effects*>(context)->frames.push_back(
            Frame{x, y, half_value, half_scaled, kind, elevation}
        );
    }

    static void linked_draw(
        void* context,
        const vis::MapPoint&,
        uint32_t linked,
        std::span<const std::byte, 8> part,
        uint32_t extra_value
    ) {
        auto* effects = static_cast<Effects*>(context);
        effects->links += 1;
        effects->link_id = linked;
        effects->linked_part = part.data();
        effects->link_value = extra_value;
    }
};

std::unique_ptr<KingdomsGame> match() {
    return std::make_unique<KingdomsGame>();
}

void check_default_hooks() {
    OA_CHECK(vis::SightHooks{}.refill == vis::refill_sight);
    OA_CHECK(vis::SightHooks{}.expire == vis::expire_sight_queue);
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
    hooks.refill = nullptr;
    vis::apply_los_setting(1, *game, settings, nullptr, nullptr, buffers, queue, hooks);
}

void abort_invalid_player() {
    auto game = match();
    KingdomsSight sight{};
    sight.live = 1;
    sight.selected_seat = 12;
    vis::retarget_sight(sight, 1, *game, {});
}

void abort_missing_plot() {
    auto game = match();
    game->map_tiles_x = 2;
    game->map_tiles_y = 2;
    vis::draw_timed_effect({}, {}, {}, *game, {}, game->players[0], nullptr, nullptr, {});
}

void abort_frame_table() {
    auto game = match();
    auto& seat = game->players[0];
    seat.los_pitch = 1;
    seat.los_rows = 1;
    const uint16_t grid[] = {1};
    vis::EffectOwner owner{};
    owner.active = 1;
    vis::EffectNode node{};
    node.timed = 1;
    node.light = 3;
    Effects effects;
    effects.nodes[0] = &node;
    vis::draw_visible_effects(owner, *game, {}, seat, grid, nullptr, effects.hooks());
}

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
    grid[1] = 1;
    OA_CHECK(vis::seat_sees_point(seat, point, grid, 16) == 0);
    grid[1] = 2;
    OA_CHECK(vis::seat_sees_point(seat, point, grid, 17) == 0);
    OA_CHECK(vis::seat_sees_point(seat, point, grid, 33) == 1);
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

    OA_CHECK(vis::pending_sight_limit == oa::sim::sight::queue_capacity);
    seat.los_pitch = 5;
    seat.los_rows = 3;
    uint16_t wide_grid[15] = {};
    uint8_t wide_los[15] = {};
    wide_grid[2 * 5 + 3] = 1u << 4;
    wide_los[2 * 5 + 3] = 2;
    point.x = 96 << 16;
    point.y = 0;
    point.z = 64 << 16;
    OA_CHECK(vis::seat_sees_point(seat, point, wide_grid, 4) == 1);
    settings.los_on = 0;
    OA_CHECK(vis::local_seat_sees_point(seat, point, settings, wide_grid, wide_los, 4));
    settings.los_on = 1;
    OA_CHECK(vis::local_seat_sees_point(seat, point, settings, wide_grid, wide_los, 4));
    point.x = 64 << 16;
    point.z = 96 << 16;
    OA_CHECK(vis::seat_sees_point(seat, point, wide_grid, 4) == 0);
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
    def.extent_or_model = 0x115c2233;
    SightFix fix;
    fix.def = &def;
    auto hooks = fix.hooks();
    vis::fill_sight_record(unit, def, *game, hooks);
    KingdomsSight stamp = unit.sight;
    OA_CHECK(stamp.selected_seat == 0x44);
    OA_CHECK(stamp.deadline == 0);
    OA_CHECK(stamp.pos_copy[0] == 0x11110000);
    OA_CHECK(stamp.pos_copy[1] == 0x22220000);
    OA_CHECK(stamp.pos_copy[2] == 0x33330000);
    OA_CHECK(stamp.cell_x == -1);
    OA_CHECK(stamp.cell_z == -1);
    OA_CHECK(stamp.height == 0);
    OA_CHECK(stamp.sight_distance == 0x1234);
    OA_CHECK(stamp.extent == 0x5c);
    OA_CHECK(stamp.live == 0);
    OA_CHECK(fix.team_calls == 0);

    game->local_seat = 3;
    unit.seat = 4;
    game->players[3].team_seat[3] = 1;
    vis::fill_sight_record(unit, def, *game, hooks);
    OA_CHECK(unit.sight.selected_seat == unit.seat);
    unit.seat = 6;
    unit.seat_byte = 5;
    game->players[3].team_seat[5] = 1;
    vis::fill_sight_record(unit, def, *game, hooks);
    OA_CHECK(unit.sight.selected_seat == 4);

    unit.seat = 0x44;
    unit.seat_byte = 10;
    fix.team_result = 0;
    vis::fill_sight_record(unit, def, *game, hooks);
    OA_CHECK(fix.team_calls == 1);
    OA_CHECK(fix.team_seat == 10);
    OA_CHECK(unit.sight.selected_seat == 0x44);
    fix.team_result = 1;
    vis::fill_sight_record(unit, def, *game, hooks);
    OA_CHECK(unit.sight.selected_seat == 4);

    vis::SightQueue queue;
    queue.count = 7;
    queue.entries[0].selected_seat = 0x44;
    vis::clear_pending_sights(queue);
    OA_CHECK(queue.count == 0);
    OA_CHECK(queue.entries[0].selected_seat == 0x44);

    KingdomsMatchSettings settings{};
    settings.los_on = 1;
    game->sim_tick = 100;
    unit.sight.live = 1;
    vis::queue_sight_stamp(unit, 9, *game, settings, queue, hooks);
    OA_CHECK(queue.count == 1);
    OA_CHECK(queue.entries[0].deadline == 109);
    OA_CHECK(queue.entries[0].live == 1);
    OA_CHECK(unit.sight.live == 0);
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

    game->sim_tick = 0xfffffff0u;
    queue.count = 0;
    vis::queue_sight_stamp(unit, 32, *game, settings, queue, hooks);
    OA_CHECK(queue.entries[0].deadline == 0x10u);

    queue.entries[0].live = 0;
    vis::retarget_sight(queue.entries[0], 4, *game, hooks);
    OA_CHECK(queue.entries[0].selected_seat == 4);
    OA_CHECK(fix.stamps == 0);
}

enum LapseBuffer : int8_t { lapse_match };

struct LapseCase {
    const char* name{};
    uint32_t match_tick{};
    oa::test::Ref world{};
    int32_t count{};
    uint32_t first_seat{};
    uint32_t first{};
    uint8_t first_live{};
    uint32_t second_seat{};
    uint32_t second{};
    uint8_t second_live{};
    uint32_t third_seat{};
    uint32_t third{};
    uint8_t third_live{};
    bool count_written{};
    int32_t count_after{};
    bool first_seat_written{};
    uint32_t first_seat_after{};
    bool first_written{};
    uint32_t first_after{};
    bool first_live_written{};
    uint8_t first_live_after{};
    bool second_seat_written{};
    uint32_t second_seat_after{};
    bool second_written{};
    uint32_t second_after{};
    bool second_live_written{};
    uint8_t second_live_after{};
    bool third_seat_written{};
    uint32_t third_seat_after{};
    bool third_written{};
    uint32_t third_after{};
    bool third_live_written{};
    uint8_t third_live_after{};
    /// Index into lapse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LapseCalled : uint8_t { lapse_calls_stamp };

inline const auto& lapse_cases = reference_file.cases<LapseCase, 11>("lapse");
inline const auto& lapse_calls = reference_file.calls<LapseCalled, 3, 11>("lapse");

enum RefillBuffer : int8_t {
    refill_match,
    refill_settings,
    refill_tiles,
    refill_counts,
    refill_objects,
    refill_units
};

struct RefillCase {
    int32_t match_width{};
    int32_t match_height{};
    oa::test::Ref match_grid{};
    uint32_t match_occupied{};
    uint8_t match_status{};
    uint8_t match_index{};
    oa::test::Ref match_los{};
    uint32_t match_length{};
    oa::test::Ref match_start{};
    oa::test::Ref match_last{};
    uint32_t match_extra_occupied{};
    uint8_t match_extra_status{};
    uint8_t match_extra_index{};
    oa::test::Ref match_extra_los{};
    uint32_t match_extra_length{};
    oa::test::Ref settings_self{};
    uint8_t settings_mapping{};
    uint8_t settings_los{};
    uint32_t units_flags{};
    uint32_t units_end_flags{};
    uint32_t units_next_flags{};
    oa::test::Ref world{};
    int32_t count{};
    oa::test::Ref root{};
    bool count_written{};
    int32_t count_after{};
    /// Index into refill_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into refill_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RefillCalled : uint8_t {
    refill_calls_make,
    refill_calls_arm,
    refill_calls_finish,
    refill_calls_fill
};

inline const auto& refill_cases = reference_file.cases<RefillCase, 5>("refill");
inline const auto& refill_changes = reference_file.changes<44>("refill");
inline const auto& refill_calls = reference_file.calls<RefillCalled, 2, 28>("refill");

/// Checks the live and stale slots, including a stamp changing the walk's end.
void check_recorded_lapse() {
    for (const auto& c : lapse_cases) {
        auto game = match();
        game->sim_tick = c.match_tick;
        vis::SightQueue queue;
        queue.count = c.count;
        auto& slots = queue.entries;
        slots[0].selected_seat = c.first_seat;
        slots[0].deadline = c.first;
        slots[0].live = c.first_live;
        slots[1].selected_seat = c.second_seat;
        slots[1].deadline = c.second;
        slots[1].live = c.second_live;
        slots[2].selected_seat = c.third_seat;
        slots[2].deadline = c.third;
        slots[2].live = c.third_live;

        struct LapseEffects {
            vis::SightQueue* queue{};
            const LapseCase* row{};
            EffectSlot effect{};
            uint32_t calls{};
        } effects{&queue, &c};

        vis::SightHooks hooks;
        hooks.area_sight = {
            &effects, [](void* context) {
                auto& log = *static_cast<LapseEffects*>(context);
                const auto& row = *log.row;
                OA_CHECK(log.calls < row.call_count);
                if (log.calls < row.call_count) {
                    const auto& call = lapse_calls[row.first_call + log.calls];
                    OA_CHECK(call.called == lapse_calls_stamp && call.argument_count == 3);
                    OA_CHECK(call.arguments[1].offset == 0 && call.arguments[2].offset == 0);
                }
                ++log.calls;
                if (std::string_view(row.name) == "shrink")
                    log.queue->count = 2;
                if (std::string_view(row.name) == "grow")
                    log.queue->count = 3;
                return &log.effect;
            }
        };
        hooks.expire(queue, *game, hooks);
        OA_CHECK(effects.calls == c.call_count);
        OA_CHECK(queue.count == (c.count_written ? c.count_after : c.count));
        OA_CHECK(
            slots[0].selected_seat == (c.first_seat_written ? c.first_seat_after : c.first_seat)
        );
        OA_CHECK(slots[0].deadline == (c.first_written ? c.first_after : c.first));
        OA_CHECK(slots[0].live == (c.first_live_written ? c.first_live_after : c.first_live));
        OA_CHECK(
            slots[1].selected_seat == (c.second_seat_written ? c.second_seat_after : c.second_seat)
        );
        OA_CHECK(slots[1].deadline == (c.second_written ? c.second_after : c.second));
        OA_CHECK(slots[1].live == (c.second_live_written ? c.second_live_after : c.second_live));
        OA_CHECK(
            slots[2].selected_seat == (c.third_seat_written ? c.third_seat_after : c.third_seat)
        );
        OA_CHECK(slots[2].deadline == (c.third_written ? c.third_after : c.third));
        OA_CHECK(slots[2].live == (c.third_live_written ? c.third_live_after : c.third_live));
    }
}

/// Checks the units visited, the refresh calls and every byte of both grids.
void check_recorded_refill() {
    for (const auto& c : refill_cases) {
        auto game = match();
        game->map_tiles_x = c.match_width;
        game->map_tiles_y = c.match_height;
        auto& seat = game->players[0];
        seat.occupied = c.match_occupied;
        seat.status = c.match_status;
        seat.index = c.match_index;
        seat.los_size = c.match_length;
        auto& extra = game->players[10];
        extra.occupied = c.match_extra_occupied;
        extra.status = c.match_extra_status;
        extra.index = c.match_extra_index;
        extra.los_size = c.match_extra_length;
        KingdomsMatchSettings settings{};
        settings.mapping_on = c.settings_mapping;
        settings.los_on = c.settings_los;
        uint16_t grid[6];
        uint8_t counts[8];
        std::memset(grid, 0x5a, sizeof grid);
        std::memset(counts, 0x5a, sizeof counts);
        vis::SightBuffers buffers;
        buffers.grid = grid;
        buffers.los[0] = counts;
        buffers.los[10] = counts + c.match_extra_los.offset;
        KingdomsUnit units[4]{};
        units[1].flags = c.units_flags;
        units[2].flags = c.units_end_flags;
        units[3].flags = c.units_next_flags;
        units[1].def = 1;
        units[2].def = 2;
        units[3].def = 3;
        vis::SightQueue queue;
        queue.count = c.count;

        struct Refresh {
            KingdomsUnitDef def{};
            vis::SightRefreshObject radar{};
            std::vector<std::pair<RefillCalled, int64_t>> calls;
        } refresh;

        vis::SightHooks hooks;
        hooks.context = &refresh;
        hooks.definition = [](void* context, oa_ref32 slot) -> const KingdomsUnitDef* {
            auto& r = *static_cast<Refresh*>(context);
            r.calls.emplace_back(refill_calls_fill, slot * sizeof(KingdomsUnit));
            return &r.def;
        };
        hooks.make_object = [](void* context) {
            auto& r = *static_cast<Refresh*>(context);
            r.calls.emplace_back(refill_calls_make, 0);
            return &r.radar;
        };
        hooks.arm_object = [](void* context, vis::SightRefreshObject& object) {
            auto& r = *static_cast<Refresh*>(context);
            OA_CHECK(&object == &r.radar);
            r.calls.emplace_back(refill_calls_arm, object.mark);
        };
        hooks.finish_object = [](void* context, vis::SightRefreshObject& object) {
            auto& r = *static_cast<Refresh*>(context);
            OA_CHECK(&object == &r.radar);
            r.calls.emplace_back(refill_calls_finish, object.mark);
        };
        hooks.refill(*game, settings, units, units + 2, buffers, queue, hooks);
        OA_CHECK(queue.count == (c.count_written ? c.count_after : c.count));
        uint8_t expected_grid[12];
        uint8_t expected_counts[8];
        uint8_t expected_objects[73]{};
        std::memset(expected_grid, 0x5a, sizeof expected_grid);
        std::memset(expected_counts, 0x5a, sizeof expected_counts);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = refill_changes[c.first_change + i];
            if (change.buffer == refill_tiles)
                expected_grid[change.offset] = change.value;
            else if (change.buffer == refill_counts)
                expected_counts[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == refill_objects);
                expected_objects[change.offset] = change.value;
            }
        }
        OA_CHECK(refresh.calls.size() == c.call_count);
        for (std::size_t i = 0; i < c.call_count && i < refresh.calls.size(); ++i) {
            const auto& call = refill_calls[c.first_call + i];
            const auto [kind, value] = refresh.calls[i];
            OA_CHECK(kind == call.called);
            if (kind == refill_calls_fill) {
                OA_CHECK(value == call.arguments[1].offset);
                OA_CHECK(
                    value + static_cast<int64_t>(offsetof(KingdomsUnit, sight)) ==
                    call.arguments[0].offset
                );
            } else if (kind == refill_calls_arm || kind == refill_calls_finish)
                OA_CHECK(value == expected_objects[72]);
        }
        OA_CHECK(std::memcmp(grid, expected_grid, sizeof grid) == 0);
        OA_CHECK(std::memcmp(counts, expected_counts, sizeof counts) == 0);
        OA_CHECK(std::memcmp(&refresh.radar, expected_objects, sizeof expected_objects) == 0);
    }
}

void check_expiry() {
    auto game = match();
    SightFix fix;
    auto hooks = fix.hooks();
    vis::SightQueue queue;
    for (int index = 0; index < 3; ++index)
        hooks.buffers.los[index] = fix.coverage.data();
    queue.count = 3;
    queue.entries[0].selected_seat = 1;
    queue.entries[1].selected_seat = 2;
    queue.entries[2].selected_seat = 3;
    queue.entries[0].deadline = 50;
    queue.entries[1].deadline = 10;
    queue.entries[2].deadline = 30;
    queue.entries[0].live = 1;
    queue.entries[1].live = 1;
    queue.entries[2].live = 1;
    game->sim_tick = 20;
    fix.stamps = 0;
    vis::expire_sight_queue(queue, *game, hooks);
    OA_CHECK(fix.stamps == 1);
    OA_CHECK(queue.count == 2);
    OA_CHECK(queue.entries[0].selected_seat == 1);
    OA_CHECK(queue.entries[0].deadline == 50);
    OA_CHECK(queue.entries[1].selected_seat == 3);
    OA_CHECK(queue.entries[1].deadline == 30);

    queue.entries[0].deadline = 100;
    queue.entries[1].deadline = 99;
    game->sim_tick = 100;
    fix.stamps = 0;
    vis::expire_sight_queue(queue, *game, hooks);
    OA_CHECK(fix.stamps == 1);
    OA_CHECK(queue.count == 1 && queue.entries[0].selected_seat == 1);
    queue.entries[0].deadline = 0x7fffffffu;
    game->sim_tick = 0x80000000u;
    fix.stamps = 0;
    vis::expire_sight_queue(queue, *game, hooks);
    OA_CHECK(fix.stamps == 1 && queue.count == 0);
    queue.count = 1;
    queue.entries[0].deadline = 0x80000000u;
    game->sim_tick = 0x7fffffffu;
    fix.stamps = 0;
    vis::expire_sight_queue(queue, *game, hooks);
    OA_CHECK(fix.stamps == 0 && queue.count == 1);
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
    game->players[1].occupied = 0x100;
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
    def.extent_or_model = 0x115c2233;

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
    KingdomsSight filled = units[2].sight;
    OA_CHECK(filled.selected_seat == 0x77);
    OA_CHECK(filled.pos_copy[0] == 0x10);
    OA_CHECK(filled.sight_distance == 40);
    OA_CHECK(filled.extent == 0x5c);
    OA_CHECK(filled.cell_x == -1);
    OA_CHECK(filled.live == 0);
    OA_CHECK(fix.def_slot == 7);
    OA_CHECK(queue.count == 0);
    OA_CHECK(fix.made == 3);
    OA_CHECK(fix.armed == 2);
    OA_CHECK(fix.finished == 3);

    std::memset(grid, 0x5a, sizeof grid);
    std::memset(los_kept, 0x5a, sizeof los_kept);
    settings.mapping_on = 1;
    settings.los_on = 1;
    fix.made = 0;
    vis::refill_sight(*game, settings, nullptr, nullptr, buffers, queue, hooks);
    OA_CHECK(std::memcmp(grid, "\x00\x00\x00\x00\x00\x00\x00\x00\x5a", 9) == 0);
    OA_CHECK(std::memcmp(los_kept, "\x00\x00\x00\x00\x00\x5a", 6) == 0);

    settings.los_on = 2;
    std::memset(los_kept, 0x5a, sizeof los_kept);
    vis::refill_sight(*game, settings, nullptr, nullptr, buffers, queue, hooks);
    OA_CHECK(std::memcmp(los_kept, "\x00\x00\x00\x00\x00\x5a", 6) == 0);
    hooks.refill = vis::refill_sight;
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
}

void check_command() {
    auto game = match();
    auto check = [&](int selector, uint8_t before, const char* word, uint8_t after, int reads) {
        KingdomsMatchSettings settings{};
        settings.los_on = before;
        vis::SightQueue queue;
        SightFix fix;
        fix.word = word;
        vis::apply_los_setting(selector, *game, settings, nullptr, nullptr, {}, queue, fix.hooks());
        OA_CHECK(settings.los_on == after);
        OA_CHECK(fix.word_calls == reads);
        OA_CHECK(fix.setting_at_refill == after);
        OA_CHECK(fix.refills == 1 && fix.refills_at_refresh == 1);
        OA_CHECK(fix.refresh_a == 0 && fix.refresh_b == 0);
    };
    check(1, 2, "", 0, 0);
    check(1, 0, "", 1, 0);
    for (const char* word : {"Off", "off", "OFF", "oFF"})
        check(0, 1, word, 0, 1);
    for (const char* word : {"On", "on", "ON", "oN"})
        check(2, 0, word, 1, 2);
    for (const char* word : {"Offf", "O", "on ", ""}) {
        check(0, 1, word, 1, 2);
        check(0, 0, word, 0, 2);
    }
    check(0, 7, "Maybe", 7, 2);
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
    vis::ShroudPicture picture{};
    auto& shroud = picture.shroud;
    shroud.flag_first = 9;
    vis::prepare_shroud(picture, *game, dev.device());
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
    OA_CHECK(dev.created_from == &picture);
    OA_CHECK(dev.managers == 2 && dev.locks == 1 && dev.unlocks == 1);
    OA_CHECK(dev.manager_state == 0);

    dev.query_result = 0;
    dev.creates = 0;
    vis::prepare_shroud(picture, *game, dev.device());
    OA_CHECK(shroud.texture == 0);
    OA_CHECK(dev.creates == 0);

    vis::set_shroud_tint(shroud, 0x11, 0x22, 0x33);
    OA_CHECK(shroud.red == 0x11 && shroud.green == 0x22 && shroud.blue == 0x33);
    vis::set_shroud_tint_packed(shroud, 0xaabbccddu);
    OA_CHECK(shroud.red == 0xbb && shroud.green == 0xcc && shroud.blue == 0xdd);

    shroud.texture = 0;
    dev.managers = 0;
    vis::bind_shroud_texture(picture, dev.device());
    OA_CHECK(dev.managers == 0);
    shroud.texture = 5;
    vis::bind_shroud_texture(picture, dev.device());
    OA_CHECK(dev.bound == static_cast<void*>(&shroud));
    OA_CHECK(dev.managers == 2 && dev.manager_state == 0);

    game->map_tiles_x = 16;
    game->map_tiles_y = 16;
    game->view_x = 16;
    game->view_y = 0;
    game->map_x = std::bit_cast<float>(0u);
    game->map_y = std::bit_cast<float>(0u);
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
    if (dev.quads.size() != 1)
        return;
    OA_CHECK(dev.quads[0].kind == 4);
    OA_CHECK(dev.quads[0].picture == 0x1234);
    OA_CHECK(dev.quads[0].corners[0].color == 0xff000000u);
    check_window(dev.quads[0].corners, 0.f, -16.f, 32.f, 16.f);
    OA_CHECK(dev.kinds.front() == 7);
    OA_CHECK(dev.kinds.back() == 4);

    // A cell past each edge: the map ends to the left and above, where the
    // first cells reach over the half cell before them.
    frame.beyond = 1;
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 3);
    if (dev.quads.size() != 3)
        return;
    check_window(dev.quads[0].corners, -32.f, -80.f, 64.f, -16.f);
    check_window(dev.quads[1].corners, -32.f, -16.f, 64.f, 16.f);
    check_window(dev.quads[2].corners, -32.f, 16.f, 64.f, 48.f);
    frame.beyond = 0;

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
    if (dev.quads.size() != 1)
        return;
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
    if (dev.quads.size() != 1)
        return;
    OA_CHECK(dev.quads[0].kind == 6);
    OA_CHECK(dev.quads[0].corners[0].color == 0x78000000u);
    OA_CHECK(dev.quads[0].corners[1].color == 0xff000000u);
    bytes[10] = 1;
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    if (dev.quads.size() != 1)
        return;
    OA_CHECK(dev.quads[0].corners[0].color == 0);

    std::memset(words, 0, sizeof words);
    game->map_x = std::bit_cast<float>(64u);
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    if (dev.quads.size() != 1)
        return;
    OA_CHECK(dev.quads[0].kind == 4);
    check_window(dev.quads[0].corners, 0.f, -16.f, 96.f, 16.f);

    game->map_x = std::bit_cast<float>(32u);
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
    game->map_x = std::bit_cast<float>(144u);
    std::memset(words, 0, sizeof words);
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    if (dev.quads.size() != 1)
        return;
    OA_CHECK(dev.quads[0].corners[0].x == -16.f);
    OA_CHECK(dev.quads[0].corners[1].x == 112.f);

    game->map_tiles_x = 4;
    game->map_tiles_y = 4;
    game->view_x = 0;
    game->view_y = -64;
    game->map_x = std::bit_cast<float>(0u);
    game->map_y = std::bit_cast<float>(0u);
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
    game->map_x = std::bit_cast<float>(0u);
    game->map_y = std::bit_cast<float>(32u);
    dev.quads.clear();
    vis::draw_shroud_cells(*game, settings, seat, words, bytes, frame, dev.device());
    OA_CHECK(dev.quads.size() == 1);
    if (dev.quads.size() != 1)
        return;
    OA_CHECK(dev.quads[0].corners[0].y == -16.f);

    dev.textures = 0;
    dev.quads.clear();
    game->players[0].los_pitch = 10;
    dev.query_result = 7;
    vis::draw_shroud(
        picture, *game, settings, seat, words, bytes, frame, dev.device(), dev.minimap()
    );
    OA_CHECK(dev.textures == 1 && dev.textured_quads == 36 && dev.manager_state == 0);
    OA_CHECK(dev.quads.empty());
    dev.query_result = 0;
    dev.textures = 0;
    vis::draw_shroud(
        picture, *game, settings, seat, words, bytes, frame, dev.device(), dev.minimap()
    );
    OA_CHECK(dev.textures == 0);
    OA_CHECK(!dev.quads.empty());
}

void check_shroud_windows() {
    auto game = match();
    game->map_tiles_x = 12;
    game->map_tiles_y = 12;
    game->map_x = std::bit_cast<float>(64u);
    auto& seat = game->players[0];
    seat.los_pitch = 6;
    seat.los_rows = 6;
    KingdomsMatchSettings settings{};
    uint16_t words[36]{};
    uint8_t bytes[36]{};
    Dev dev;
    auto draw = [&](int x, int y, uint32_t map_y, std::size_t count) {
        game->view_x = x;
        game->view_y = y;
        game->map_y = std::bit_cast<float>(map_y);
        dev.quads.clear();
        vis::draw_shroud_cells(*game, settings, seat, words, bytes, {128, 0, 0}, dev.device());
        OA_CHECK(dev.quads.size() == count);
        OA_CHECK(dev.manager_state == 0);
        return dev.quads.size() == count;
    };
    if (draw(64, 0, 64, 3)) {
        check_window(dev.quads[0].corners, -16, -16, 80, 16);
        check_window(dev.quads[1].corners, -16, 16, 80, 48);
        check_window(dev.quads[2].corners, -16, 48, 80, 80);
    }
    if (draw(64, -48, 64, 3)) {
        check_window(dev.quads[0].corners, -16, 0, 80, 32);
        check_window(dev.quads[2].corners, -16, 64, 80, 96);
    }
    if (draw(64, -49, 64, 2)) {
        check_window(dev.quads[0].corners, -16, -31, 80, 33);
        check_window(dev.quads[1].corners, -16, 33, 80, 65);
    }
    if (draw(64, -10, 58, 3)) {
        check_window(dev.quads[0].corners, -16, -6, 80, 26);
        check_window(dev.quads[2].corners, -16, 58, 80, 90);
    }
    for (int i = 1; i < 36; i += 2)
        words[i] = 1;
    if (draw(-1, -65, 80, 4)) {
        check_window(dev.quads[0].corners, -15, -15, 49, 49);
        check_window(dev.quads[1].corners, 49, -15, 81, 49);
        check_window(dev.quads[2].corners, -15, 49, 49, 81);
        check_window(dev.quads[3].corners, 49, 49, 81, 81);
    }

    settings.los_on = 1;
    std::memset(words, 0xff, sizeof words);
    bytes[8] = 1;
    if (draw(64, 0, 64, 5)) {
        OA_CHECK(dev.quads[0].kind == 6);
        OA_CHECK(dev.quads[0].corners[0].color == 0x78000000u);
        OA_CHECK(dev.quads[0].corners[1].color == 0);
        check_window(dev.quads[0].corners, -16, -16, 16, 16);
    }
    bytes[8] = 0;
    bytes[9] = 1;
    if (draw(64, 0, 64, 5)) {
        OA_CHECK(dev.quads[0].kind == 5);
        check_window(dev.quads[0].corners, -16, -16, 16, 16);
        OA_CHECK(dev.quads[1].kind == 6 && dev.quads[1].corners[1].color == 0);
    }
    bytes[9] = 0;
    bytes[15] = 1;
    if (draw(64, 0, 64, 7)) {
        check_window(dev.quads[0].corners, -16, -16, 16, 16);
        OA_CHECK(dev.quads[1].kind == 6 && dev.quads[1].corners[2].color == 0);
    }
}

void check_frames() {
    auto game = match();
    game->sim_tick = 1000;
    auto& seat = game->players[0];
    seat.los_pitch = 1;
    seat.los_rows = 1;
    const uint16_t grid[] = {1};
    vis::EffectOwner owner{};
    owner.active = 1;
    vis::EffectNode nodes[2]{};
    nodes[0].next = 2;
    auto& node = nodes[1];
    node.position = {16 << 16, 0, 16 << 16};
    node.timed = 1;

    struct Case {
        int32_t elapsed;
        uint32_t index;
        int32_t half_value;
        int32_t half_scaled;
    };

    constexpr Case cases[] = {
        {30, 0, -24, -18},
        {7, 1, 46, 34},
        {2147483647, 0, 286331187, 214748390},
        {-2147483647 - 1, 2, -390451472, -292838604},
        {1000000000, 0, 280817013, 210612760},
        {31, 0, -25, -19},
        {-1, 0, 33, 25},
    };
    for (const auto& item : cases) {
        node.start = 1000u - static_cast<uint32_t>(item.elapsed);
        node.light = static_cast<int32_t>(item.index);
        Effects effects;
        effects.nodes[0] = &nodes[0];
        effects.nodes[1] = &node;
        vis::draw_visible_effects(owner, *game, {}, seat, grid, nullptr, effects.hooks());
        OA_CHECK(effects.screens.size() == 4);
        OA_CHECK(effects.sprites.empty());
        OA_CHECK(effects.frames.size() == 1);
        if (!effects.frames.empty()) {
            const auto& frame = effects.frames.front();
            OA_CHECK(frame.x == 16 && frame.y == 16 && frame.kind == 196);
            OA_CHECK(frame.half_value == item.half_value);
            OA_CHECK(frame.half_scaled == item.half_scaled);
        }
    }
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
    node.position.x = 40 << 16;
    node.position.y = 8 << 16;
    node.position.z = 50 << 16;
    node.start = 50;
    node.light = 1;
    node.timed = 1;
    node.cursor.sequence = 1;
    game->sim_tick = 150;
    vis::EffectOwner owner{};
    owner.active = 1;
    Effects effects;
    effects.nodes[0] = &node;
    vis::draw_los_culled_effects(owner, *game, settings, seat, grid, los, effects.hooks());
    OA_CHECK(effects.prepares == 1);
    OA_CHECK(effects.frames.size() == 1);
    if (effects.frames.size() != 1)
        return;
    OA_CHECK(effects.frames[0].x == 30);
    OA_CHECK(effects.frames[0].y == 42);
    OA_CHECK(effects.frames[0].half_value == -190);
    OA_CHECK(effects.frames[0].half_scaled == -142);
    OA_CHECK(effects.frames[0].kind == 196);
    OA_CHECK(effects.sprites.size() == 1);
    if (effects.sprites.size() != 1)
        return;
    OA_CHECK(effects.sprites[0].sprite == 80);
    OA_CHECK(effects.sprites[0].elevation == 8);
    OA_CHECK(effects.sprites[0].a == 0 && effects.sprites[0].b == 0 && effects.sprites[0].c == 0);

    OA_CHECK(
        effects.lookups.size() == 1 &&
        effects.lookups[0] == reinterpret_cast<const std::byte*>(&node)
    );
    OA_CHECK(effects.sprites[0].x == 30 && effects.sprites[0].y == 42);
    node.timed = 0;
    effects.frames.clear();
    effects.sprites.clear();
    vis::draw_visible_effects(owner, *game, settings, seat, grid, los, effects.hooks());
    OA_CHECK(effects.frames.empty());
    OA_CHECK(effects.sprites.size() == 1);

    KingdomsShot timed{};
    timed.weapon = 1;
    timed.live_z = 32 << 16;
    auto* bytes = reinterpret_cast<std::byte*>(&timed);
    const uint32_t ready = 6, link = 9, extra = 4;
    std::memcpy(bytes + 0x50, &ready, 4);
    std::memcpy(bytes + 0x93, &link, 4);
    std::memcpy(bytes + 0x54, &extra, 4);
    KingdomsWeapon pictures{};
    pictures.shadow = 1;
    pictures.weapon_art = 1;
    game->map_tiles_x = 4;
    game->map_tiles_y = 4;
    map::MapPlot plots[16]{};
    plots[8].height = 64;
    seat.los_pitch = 4;
    seat.los_rows = 4;
    grid[0] = 1;
    grid[4] = 1;
    game->view_x = 0;
    game->view_y = 0;
    Effects raised;
    vis::draw_timed_effect(
        timed, pictures, plots, *game, settings, seat, grid, los, raised.hooks()
    );
    OA_CHECK(raised.screens.size() == 2);
    if (raised.screens.size() != 2)
        return;
    OA_CHECK(raised.screens[0] == (64 << 16));
    OA_CHECK(raised.screens[1] == 0);
    OA_CHECK(raised.sprites.size() == 2);
    if (raised.sprites.size() != 2)
        return;
    OA_CHECK(raised.sprites[0].sprite == 71);
    OA_CHECK(raised.sprites[0].y == 0);
    OA_CHECK(raised.sprites[0].elevation == 64 && raised.sprites[1].elevation == 0);
    OA_CHECK(raised.sprites[0].a == 1 && raised.sprites[0].b == 0 && raised.sprites[0].c == 0);
    OA_CHECK(raised.sprites[1].sprite == 70);
    OA_CHECK(raised.sprites[1].y == 32);
    OA_CHECK(raised.sprites[1].a == 0);
    OA_CHECK(raised.links == 1);
    OA_CHECK(raised.link_id == 9);
    OA_CHECK(raised.linked_part == bytes + 0x34);
    OA_CHECK(raised.lookups.size() == 2 && raised.lookups[0] == bytes + 0x48);
    OA_CHECK(raised.lookups.size() == 2 && raised.lookups[1] == bytes + 0x3c);
    OA_CHECK(raised.link_value == 4);

    grid[0] = 0;
    Effects missed;
    vis::draw_timed_effect(
        timed, pictures, plots, *game, settings, seat, grid, los, missed.hooks()
    );
    OA_CHECK(missed.sprites.size() == 1);
    if (missed.sprites.size() != 1)
        return;
    OA_CHECK(missed.sprites[0].a == 0);

    pictures.shadow = 0;
    Effects ground;
    vis::draw_timed_effect(
        timed, pictures, plots, *game, settings, seat, grid, los, ground.hooks()
    );
    OA_CHECK(ground.screens.size() == 1 && ground.sprites.size() == 1);
    pictures.shadow = 1;
    grid[0] = 1;
    Effects lifted;
    lifted.changed_plot = &plots[8];
    vis::draw_timed_effect(
        timed, pictures, plots, *game, settings, seat, grid, los, lifted.hooks()
    );
    OA_CHECK(!lifted.sprites.empty() && lifted.sprites[0].y == 16);
    plots[8].height = 64;
    timed.ready_tick = 10;
    timed.model = 0;
    game->sim_tick = 9;
    grid[0] = 1;
    Effects early;
    vis::draw_due_effect(timed, pictures, plots, *game, settings, seat, grid, los, early.hooks());
    OA_CHECK(early.screens.empty());
    game->sim_tick = 0;
    timed.ready_tick = 0xffffffffu;
    vis::draw_due_effect(timed, pictures, plots, *game, settings, seat, grid, los, early.hooks());
    OA_CHECK(early.screens.empty());
    game->sim_tick = 10;
    timed.ready_tick = 10;
    Effects due;
    vis::draw_due_effect(timed, pictures, plots, *game, settings, seat, grid, los, due.hooks());
    OA_CHECK(due.screens.size() == 1);
    OA_CHECK(due.sprites.size() == 2);
    OA_CHECK(due.links == 0);
    OA_CHECK(!due.sprites.empty() && due.sprites[0].y == 0 && due.sprites[0].a == 1);
}

enum SightBitBuffer : int8_t {
    sight_bit_seat,
    sight_bit_world,
    sight_bit_words,
    sight_bit_coverage,
    sight_bit_match
};

struct SightBitCase {
    oa::test::Ref player{};
    oa::test::Ref point{};
    oa::test::Ref seat_coverage{};
    uint32_t seat_pitch{};
    uint32_t seat_rows{};
    int32_t world_x{};
    int32_t world_y{};
    int32_t world_z{};
    uint8_t match_periodic{};
    oa::test::Ref match_grid{};
    oa::test::Ref match_slot{};
    int32_t result{};
};

inline const auto& sight_bit_cases = reference_file.cases<SightBitCase, 6>("sight_bit");

enum SightCellBuffer : int8_t {
    sight_cell_seat,
    sight_cell_world,
    sight_cell_words,
    sight_cell_coverage,
    sight_cell_match,
    sight_cell_container,
    sight_cell_rules
};

struct SightCellCase {
    oa::test::Ref player{};
    oa::test::Ref point{};
    oa::test::Ref seat_coverage{};
    uint32_t seat_pitch{};
    uint32_t seat_rows{};
    int32_t world_x{};
    int32_t world_y{};
    int32_t world_z{};
    uint8_t match_periodic{};
    oa::test::Ref match_grid{};
    oa::test::Ref container_data{};
    uint8_t rules_los_on{};
    oa::test::Ref match_slot{};
    oa::test::Ref settings_slot{};
    int32_t result{};
};

inline const auto& sight_cell_cases = reference_file.cases<SightCellCase, 6>("sight_cell");

struct DropSightsCase {
    int32_t count{};
    bool count_written{};
    int32_t count_after{};
};

inline const auto& drop_sights_cases = reference_file.cases<DropSightsCase, 2>("drop_sights");

enum FillStampBuffer : int8_t { fill_stamp_unit, fill_stamp_def, fill_stamp_match };

struct FillStampCase {
    oa::test::Ref stamp{};
    oa::test::Ref source{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref unit_definition{};
    uint32_t unit_seat{};
    uint8_t unit_seat_byte{};
    uint32_t unit_deadline{};
    int32_t unit_height{};
    uint8_t unit_live{};
    uint32_t def_extent{};
    int16_t def_distance{};
    oa::test::Ref match_slot{};
    /// Index into fill_stamp_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& fill_stamp_cases = reference_file.cases<FillStampCase, 3>("fill_stamp");
inline const auto& fill_stamp_changes = reference_file.changes<60>("fill_stamp");

enum QueueStampBuffer : int8_t {
    queue_stamp_unit,
    queue_stamp_match,
    queue_stamp_container,
    queue_stamp_rules
};

struct QueueStampCase {
    oa::test::Ref source{};
    int32_t delay{};
    uint32_t unit_selected{};
    uint8_t unit_live{};
    uint32_t match_tick{};
    oa::test::Ref container_data{};
    uint8_t rules_los_on{};
    oa::test::Ref match_slot{};
    oa::test::Ref settings_slot{};
    int32_t count{};
    uint32_t selected{};
    uint32_t deadline{};
    uint8_t live{};
    bool count_written{};
    int32_t count_after{};
    bool selected_written{};
    uint32_t selected_after{};
    bool deadline_written{};
    uint32_t deadline_after{};
    bool live_written{};
    uint8_t live_after{};
    /// Index into queue_stamp_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& queue_stamp_cases = reference_file.cases<QueueStampCase, 1>("queue_stamp");
inline const auto& queue_stamp_changes = reference_file.changes<1>("queue_stamp");

enum ChangeSeatBuffer : int8_t { change_seat_stamp };

struct ChangeSeatCase {
    oa::test::Ref target{};
    uint32_t seat{};
    uint32_t stamp_selected{};
    uint8_t stamp_live{};
    /// Index into change_seat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into change_seat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChangeSeatCalled : uint8_t { change_seat_calls_stamp };

inline const auto& change_seat_cases = reference_file.cases<ChangeSeatCase, 1>("change_seat");
inline const auto& change_seat_changes = reference_file.changes<2>("change_seat");
inline const auto& change_seat_calls = reference_file.calls<ChangeSeatCalled, 3, 1>("change_seat");

enum SightCommandBuffer : int8_t {
    sight_command_command,
    sight_command_container,
    sight_command_rules,
    sight_command_methods,
    sight_command_text
};

struct SightCommandCase {
    oa::test::Ref request{};
    uint32_t command_selector{};
    oa::test::Ref container_data{};
    uint8_t rules_los_on{};
    oa::test::Ref rules_table{};
    uint8_t text_word[4]{};
    oa::test::Ref settings_slot{};
    uint32_t locale{};
    /// Index into sight_command_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sight_command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SightCommandCalled : uint8_t {
    sight_command_calls_word,
    sight_command_calls_refill,
    sight_command_calls_refresh
};

inline const auto& sight_command_cases = reference_file.cases<SightCommandCase, 2>("sight_command");
inline const auto& sight_command_changes = reference_file.changes<1>("sight_command");
inline const auto& sight_command_calls =
    reference_file.calls<SightCommandCalled, 3, 7>("sight_command");

/// Compare the whole packed record, including the bytes left alone.
template <class Record, class Case, class Change>
void check_changed_record(
    const Record& before,
    const Record& after,
    const Case& item,
    const Change* changes,
    int8_t buffer
) {
    unsigned char expected[sizeof(Record)];
    std::memcpy(expected, &before, sizeof expected);
    for (uint32_t i = 0; i < item.change_count; ++i) {
        const auto& change = changes[item.first_change + i];
        OA_CHECK(change.buffer == buffer && change.offset < sizeof expected);
        if (change.offset < sizeof expected)
            expected[change.offset] = change.value;
    }
    OA_CHECK(std::memcmp(expected, &after, sizeof expected) == 0);
}

enum ReleaseDiskBuffer : int8_t {
    release_disk_game,
    release_disk_owner,
    release_disk_settings,
    release_disk_player,
    release_disk_los,
    release_disk_heights,
    release_disk_words,
    release_disk_effect,
    release_disk_sight
};

struct ReleaseDiskCase {
    const char* name{};
    oa::test::Ref sight_arg{};
    uint32_t new_seat{};
    uint8_t game_periodic{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    oa::test::Ref game_words{};
    uint8_t game_sea{};
    oa::test::Ref game_heights{};
    int32_t game_columns{};
    int32_t game_rows{};
    oa::test::Ref owner_settings{};
    uint8_t settings_los_on{};
    uint8_t settings_mapping{};
    oa::test::Ref player_los{};
    int32_t player_pitch{};
    uint8_t player_index{};
    oa::test::Ref sight_player{};
    int32_t sight_pos_x{};
    int32_t sight_pos_y{};
    int32_t sight_pos_z{};
    int16_t sight_cell_x{};
    int16_t sight_cell_z{};
    int32_t sight_height{};
    int16_t sight_distance{};
    uint8_t sight_extent{};
    uint8_t sight_live{};
    oa::test::Ref game_ptr{};
    oa::test::Ref owner_ptr{};
    /// Index into release_disk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_disk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseDiskCalled : uint8_t { release_disk_calls_effect };

inline const auto& release_disk_cases = reference_file.cases<ReleaseDiskCase, 1>("release_disk");
inline const auto& release_disk_changes = reference_file.changes<17>("release_disk");
inline const auto& release_disk_calls =
    reference_file.calls<ReleaseDiskCalled, 1, 1>("release_disk");

void check_disk_removal() {
    for (const auto& item : release_disk_cases) {
        auto game = match();
        game->periodic_seat = item.game_periodic;
        game->map_tiles_x = item.game_tiles_x;
        game->map_tiles_y = item.game_tiles_y;
        game->height_columns = item.game_columns;
        auto& player = game->players[1];
        player.index = item.player_index;
        player.los_pitch = static_cast<uint32_t>(item.player_pitch);
        KingdomsUnit unit{};
        unit.sight.selected_seat = 2;
        unit.sight.cell_x = item.sight_cell_x;
        unit.sight.cell_z = item.sight_cell_z;
        unit.sight.height = item.sight_height;
        unit.sight.extent = item.sight_extent;
        unit.sight.live = item.sight_live;
        unit.sight.sight_distance = item.sight_distance;
        std::array<uint8_t, 128> expected{};
        EffectSlot marked{};
        auto after = unit.sight;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto& change = release_disk_changes[item.first_change + i];
            if (change.buffer == release_disk_los)
                expected.at(change.offset) = change.value;
            else if (change.buffer == release_disk_effect) {
                OA_CHECK(change.offset == 72);
                marked.mark = change.value;
            } else {
                OA_CHECK(change.buffer == release_disk_sight);
                reinterpret_cast<unsigned char*>(&after)[change.offset] = change.value;
            }
        }
        for (bool full_queue : {false, true}) {
            SightFix fix;
            auto hooks = fix.hooks();
            hooks.buffers.los[1] = fix.coverage.data();
            std::array<uint8_t, 128> other{};
            hooks.buffers.los[3] = other.data();
            KingdomsUnit current = unit;
            auto wanted = after;
            if (full_queue) {
                vis::SightQueue queue{};
                queue.count = 20;
                KingdomsMatchSettings settings{};
                settings.los_on = 1;
                vis::queue_sight_stamp(current, 9, *game, settings, queue, hooks);
                OA_CHECK(queue.count == 20);
                wanted.selected_seat = 2;
            } else {
                vis::retarget_sight(current.sight, item.new_seat, *game, hooks);
            }
            OA_CHECK(std::memcmp(&current.sight, &wanted, 32) == 0);
            OA_CHECK(fix.coverage == expected);
            OA_CHECK((other == std::array<uint8_t, 128>{}));
            OA_CHECK(release_disk_calls[item.first_call].called == release_disk_calls_effect);
            OA_CHECK(static_cast<uint32_t>(fix.stamps) == item.call_count);
            OA_CHECK(fix.effect.mark == marked.mark);
            for (auto word : fix.grid)
                OA_CHECK(word == 0);
        }
    }
}

void check_recorded_sight() {
    check_disk_removal();
    uint16_t words[16];
    uint8_t coverage[16];
    std::memset(words, 0xff, sizeof words);
    std::memset(coverage, 1, sizeof coverage);
    KingdomsPlayer seat{};
    for (const auto& item : sight_bit_cases) {
        seat.los_pitch = item.seat_pitch;
        seat.los_rows = item.seat_rows;
        const vis::MapPoint point{item.world_x, item.world_y, item.world_z};
        OA_CHECK(vis::seat_sees_point(seat, point, words, item.match_periodic) == item.result);
    }
    for (const auto& item : sight_cell_cases) {
        seat.los_pitch = item.seat_pitch;
        seat.los_rows = item.seat_rows;
        const vis::MapPoint point{item.world_x, item.world_y, item.world_z};
        KingdomsMatchSettings rules{};
        rules.los_on = item.rules_los_on;
        OA_CHECK(
            vis::local_seat_sees_point(seat, point, rules, words, coverage, item.match_periodic) ==
            (item.result != 0)
        );
    }
    for (const auto& item : drop_sights_cases) {
        vis::SightQueue queue{};
        queue.count = item.count;
        vis::clear_pending_sights(queue);
        OA_CHECK(queue.count == item.count_after);
    }
    auto game = match();
    for (const auto& item : fill_stamp_cases) {
        KingdomsUnit unit{};
        unit.pos_x = item.unit_x;
        unit.pos_y = item.unit_y;
        unit.pos_z = item.unit_z;
        unit.sight.deadline = item.unit_deadline;
        unit.sight.height = item.unit_height;
        unit.sight.live = item.unit_live;
        unit.seat = item.unit_seat;
        unit.seat_byte = item.unit_seat_byte;
        unit.def = 1;
        KingdomsUnitDef def{};
        def.extent_or_model = static_cast<int32_t>(item.def_extent);
        def.sight_distance = item.def_distance;
        const auto before = unit;
        vis::fill_sight_record(unit, def, *game, {});
        check_changed_record(before, unit, item, fill_stamp_changes, fill_stamp_unit);
    }
    for (const auto& item : queue_stamp_cases) {
        vis::SightQueue queue{};
        queue.count = item.count;
        KingdomsUnit unit{};
        KingdomsSight stamp{};
        stamp.selected_seat = item.unit_selected;
        stamp.live = item.unit_live;
        unit.sight = stamp;
        game->sim_tick = item.match_tick;
        KingdomsMatchSettings rules{};
        rules.los_on = item.rules_los_on;
        const auto before = unit;
        vis::queue_sight_stamp(unit, item.delay, *game, rules, queue, {});
        check_changed_record(before, unit, item, queue_stamp_changes, queue_stamp_unit);
        OA_CHECK(queue.count == item.count_after);
        const auto& entry = queue.entries[item.count];
        OA_CHECK(entry.selected_seat == item.selected_after);
        OA_CHECK(entry.deadline == item.deadline_after);
        OA_CHECK(entry.live == item.live_after);
    }
    for (const auto& item : change_seat_cases) {
        KingdomsSight stamp{};
        stamp.selected_seat = item.stamp_selected;
        stamp.live = item.stamp_live;
        SightFix fix;
        auto hooks = fix.hooks();
        hooks.buffers.los[6] = fix.coverage.data();
        game->players[6].index = game->periodic_seat;
        game->map_tiles_x = 2;
        game->map_tiles_y = 2;
        stamp.extent = 1;
        const auto original = stamp;
        vis::retarget_sight(stamp, item.seat, *game, hooks);
        check_changed_record(original, stamp, item, change_seat_changes, change_seat_stamp);
        OA_CHECK(static_cast<uint32_t>(fix.stamps) == item.call_count);
        const auto& call = change_seat_calls[item.first_call];
        OA_CHECK(stamp.live == call.arguments[1].offset);
        OA_CHECK(fix.grid[0] == call.arguments[2].offset);
    }
    for (const auto& item : sight_command_cases) {
        KingdomsMatchSettings rules{};
        rules.los_on = item.rules_los_on;
        const auto before = rules;
        vis::SightQueue queue{};
        SightFix fix;
        fix.word = reinterpret_cast<const char*>(item.text_word);
        vis::apply_los_setting(
            static_cast<int32_t>(item.command_selector),
            *game,
            rules,
            nullptr,
            nullptr,
            {},
            queue,
            fix.hooks()
        );
        check_changed_record(before, rules, item, sight_command_changes, sight_command_rules);
        const auto* calls = sight_command_calls + item.first_call;
        int reads = 0, refills = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            if (calls[i].called == sight_command_calls_word)
                ++reads;
            if (calls[i].called == sight_command_calls_refill)
                ++refills;
            if (calls[i].called == sight_command_calls_refresh) {
                OA_CHECK(fix.refresh_a == calls[i].arguments[1].offset);
                OA_CHECK(fix.refresh_b == calls[i].arguments[2].offset);
            }
        }
        OA_CHECK(fix.word_calls == reads && fix.refills == refills);
    }
}

enum TimedBuffer : int8_t {
    timed_shot,
    timed_definition,
    timed_match,
    timed_words,
    timed_container,
    timed_rules
};

struct TimedCase {
    oa::test::Ref source{};
    oa::test::Ref shot_definition{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t shot_due{};
    uint32_t shot_extra{};
    uint32_t shot_linked{};
    int32_t definition_ground{};
    uint32_t definition_raised{};
    uint32_t match_pitch{};
    uint32_t match_rows{};
    oa::test::Ref match_grid{};
    int32_t match_view_x{};
    int32_t match_view_y{};
    uint32_t match_tick{};
    oa::test::Ref container_data{};
    uint8_t rules_los_on{};
    oa::test::Ref match_slot{};
    oa::test::Ref settings_slot{};
    /// Index into timed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TimedCalled : uint8_t {
    timed_calls_height,
    timed_calls_screen,
    timed_calls_sprite,
    timed_calls_draw,
    timed_calls_linked
};

inline const auto& timed_cases = reference_file.cases<TimedCase, 2>("timed");
inline const auto& timed_calls = reference_file.calls<TimedCalled, 6, 13>("timed");

enum DueBuffer : int8_t {
    due_shot,
    due_definition,
    due_match,
    due_words,
    due_container,
    due_rules
};

struct DueCase {
    oa::test::Ref source{};
    oa::test::Ref shot_definition{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t shot_due{};
    uint32_t shot_extra{};
    uint32_t shot_linked{};
    int32_t definition_ground{};
    uint32_t definition_raised{};
    uint32_t match_pitch{};
    uint32_t match_rows{};
    oa::test::Ref match_grid{};
    int32_t match_view_x{};
    int32_t match_view_y{};
    uint32_t match_tick{};
    oa::test::Ref container_data{};
    uint8_t rules_los_on{};
    oa::test::Ref match_slot{};
    oa::test::Ref settings_slot{};
    /// Index into due_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DueCalled : uint8_t {
    due_calls_height,
    due_calls_screen,
    due_calls_sprite,
    due_calls_draw,
    due_calls_linked
};

inline const auto& due_cases = reference_file.cases<DueCase, 2>("due");
inline const auto& due_calls = reference_file.calls<DueCalled, 6, 10>("due");

enum EffectListBuffer : int8_t {
    effect_list_owner,
    effect_list_node,
    effect_list_match,
    effect_list_words,
    effect_list_container,
    effect_list_rules
};

struct EffectListCase {
    oa::test::Ref source{};
    oa::test::Ref owner_head{};
    int32_t node_x{};
    int32_t node_y{};
    int32_t node_z{};
    uint32_t node_started{};
    uint32_t node_index{};
    uint8_t node_animated{};
    uint32_t match_pitch{};
    uint32_t match_rows{};
    oa::test::Ref match_grid{};
    int32_t match_view_x{};
    int32_t match_view_y{};
    uint32_t match_tick{};
    oa::test::Ref container_data{};
    uint8_t rules_los_on{};
    oa::test::Ref match_slot{};
    oa::test::Ref settings_slot{};
    /// Index into effect_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EffectListCalled : uint8_t {
    effect_list_calls_prepare,
    effect_list_calls_screen,
    effect_list_calls_frame
};

using EffectListCall = oa::test::Call<EffectListCalled, 6>;

inline const auto& effect_list_cases = reference_file.cases<EffectListCase, 7>("effect_list");
inline const auto& effect_list_calls = reference_file.calls<EffectListCalled, 6, 27>("effect_list");

enum ForwardListBuffer : int8_t { forward_list_owner };

struct ForwardListCase {
    oa::test::Ref owner_head{};
    oa::test::Ref owner_slot{};
    /// Index into forward_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ForwardListCalled : uint8_t {
    forward_list_calls_prepare,
    forward_list_calls_screen,
    forward_list_calls_frame
};

using ForwardListCall = oa::test::Call<ForwardListCalled, 1>;

inline const auto& forward_list_cases = reference_file.cases<ForwardListCase, 1>("forward_list");
inline const auto& forward_list_calls =
    reference_file.calls<ForwardListCalled, 1, 1>("forward_list");

/// One visible four by four grid, with a view and clock for each draw.
struct VisibleGrid {
    std::unique_ptr<KingdomsGame> game = match();
    KingdomsMatchSettings rules{};
    uint16_t words[16]{};

    template <class Case>
    explicit VisibleGrid(const Case& item) {
        auto& seat = game->players[0];
        seat.los_pitch = item.match_pitch;
        seat.los_rows = item.match_rows;
        game->view_x = item.match_view_x;
        game->view_y = item.match_view_y;
        game->sim_tick = item.match_tick;
        rules.los_on = item.rules_los_on;
        std::memset(words, 0xff, sizeof words);
    }
};

/// Check each call as it arrives, supplying the result attached to that call.
template <class Call>
struct DrawCalls {
    const Call* calls{};
    uint32_t count{};
    uint32_t used{};

    const Call& next(uint8_t kind) {
        OA_CHECK(used < count);
        const auto& call = calls[used < count ? used : 0];
        ++used;
        OA_CHECK(static_cast<uint8_t>(call.called) == kind);
        return call;
    }

    static DrawCalls& from(void* context) { return *static_cast<DrawCalls*>(context); }
};

template <class Case, class Call, class Draw>
void check_shot_call(const Case& item, const Call* calls, Draw draw) {
    VisibleGrid grid(item);
    KingdomsShot shot{};
    shot.live_x = item.shot_x;
    shot.live_y = item.shot_y;
    shot.live_z = item.shot_z;
    shot.weapon = 1;
    shot.ready_tick = item.shot_due;
    auto* bytes = reinterpret_cast<std::byte*>(&shot);
    std::memcpy(bytes + 0x54, &item.shot_extra, 4);
    std::memcpy(bytes + 0x93, &item.shot_linked, 4);
    KingdomsWeapon def{};
    def.weapon_art = static_cast<oa_ref32>(item.definition_ground);
    def.shadow = item.definition_raised;
    grid.game->map_tiles_x = 8;
    grid.game->map_tiles_y = 8;
    std::array<map::MapPlot, 64> plots{};
    for (auto& plot : plots)
        plot.height = 64;

    struct ExpectedCalls : DrawCalls<Call> {
        const KingdomsShot* object{};
        const std::byte* base{};

        static ExpectedCalls& state(void* p) { return *static_cast<ExpectedCalls*>(p); }

        const Call& draw_call(uint8_t kind) {
            if (this->used < this->count &&
                static_cast<uint8_t>(this->calls[this->used].called) == timed_calls_height) {
                const auto& sample = this->next(timed_calls_height);
                OA_CHECK(sample.arguments[0].offset == 4 && sample.result.offset == 64);
            }
            return this->next(kind);
        }
    };

    ExpectedCalls expected_calls{{calls + item.first_call, item.call_count}, &shot, bytes};
    vis::EffectHooks hooks{};
    hooks.context = &expected_calls;
    hooks.on_screen = [](void* p, const vis::MapPoint& point) {
        auto& state = ExpectedCalls::state(p);
        const auto& call = state.draw_call(timed_calls_screen);
        OA_CHECK(point.x == state.object->live_x && point.z == state.object->live_z);
        OA_CHECK(point.y == (call.arguments[0].buffer == -2 ? 4194304 : state.object->live_y));
        return static_cast<int>(call.result.offset);
    };
    hooks.sprite = [](void* p, std::span<const std::byte, 12> part) {
        auto& state = ExpectedCalls::state(p);
        const auto& call = state.draw_call(timed_calls_sprite);
        OA_CHECK(part.data() == state.base + call.arguments[0].offset);
        return static_cast<int>(call.result.offset);
    };
    hooks.linked_draw = [](void* p,
                           const vis::MapPoint& point,
                           uint32_t linked,
                           std::span<const std::byte, 8> part,
                           uint32_t extra) {
        auto& state = ExpectedCalls::state(p);
        const auto& call = state.next(timed_calls_linked);
        OA_CHECK(
            point.x == state.object->live_x && point.y == state.object->live_y &&
            point.z == state.object->live_z
        );
        OA_CHECK(linked == call.arguments[1].offset);
        OA_CHECK(part.data() == state.base + call.arguments[2].offset);
        OA_CHECK(extra == call.arguments[3].offset);
    };
    hooks.draw_sprite = [](void* p,
                           int sprite,
                           int32_t x,
                           int32_t y,
                           int32_t a,
                           int32_t b,
                           int32_t c,
                           int32_t elevation) {
        const auto& call = ExpectedCalls::state(p).next(timed_calls_draw);
        OA_CHECK(elevation == (call.arguments[3].offset ? 64 : 5));
        OA_CHECK(sprite == call.arguments[0].offset);
        OA_CHECK(
            x == static_cast<int32_t>(call.arguments[1].offset) &&
            y == static_cast<int32_t>(call.arguments[2].offset)
        );
        OA_CHECK(
            a == call.arguments[3].offset && b == call.arguments[4].offset &&
            c == call.arguments[5].offset
        );
    };
    draw(
        shot, def, plots, *grid.game, grid.rules, grid.game->players[0], grid.words, nullptr, hooks
    );
    OA_CHECK(expected_calls.used == expected_calls.count);
}

void check_recorded_draws() {
    for (const auto& item : timed_cases)
        check_shot_call(item, timed_calls, vis::draw_timed_effect);
    for (const auto& item : due_cases)
        check_shot_call(item, due_calls, vis::draw_due_effect);
    for (const auto& item : effect_list_cases) {
        VisibleGrid grid(item);
        vis::EffectOwner owner{};
        owner.active = 1;
        vis::EffectNode node{};
        node.position = {item.node_x, item.node_y, item.node_z};
        node.start = item.node_started;
        node.timed = item.node_animated;
        node.light = static_cast<int32_t>(item.node_index);

        struct ExpectedCalls : DrawCalls<EffectListCall> {
            const vis::EffectOwner* list{};
            const vis::EffectNode* head{};

            static ExpectedCalls& state(void* p) { return *static_cast<ExpectedCalls*>(p); }
        };

        ExpectedCalls expected_calls{
            {effect_list_calls + item.first_call, item.call_count}, &owner, &node
        };
        vis::EffectHooks hooks{};
        hooks.context = &expected_calls;
        hooks.prepare = [](void* p, vis::EffectOwner& list) {
            auto& state = ExpectedCalls::state(p);
            state.next(effect_list_calls_prepare);
            OA_CHECK(&list == state.list);
        };
        hooks.resolve = [](void* p, oa_ref32 slot) {
            OA_CHECK(slot == 1);
            return ExpectedCalls::state(p).head;
        };
        hooks.on_screen = [](void* p, const vis::MapPoint& point) {
            auto& state = ExpectedCalls::state(p);
            const auto& call = state.next(effect_list_calls_screen);
            OA_CHECK(
                point.x == state.head->position.x && point.y == state.head->position.y &&
                point.z == state.head->position.z
            );
            return static_cast<int>(call.result.offset);
        };
        hooks.draw_frame = [](void* p,
                              int32_t x,
                              int32_t y,
                              int32_t value,
                              int32_t scaled,
                              int32_t kind,
                              int32_t elevation) {
            auto& state = ExpectedCalls::state(p);
            const auto& call = state.next(effect_list_calls_frame);
            OA_CHECK(elevation == state.head->position.y >> 16);
            OA_CHECK(
                x == static_cast<int32_t>(call.arguments[1].offset) &&
                y == static_cast<int32_t>(call.arguments[2].offset)
            );
            OA_CHECK(value == static_cast<int32_t>(call.arguments[3].offset));
            OA_CHECK(scaled == static_cast<int32_t>(call.arguments[4].offset));
            OA_CHECK(kind == call.arguments[5].offset);
        };
        vis::draw_visible_effects(
            owner, *grid.game, grid.rules, grid.game->players[0], grid.words, nullptr, hooks
        );
        OA_CHECK(expected_calls.used == expected_calls.count);
    }
    for (const auto& item : forward_list_cases) {
        auto game = match();
        vis::EffectOwner owner{};
        owner.active = static_cast<oa_ref32>(item.owner_head.offset);

        struct ExpectedCalls : DrawCalls<ForwardListCall> {
            const vis::EffectOwner* expected{};
        };

        ExpectedCalls expected_calls{
            {forward_list_calls + item.first_call, item.call_count}, &owner
        };
        vis::EffectHooks hooks{};
        hooks.context = &expected_calls;
        hooks.prepare = [](void* p, vis::EffectOwner& list) {
            auto& state = *static_cast<ExpectedCalls*>(p);
            state.next(forward_list_calls_prepare);
            OA_CHECK(&list == state.expected);
        };
        vis::draw_los_culled_effects(owner, *game, {}, game->players[0], nullptr, nullptr, hooks);
        OA_CHECK(expected_calls.used == expected_calls.count);
    }
}

enum TintBuffer : int8_t { tint_picture };

struct TintCase {
    oa::test::Ref source{};
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    /// Index into tint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& tint_cases = reference_file.cases<TintCase, 2>("tint");
inline const auto& tint_changes = reference_file.changes<5>("tint");

enum TintColorBuffer : int8_t { tint_color_picture };

struct TintColorCase {
    oa::test::Ref source{};
    uint32_t color{};
    /// Index into tint_color_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& tint_color_cases = reference_file.cases<TintColorCase, 2>("tint_color");
inline const auto& tint_color_changes = reference_file.changes<6>("tint_color");

enum ShroudInitBuffer : int8_t {
    shroud_init_picture,
    shroud_init_match,
    shroud_init_info,
    shroud_init_manager,
    shroud_init_device,
    shroud_init_table
};

struct ShroudInitCase {
    oa::test::Ref source{};
    oa::test::Ref match_info{};
    uint32_t match_fog{};
    oa::test::Ref device_methods{};
    oa::test::Ref match_slot{};
    oa::test::Ref result{};
    /// Index into shroud_init_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shroud_init_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShroudInitCalled : uint8_t {
    shroud_init_calls_manager,
    shroud_init_calls_lock,
    shroud_init_calls_unlock,
    shroud_init_calls_query,
    shroud_init_calls_create
};

inline const auto& shroud_init_cases = reference_file.cases<ShroudInitCase, 1>("shroud_init");
inline const auto& shroud_init_changes = reference_file.changes<25>("shroud_init");
inline const auto& shroud_init_calls = reference_file.calls<ShroudInitCalled, 6, 6>("shroud_init");

enum ShroudBindBuffer : int8_t {
    shroud_bind_picture,
    shroud_bind_manager,
    shroud_bind_device,
    shroud_bind_table
};

struct ShroudBindCase {
    oa::test::Ref source{};
    uint32_t picture_texture{};
    oa::test::Ref device_methods{};
    /// Index into shroud_bind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShroudBindCalled : uint8_t {
    shroud_bind_calls_manager,
    shroud_bind_calls_lock,
    shroud_bind_calls_unlock,
    shroud_bind_calls_bind
};

inline const auto& shroud_bind_cases = reference_file.cases<ShroudBindCase, 1>("shroud_bind");
inline const auto& shroud_bind_calls = reference_file.calls<ShroudBindCalled, 2, 5>("shroud_bind");

enum ShroudDrawBuffer : int8_t {
    shroud_draw_picture,
    shroud_draw_manager,
    shroud_draw_device,
    shroud_draw_table
};

struct ShroudDrawCase {
    oa::test::Ref source{};
    oa::test::Ref device_methods{};
    /// Index into shroud_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShroudDrawCalled : uint8_t {
    shroud_draw_calls_manager,
    shroud_draw_calls_lock,
    shroud_draw_calls_unlock,
    shroud_draw_calls_query,
    shroud_draw_calls_texture
};

inline const auto& shroud_draw_cases = reference_file.cases<ShroudDrawCase, 1>("shroud_draw");
inline const auto& shroud_draw_calls = reference_file.calls<ShroudDrawCalled, 2, 6>("shroud_draw");

enum ShroudCellsBuffer : int8_t {
    shroud_cells_picture,
    shroud_cells_match,
    shroud_cells_words,
    shroud_cells_container,
    shroud_cells_rules,
    shroud_cells_manager,
    shroud_cells_device,
    shroud_cells_table
};

struct ShroudCellsCase {
    oa::test::Ref source{};
    uint32_t match_pitch{};
    uint32_t match_rows{};
    oa::test::Ref match_grid{};
    int32_t match_view_x{};
    int32_t match_view_y{};
    int32_t match_tiles_x{};
    int32_t match_tiles_y{};
    uint32_t match_picture{};
    uint32_t match_map_x{};
    uint32_t match_map_y{};
    oa::test::Ref container_data{};
    uint8_t rules_los_on{};
    oa::test::Ref device_methods{};
    oa::test::Ref match_slot{};
    oa::test::Ref settings_slot{};
    /// Index into shroud_cells_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShroudCellsCalled : uint8_t {
    shroud_cells_calls_manager,
    shroud_cells_calls_lock,
    shroud_cells_calls_unlock,
    shroud_cells_calls_primitive,
    shroud_cells_calls_draw
};

inline const auto& shroud_cells_cases = reference_file.cases<ShroudCellsCase, 1>("shroud_cells");
inline const auto& shroud_cells_calls =
    reference_file.calls<ShroudCellsCalled, 3, 8>("shroud_cells");

template <class Case, class Call>
void check_device_lock(const Dev& dev, const Case& item, const Call* calls) {
    int managers = 0, locks = 0, unlocks = 0;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const uint8_t kind = calls[item.first_call + i].called;
        if (kind == shroud_init_calls_manager)
            ++managers;
        if (kind == shroud_init_calls_lock)
            ++locks;
        if (kind == shroud_init_calls_unlock)
            ++unlocks;
    }
    OA_CHECK(dev.managers == managers && dev.locks == locks && dev.unlocks == unlocks);
}

enum ShroudWrapBuffer : int8_t {
    shroud_wrap_picture,
    shroud_wrap_match,
    shroud_wrap_words,
    shroud_wrap_container,
    shroud_wrap_rules,
    shroud_wrap_manager,
    shroud_wrap_device,
    shroud_wrap_table,
    shroud_wrap_coverage
};

struct ShroudWrapCase {
    oa::test::Ref source{};
    uint32_t match_pitch{};
    uint32_t match_rows{};
    oa::test::Ref match_grid{};
    int32_t match_view_x{};
    int32_t match_view_y{};
    int32_t match_tiles_x{};
    int32_t match_tiles_y{};
    uint32_t match_picture{};
    uint32_t match_map_x{};
    uint32_t match_map_y{};
    oa::test::Ref match_coverage{};
    oa::test::Ref container_data{};
    uint8_t rules_los_on{};
    oa::test::Ref device_methods{};
    oa::test::Ref match_slot{};
    oa::test::Ref settings_slot{};
    /// Index into shroud_wrap_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShroudWrapCalled : uint8_t {
    shroud_wrap_calls_manager,
    shroud_wrap_calls_lock,
    shroud_wrap_calls_unlock,
    shroud_wrap_calls_primitive,
    shroud_wrap_calls_draw
};

inline const auto& shroud_wrap_cases = reference_file.cases<ShroudWrapCase, 3>("shroud_wrap");
inline const auto& shroud_wrap_calls = reference_file.calls<ShroudWrapCalled, 2, 18>("shroud_wrap");

void check_recorded_shroud() {
    const vis::ShroudPicture empty{};
    for (const auto& item : tint_cases) {
        vis::ShroudPicture picture{};
        vis::set_shroud_tint(picture.shroud, item.red, item.green, item.blue);
        check_changed_record(empty, picture, item, tint_changes, tint_picture);
    }
    for (const auto& item : tint_color_cases) {
        vis::ShroudPicture picture{};
        vis::set_shroud_tint_packed(picture.shroud, item.color);
        check_changed_record(empty, picture, item, tint_color_changes, tint_color_picture);
    }
    auto game = match();
    for (const auto& item : shroud_init_cases) {
        game->players[0].player_info = 1;
        game->sides[0].fog_color = item.match_fog;
        Dev dev;
        const auto& query = shroud_init_calls[item.first_call + 2];
        const auto& create = shroud_init_calls[item.first_call + 3];
        dev.query_result = static_cast<int>(query.result.offset);
        vis::ShroudPicture picture{};
        auto& result = vis::prepare_shroud(picture, *game, dev.device());
        OA_CHECK(&result == &picture);
        check_changed_record(empty, picture, item, shroud_init_changes, shroud_init_picture);
        check_device_lock(dev, item, shroud_init_calls);
        OA_CHECK(dev.query_arg == query.arguments[1].offset && dev.creates == 1);
        OA_CHECK(dev.create_kind == create.arguments[1].offset);
        OA_CHECK(
            dev.create_w == create.arguments[2].offset && dev.create_h == create.arguments[3].offset
        );
        OA_CHECK(dev.create_extra == create.arguments[5].offset);
        OA_CHECK(picture.shroud.texture == create.result.offset);
    }
    for (const auto& item : shroud_bind_cases) {
        Dev dev;
        vis::ShroudPicture picture{};
        picture.shroud.texture = item.picture_texture;
        vis::bind_shroud_texture(picture, dev.device());
        check_device_lock(dev, item, shroud_bind_calls);
        const auto& call = shroud_bind_calls[item.first_call + 2];
        OA_CHECK(
            dev.bound == reinterpret_cast<unsigned char*>(&picture) +
                             static_cast<std::size_t>(call.arguments[1].offset)
        );
    }
    for (const auto& item : shroud_draw_cases) {
        Dev dev;
        const auto& query = shroud_draw_calls[item.first_call + 2];
        dev.query_result = static_cast<int>(query.result.offset);
        vis::ShroudPicture picture{};
        game->map_tiles_x = 8;
        game->map_tiles_y = 8;
        game->players[0].los_pitch = 4;
        uint16_t words[16]{};
        vis::draw_shroud(
            picture, *game, {}, game->players[0], words, nullptr, {}, dev.device(), dev.minimap()
        );
        OA_CHECK(dev.managers == 4 && dev.locks == 2 && dev.unlocks == 2);
        OA_CHECK(dev.manager_state == 0 && dev.textured_quads == 36);
        OA_CHECK(dev.query_arg == query.arguments[1].offset);
        OA_CHECK(dev.textures == 1 && dev.quads.empty());
    }
    for (const auto& item : texture_pass_cases) {
        Dev dev;
        dev.query_result = static_cast<int>(texture_pass_calls[item.first_call + 2].result.offset);
        vis::ShroudPicture picture{};
        picture.shroud.texture = item.picture_texture;
        vis::set_shroud_tint(
            picture.shroud, item.picture_red, item.picture_green, item.picture_blue
        );
        const auto before = picture;
        auto scene = match();
        scene->view_x = item.game_view_x;
        scene->view_y = item.game_view_y;
        scene->map_x = std::bit_cast<float>(item.game_map_x);
        scene->map_y = std::bit_cast<float>(item.game_map_y);
        scene->map_tiles_x = static_cast<int32_t>(item.game_tiles_x);
        scene->map_tiles_y = static_cast<int32_t>(item.game_tiles_y);
        scene->periodic_seat = item.game_seat;
        auto& seat = scene->players[item.game_seat];
        seat.los_pitch = item.game_pitch;
        KingdomsMatchSettings rules{};
        rules.los_on = item.settings_los_on;
        uint16_t words[512]{8, 8, 8, 8};
        uint8_t coverage[512]{0, 2, 2, 0};
        vis::draw_shroud(
            picture, *scene, rules, seat, words, coverage, {}, dev.device(), dev.minimap()
        );
        check_changed_record(before, picture, item, texture_pass_changes, texture_pass_picture);
        OA_CHECK(dev.events.size() == item.call_count && dev.manager_state == 0);
        for (uint32_t i = 0; i < item.call_count && i < dev.events.size(); ++i) {
            const auto& event = dev.events[i];
            const auto& expected = texture_pass_calls[item.first_call + i];
            OA_CHECK(event.call == expected.called);
            if (expected.argument_count >= 2)
                OA_CHECK(event.first == expected.arguments[1].offset);
            if (expected.argument_count >= 3)
                OA_CHECK(event.second == expected.arguments[expected.argument_count - 1].offset);
        }
    }
    for (const auto& item : shroud_wrap_cases) {
        Dev dev;
        auto& seat = game->players[0];
        seat.los_pitch = item.match_pitch;
        seat.los_rows = item.match_rows;
        game->map_tiles_x = item.match_tiles_x;
        game->map_tiles_y = item.match_tiles_y;
        game->view_x = item.match_view_x;
        game->view_y = item.match_view_y;
        game->map_x = std::bit_cast<float>(item.match_map_x);
        game->map_y = std::bit_cast<float>(item.match_map_y);
        uint16_t words[36]{};
        vis::draw_shroud_cells(
            *game, {}, seat, words, nullptr, {item.match_picture, 0, 0}, dev.device()
        );
        check_device_lock(dev, item, shroud_wrap_calls);
        const auto* calls = shroud_wrap_calls + item.first_call;
        OA_CHECK(dev.quads.empty() && dev.kinds.size() == 2);
        if (dev.kinds.size() == 2) {
            OA_CHECK(dev.kinds[0] == calls[2].arguments[1].offset);
            OA_CHECK(dev.kinds[1] == calls[3].arguments[1].offset);
        }
    }
    for (const auto& item : shroud_cells_cases) {
        Dev dev;
        auto& seat = game->players[0];
        seat.los_pitch = item.match_pitch;
        seat.los_rows = item.match_rows;
        game->map_tiles_x = item.match_tiles_x;
        game->map_tiles_y = item.match_tiles_y;
        game->view_x = item.match_view_x;
        game->view_y = item.match_view_y;
        std::memcpy(&game->map_x, &item.match_map_x, sizeof item.match_map_x);
        std::memcpy(&game->map_y, &item.match_map_y, sizeof item.match_map_y);
        KingdomsMatchSettings rules{};
        rules.los_on = item.rules_los_on;
        uint16_t words[16]{};
        vis::draw_shroud_cells(
            *game, rules, seat, words, nullptr, {item.match_picture, 0, 0}, dev.device()
        );
        check_device_lock(dev, item, shroud_cells_calls);
        const auto* calls = shroud_cells_calls + item.first_call;
        OA_CHECK(dev.kinds.size() == 3);
        if (dev.kinds.size() == 3) {
            OA_CHECK(dev.kinds[0] == calls[2].arguments[1].offset);
            OA_CHECK(dev.kinds[1] == calls[3].arguments[1].offset);
            OA_CHECK(dev.kinds[2] == calls[5].arguments[1].offset);
        }
        OA_CHECK(dev.quads.size() == 1);
        if (!dev.quads.empty()) {
            const auto& quad = dev.quads.front();
            OA_CHECK(quad.picture == calls[4].arguments[1].offset);
            OA_CHECK(quad.kind == calls[3].arguments[1].offset);
            check_window(quad.corners, 0.f, 0.f, 32.f, 32.f);
            for (const auto& corner : quad.corners)
                OA_CHECK(corner.color == 0xff000000u);
        }
    }
}

void check_recorded_visibility() {
    check_recorded_sight();
    check_recorded_draws();
    check_recorded_shroud();
}

// clang-format off
enum CornerSightBuffer : int8_t { corner_sight_game, corner_sight_unit, corner_sight_def, corner_sight_state, corner_sight_options, corner_sight_los, corner_sight_grid };

struct CornerSightCase {
    const char* name{};
    oa::test::Ref player{};
    oa::test::Ref subject{};
    uint8_t game_viewer{};
    oa::test::Ref game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    oa::test::Ref game_grid{};
    int32_t unit_pos[3]{};
    oa::test::Ref unit_kind{};
    oa::test::Ref unit_seat{};
    uint8_t unit_activity{};
    uint32_t unit_flags{};
    int32_t def_bounds[9]{};
    oa::test::Ref state_setting{};
    uint8_t options_fog{};
    uint8_t los_cells[16]{};
    uint16_t grid_words[16]{};
    oa::test::Ref match{};
    oa::test::Ref session{};
    uint32_t result{};
};

inline const auto& corner_sight_cases = reference_file.cases<CornerSightCase, 40>("corner_sight");

// clang-format on

// clang-format off
enum PlotSightBuffer : int8_t { plot_sight_game, plot_sight_state, plot_sight_options, plot_sight_los, plot_sight_grid };

struct PlotSightCase {
    oa::test::Ref player{};
    int32_t x{};
    int32_t z{};
    int32_t width{};
    int32_t depth{};
    int32_t height{};
    uint8_t game_viewer{};
    oa::test::Ref game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    oa::test::Ref game_grid{};
    oa::test::Ref state_setting{};
    uint8_t options_fog{};
    uint8_t los_cells[16]{};
    uint16_t grid_words[16]{};
    oa::test::Ref match{};
    oa::test::Ref session{};
    uint32_t result{};
};

inline const auto& plot_sight_cases = reference_file.cases<PlotSightCase, 40>("plot_sight");

// clang-format on

void check_feature_corners() {
    for (const auto& c : plot_sight_cases) {
        KingdomsPlayer viewer{};
        viewer.los_pitch = c.game_pitch;
        viewer.los_rows = c.game_rows;
        KingdomsMatchSettings settings{};
        settings.los_on = c.options_fog;
        const bool seen = vis::feature_in_sight(
            viewer,
            static_cast<int16_t>(c.x),
            static_cast<int16_t>(c.z),
            static_cast<int16_t>(c.width),
            static_cast<int16_t>(c.depth),
            static_cast<int16_t>(c.height),
            settings,
            c.grid_words,
            c.los_cells,
            c.game_viewer
        );
        OA_CHECK(static_cast<uint32_t>(seen) == c.result);
    }
}

void check_unit_corners() {
    for (const auto& c : corner_sight_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->periodic_seat = c.game_viewer;
        const auto seat = static_cast<uint8_t>((c.player.offset - 0x2404) / 0x110);
        auto& viewer = game->players[seat];
        viewer.los_pitch = c.game_pitch;
        viewer.los_rows = c.game_rows;
        KingdomsMatchSettings settings{};
        settings.los_on = c.options_fog;
        KingdomsUnitDef def{};
        def.extent_min_x = c.def_bounds[0];
        def.extent_min_y = c.def_bounds[1];
        def.extent_min_z = c.def_bounds[2];
        def.extent_max_x = c.def_bounds[3];
        def.extent_or_model = c.def_bounds[4];
        def.extent_max_z = c.def_bounds[5];
        def.extent_width_x = c.def_bounds[6];
        def.extent_width_y = c.def_bounds[7];
        def.extent_width_z = c.def_bounds[8];
        auto los = std::to_array(c.los_cells);
        auto grid = std::to_array(c.grid_words);
        vis::SightBuffers buffers{};
        buffers.grid = grid.data();
        buffers.los[seat] = los.data();
        KingdomsUnit unit{};
        unit.seat = static_cast<uint32_t>((c.unit_seat.offset - 0x2404) / 0x110 + 1);
        unit.activity = c.unit_activity;
        unit.flags = c.unit_flags;
        unit.pos_x = c.unit_pos[0];
        unit.pos_y = c.unit_pos[1];
        unit.pos_z = c.unit_pos[2];
        const bool seen = vis::ui_hud_format_unit_number(*game, seat, unit, def, settings, buffers);
        OA_CHECK(static_cast<uint32_t>(seen) == c.result);
    }
}

/// air.off-map-targets: an aircraft within the margin is seen as the nearest map point is.
void check_aircraft_past_the_edge() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = game->map_tiles_y = 8;
    auto& viewer = game->players[0];
    viewer.los_pitch = viewer.los_rows = 4;
    KingdomsMatchSettings settings{};
    settings.los_on = 1;
    std::array<uint8_t, 16> los{};
    los[4] = 1;
    vis::SightBuffers buffers{};
    buffers.los[0] = los.data();
    const KingdomsUnitDef def{};
    KingdomsUnit unit{};
    unit.seat = 2;
    unit.flags = OA_KINGDOMS_UNIT_ALIVE | 2u;
    unit.pos_x = -3 * (1 << 20);
    unit.pos_y = 100 << 16;
    unit.pos_z = 2 << 20;
    const auto seen = [&](int32_t margin) {
        return vis::ui_hud_format_unit_number(*game, 0, unit, def, settings, buffers, margin);
    };
    OA_CHECK(!seen(0));
    OA_CHECK(!seen(2));
    OA_CHECK(seen(3));
    los[4] = 0;
    OA_CHECK(!seen(3));
    los[4] = 1;
    unit.flags = OA_KINGDOMS_UNIT_ALIVE | 1u;
    OA_CHECK(!seen(3));
}

} // namespace

int main() {
    check_default_hooks();
    oa::test::expect_abort_with("not implemented: visibility", abort_named);
    oa::test::expect_abort_with("not implemented: refill_sight", abort_unset_hook);
    oa::test::expect_abort_with("effect frame table", abort_frame_table);
    oa::test::expect_abort_with("plot", abort_missing_plot);
    oa::test::expect_abort_with("selected sight player", abort_invalid_player);
    check_cells();
    check_feature_corners();
    check_unit_corners();
    check_aircraft_past_the_edge();
    check_fill_and_queue();
    check_recorded_lapse();
    check_recorded_refill();
    check_expiry();
    check_refill_and_command();
    check_command();
    check_recorded_visibility();
    check_shroud();
    check_shroud_windows();
    check_frames();
    check_markers_and_effects();
    return oa::test::check_exit_status();
}
