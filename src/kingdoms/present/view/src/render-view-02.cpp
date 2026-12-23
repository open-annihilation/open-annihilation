// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/view/camera.hpp"

#include "oa/base/geometry.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/base/rand15.hpp"
#include "oa/kingdoms/present/view.hpp"
#include "oa/present/drawing/lines.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstring>
#include <string>
#include <utility>

namespace oa::kingdoms::present::view {
namespace {

namespace bank = oa::data::save_bank;
using sim::map::CellPoint;

constexpr int32_t width_word = 1;
constexpr int32_t height_word = 2;
constexpr int32_t default_width = 3200;
constexpr int32_t default_height = 2400;
constexpr uint32_t cell_pixels = 16;
constexpr uint32_t half_cell = 8;
constexpr int32_t immediate = 0;
constexpr int fractional_bits = 16;
constexpr uint32_t selected = 0x10;
constexpr uint32_t yellow = 0xffffff00;
constexpr uint32_t white = 0xffffffff;
constexpr uint32_t line_list = 2;
constexpr uint32_t outline_mode = 1;
constexpr uint32_t inset = 1;
constexpr size_t camera_bytes = 88;

static_assert(sizeof(CameraPresets) == sizeof(KingdomsGame::block_after_focus_object));

using core::require_hook;

/// Reads a whole viewport dimension from its shared storage.
int32_t viewport_pixels(float value) noexcept {
    return std::bit_cast<int32_t>(value);
}

/// Reads all four bookmarks together, including coordinates of unused slots.
CameraPresets bookmarks(const KingdomsGame& game) {
    CameraPresets slots{};
    std::memcpy(static_cast<void*>(&slots), game.block_after_focus_object, sizeof(slots));
    return slots;
}

/// Writes the complete bank, preserving coordinates in the other slots.
void write_bookmarks(KingdomsGame& game, const CameraPresets& slots) noexcept {
    std::memcpy(game.block_after_focus_object, &slots, sizeof(slots));
}

/// Both bookmark commands sound the selection cue before accessing the slot.
template <class Apply>
void bookmark_command(
    void* command, const sim::ai::knowledge::SquadCommandHooks& hooks, Apply apply
) {
    const auto number = require_hook(hooks.token_int, "console_get_token_int", not_implemented)(
        hooks.context, command, 1, 0
    );
    if (number < 1 || number > 4)
        return;
    require_hook(hooks.play_named_sound, "play_named_sound", not_implemented)(
        hooks.context, "SelectSquad", 7, 0, 127
    );
    apply(number - 1);
}

/// Bounds a requested extent by the visible span first and the whole map last.
int32_t extent(int32_t request, int32_t cells, int32_t limit) {
    const auto visible = static_cast<int32_t>(static_cast<uint32_t>(cells) * cell_pixels);
    return std::min(std::max(request, visible), limit);
}

/// Centres the requested span on the view, wrapping pixel arithmetic at 32 bits.
int32_t crop(int32_t origin, int32_t cells, int32_t size, int32_t limit) {
    const auto center = static_cast<uint32_t>(origin) + static_cast<uint32_t>(cells) * half_cell;
    const auto first = static_cast<int32_t>(center - static_cast<uint32_t>(size / 2));
    const auto last =
        static_cast<int32_t>(static_cast<uint32_t>(limit) - static_cast<uint32_t>(size));
    return std::min(std::max(first, 0), last);
}

/// Halves the wrapped sum of two signed values toward zero.
int32_t average(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)) / 2;
}

} // namespace

core::PicturePoint project_order_point(CellPoint point, const OrderFrame& frame) noexcept {
    return {
        static_cast<int32_t>(
            static_cast<uint32_t>(point.x >> fractional_bits) - static_cast<uint32_t>(frame.x)
        ),
        oa::base::geometry::whole_view_row(point.y, point.z, frame.z)
    };
}

void console_blend_saved_point(
    KingdomsGame& game, uint8_t no_shake, int32_t magnitude, int32_t duration
) noexcept {
    if (no_shake)
        return;
    if (game.shake_enabled) {
        game.shake_duration = average(game.shake_duration, duration);
        game.shake_amplitude = static_cast<int32_t>(
            static_cast<uint32_t>(game.shake_amplitude) + static_cast<uint32_t>(magnitude)
        );
    } else {
        game.shake_amplitude = magnitude;
        game.shake_duration = duration;
    }
    game.shake_remaining = game.shake_duration;
    if (game.shake_remaining > 0)
        game.shake_enabled = 1;
}

