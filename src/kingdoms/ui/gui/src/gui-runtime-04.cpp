// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/chat_popup.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/ui/gui.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

namespace oa::kingdoms::ui::gui {
namespace {

using oa::base::game_math::truncate_low32;

constexpr float expired = 0.0f;
constexpr float lower_edge = -500.0f;
constexpr float upper_edge = 900.0f;
constexpr int32_t first_mode = 1;
constexpr int32_t second_mode = 2;
constexpr int32_t third_mode = 3;
constexpr int32_t requested_state = 2;
constexpr uint32_t timed_ticks = 100;
constexpr uint32_t horizontal_gap = 30;
constexpr uint32_t vertical_gap = 50;
constexpr uint32_t text_inset = 20;
constexpr uint32_t row_height = 18;
constexpr uint32_t list_padding = 5;
constexpr uint32_t right_above = 0;
constexpr uint32_t left_above = 1;
constexpr uint32_t right_below = 2;
constexpr uint32_t left_below = 3;
constexpr uint32_t texture_height = 10;
constexpr uint32_t texture_width = 9;
constexpr uint32_t surface_kind = 2;
constexpr uint16_t background_pixel = 0x8000;
constexpr uint16_t border_pixel = 0xb148;
constexpr int32_t default_font = -1;

/// Reports the first missing service at the point where the screen needs it.
template <class T>
T required(T service, const char* name) {
    if (!service) {
        not_implemented(name);
    }
    return service;
}

/// Visits the lines in forward order, following each link after its line has been processed.
template <class Visit>
void visit_lines(const LineDisplay& display, const PopupHooks& hooks, Visit visit) {
    const auto node = required(hooks.node, "line node");
    oa_ref32 position = node(hooks.context, display.head).next;
    while (position != display.head) {
        const LineNode& link = node(hooks.context, position);
        visit(required(hooks.line, "moving line")(hooks.context, link.line));
        position = link.next;
    }
}

/// Expired timers store positive zero even for a negative zero result. Keep unordered times.
double timer_left(double ticks) {
    return std::signbit(ticks) && !std::isnan(ticks) ? expired : ticks;
}

/// Limits only the edge in the direction of travel. A stationary line uses the lower edge.
float stepped(float position, float step) {
    const double sum = double(step) + position;
    if (step > expired) {
        return std::isnan(sum) ? upper_edge : float(std::min(sum, double(upper_edge)));
    }
    return float(std::max(sum, double(lower_edge)));
}

/// Gets the control currently assigned to a line's mode.
KingdomsWindow& control(const PopupHooks& hooks, oa_ref32 id) {
    return required(hooks.window, "window")(hooks.context, id);
}

/// Acquires the current desktop lock.
void enter_desktop(const PopupHooks& hooks) {
    const auto lock = required(hooks.desktop_lock, "desktop lock")(hooks.context);
    required(hooks.enter, "enter desktop")(hooks.context, lock);
}

/// Releases one level of the current desktop lock.
void leave_desktop(const PopupHooks& hooks) {
    const auto lock = required(hooks.desktop_lock, "desktop lock")(hooks.context);
    required(hooks.leave, "leave desktop")(hooks.context, lock);
}

/// Returns the desktop width in pixels.
int32_t desktop_width(const PopupHooks& hooks) {
    return required(hooks.width, "desktop width")(hooks.context);
}

/// Returns the desktop height in pixels.
int32_t desktop_height(const PopupHooks& hooks) {
    return required(hooks.height, "desktop height")(hooks.context);
}

/// Paints the selected control after clipping its width and truncating its position toward zero.
void paint_line(const LineDisplay& display, const MovingLine& line, const PopupHooks& hooks) {
    if (line.remaining == expired || std::isnan(line.remaining)) {
        return;
    }
    const auto paint = [&](auto slot, bool resize) {
        if (resize) {
            const auto width = truncate_low32(double(desktop_width(hooks)) - line.x);
            required(hooks.set_width, "set width")(hooks.context, control(hooks, slot()), width);
        }
        const auto y = truncate_low32(line.y);
        const auto x = truncate_low32(line.x);
        required(hooks.move, "move")(hooks.context, control(hooks, slot()), x, y);
        required(hooks.draw, "draw")(hooks.context, control(hooks, slot()));
    };
    switch (line.mode) {
    case first_mode: {
        const float right = float(double(control(hooks, display.first).width) + line.x);
        paint([&] { return display.first; }, !(desktop_width(hooks) >= double(right)));
        break;
    }
    case second_mode:
        paint([&] { return display.second; }, true);
        break;
    case third_mode:
        paint([&] { return display.third; }, true);
        break;
    }
}

/// Initializes a white vertex without disturbing the highlight channel.
void set_vertex(PopupVertex& vertex, float x, float y) {
    vertex.x = x;
    vertex.y = y;
    vertex.z = 0.0f;
    vertex.reciprocal_w = 1.0f;
    vertex.colour = UINT32_MAX;
    vertex.u = x;
    vertex.v = y;
}

/// Creates both textures from the same temporary pixel buffer, querying each size anew.
std::unique_ptr<uint16_t[]>
make_surfaces(HelpPopup& popup, oa_ref32 renderer, const PopupHooks& hooks) {
    popup.background = 0;
    const auto property = required(hooks.property, "renderer property");
    const auto height = property(hooks.context, renderer, texture_height);
    const auto width = property(hooks.context, renderer, texture_width);
    const auto count = int32_t(height * width);
    const auto size = size_t(std::max(count, 0));
    auto buffer = std::make_unique_for_overwrite<uint16_t[]>(size);
    const std::span pixels(buffer.get(), size);
    const auto create = [&](uint16_t pixel) {
        std::fill(pixels.begin(), pixels.end(), pixel);
        const auto rows = property(hooks.context, renderer, texture_height);
        const auto columns = property(hooks.context, renderer, texture_width);
        return required(hooks.surface, "create surface")(
            hooks.context, renderer, surface_kind, columns, rows, pixels, 0, 0
        );
    };
    popup.background = create(background_pixel);
    popup.border = 0;
    popup.border = create(border_pixel);
    return buffer;
}

/// Attaches the list and its named slider before loading and wrapping the text.
KingdomsListBox& make_list(
    HelpPopup& popup,
    PopupChildren children,
    const char* text,
    uint32_t width,
    const PopupHooks& hooks
) {
    auto* list = children.list
                     ? required(hooks.init_list, "init list")(hooks.context, *children.list)
                     : nullptr;
    popup.list = list ? children.list_id : oa_ref32{};
    required(hooks.place_list, "place list")(
        hooks.context, list, 0, 0, int32_t(width), 0, popup.window, 1
    );
    auto* slider = children.slider
                       ? required(hooks.init_slider, "init slider")(hooks.context, *children.slider)
                       : nullptr;
    required(hooks.place_slider, "place slider")(
        hooks.context, slider, "slider", 0, 0, 0, 0, list, 0
    );
    required(list, "popup list")->hide_slider_only = 1;
    required(hooks.load_dialog, "load dialog")(hooks.context, popup.window, "RC1Line.gui");
    required(hooks.wrap, "wrap text")(
        hooks.context,
        text,
        width - text_inset,
        *list,
        0,
        "B_Times New Roman (100).gaf",
        default_font
    );
    return *list;
}

/// Sets the anchor and initial size before applying the timed popup's centred placement.
void place_popup(
    HelpPopup& popup, int32_t x, int32_t y, uint32_t width, uint32_t height, const PopupHooks& hooks
) {
    desktop_height(hooks);
    const bool right = uint32_t(x) + horizontal_gap + width < uint32_t(desktop_width(hooks));
    const auto top = int32_t(uint32_t(y) - vertical_gap);
    const bool above = top > 0;
    popup.corner = right ? (above ? right_above : right_below) : (above ? left_above : left_below);
    popup.target_x =
        int32_t(right ? uint32_t(x) + horizontal_gap : uint32_t(x) - width - horizontal_gap);
    popup.target_y = above ? top : int32_t(uint32_t(y) + vertical_gap);
    popup.window.left = x;
    popup.window.top = y;
    required(hooks.set_height, "set height")(hooks.context, popup.window, int32_t(height));
    required(hooks.set_width, "set width")(hooks.context, popup.window, int32_t(width));
    popup.origin_x = x;
    popup.origin_y = y;
    popup.fade = 0.0f;
    popup.scale = 0.0f;
    if (popup.ticks != 0) {
        popup.corner = left_above;
        popup.target_y = int32_t(uint32_t(y) - (height >> 1));
        popup.target_x = int32_t(uint32_t(x) - (width >> 1));
        popup.scale = 1.0f;
        popup.fade = 1.0f;
    }
}

} // namespace

void advance_moving_lines(const LineDisplay& display, float elapsed, const PopupHooks& hooks) {
    if (!display.enabled) {
        return;
    }
    visit_lines(display, hooks, [elapsed](MovingLine& line) {
        const auto before = truncate_low32(line.remaining);
        line.remaining = float(timer_left(double(line.remaining) - elapsed));
        const double waiting = timer_left(double(line.delay) - elapsed);
        line.delay = float(waiting);
        if (before != truncate_low32(line.remaining) && !(waiting > expired)) {
            line.x = stepped(line.x, line.step_x);
            line.y = stepped(line.y, line.step_y);
        }
    });
}

void draw_moving_lines(const LineDisplay& display, float elapsed, const PopupHooks& hooks) {
    if (!display.enabled) {
        return;
    }
    advance_moving_lines(display, elapsed, hooks);
    enter_desktop(hooks);
    visit_lines(display, hooks, [&](const MovingLine& line) { paint_line(display, line, hooks); });
    leave_desktop(hooks);
}

HelpPopup* gui_load_chat_line(
    HelpPopup& popup,
    const char* text,
    int32_t x,
    int32_t y,
    uint32_t width,
    uint8_t forward_click,
    uint8_t timed,
    oa_ref32 calls,
    PopupChildren children,
    const PopupHooks& hooks
) {
    required(hooks.dialog, "init dialog")(hooks.context, popup.window, 0, 1, 1);
    popup.window.calls = calls;
    popup.ticks = timed ? timed_ticks : 0;
    set_vertex(popup.vertices[0], 0.0f, 0.0f);
    set_vertex(popup.vertices[1], 1.0f, 0.0f);
    set_vertex(popup.vertices[2], 1.0f, 1.0f);
    set_vertex(popup.vertices[3], 0.0f, 1.0f);
    popup.forward_click = forward_click;
    const auto graphics = required(hooks.graphics_lock, "graphics lock");
    const auto renderer =
        required(hooks.acquire, "acquire renderer")(hooks.context, graphics(hooks.context));
    {
        auto pixels = make_surfaces(popup, renderer, hooks);
        auto& list = make_list(popup, children, text, width, hooks);
        const uint32_t height = uint32_t(list.item_count) * row_height + list_padding;
        enter_desktop(hooks);
        place_popup(popup, x, y, width, height, hooks);
        required(hooks.move, "move")(hooks.context, list.window, popup.target_x, popup.target_y);
        required(hooks.set_height, "set height")(hooks.context, list.window, int32_t(height));
        required(hooks.layout, "list layout")(hooks.context, list);
        if (!required(hooks.captured, "captured window")(hooks.context) || !popup.ticks) {
            required(hooks.capture, "set capture")(hooks.context, popup.window);
        }
        popup.visible = 1;
        popup.dismissible = 0;
        leave_desktop(hooks);
    }
    required(hooks.release, "release renderer")(hooks.context, graphics(hooks.context));
    return &popup;
}

void draw_console_backdrop(
    KingdomsDialog& dialog, oa_ref32 child, int32_t brush, const PopupHooks& hooks
) {
    control(hooks, child).enabled = 1;
    required(hooks.draw, "draw")(hooks.context, control(hooks, child));
    const auto height = desktop_height(hooks);
    const auto width = desktop_width(hooks);
    required(hooks.fill, "fill rectangle")(hooks.context, 0, 0, width, height, brush);
    control(hooks, child).enabled = 0;
    required(hooks.draw_dialog, "draw dialog")(hooks.context, dialog);
}

void draw_registration_console(RegistrationConsole& console, const PopupHooks& hooks) {
    draw_console_backdrop(console.window, console.child, console.brush, hooks);
}

void draw_update_console(UpdateConsole& console, const PopupHooks& hooks) {
    draw_console_backdrop(console.window, console.child, console.brush, hooks);
}

void gui_disable_pane_whisper_icon(const PaneControls& pane, const PopupHooks& hooks) {
    required(hooks.set_value, "set value")(
        hooks.context, control(hooks, pane.control), requested_state
    );
}

} // namespace oa::kingdoms::ui::gui
