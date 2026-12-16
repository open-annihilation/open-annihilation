// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight cells, the pending sight queue, shroud quads, and the markers drawn
// where the periodic seat can see.

#include "oa/kingdoms/sim/visibility.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/sim/sight.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>

namespace oa::kingdoms::sim::visibility {
namespace {

constexpr int32_t command_toggle = 1;
constexpr int32_t command_word_index = 1;
constexpr const char* command_off = "OFF";
constexpr const char* command_on = "ON";
constexpr const char* command_fallback = "";
constexpr int32_t shroud_window_inset = 2;

struct FrameTriple {
    int32_t divisor{};
    int32_t start{};
    int32_t end{};
};

constexpr auto effect_frame_table = std::to_array<FrameTriple>({
    {15, 64, 8},
    {22, 128, 16},
    {22, 200, 32},
});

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

uint8_t team_byte_at(const KingdomsPlayer& local, uint8_t seat_byte, const SightHooks& hooks) {
    if (seat_byte < OA_KINGDOMS_PLAYER_COUNT)
        return local.team_seat[seat_byte];
    return need(hooks.team_byte, "team byte")(hooks.context, local, seat_byte);
}

uint32_t shown_seat(const KingdomsGame& game, const KingdomsUnit& unit, const SightHooks& hooks) {
    const KingdomsPlayer& local = game.players[game.local_seat];
    if (team_byte_at(local, unit.seat_byte, hooks) == 0)
        return unit.seat;
    return static_cast<oa_ref32>(game.local_seat) + 1u;
}

bool command_matches(std::string_view word, std::string_view expected) noexcept {
    if (word.size() != expected.size())
        return false;
    for (std::size_t i = 0; i < word.size(); ++i) {
        if (word[i] != expected[i] && word[i] != expected[i] + ('a' - 'A'))
            return false;
    }
    return true;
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
    const auto mx = world_short(marker.point.x);
    const auto height = world_short(marker.point.y);
    const auto mz = world_short(marker.point.z);
    if (!seat_visible(seat, mx, height, mz, settings, grid, los, game.periodic_seat))
        return;
    const uint32_t found = need(hooks.lookup, "marker lookup")(hooks.context, marker.key, second);
    const int32_t x = marker_screen_x(mx, origin_x);
    const int32_t y = marker_screen_y(mz, height, origin_y);
    need(hooks.draw_marker, "marker draw")(hooks.context, draw_context, found, x, y);
}

template <typename Span>
void draw_span_rect(
    const Span& span,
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
    const auto sx = world_short(span.point.x);
    const auto height = world_short(span.point.y);
    const auto sz = world_short(span.point.z);
    if (!seat_visible(seat, sx, height, sz, settings, grid, los, game.periodic_seat))
        return;
    const int32_t x = marker_screen_x(sx, origin_x);
    const int32_t y = span_screen_y(sz, height, origin_y);
    const SpanRect rect{x, y, x + 1, y + 1};
    need(hooks.draw_span, "span draw")(hooks.context, draw_context, rect, span.extra);
}

void* device_manager(const ShroudDevice& device) {
    return need(device.manager, "shroud manager")(device.context);
}

void* lock_device(const ShroudDevice& device) {
    return need(device.lock, "shroud lock")(device.context, device_manager(device));
}

void unlock_device(const ShroudDevice& device) {
    need(device.unlock, "shroud unlock")(device.context, device_manager(device));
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

int32_t frame_value(int32_t elapsed, const FrameTriple& triple) noexcept {
    double value = static_cast<double>(elapsed);
    value = value / static_cast<double>(triple.divisor);
    value = value * static_cast<double>(triple.end - triple.start);
    value = value + static_cast<double>(triple.start);
    return oa::base::game_math::truncate_low32(value);
}

int32_t screen_difference(int32_t position, int32_t origin) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(position) - static_cast<uint32_t>(origin));
}

int32_t screen_sum(int32_t position, int32_t offset) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(position) + static_cast<uint32_t>(offset));
}

int32_t effect_screen_x(const MapPoint& point, int32_t view_x) noexcept {
    return screen_difference(world_short(point.x), view_x);
}

