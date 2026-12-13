// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight cells, the pending sight queue, shroud quads, and the markers drawn
// where the periodic seat can see.

#include "oa/kingdoms/sim/visibility.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <type_traits>

namespace oa::kingdoms::sim::visibility {
namespace {

constexpr int32_t command_toggle = 1;
constexpr int32_t command_word_index = 1;
constexpr const char* command_off = "Off";
constexpr const char* command_on = "On";
constexpr const char* command_fallback = "";
constexpr int32_t shroud_window_inset = 2;
constexpr int sight_seat_count = 10;
constexpr uint8_t sight_absent_index = 10;

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        not_implemented(name);
    return fn;
}

struct Cell {
    uint32_t column = 0;
    uint32_t row = 0;
    bool inside = false;
};

Cell cell_at(const KingdomsPlayer& seat, int16_t x, int16_t height, int16_t z) noexcept {
    const int32_t column = static_cast<int32_t>(x) >> sight_cell_shift;
    const int32_t row =
        (static_cast<int32_t>(z) - (static_cast<int32_t>(height) >> 1)) >> sight_cell_shift;
    Cell cell;
    cell.column = static_cast<uint32_t>(column);
    cell.row = static_cast<uint32_t>(row);
    cell.inside = cell.column < seat.los_pitch && cell.row < seat.los_rows;
    return cell;
}

int bit_visible(
    const KingdomsPlayer& seat,
    int16_t x,
    int16_t height,
    int16_t z,
    const uint16_t* grid,
    uint8_t periodic_seat
) noexcept {
    const Cell cell = cell_at(seat, x, height, z);
    if (!cell.inside)
        return 0;
    const uint32_t bit = 1u << (periodic_seat & 31u);
    const uint16_t word = grid[static_cast<std::size_t>(cell.row) * seat.los_pitch + cell.column];
    const uint32_t masked = static_cast<uint32_t>(word) & bit;
    return masked == 0 ? 0 : 1;
}

bool byte_visible(
    const KingdomsPlayer& seat, int16_t x, int16_t height, int16_t z, const uint8_t* los
) noexcept {
    const Cell cell = cell_at(seat, x, height, z);
    if (!cell.inside)
        return false;
    return los[static_cast<std::size_t>(cell.row) * seat.los_pitch + cell.column] != 0;
}

bool seat_visible(
    const KingdomsPlayer& seat,
    int16_t x,
    int16_t height,
    int16_t z,
    const KingdomsMatchSettings& settings,
    const uint16_t* grid,
    const uint8_t* los,
    uint8_t periodic_seat
) noexcept {
    if (settings.los_on == 0)
        return bit_visible(seat, x, height, z, grid, periodic_seat) != 0;
    return byte_visible(seat, x, height, z, los);
}

void paint(uint8_t* dest, uint32_t count, uint8_t byte) noexcept {
    if (count == 0)
        return;
    const uint32_t dwords = count >> 2;
    const uint32_t tail = count & 3u;
    const uint32_t pattern = static_cast<uint32_t>(byte) * 0x01010101u;
    for (uint32_t i = 0; i < dwords; ++i)
        std::memcpy(dest + static_cast<std::size_t>(i) * 4u, &pattern, 4);
    std::memset(dest + static_cast<std::size_t>(dwords) * 4u, byte, tail);
}

uint8_t grid_fill_byte(uint8_t mapping_on) noexcept {
    uint32_t value = mapping_on == 0 ? 0u : 0xffffffffu;
    value &= sight_grid_fill_mask;
    value += sight_grid_fill_add;
    return static_cast<uint8_t>(value);
}

// SightStamp and the unit's sight record are the same 32 bytes.
void copy_sight_record(void* dest, const void* src) noexcept {
    std::memcpy(dest, src, sizeof(SightStamp));
}

void write_stamp(KingdomsUnit& unit, const SightStamp& stamp) noexcept {
    static_assert(sizeof(SightStamp) == sizeof(unit.sight));
    static_assert(std::is_trivially_copyable_v<SightStamp>);
    static_assert(std::is_trivially_copyable_v<KingdomsSight>);
    copy_sight_record(&unit.sight, &stamp);
}

void read_stamp(const KingdomsUnit& unit, SightStamp& stamp) noexcept {
    copy_sight_record(&stamp, &unit.sight);
}

uint8_t team_byte_at(const KingdomsPlayer& local, uint8_t seat_byte, const SightHooks& hooks) {
    if (seat_byte < OA_KINGDOMS_PLAYER_COUNT)
        return local.team_seat[seat_byte];
    return need(hooks.team_byte, "team byte")(hooks.context, local, seat_byte);
}

uint32_t shown_seat(const KingdomsGame& game, const KingdomsUnit& unit, const SightHooks& hooks) {
    const KingdomsPlayer& local = game.players[game.local_seat];
    if (team_byte_at(local, unit.seat_byte, hooks) == 0)
        return unit.seat;
    return local_player_ref_bit | static_cast<uint32_t>(game.local_seat);
}

bool seat_kept(const KingdomsPlayer& player) noexcept {
    if (player.occupied == 0)
        return false;
    const uint8_t status = player.status;
    if (status != sight_seat_status_first && status != sight_seat_status_second &&
        status != sight_seat_status_third)
        return false;
    return player.index != sight_absent_index;
}

void stamp_sight(SightStamp& sight, const SightHooks& hooks) {
    need(hooks.stamp, "sight stamp")(hooks.context, sight, 0, 0);
}

int32_t trunc_i32(double value) noexcept {
    if (value >= static_cast<double>(std::numeric_limits<int32_t>::max()))
        return std::numeric_limits<int32_t>::max();
    if (value <= static_cast<double>(std::numeric_limits<int32_t>::min()))
        return std::numeric_limits<int32_t>::min();
    return static_cast<int32_t>(value);
}

int32_t screen_short(int32_t value) noexcept {
    return static_cast<int16_t>(value);
}

int32_t marker_screen_x(int16_t x, int16_t origin) noexcept {
    return screen_short(static_cast<int32_t>(x) - static_cast<int32_t>(origin));
}

int32_t marker_screen_y(int16_t z, int16_t height, int16_t origin) noexcept {
    const int32_t y = (static_cast<int32_t>(z) - (static_cast<int32_t>(height) >> 1)) -
                      static_cast<int32_t>(origin);
    return screen_short(y);
}

int32_t span_screen_y(int16_t z, int16_t height, int16_t origin) noexcept {
    const int32_t truncated = screen_short(static_cast<int32_t>(z) - static_cast<int32_t>(origin));
    return truncated - (static_cast<int32_t>(height) >> 1);
}

void draw_marker_key(
    const SeenMarker& marker,
    uint32_t second,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
) {
    if (!seat_visible(
            seat, marker.x, marker.height, marker.z, settings, grid, los, game.periodic_seat
        ))
        return;
    const uint32_t found = need(hooks.lookup, "marker lookup")(hooks.context, marker.key, second);
    const int32_t x = marker_screen_x(marker.x, origin_x);
    const int32_t y = marker_screen_y(marker.z, marker.height, origin_y);
    need(hooks.draw_marker, "marker draw")(hooks.context, draw_context, found, x, y);
}

void* enter_device(const ShroudDevice& device) {
    return need(device.enter, "shroud lock")(device.context);
}

void* open_device(const ShroudDevice& device, void* token) {
    return need(device.open, "shroud device")(device.context, token);
}

void leave_device(const ShroudDevice& device, void* token) {
    need(device.leave, "shroud unlock")(device.context, token);
}

void store_bits(float& slot, uint32_t bits) noexcept {
    std::memcpy(&slot, &bits, sizeof bits);
}

enum class CornerKind { unseen, explored, visible };

CornerKind corner_kind(
    uint16_t word, uint32_t bit, bool los_on, const uint8_t* los, std::size_t index
) noexcept {
    if ((static_cast<uint32_t>(word) & bit) == 0)
        return CornerKind::unseen;
    if (!los_on || los[index] != 0)
        return CornerKind::visible;
    return CornerKind::explored;
}

uint32_t corner_color(CornerKind kind) noexcept {
    if (kind == CornerKind::unseen)
        return shroud_unseen;
    if (kind == CornerKind::explored)
        return shroud_explored;
    return shroud_visible;
}

void place_corner(ShroudCorner& corner, float x, float y, float s, float t) noexcept {
    corner.x = x;
    corner.y = y;
    corner.z = 0.f;
    corner.w = 1.f;
    corner.color = 0xffffffffu;
    corner.gap = 0;
    corner.s = s;
    corner.t = t;
}

int32_t frame_value(int32_t elapsed, const int32_t* triple) noexcept {
    double value = static_cast<double>(elapsed);
    value = value / static_cast<double>(triple[0]);
    value = value * static_cast<double>(triple[2] - triple[1]);
    value = value + static_cast<double>(triple[1]);
    return trunc_i32(value);
}

int32_t effect_screen_x(const MapPoint& point, int32_t view_x) noexcept {
    return static_cast<int32_t>(world_short(point.x)) - view_x;
}

int32_t effect_screen_y(const MapPoint& point, int32_t view_y) noexcept {
    return static_cast<int32_t>(world_short(point.z)) -
           (static_cast<int32_t>(world_short(point.y)) >> 1) - view_y;
}

bool point_visible(
    const MapPoint& point,
    const KingdomsPlayer& seat,
    const KingdomsMatchSettings& settings,
    const uint16_t* grid,
    const uint8_t* los,
    uint8_t periodic_seat
) noexcept {
    return seat_visible(
        seat,
        world_short(point.x),
        world_short(point.y),
        world_short(point.z),
        settings,
        grid,
        los,
        periodic_seat
    );
}

void draw_effects(
    EffectNode* head,
    const EffectFrames& frames,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
) {
    need(hooks.prepare, "prepare effects")(hooks.context);
    for (EffectNode* node = head; node != nullptr; node = node->next) {
        if (need(hooks.on_screen, "effect on screen")(hooks.context, node->point) == 0)
            continue;
        if (!point_visible(node->point, seat, settings, grid, los, game.periodic_seat))
            continue;
        if (node->animated == 0)
            continue;
        const uint32_t elapsed_bits = game.sim_tick - node->started;
        const int32_t elapsed = static_cast<int32_t>(elapsed_bits);
        const int32_t* triple = frames.triples + static_cast<std::size_t>(node->frame_index) * 3u;
        const int32_t value = frame_value(elapsed, triple);
        const int32_t scaled = trunc_i32(static_cast<double>(value) * sprite_frame_scale);
        const int32_t x = effect_screen_x(node->point, game.view_x);
        const int32_t y = effect_screen_y(node->point, game.view_y);
        need(hooks.draw_frame, "effect frame")(
            hooks.context, x, y, value / 2, scaled / 2, sprite_frame_kind
        );
    }
    for (EffectNode* node = head; node != nullptr; node = node->next) {
        if (need(hooks.on_screen, "effect on screen")(hooks.context, node->point) == 0)
            continue;
        if (!point_visible(node->point, seat, settings, grid, los, game.periodic_seat))
            continue;
        if (node->sprite_ready == 0)
            continue;
        const int sprite = need(hooks.sprite, "effect sprite")(hooks.context, *node);
        const int32_t x = effect_screen_x(node->point, game.view_x);
        const int32_t y = effect_screen_y(node->point, game.view_y);
        need(hooks.draw_sprite, "effect sprite draw")(hooks.context, sprite, x, y, 0, 0, 0);
    }
}

void draw_ground(
    const TimedEffect& effect,
    const MapPoint& point,
    const KingdomsGame& game,
    const EffectHooks& hooks
) {
    const int sprite = need(hooks.sprite_key, "effect sprite")(hooks.context, effect.ground_sprite);
    const int32_t x = effect_screen_x(point, game.view_x);
    const int32_t y = effect_screen_y(point, game.view_y);
    need(hooks.draw_sprite, "effect sprite draw")(hooks.context, sprite, x, y, 0, 0, 0);
}

void draw_raised_at(
    const TimedEffect& effect,
    const MapPoint& point,
    int height,
    const KingdomsGame& game,
    const EffectHooks& hooks
) {
    const int sprite = need(hooks.sprite_key, "effect sprite")(hooks.context, effect.raised_sprite);
    const int32_t x = effect_screen_x(point, game.view_x);
    const int32_t y = static_cast<int32_t>(world_short(point.z)) - game.view_y - (height >> 1);
    need(hooks.draw_sprite, "effect sprite draw")(hooks.context, sprite, x, y, 1, 0, 0);
}

} // namespace

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