bool console_test_point_in_view(const KingdomsGame& game, const CellPoint& point) noexcept {
    const auto right =
        static_cast<uint32_t>(game.view_x) + static_cast<uint32_t>(viewport_pixels(game.map_x));
    const auto bottom =
        static_cast<uint32_t>(game.view_y) + static_cast<uint32_t>(viewport_pixels(game.map_y));
    const Rect32 bounds{
        game.view_x, game.view_y, static_cast<int32_t>(right), static_cast<int32_t>(bottom)
    };
    const auto projected = static_cast<uint32_t>(point.z) - static_cast<uint32_t>(point.y >> 1);
    return base::geometry::rect_contains_point(
        &bounds, point.x >> fractional_bits, static_cast<int32_t>(projected) >> fractional_bits
    );
}

void render_clamp_view_origin(KingdomsGame& game, const ViewRadarHooks& hooks) {
    using oa::base::geometry::clamp_view_axis;
    game.view_x = clamp_view_axis(game.view_x, game.screen_div_x, viewport_pixels(game.map_x));
    game.view_y = clamp_view_axis(game.view_y, game.screen_div_y, viewport_pixels(game.map_y));
    require_hook(hooks.refresh, "render_project_view_to_widget", not_implemented)(
        hooks.context, game
    );
}

void render_clamp_view_target(KingdomsGame& game) noexcept {
    using oa::base::geometry::clamp_view_axis;
    game.view_target_x =
        clamp_view_axis(game.view_target_x, game.screen_div_x, viewport_pixels(game.map_x));
    game.view_target_y =
        clamp_view_axis(game.view_target_y, game.screen_div_y, viewport_pixels(game.map_y));
}

void render_set_view_or_target(
    KingdomsGame& game, int32_t x, int32_t y, int32_t glide, const ViewRadarHooks& hooks
) {
    const auto move = [&hooks](KingdomsGame& match, int32_t column, int32_t row) {
        match.view_x = column;
        match.view_y = row;
        render_clamp_view_origin(match, hooks);
        return std::pair{int32_t(match.view_x), int32_t(match.view_y)};
    };
    const auto target = [](KingdomsGame& match, int32_t column, int32_t row) {
        match.view_target_x = column;
        match.view_target_y = row;
    };
    oa::base::geometry::set_view_or_target(
        game, x, y, glide, move, target, render_clamp_view_target
    );
}

void render_clear_view_focus(KingdomsGame& game) noexcept {
    oa::base::geometry::clear_view_focus([&](int16_t ticks, oa_ref32 unit, oa_ref32 object) {
        game.view_hold = ticks;
        game.focus_unit = unit;
        game.focus_object = object;
    });
}

void render_edge_scroll_view(
    KingdomsGame& game,
    int32_t speed,
    int32_t width,
    int32_t height,
    const ViewScrollHooks& hooks,
    const ViewRadarHooks& radar
) {
    constexpr base::geometry::ScrollArrows<int32_t> arrows{0x193, 0x194, 0x195, 0x196};
    const auto step = base::geometry::camera_scroll_step(speed, game.clock_step);
    if (step == 0)
        return;
    present::core::CursorSample sample{};
    present::core::save_cursor_sample(
        require_hook(hooks.display, "cursor display", not_implemented)(hooks.context), sample
    );
    base::geometry::ScrollPointer pointer{sample.x, sample.y};
    require_hook(hooks.position, "desktop pointer", not_implemented)(
        hooks.context, pointer.desktop_x, pointer.desktop_y
    );
    const auto at = base::geometry::camera_scroll_pointer(pointer, width, height, [&] {
        return require_hook(hooks.focus, "focused window", not_implemented)(hooks.context) ==
               game.window;
    });
    const int32_t x = game.view_x;
    const int32_t y = game.view_y;
    if (!require_hook(hooks.allowed, "ui_hud_pick_end_banner", not_implemented)(hooks.context))
        return;
    base::geometry::scroll_camera(
        x,
        y,
        width,
        height,
        step,
        at,
        arrows,
        [&](int32_t key) {
            return require_hook(hooks.key, "held key", not_implemented)(hooks.context, key);
        },
        [&](int32_t column, int32_t row) {
            render_set_view_or_target(game, column, row, immediate, radar);
            render_clear_view_focus(game);
        }
    );
}