int32_t effect_screen_y(const MapPoint& point, int32_t view_y) noexcept {
    const int32_t y = world_short(point.z) - (world_short(point.y) >> 1);
    return screen_difference(y, view_y);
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

const EffectNode* resolve_node(oa_ref32 ref, const EffectHooks& hooks) {
    if (ref == 0)
        return nullptr;
    const auto* node = need(hooks.resolve, "effect node")(hooks.context, ref);
    if (!node)
        not_implemented("effect node");
    return node;
}

void draw_effects(
    EffectOwner& owner,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
) {
    need(hooks.prepare, "prepare effects")(hooks.context, owner);
    for (const auto* node = resolve_node(owner.active, hooks); node != nullptr;
         node = resolve_node(node->next, hooks)) {
        const MapPoint point = node->position;
        if (need(hooks.on_screen, "effect on screen")(hooks.context, point) == 0)
            continue;
        if (!point_visible(point, seat, settings, grid, los, game.periodic_seat))
            continue;
        if (node->timed == 0)
            continue;
        const uint32_t elapsed_bits = game.sim_tick - node->start;
        const int32_t elapsed = static_cast<int32_t>(elapsed_bits);
        const auto index = static_cast<uint32_t>(node->light);
        if (index >= effect_frame_table.size())
            not_implemented("effect frame table");
        const int32_t value = frame_value(elapsed, effect_frame_table[index]);
        const int32_t scaled =
            oa::base::game_math::truncate_low32(static_cast<double>(value) * sprite_frame_scale);
        const int32_t x = effect_screen_x(point, game.view_x);
        const int32_t y = effect_screen_y(point, game.view_y);
        need(hooks.draw_frame, "effect frame")(
            hooks.context, x, y, value / 2, scaled / 2, sprite_frame_kind
        );
    }
    for (const auto* node = resolve_node(owner.active, hooks); node != nullptr;
         node = resolve_node(node->next, hooks)) {
        const MapPoint point = node->position;
        if (need(hooks.on_screen, "effect on screen")(hooks.context, point) == 0)
            continue;
        if (!point_visible(point, seat, settings, grid, los, game.periodic_seat))
            continue;
        if (node->cursor.sequence == 0)
            continue;
        const int sprite = need(hooks.sprite, "effect sprite")(
            hooks.context, std::as_bytes(std::span{node, 1}).first<sizeof(SpritePart)>()
        );
        const int32_t x = effect_screen_x(point, game.view_x);
        const int32_t y = effect_screen_y(point, game.view_y);
        need(hooks.draw_sprite, "effect sprite draw")(
            hooks.context, sprite, x, y, 0, 0, 0, world_short(point.y)
        );
    }
}

void draw_ground(
    const KingdomsShot& effect,
    const MapPoint& point,
    const KingdomsGame& game,
    const EffectHooks& hooks
) {
    const int sprite = need(hooks.sprite, "effect sprite")(
        hooks.context, std::as_bytes(std::span{effect.weapon_art_state})
    );
    const int32_t x = effect_screen_x(point, game.view_x);
    const int32_t y = effect_screen_y(point, game.view_y);
    need(hooks.draw_sprite, "effect sprite draw")(
        hooks.context, sprite, x, y, 0, 0, 0, world_short(point.y)
    );
}

void draw_raised_at(
    const KingdomsShot& effect,
    const MapPoint& point,
    int height,
    const KingdomsGame& game,
    const EffectHooks& hooks
) {
    const int sprite = need(hooks.sprite, "effect sprite")(
        hooks.context,
        std::as_bytes(std::span{effect.weapon_shadow_state}).first<sizeof(SpritePart)>()
    );
    const int32_t x = effect_screen_x(point, game.view_x);
    const int32_t y =
        screen_difference(screen_difference(world_short(point.z), game.view_y), height >> 1);
    need(hooks.draw_sprite, "effect sprite draw")(hooks.context, sprite, x, y, 1, 0, 0, height);
}

} // namespace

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

bool feature_in_sight(
    const KingdomsPlayer& seat,
    int16_t x,
    int16_t z,
    int16_t width,
    int16_t depth,
    int16_t height,
    const KingdomsMatchSettings& settings,
    const uint16_t* grid,
    const uint8_t* los,
    uint8_t periodic_seat
) noexcept {
    const auto visible = [&](int32_t column, int32_t row) {
        constexpr int32_t plot_size = 16;
        return seat_visible(
            seat,
            static_cast<int16_t>(column * plot_size),
            height,
            static_cast<int16_t>(row * plot_size),
            settings,
            grid,
            los,
            periodic_seat
        );
    };
    return visible(x, z) || visible(x + width, z + depth);
}