std::span<const std::string_view> not_implemented() noexcept {
    return {};
}

int seat_sees_point(
    const KingdomsPlayer& seat, const MapPoint& point, const uint16_t* grid, uint8_t periodic_seat
) noexcept {
    return bit_visible(
        seat, world_short(point.x), world_short(point.y), world_short(point.z), grid, periodic_seat
    );
}

bool local_seat_sees_point(
    const KingdomsPlayer& seat,
    const MapPoint& point,
    const KingdomsMatchSettings& settings,
    const uint16_t* grid,
    const uint8_t* los,
    uint8_t periodic_seat
) noexcept {
    return seat_visible(
        seat,
        world_short(point.x),
        world_short(point.y),
        world_short(point.z),
        settings,
        grid,
        los,
        periodic_seat
    );
}

void clear_pending_sights(SightQueue& queue) noexcept {
    queue.count = 0;
}

void fill_sight_record(
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const KingdomsGame& game,
    const SightHooks& hooks
) {
    SightStamp stamp;
    stamp.pos_x = unit.pos_x;
    stamp.pos_y = unit.pos_y;
    stamp.pos_z = unit.pos_z;
    stamp.deadline = 0;
    stamp.mark_a = sight_mark;
    stamp.mark_b = sight_mark;
    stamp.mark_tail = 0;
    stamp.sight_distance = def.sight_distance;
    stamp.extent = static_cast<uint8_t>((static_cast<uint32_t>(def.extent_or_model) >> 16) & 0xffu);
    stamp.live = 0;
    stamp.selected_seat = shown_seat(game, unit, hooks);
    write_stamp(unit, stamp);
}