void render_center_view_on_point(
    KingdomsGame& game, CellPoint point, int32_t glide, const ViewRadarHooks& hooks
) {
    using oa::base::geometry::view_pixel;
    using oa::base::geometry::view_row;
    auto radar = hooks;
    sim::map::ViewShiftHooks shift{};
    shift.context = &radar;
    shift.place_view = [](void* context, KingdomsGame& active, int32_t x, int32_t y, int32_t aim) {
        render_set_view_or_target(active, x, y, aim, *static_cast<const ViewRadarHooks*>(context));
    };
    sim::map::map_shift_point_by_half_map(
        game, view_pixel(point.x), view_row(point.y, point.z), glide, shift
    );
}

namespace {
constexpr uint8_t report_visited = 0x10, report_current = 0x20;

/// Drops one mark from every kept report.
void clear_report_mark(KingdomsGame& game, uint8_t mark) noexcept {
    for (auto& message : game.messages)
        message.tag = static_cast<uint8_t>(message.tag & ~mark);
}
} // namespace

uint32_t render_center_view_on_message_unit(
    KingdomsGame& game, std::span<const KingdomsUnit> units, const ReportViewHooks& hooks
) {
    constexpr uint32_t count = OA_KINGDOMS_MESSAGE_COUNT;
    constexpr uint32_t stride = sizeof(KingdomsUnit);
    const uint32_t newest = game.ring_write;
    for (uint32_t index = game.ring_read; index != newest;) {
        if (index >= count)
            not_implemented("report index");
        auto& message = game.messages[index];
        const uint16_t code = message.code;
        if (!(message.tag & report_visited) && code != 0) {
            const uint32_t begin = game.unit_array_begin;
            const uint32_t ref = begin + code * stride;
            if (ref != 0 && ref >= begin && ref <= game.unit_array_end) {
                if (code >= units.size())
                    not_implemented("report unit");
                const auto& unit = units[code];
                if (unit.flags & OA_KINGDOMS_UNIT_ALIVE) {
                    message.tag =
                        static_cast<uint8_t>(message.tag | report_visited | report_current);
                    if (!hooks.shift)
                        not_implemented("map_shift_point_by_half_map");
                    const auto column =
                        static_cast<int16_t>(static_cast<uint32_t>(unit.pos_x) >> 16);
                    const auto row = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_z) >> 16);
                    hooks.shift(game, column, row, 1, hooks.place);
                    return 1;
                }
            }
        }
        if (++index == count)
            index = 0;
    }
    return 0;
}

void render_center_view_on_last_report(
    KingdomsGame& game, std::span<const KingdomsUnit> units, const ReportViewHooks& hooks
) {
    clear_report_mark(game, report_current);
    if (render_center_view_on_message_unit(game, units, hooks))
        return;
    clear_report_mark(game, report_visited);
    (void)render_center_view_on_message_unit(game, units, hooks);
}

void render_shake_view(KingdomsGame& game, uint32_t& seed) noexcept {
    if (!game.shake_enabled)
        return;
    oa::base::geometry::shake_view(
        game,
        game.shake_amplitude,
        game.shake_amplitude,
        oa::base::rand15::kRand15Max + 1,
        [&] { game.shake_enabled = 0; },
        [&] { return oa::base::rand15::rand15_step(&seed); },
        [&](int32_t x, int32_t y) {
            game.view_x =
                static_cast<int32_t>(static_cast<uint32_t>(game.view_x) + static_cast<uint32_t>(x));
            game.view_y =
                static_cast<int32_t>(static_cast<uint32_t>(game.view_y) + static_cast<uint32_t>(y));
        }
    );
}

