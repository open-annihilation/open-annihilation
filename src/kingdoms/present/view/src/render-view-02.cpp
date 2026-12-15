// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/view/camera.hpp"

#include "oa/kingdoms/present/view.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <string>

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

/// Requires a service when the operation reaches it.
template <class F>
F require(F operation, const char* name) {
    if (!operation)
        not_implemented(name);
    return operation;
}

/// Reads all four bookmarks together, including coordinates of unused slots.
CameraPresets bookmarks(const KingdomsGame& game) {
    CameraPresets slots{};
    std::memcpy(static_cast<void*>(&slots), game.block_after_focus_object, sizeof(slots));
    return slots;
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

/// Halves the wrapped sum of two fixed coordinates toward zero.
int32_t average(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)) / 2;
}

/// Projects the integer parts of the coordinates before subtracting the frame origin.
struct Pixel {
    int32_t x{};
    int32_t y{};
};

/// Subtracts half the integer altitude, rounding the half down.
Pixel project(CellPoint point, const OrderFrame& frame) {
    const int32_t y = (point.z >> fractional_bits) - ((point.y >> fractional_bits) >> 1);
    return {
        static_cast<int32_t>(
            static_cast<uint32_t>(point.x >> fractional_bits) - static_cast<uint32_t>(frame.x)
        ),
        static_cast<int32_t>(static_cast<uint32_t>(y) - static_cast<uint32_t>(frame.z))
    };
}

} // namespace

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
        width =
            require(hooks.integer, "console_get_token_int")(hooks.context, command, width_word, 0);
    if (command.count > height_word)
        height =
            require(hooks.integer, "console_get_token_int")(hooks.context, command, height_word, 0);
    const std::string_view word =
        require(hooks.word, "console_get_token")(hooks.context, command, width_word, "");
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
    require(hooks.create_directories, "vfs_create_directories")(hooks.context, directory.c_str());
    require(hooks.write_tiled_bmp, "render_write_tiled_bmp")(
        hooks.context, directory.c_str(), "BIGSHOT", x, z, width, height
    );
    game.last_clock = media::video::video_scale_display_clock(display, clock);
}

void render_zero_camera_block(KingdomsGame& game) noexcept {
    auto* bytes = reinterpret_cast<std::byte*>(&game);
    std::memset(bytes + offsetof(KingdomsGame, focus_unit), 0, camera_bytes);
}

void render_load_camera_presets(
    KingdomsGame& game, bank::Bank& saved, const sim::map::ViewShiftHooks& hooks
) {
    bank::bank_open_account(&saved, "Camera");
    const auto z = bank::bank_get_int(&saved, "Z Position", game.view_y);
    const auto x = bank::bank_get_int(&saved, "X Position", game.view_x);
    require(hooks.place_view, "render_set_view_or_target")(hooks.context, game, x, z, immediate);
    auto slots = bookmarks(game);
    for (size_t i = 0; i < std::size(slots.used); ++i) {
        const auto suffix = std::to_string(i);
        slots.used[i] =
            static_cast<uint8_t>(bank::bank_get_int(&saved, ("PresetUsed" + suffix).c_str(), 0));
        if (slots.used[i]) {
            slots.x[i] = bank::bank_get_int(&saved, ("PresetX" + suffix).c_str(), 0);
            slots.z[i] = bank::bank_get_int(&saved, ("PresetZ" + suffix).c_str(), 0);
        }
    }
    std::memcpy(game.block_after_focus_object, &slots, sizeof(slots));
}