void refill_sight(
    KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    KingdomsUnit* units_begin,
    KingdomsUnit* units_end,
    const SightBuffers& buffers,
    SightQueue& queue,
    const SightHooks& hooks
) {
    const uint32_t product =
        static_cast<uint32_t>(game.map_tiles_y) * static_cast<uint32_t>(game.map_tiles_x);
    const uint32_t dword_count = (product << 1) >> 2;
    paint(
        reinterpret_cast<uint8_t*>(buffers.grid), dword_count, grid_fill_byte(settings.mapping_on)
    );

    const uint8_t seat_byte = settings.los_on == 0 ? sight_byte_open : sight_byte_shut;
    for (int seat = 0; seat < sight_seat_count; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        if (!seat_kept(player))
            continue;
        paint(buffers.los[seat], player.los_size, seat_byte);
    }

    if (units_begin != nullptr && units_end != nullptr &&
        reinterpret_cast<uintptr_t>(units_begin + 1) <= reinterpret_cast<uintptr_t>(units_end)) {
        for (KingdomsUnit* unit = units_begin + 1;
             reinterpret_cast<uintptr_t>(unit) <= reinterpret_cast<uintptr_t>(units_end);
             ++unit) {
            if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
                continue;
            const KingdomsUnitDef* def =
                need(hooks.definition, "unit definition")(hooks.context, unit->def);
            if (def == nullptr)
                not_implemented("unit definition");
            fill_sight_record(*unit, *def, game, hooks);
        }
    }

    queue.count = 0;
    SightRefreshObject* first = need(hooks.make_object, "sight object")(hooks.context);
    first->mark = sight_refresh_mark;
    SightRefreshObject* second = hooks.make_object(hooks.context);
    need(hooks.arm_object, "arm sight object")(hooks.context, *second);
    SightRefreshObject* third = hooks.make_object(hooks.context);
    need(hooks.finish_object, "finish sight object")(hooks.context, *third);
}