bool ui_hud_format_unit_number(
    const KingdomsGame& game,
    uint8_t viewer,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const KingdomsMatchSettings& settings,
    const SightBuffers& buffers
) noexcept {
    constexpr uint8_t hidden = 4;
    constexpr uint32_t occupancy = 3;
    if (unit.seat == static_cast<oa_ref32>(viewer) + 1)
        return true;
    if ((unit.activity & hidden) || !(unit.flags & occupancy))
        return false;
    if (viewer >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("unit sight viewer");
    return oa::sim::sight::corners_visible(
        {static_cast<uint32_t>(unit.pos_x) + static_cast<uint32_t>(def.extent_min_x),
         static_cast<uint32_t>(unit.pos_y) + static_cast<uint32_t>(def.extent_or_model),
         static_cast<uint32_t>(unit.pos_z) + static_cast<uint32_t>(def.extent_min_z)},
        static_cast<uint32_t>(def.extent_width_x),
        static_cast<uint32_t>(def.extent_width_y),
        static_cast<uint32_t>(def.extent_width_z),
        [&](const auto& p) {
            const MapPoint point{
                static_cast<int32_t>(p[0]), static_cast<int32_t>(p[1]), static_cast<int32_t>(p[2])
            };
            return local_seat_sees_point(
                game.players[viewer],
                point,
                settings,
                buffers.grid,
                buffers.los[viewer],
                game.periodic_seat
            );
        }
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
    unit.sight.pos_copy[0] = unit.pos_x;
    unit.sight.pos_copy[1] = unit.pos_y;
    unit.sight.deadline = 0;
    unit.sight.pos_copy[2] = unit.pos_z;
    unit.sight.extent =
        static_cast<uint8_t>((static_cast<uint32_t>(def.extent_or_model) >> 16) & 0xffu);
    unit.sight.sight_distance = def.sight_distance;
    unit.sight.selected_seat = shown_seat(game, unit, hooks);
    unit.sight.live = 0;
    unit.sight.cell_z = sight_mark;
    unit.sight.cell_x = sight_mark;
    unit.sight.height = 0;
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
        if (command_matches(word, command_off)) {
            settings.los_on = 0;
        } else {
            word = hooks.command_word(hooks.context, command_word_index, command_fallback);
            if (command_matches(word, command_on))
                settings.los_on = 1;
        }
    }
    need(hooks.refill, "refill_sight")(
        game, settings, units_begin, units_end, buffers, queue, hooks
    );
    need(hooks.refresh_settings, "refresh settings")(hooks.context, 0, 0);
}

ShroudPicture&
prepare_shroud(ShroudPicture& picture, const KingdomsGame& game, const ShroudDevice& device) {
    auto& shroud = picture.shroud;
    shroud.flag_first = shroud_flag_first;
    shroud.flag_second = shroud_flag_second;
    shroud.flag_third = shroud_flag_third;
    shroud.spread = std::bit_cast<float>(shroud_spread_bits);
    shroud.half = std::bit_cast<float>(shroud_half_bits);
    shroud.lift = std::bit_cast<float>(shroud_lift_bits);
    shroud.across = std::bit_cast<float>(shroud_across_bits);
    shroud.down = std::bit_cast<float>(shroud_down_bits);
    shroud.rise = std::bit_cast<float>(shroud_rise_bits);
    const KingdomsPlayer& player = game.players[game.periodic_seat];
    const uint8_t side = need(device.side_index, "side index")(device.context, player.player_info);
    set_shroud_tint_packed(shroud, game.sides[side].fog_color);

    void* hardware = lock_device(device);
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
            picture,
            0
        );
    }
    unlock_device(device);
    return picture;
}