void render_save_camera_presets(const KingdomsGame& game, bank::Bank& saved) {
    bank::bank_open_account(&saved, "Camera");
    bank::bank_set_int(&saved, "X Position", game.view_x);
    bank::bank_set_int(&saved, "Z Position", game.view_y);
    const auto slots = bookmarks(game);
    for (size_t i = 0; i < std::size(slots.used); ++i) {
        if (!slots.used[i])
            continue;
        const auto suffix = std::to_string(i);
        bank::bank_set_int(&saved, ("PresetUsed" + suffix).c_str(), slots.used[i]);
        bank::bank_set_int(&saved, ("PresetX" + suffix).c_str(), slots.x[i]);
        bank::bank_set_int(&saved, ("PresetZ" + suffix).c_str(), slots.z[i]);
    }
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
    const auto visible = require(hooks.visible, "console_test_point_in_view");
    if (!visible(hooks.context, a) && !visible(hooks.context, b))
        return;
    const auto start = project(a, frame);
    const auto finish = project(b, frame);
    const auto flags = require(hooks.unit, "bound unit")(hooks.context, order.bound).flags;
    const auto ink = (flags & selected) ? yellow : white;
    const auto [left, right] = std::minmax(start.x, finish.x);
    const auto [top, bottom] = std::minmax(start.y, finish.y);

    const auto& draw = hooks.draw;
    const auto holder = require(draw.holder, "holder");
    auto& target = holder(draw.context);
    const auto backend = require(draw.acquire, "acquire")(draw.context, target);
    require(hooks.state, "state")(hooks.context, backend, outline_mode, 0);
    const auto code = require(hooks.outcode, "render_screen_outcode");
    const auto tl = code(hooks.context, left, top);
    const auto tr = code(hooks.context, right, top);
    const auto br = code(hooks.context, right, bottom);
    const auto bl = code(hooks.context, left, bottom);

    const auto clip = [](int32_t n, int32_t limit) { return n < 0 ? 0 : std::min(n, limit); };
    const auto x = clip(left, width);
    const auto y = clip(top, height);
    const auto end_x = clip(right, width);
    const auto end_y = clip(bottom, height);

    // Move inward in whole pixels before rounding each coordinate to float.
    const auto inner_left = static_cast<int32_t>(static_cast<uint32_t>(x) + inset);
    const auto inner_top = static_cast<int32_t>(static_cast<uint32_t>(y) + inset);
    const auto inner_right = static_cast<int32_t>(static_cast<uint32_t>(end_x) - inset);
    const auto inner_bottom = static_cast<int32_t>(static_cast<uint32_t>(end_y) - inset);

    // Four sides, each with an outer and an inner pair.
    std::array<core::HandlerVertex, 16> vertices{};
    size_t count = 0;
    const auto point = [&](int32_t column, int32_t row) {
        vertices[count++] = {
            static_cast<float>(column), static_cast<float>(row), 0.0f, 1.0f, ink, 0, 0.0f, 0.0f
        };
    };
    if (!(tl & tr)) {
        point(x, y);
        point(end_x, y);
        point(inner_left, inner_top);
        point(inner_right, inner_top);
    }
    if (!(tr & br)) {
        point(end_x, y);
        point(end_x, end_y);
        point(inner_right, inner_top);
        point(inner_right, inner_bottom);
    }
    if (!(br & bl)) {
        point(x, end_y);
        point(end_x, end_y);
        point(inner_left, inner_bottom);
        point(inner_right, inner_bottom);
    }
    if (!(tl & bl)) {
        point(x, y);
        point(x, end_y);
        point(inner_left, inner_top);
        point(inner_left, inner_bottom);
    }
    if (count > 1)
        require(hooks.submit, "submit")(
            hooks.context, backend, line_list, std::span(vertices).first(count)
        );
    auto& locked = holder(draw.context);
    require(draw.leave, "leave")(draw.context, locked);
}

std::span<const std::string_view> camera_not_implemented() noexcept {
    static constexpr std::string_view names[] = {
        "render_cycle_focus_unit",
        "render_clear_view_focus",
        "render_clamp_view_origin",
        "render_clamp_view_target",
        "render_set_view_or_target",
        "render_center_view_on_point",
        "render_chase_focus",
        "render_shake_view",
        "render_begin_mouse_look",
        "render_drag_mouse_look",
        "render_edge_scroll_view",
        "render_store_camera_preset",
        "render_restore_saved_view",
        "render_screen_outcode",
        "render_draw_cursor_path",
        "render_draw_weapon_overlay",
        "render_draw_range_ring",
        "render_draw_target_ring",
    };
    return names;
}

} // namespace oa::kingdoms::present::view