void queue_sight_stamp(
    KingdomsUnit& unit,
    int32_t delay,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    SightQueue& queue,
    const SightHooks& hooks
) {
    if (settings.los_on == 0)
        return;
    if (queue.count < pending_sight_limit) {
        const int32_t index = queue.count;
        queue.count = queue.count + 1;
        read_stamp(unit, queue.entries[index]);
        queue.entries[index].deadline =
            static_cast<uint32_t>(game.sim_tick) + static_cast<uint32_t>(delay);
        SightStamp cleared;
        read_stamp(unit, cleared);
        cleared.live = 0;
        write_stamp(unit, cleared);
        return;
    }
    SightStamp sight;
    read_stamp(unit, sight);
    stamp_sight(sight, hooks);
    write_stamp(unit, sight);
}

void retarget_sight(SightStamp& sight, uint32_t selected_seat, const SightHooks& hooks) {
    if (sight.live == 0) {
        sight.selected_seat = selected_seat;
        return;
    }
    stamp_sight(sight, hooks);
    sight.selected_seat = selected_seat;
}

void expire_sight_queue(SightQueue& queue, const KingdomsGame& game, const SightHooks& hooks) {
    int32_t kept = queue.count;
    int32_t seen = queue.count;
    if (queue.count > 0) {
        for (int32_t index = 0; index < seen; ++index) {
            if (queue.entries[index].deadline < game.sim_tick) {
                stamp_sight(queue.entries[index], hooks);
                kept -= 1;
                seen = queue.count;
            }
        }
        if (kept != seen) {
            const int32_t end = seen;
            int32_t first = 0;
            while (first < end && !(queue.entries[first].deadline < game.sim_tick))
                first += 1;
            if (first == end) {
                queue.count = kept;
                return;
            }
            int32_t dest = first;
            for (int32_t src = first + 1; src < end; ++src) {
                if (!(queue.entries[src].deadline < game.sim_tick)) {
                    queue.entries[dest] = queue.entries[src];
                    dest += 1;
                }
            }
            queue.count = kept;
        }
    }
}