void bind_shroud_texture(ShroudPicture& picture, const ShroudDevice& device) {
    auto& shroud = picture.shroud;
    if (shroud.texture == 0)
        return;
    void* hardware = lock_device(device);
    need(device.bind, "shroud bind")(device.context, hardware, static_cast<void*>(&shroud.texture));
    unlock_device(device);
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
    const int32_t biased_y = screen_sum(game.view_y, shroud_view_bias);
    int32_t column = view_x / shroud_cell_pixels;
    int32_t row = biased_y / shroud_cell_pixels;
    const int32_t rem_x = view_x % shroud_cell_pixels;
    const int32_t rem_y = biased_y % shroud_cell_pixels;
    int32_t map_x_bits = 0;
    int32_t map_y_bits = 0;
    std::memcpy(&map_x_bits, &game.map_x, sizeof map_x_bits);
    std::memcpy(&map_y_bits, &game.map_y, sizeof map_y_bits);
    const int32_t right_sum = screen_sum(map_x_bits, view_x);
    const int32_t bottom_sum = screen_sum(map_y_bits, biased_y);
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

    void* hardware = lock_device(device);
    auto* set_primitive = need(device.set_primitive, "shroud primitive");
    set_primitive(device.context, hardware, shroud_primitive_begin);

    const bool los_on = settings.los_on != 0;
    const uint32_t bit = 1u << (game.periodic_seat & 31u);
    const int32_t half_width = game.map_tiles_x / 2;
    const uint32_t byte_pitch = seat.los_pitch;

    if (column <= column_end) {
        for (int32_t r = row; r <= row_end; ++r) {
            const int32_t x_int = screen_difference(frame.origin_x, pixel_x);
            const int32_t y_int = screen_difference(
                screen_sum((r - row) * shroud_cell_pixels, frame.origin_y), pixel_y
            );
            const float x0 = static_cast<float>(x_int);
            const float y0 = static_cast<float>(y_int);
            const float x1 = static_cast<float>(screen_sum(x_int, shroud_cell_pixels));
            const float y1 = static_cast<float>(screen_sum(y_int, shroud_cell_pixels));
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
    unlock_device(device);
}

void draw_shroud(
    ShroudPicture& picture,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const ShroudFrame& frame,
    const ShroudDevice& device,
    const map::MinimapDevice& minimap
) {
    void* hardware = lock_device(device);
    const int query =
        need(device.query, "shroud query")(device.context, hardware, shroud_query_arg);
    if (query == 0)
        draw_shroud_cells(game, settings, seat, grid, los, frame, device);
    else
        map::map_draw_minimap(picture, game, settings, grid, los, minimap);
    unlock_device(device);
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
    draw_span_rect(span, draw_context, origin_x, origin_y, game, settings, seat, grid, los, hooks);
}

void draw_seen_span_wide(
    const SeenSpanWide& span,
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
    draw_span_rect(span, draw_context, origin_x, origin_y, game, settings, seat, grid, los, hooks);
}

void draw_visible_effects(
    EffectOwner& owner,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
) {
    draw_effects(owner, game, settings, seat, grid, los, hooks);
}

void draw_los_culled_effects(
    EffectOwner& owner,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
) {
    draw_visible_effects(owner, game, settings, seat, grid, los, hooks);
}

void draw_timed_effect(
    const KingdomsShot& effect,
    const KingdomsWeapon& def,
    std::span<const map::MapPlot> plots,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
) {
    const MapPoint point{effect.live_x, effect.live_y, effect.live_z};
    const int height = map::map_ground_height(game, plots, point);
    if (def.shadow != 0) {
        MapPoint adjusted = point;
        adjusted.y = static_cast<int32_t>(static_cast<uint32_t>(height) << 16);
        if (need(hooks.on_screen, "effect on screen")(hooks.context, adjusted) != 0 &&
            point_visible(adjusted, seat, settings, grid, los, game.periodic_seat)) {
            const int raised = map::map_ground_height(game, plots, point);
            draw_raised_at(effect, point, raised, game, hooks);
        }
    }
    if (need(hooks.on_screen, "effect on screen")(hooks.context, point) == 0)
        return;
    if (!point_visible(point, seat, settings, grid, los, game.periodic_seat))
        return;
    const oa_ref32 linked = shot_draw_link(effect);
    if (linked != 0) {
        need(hooks.linked_draw, "linked effect")(
            hooks.context, point, linked, shot_link_part(effect), shot_shadow_extra(effect)
        );
    }
    if (def.weapon_art != 0)
        draw_ground(effect, point, game, hooks);
}

void draw_due_effect(
    const KingdomsShot& effect,
    const KingdomsWeapon& def,
    std::span<const map::MapPlot> plots,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
) {
    if (game.sim_tick < effect.ready_tick)
        return;
    const MapPoint point{effect.live_x, effect.live_y, effect.live_z};
    if (need(hooks.on_screen, "effect on screen")(hooks.context, point) == 0)
        return;
    if (!point_visible(point, seat, settings, grid, los, game.periodic_seat))
        return;
    if (def.shadow != 0) {
        const int height = map::map_ground_height(game, plots, point);
        draw_raised_at(effect, point, height, game, hooks);
    }
    const oa_ref32 linked = shot_draw_link(effect);
    if (linked != 0) {
        need(hooks.linked_draw, "linked effect")(
            hooks.context, point, linked, shot_link_part(effect), shot_shadow_extra(effect)
        );
    }
    if (def.weapon_art != 0)
        draw_ground(effect, point, game, hooks);
}

} // namespace oa::kingdoms::sim::visibility