void render_chase_focus(
    KingdomsGame& game,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsShot> shots,
    uint32_t& seed,
    const ViewRadarHooks& hooks
) {
    using oa::base::geometry::glide_axis;
    const auto aim = [&](CellPoint point) {
        constexpr int32_t glide = 1;
        render_center_view_on_point(game, point, glide, hooks);
    };
    const auto hold = [&](int16_t ticks) {
        game.view_hold = ticks;
        aim({static_cast<int32_t>(game.hold_x), game.hold_y, static_cast<int32_t>(game.hold_z)});
    };
    const auto track = [&](oa_ref32 ref) {
        if (ref > shots.size())
            not_implemented("camera shot reference");
        const auto& shot = shots[ref - 1];
        aim({shot.live_x, shot.live_y, shot.live_z});
    };
    const auto follow = [&](oa_ref32 ref) {
        const auto offset = ref - game.unit_array_begin;
        if (ref < game.unit_array_begin || offset >= units.size_bytes() ||
            offset % sizeof(KingdomsUnit))
            not_implemented("camera unit reference");
        const auto& unit = units[offset / sizeof(KingdomsUnit)];
        if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE))
            return false;
        aim({unit.pos_x, unit.pos_y, unit.pos_z});
        return true;
    };
    oa::base::geometry::follow_view(
        game.view_hold, game.focus_object, game.focus_unit, hold, track, follow, [&] {
            render_clear_view_focus(game);
        }
    );
    game.view_x = glide_axis(game.view_x, game.view_target_x, OA_KINGDOMS_VIEW_LIMIT);
    game.view_y = glide_axis(game.view_y, game.view_target_y, OA_KINGDOMS_VIEW_LIMIT);
    render_shake_view(game, seed);
    render_clamp_view_origin(game, hooks);
}

void render_write_screenshot(
    KingdomsGame& game,
    const sim::ai::profile::ProfileTokens& command,
    int32_t columns,
    int32_t rows,
    const media::video::DisplayTables& display,
    const media::video::ClockHooks& clock,
    const ScreenshotHooks& hooks
) {
    int32_t width = default_width;
    int32_t height = default_height;
    if (command.count > width_word)
        width = require_hook(hooks.integer, "console_get_token_int", not_implemented)(
            hooks.context, command, width_word, 0
        );
    if (command.count > height_word)
        height = require_hook(hooks.integer, "console_get_token_int", not_implemented)(
            hooks.context, command, height_word, 0
        );
    const std::string_view word = require_hook(hooks.word, "console_get_token", not_implemented)(
        hooks.context, command, width_word, ""
    );
    if (std::ranges::equal(word, std::string_view("all"), [](char c, char lower) {
            return c == lower || c == lower - ('a' - 'A');
        })) {
        width = game.screen_div_x;
        height = game.screen_div_y;
    }
    width = extent(width, columns, game.screen_div_x);
    height = extent(height, rows, game.screen_div_y);
    const int32_t x = crop(game.view_x, columns, width, game.screen_div_x);
    const int32_t z = crop(game.view_y, rows, height, game.screen_div_y);
    const auto end = std::ranges::find(game.base_dir, '\0');
    const std::string directory = std::string(game.base_dir, end) + "\\screenshots";
    require_hook(hooks.create_directories, "vfs_create_directories", not_implemented)(
        hooks.context, directory.c_str()
    );
    require_hook(hooks.write_tiled_bmp, "render_write_tiled_bmp", not_implemented)(
        hooks.context, directory.c_str(), "BIGSHOT", x, z, width, height
    );
    game.last_clock = media::video::video_scale_display_clock(display, clock);
}

void render_zero_camera_block(KingdomsGame& game) noexcept {
    auto* bytes = reinterpret_cast<std::byte*>(&game);
    std::memset(bytes + offsetof(KingdomsGame, focus_unit), 0, camera_bytes);
}

void render_store_camera_preset(KingdomsGame& game, int32_t slot) noexcept {
    auto slots = bookmarks(game);
    oa::base::geometry::store_camera_slot(slots, slot, game.view_x, game.view_y);
    write_bookmarks(game, slots);
}