void apply_los_setting(
    int32_t selector,
    KingdomsGame& game,
    KingdomsMatchSettings& settings,
    KingdomsUnit* units_begin,
    KingdomsUnit* units_end,
    const SightBuffers& buffers,
    SightQueue& queue,
    const SightHooks& hooks
) {
    if (selector == command_toggle) {
        settings.los_on = settings.los_on == 0 ? static_cast<uint8_t>(1) : static_cast<uint8_t>(0);
    } else {
        const char* word = need(hooks.command_word, "command word")(
            hooks.context, command_word_index, command_fallback
        );
        const int off = need(hooks.compare_text, "compare text")(hooks.context, word, command_off);
        if (off == 0) {
            settings.los_on = 0;
        } else {
            word = hooks.command_word(hooks.context, command_word_index, command_fallback);
            const int on = hooks.compare_text(hooks.context, word, command_on);
            if (on == 0)
                settings.los_on = 1;
        }
    }
    refill_sight(game, settings, units_begin, units_end, buffers, queue, hooks);
    need(hooks.refresh_settings, "refresh settings")(hooks.context, 0, 0);
}

Shroud& prepare_shroud(Shroud& shroud, const KingdomsGame& game, const ShroudDevice& device) {
    shroud.flag_first = shroud_flag_first;
    shroud.flag_second = shroud_flag_second;
    shroud.flag_third = shroud_flag_third;
    store_bits(shroud.spread, shroud_spread_bits);
    store_bits(shroud.half, shroud_half_bits);
    store_bits(shroud.lift, shroud_lift_bits);
    store_bits(shroud.across, shroud_across_bits);
    store_bits(shroud.down, shroud_down_bits);
    store_bits(shroud.rise, shroud_rise_bits);
    const KingdomsPlayer& player = game.players[game.periodic_seat];
    const uint8_t side = need(device.side_index, "side index")(device.context, player.player_info);
    set_shroud_tint_packed(shroud, game.sides[side].fog_color);

    void* token = enter_device(device);
    void* hardware = open_device(device, token);
    const int query =
        need(device.query, "shroud query")(device.context, hardware, shroud_query_arg);
    if (query == 0) {
        shroud.texture = 0;
    } else {
        shroud.texture = need(device.create_texture, "shroud texture create")(
            device.context,
            hardware,
            shroud_texture_kind,
            shroud_texture_edge,
            shroud_texture_edge,
            shroud,
            0
        );
    }
    void* closing = enter_device(device);
    leave_device(device, closing);
    return shroud;
}

void bind_shroud_texture(Shroud& shroud, const ShroudDevice& device) {
    if (shroud.texture == 0)
        return;
    void* token = enter_device(device);
    void* hardware = open_device(device, token);
    need(device.bind, "shroud bind")(device.context, hardware, &shroud.texture);
    void* closing = enter_device(device);
    leave_device(device, closing);
}

void set_shroud_tint(Shroud& shroud, uint8_t red, uint8_t green, uint8_t blue) noexcept {
    shroud.red = red;
    shroud.green = green;
    shroud.blue = blue;
}

void set_shroud_tint_packed(Shroud& shroud, uint32_t color) noexcept {
    set_shroud_tint(
        shroud,
        static_cast<uint8_t>(color >> 16),
        static_cast<uint8_t>(color >> 8),
        static_cast<uint8_t>(color)
    );
}

void draw_shroud_cells(
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const ShroudFrame& frame,
    const ShroudDevice& device
) {
    const int32_t view_x = game.view_x;
    const int32_t biased_y = game.view_y + shroud_view_bias;
    int32_t column = view_x / shroud_cell_pixels;
    int32_t row = biased_y / shroud_cell_pixels;
    const int32_t rem_x = view_x % shroud_cell_pixels;
    const int32_t rem_y = biased_y % shroud_cell_pixels;
    int32_t map_x_bits = 0;
    int32_t map_y_bits = 0;
    std::memcpy(&map_x_bits, &game.map_x, sizeof map_x_bits);
    std::memcpy(&map_y_bits, &game.map_y, sizeof map_y_bits);
    const int32_t right_sum = map_x_bits + view_x;
    const int32_t bottom_sum = map_y_bits + biased_y;
    int32_t column_end = right_sum / shroud_cell_pixels;
    int32_t row_end = bottom_sum / shroud_cell_pixels;
    int32_t pixel_x = 0;
    int32_t pixel_y = 0;
    if (rem_x < shroud_half_cell) {
        pixel_x = rem_x + shroud_half_cell;
        column -= 1;
    } else {
        pixel_x = rem_x - shroud_half_cell;
    }
    if (rem_y < shroud_half_cell) {
        pixel_y = rem_y + shroud_half_cell;
        row -= 1;
    } else {
        pixel_y = rem_y - shroud_half_cell;
    }
    if ((right_sum % shroud_cell_pixels) >= shroud_half_cell)
        column_end += 1;
    if ((bottom_sum % shroud_cell_pixels) >= shroud_half_cell)
        row_end += 1;

    int clamped_x = 0;
    int clamped_y = 0;
    if (column < 0) {
        pixel_x -= shroud_cell_pixels;
        column = 0;
        clamped_x = 1;
    }
    if (row < 0) {
        pixel_y -= shroud_cell_pixels;
        row = 0;
        clamped_y = 1;
    }
    const int32_t limit_x = game.map_tiles_x / 2 - shroud_window_inset;
    if (column_end <= limit_x)
        column_end -= 1;
    else
        column_end = limit_x;
    const int32_t limit_y = game.map_tiles_y / 2 - shroud_window_inset;
    if (row_end <= limit_y)
        row_end -= 1;
    else
        row_end = limit_y;

    void* token = enter_device(device);
    void* hardware = open_device(device, token);
    auto* set_primitive = need(device.set_primitive, "shroud primitive");
    set_primitive(device.context, hardware, shroud_primitive_begin);

    const bool los_on = settings.los_on != 0;
    const uint32_t bit = 1u << (game.periodic_seat & 31u);
    const int32_t half_width = game.map_tiles_x / 2;
    const uint32_t byte_pitch = seat.los_pitch;

    if (row <= row_end) {
        for (int32_t r = row; r <= row_end; ++r) {
            const int32_t x_int = frame.origin_x - pixel_x;
            const int32_t y_int = (r - row) * shroud_cell_pixels + frame.origin_y - pixel_y;
            const float x0 = static_cast<float>(x_int);
            const float y0 = static_cast<float>(y_int);
            const float x1 = static_cast<float>(x_int + shroud_cell_pixels);
            const float y1 = static_cast<float>(y_int + shroud_cell_pixels);
            ShroudCorner corners[4]{};
            place_corner(corners[0], x0, y0, 0.f, 0.f);
            place_corner(corners[1], x1, y0, 1.f, 0.f);
            place_corner(corners[2], x1, y1, 1.f, 1.f);
            place_corner(corners[3], x0, y1, 0.f, 1.f);
            if (clamped_y != 0 && r == 0) {
                corners[0].y -= shroud_cell_step;
                corners[1].y -= shroud_cell_step;
            }
            const uint16_t* word =
                grid + (static_cast<std::size_t>(r) * static_cast<std::size_t>(half_width) +
                        static_cast<std::size_t>(column));
            for (int32_t c = column; c <= column_end; ++c) {
                const std::size_t here =
                    static_cast<std::size_t>(r) * byte_pitch + static_cast<std::size_t>(c);
                const std::size_t below =
                    static_cast<std::size_t>(r + 1) * byte_pitch + static_cast<std::size_t>(c);
                const CornerKind kinds[4] = {
                    corner_kind(word[0], bit, los_on, los, here),
                    corner_kind(word[1], bit, los_on, los, here + 1),
                    corner_kind(
                        word[static_cast<std::size_t>(half_width) + 1], bit, los_on, los, below + 1
                    ),
                    corner_kind(
                        word[static_cast<std::size_t>(half_width)], bit, los_on, los, below
                    ),
                };
                int unseen = 0;
                int explored = 0;
                int visible = 0;
                for (int corner = 0; corner < 4; ++corner) {
                    corners[corner].color = corner_color(kinds[corner]);
                    if (kinds[corner] == CornerKind::unseen)
                        unseen += 1;
                    else if (kinds[corner] == CornerKind::explored)
                        explored += 1;
                    else
                        visible += 1;
                }
                if (visible != 4) {
                    bool nudged = false;
                    if (clamped_x != 0 && c == 0) {
                        corners[0].x -= shroud_cell_step;
                        corners[3].x -= shroud_cell_step;
                        nudged = true;
                    }
                    int extra = 0;
                    if (unseen == 4) {
                        set_primitive(device.context, hardware, shroud_primitive_unseen);
                        int run = 1;
                        if (c + 1 <= column_end) {
                            const uint16_t* top = word + 2;
                            const uint16_t* bottom =
                                word + static_cast<std::size_t>(half_width) + 2;
                            int32_t step = 1;
                            while (c + step <= column_end) {
                                if (((static_cast<uint32_t>(*top) & bit) != 0) ||
                                    ((static_cast<uint32_t>(*bottom) & bit) != 0))
                                    break;
                                run += 1;
                                top += 1;
                                bottom += 1;
                                step += 1;
                            }
                        }
                        extra = run - 1;
                    } else if (explored == 4) {
                        set_primitive(device.context, hardware, shroud_primitive_explored);
                        int run = 1;
                        if (c + 1 <= column_end) {
                            const uint16_t* top = word + 2;
                            const uint16_t* bottom =
                                word + static_cast<std::size_t>(half_width) + 2;
                            int32_t step = 1;
                            while (c + step <= column_end) {
                                if ((static_cast<uint32_t>(*top) & bit) == 0 || !los_on)
                                    break;
                                const std::size_t top_byte =
                                    static_cast<std::size_t>(r) * byte_pitch +
                                    static_cast<std::size_t>(c + step + 1);
                                if (los[top_byte] != 0)
                                    break;
                                if ((static_cast<uint32_t>(*bottom) & bit) == 0)
                                    break;
                                const std::size_t bottom_byte =
                                    static_cast<std::size_t>(r + 1) * byte_pitch +
                                    static_cast<std::size_t>(c + step + 1);
                                if (los[bottom_byte] != 0)
                                    break;
                                run += 1;
                                top += 1;
                                bottom += 1;
                                step += 1;
                            }
                        }
                        extra = run - 1;
                    } else {
                        set_primitive(device.context, hardware, shroud_primitive_mixed);
                    }
                    const float widen = static_cast<float>(extra * shroud_cell_pixels);
                    corners[1].x += widen;
                    corners[2].x += widen;
                    need(device.draw, "shroud quad")(
                        device.context, hardware, frame.picture, corners
                    );
                    c += extra;
                    word += extra;
                    corners[0].x += widen;
                    corners[3].x += widen;
                    if (nudged) {
                        corners[0].x += shroud_cell_step;
                        corners[3].x += shroud_cell_step;
                    }
                }
                for (ShroudCorner& corner : corners)
                    corner.x += shroud_cell_step;
                word += 1;
            }
        }
    }
    set_primitive(device.context, hardware, shroud_primitive_unseen);
    void* closing = enter_device(device);
    leave_device(device, closing);
}