std::optional<std::array<int32_t, 2>> render_camera_preset(const KingdomsGame& game, int32_t slot) {
    if (slot < 0 || slot >= 4)
        return std::nullopt;
    const auto slots = bookmarks(game);
    if (!slots.camera_slot_valid[slot])
        return std::nullopt;
    return std::array<int32_t, 2>{slots.camera_slot_x[slot], slots.camera_slot_y[slot]};
}

void render_restore_saved_view(KingdomsGame& game, int32_t slot, const ViewRadarHooks& hooks) {
    const auto slots = bookmarks(game);
    if (!slots.camera_slot_valid[slot])
        return;
    oa::base::geometry::recall_camera_slot(
        slots,
        slot,
        [&] { render_clear_view_focus(game); },
        [&](int32_t x, int32_t z, int32_t glide) {
            render_set_view_or_target(game, x, z, glide, hooks);
        }
    );
}

void sim_command_select_group(
    void* command, KingdomsGame& game, const sim::ai::knowledge::SquadCommandHooks& hooks
) {
    bookmark_command(command, hooks, [&](int32_t slot) { render_store_camera_preset(game, slot); });
}

void sim_command_add_group(
    void* command,
    KingdomsGame& game,
    const sim::ai::knowledge::SquadCommandHooks& hooks,
    const ViewRadarHooks& radar
) {
    bookmark_command(command, hooks, [&](int32_t slot) {
        render_restore_saved_view(game, slot, radar);
    });
}

void sim_command_recall_saved_view(
    void* command,
    KingdomsGame& game,
    const sim::ai::knowledge::SquadCommandHooks& hooks,
    const SavedViewPlace& place
) {
    bookmark_command(command, hooks, [&](int32_t slot) {
        const auto preset = render_camera_preset(game, slot);
        if (preset && place.place)
            place.place(place.context, (*preset)[0], (*preset)[1]);
    });
}

void render_load_camera_presets(
    KingdomsGame& game, bank::Bank& saved, const sim::map::ViewShiftHooks& hooks
) {
    bank::bank_open_account(&saved, "Camera");
    const auto z = bank::bank_get_int(&saved, "Z Position", game.view_y);
    const auto x = bank::bank_get_int(&saved, "X Position", game.view_x);
    require_hook(hooks.place_view, "render_set_view_or_target", not_implemented)(
        hooks.context, game, x, z, immediate
    );
    auto slots = bookmarks(game);
    for (size_t i = 0; i < std::size(slots.camera_slot_valid); ++i) {
        const auto suffix = std::to_string(i);
        slots.camera_slot_valid[i] =
            static_cast<uint8_t>(bank::bank_get_int(&saved, ("PresetUsed" + suffix).c_str(), 0));
        if (slots.camera_slot_valid[i]) {
            slots.camera_slot_x[i] = bank::bank_get_int(&saved, ("PresetX" + suffix).c_str(), 0);
            slots.camera_slot_y[i] = bank::bank_get_int(&saved, ("PresetZ" + suffix).c_str(), 0);
        }
    }
    write_bookmarks(game, slots);
}

void render_save_camera_presets(const KingdomsGame& game, bank::Bank& saved) {
    bank::bank_open_account(&saved, "Camera");
    bank::bank_set_int(&saved, "X Position", game.view_x);
    bank::bank_set_int(&saved, "Z Position", game.view_y);
    const auto slots = bookmarks(game);
    for (size_t i = 0; i < std::size(slots.camera_slot_valid); ++i) {
        if (!slots.camera_slot_valid[i])
            continue;
        const auto suffix = std::to_string(i);
        bank::bank_set_int(&saved, ("PresetUsed" + suffix).c_str(), slots.camera_slot_valid[i]);
        bank::bank_set_int(&saved, ("PresetX" + suffix).c_str(), slots.camera_slot_x[i]);
        bank::bank_set_int(&saved, ("PresetZ" + suffix).c_str(), slots.camera_slot_y[i]);
    }
}