void draw_shroud(
    Shroud& shroud,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const ShroudFrame& frame,
    const ShroudDevice& device
) {
    void* token = enter_device(device);
    void* hardware = open_device(device, token);
    const int query =
        need(device.query, "shroud query")(device.context, hardware, shroud_query_arg);
    if (query == 0)
        draw_shroud_cells(game, settings, seat, grid, los, frame, device);
    else
        need(device.draw_texture, "shroud texture")(device.context, shroud);
    (void)token;
    (void)hardware;
    void* closing = enter_device(device);
    leave_device(device, closing);
}

void draw_seen_marker(
    const SeenMarker& marker,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
) {
    draw_marker_key(
        marker,
        marker.wide_key,
        draw_context,
        origin_x,
        origin_y,
        game,
        settings,
        seat,
        grid,
        los,
        hooks
    );
}

void draw_seen_marker_wide(
    const SeenMarker& marker,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
) {
    draw_marker_key(
        marker,
        marker.wide_key,
        draw_context,
        origin_x,
        origin_y,
        game,
        settings,
        seat,
        grid,
        los,
        hooks
    );
}

void draw_seen_marker_near(
    const SeenMarker& marker,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
) {
    draw_marker_key(
        marker,
        marker.near_key,
        draw_context,
        origin_x,
        origin_y,
        game,
        settings,
        seat,
        grid,
        los,
        hooks
    );
}