std::span<const core::HandlerVertex> clipped_outline(
    core::PictureRect box,
    int32_t max_x,
    int32_t max_y,
    uint32_t outer,
    uint32_t inner,
    OutlineVertices& vertices
) noexcept {
    const auto left = std::min(box.x1, box.x2);
    const auto right = std::max(box.x1, box.x2);
    const auto top = std::min(box.y1, box.y2);
    const auto bottom = std::max(box.y1, box.y2);
    const auto code = [=](int32_t x, int32_t y) {
        return oa::present::drawing::clip_outcode(
            0, 0, int64_t{max_x} + 1, int64_t{max_y} + 1, x, y
        );
    };
    const auto tl = code(left, top), tr = code(right, top);
    const auto br = code(right, bottom), bl = code(left, bottom);

    const auto clip = [](int32_t n, int32_t limit) { return n < 0 ? 0 : std::min(n, limit); };
    const auto x = clip(left, max_x);
    const auto y = clip(top, max_y);
    const auto end_x = clip(right, max_x);
    const auto end_y = clip(bottom, max_y);

    // Move inward in whole pixels before rounding each coordinate to float.
    const auto inner_left = static_cast<int32_t>(static_cast<uint32_t>(x) + inset);
    const auto inner_top = static_cast<int32_t>(static_cast<uint32_t>(y) + inset);
    const auto inner_right = static_cast<int32_t>(static_cast<uint32_t>(end_x) - inset);
    const auto inner_bottom = static_cast<int32_t>(static_cast<uint32_t>(end_y) - inset);
    size_t count = 0;
    const auto point = [&](int32_t column, int32_t row, uint32_t colour) {
        vertices[count++] = {
            static_cast<float>(column), static_cast<float>(row), 0.0f, 1.0f, colour, 0, 0.0f, 0.0f
        };
    };
    if (!(tl & tr)) {
        point(x, y, outer);
        point(end_x, y, outer);
        point(inner_left, inner_top, inner);
        point(inner_right, inner_top, inner);
    }
    if (!(tr & br)) {
        point(end_x, y, outer);
        point(end_x, end_y, outer);
        point(inner_right, inner_top, inner);
        point(inner_right, inner_bottom, inner);
    }
    if (!(br & bl)) {
        point(x, end_y, outer);
        point(end_x, end_y, outer);
        point(inner_left, inner_bottom, inner);
        point(inner_right, inner_bottom, inner);
    }
    if (!(tl & bl)) {
        point(x, y, outer);
        point(x, end_y, outer);
        point(inner_left, inner_top, inner);
        point(inner_left, inner_bottom, inner);
    }
    return std::span(vertices).first(count);
}

void render_draw_clipped_beam(
    const OrderFrame& frame,
    const sim::orders::KingdomsOrder& order,
    CellPoint& middle,
    int32_t width,
    int32_t height,
    const OutlineHooks& hooks
) {
    const CellPoint a{order.span_a, order.span_b, order.span_c};
    const CellPoint b{order.span_d, order.span_e, order.span_f};
    middle = {average(a.x, b.x), average(a.y, b.y), average(a.z, b.z)};
    const auto visible = require_hook(hooks.visible, "console_test_point_in_view", not_implemented);
    if (!visible(hooks.context, a) && !visible(hooks.context, b))
        return;
    const auto start = project_order_point(a, frame);
    const auto finish = project_order_point(b, frame);
    const auto flags =
        require_hook(hooks.unit, "bound unit", not_implemented)(hooks.context, order.bound).flags;
    const auto ink = (flags & selected) ? yellow : white;

    const auto& draw = hooks.draw;
    const auto holder = require_hook(draw.holder, "holder", not_implemented);
    auto& target = holder(draw.context);
    const auto backend =
        require_hook(draw.acquire, "acquire", not_implemented)(draw.context, target);
    require_hook(hooks.state, "state", not_implemented)(hooks.context, backend, outline_mode, 0);
    OutlineVertices vertices{};
    const auto lines =
        clipped_outline({start.x, start.y, finish.x, finish.y}, width, height, ink, ink, vertices);
    if (!lines.empty())
        require_hook(hooks.submit, "submit", not_implemented)(
            hooks.context, backend, line_list, lines
        );
    auto& locked = holder(draw.context);
    require_hook(draw.leave, "leave", not_implemented)(draw.context, locked);
}

std::span<const std::string_view> camera_not_implemented() noexcept {
    static constexpr std::string_view names[] = {
        "render_begin_mouse_look",
        "render_drag_mouse_look",
    };
    return names;
}

} // namespace oa::kingdoms::present::view