void draw_seen_span(
    const SeenSpan& span,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
) {
    if (!seat_visible(seat, span.x, span.height, span.z, settings, grid, los, game.periodic_seat))
        return;
    const int32_t x = marker_screen_x(span.x, origin_x);
    const int32_t y = span_screen_y(span.z, span.height, origin_y);
    need(hooks.draw_span, "span draw")(
        hooks.context, &span, draw_context, x, y, x + 1, y + 1, span.extra, true
    );
}

void draw_seen_span_wide(
    const SeenSpan& span,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
) {
    if (!seat_visible(seat, span.x, span.height, span.z, settings, grid, los, game.periodic_seat))
        return;
    const int32_t x = marker_screen_x(span.x, origin_x);
    const int32_t y = span_screen_y(span.z, span.height, origin_y);
    need(hooks.draw_span, "span draw")(
        hooks.context, nullptr, draw_context, x, y, x + 1, y + 1, span.extra, false
    );
}

void draw_visible_effects(
    EffectNode* head,
    const EffectFrames& frames,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
) {
    draw_effects(head, frames, game, settings, seat, grid, los, hooks);
}

void draw_los_culled_effects(
    EffectNode* head,
    const EffectFrames& frames,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
) {
    draw_visible_effects(head, frames, game, settings, seat, grid, los, hooks);
}

void draw_timed_effect(
    const TimedEffect& effect,
    const EffectDef& def,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
) {
    const MapPoint point{effect.pos_x, effect.pos_y, effect.pos_z};
    if (def.raised_picture != 0) {
        const int height = need(hooks.height, "effect height")(hooks.context, point);
        MapPoint adjusted = point;
        adjusted.y = height << 16;
        if (need(hooks.on_screen, "effect on screen")(hooks.context, adjusted) != 0 &&
            point_visible(adjusted, seat, settings, grid, los, game.periodic_seat)) {
            const int raised = hooks.height(hooks.context, point);
            draw_raised_at(effect, point, raised, game, hooks);
        }
    }
    if (need(hooks.on_screen, "effect on screen")(hooks.context, point) == 0)
        return;
    if (!point_visible(point, seat, settings, grid, los, game.periodic_seat))
        return;
    if (effect.linked != 0) {
        need(hooks.linked_draw, "linked effect")(
            hooks.context, point, effect.linked, effect.extra_key, effect.extra_value
        );
    }
    if (def.ground_picture != 0)
        draw_ground(effect, point, game, hooks);
}

void draw_due_effect(
    const TimedEffect& effect,
    const EffectDef& def,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
) {
    if (game.sim_tick < effect.due_tick)
        return;
    const MapPoint point{effect.pos_x, effect.pos_y, effect.pos_z};
    if (need(hooks.on_screen, "effect on screen")(hooks.context, point) == 0)
        return;
    if (!point_visible(point, seat, settings, grid, los, game.periodic_seat))
        return;
    if (def.raised_picture != 0) {
        const int height = need(hooks.height, "effect height")(hooks.context, point);
        draw_raised_at(effect, point, height, game, hooks);
    }
    if (effect.linked != 0) {
        need(hooks.linked_draw, "linked effect")(
            hooks.context, point, effect.linked, effect.extra_key, effect.extra_value
        );
    }
    if (def.ground_picture != 0)
        draw_ground(effect, point, game, hooks);
}

} // namespace oa::kingdoms::sim::visibility
