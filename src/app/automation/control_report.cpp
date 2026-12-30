// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The controls as the protocol writes them (control_report.hpp).
#include "control_report.hpp"

#include "device_push.hpp"

#include "oa/app/shell/canvas_placement.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::automation {
namespace {

/// Writes a rectangle as the protocol does: [x, y, width, height].
///
/// @param[in,out] json the JSON being written
/// @param x its left column
/// @param y its top row
/// @param width its width
/// @param height its height
void write_rect(JsonWriter& json, int32_t x, int32_t y, int32_t width, int32_t height) {
    json.begin_array();
    json.integer(x);
    json.integer(y);
    json.integer(width);
    json.integer(height);
    json.end_array();
}

/// Writes a control's rectangle in the window's own pixels: the one the
/// host gives, else the canvas rectangle placed through the window.
///
/// @param[in,out] json the JSON being written
/// @param placement where the window shows the canvas
/// @param control the control
void write_window_rect(
    JsonWriter& json, const WindowPlacement& placement, const AutomationControl& control
) {
    if (control.window_pixels) {
        write_rect(
            json, control.window_x, control.window_y, control.window_width, control.window_height
        );
        return;
    }
    float left = 0.0F;
    float top = 0.0F;
    float right = 0.0F;
    float bottom = 0.0F;
    if (!canvas_to_window(
            placement, static_cast<float>(control.x), static_cast<float>(control.y), left, top
        ) ||
        !canvas_to_window(
            placement,
            static_cast<float>(control.x + control.width),
            static_cast<float>(control.y + control.height),
            right,
            bottom
        )) {
        json.null();
        return;
    }
    const auto pixel = [&placement](float coordinate) {
        return static_cast<int32_t>(std::lround(coordinate * placement.density));
    };
    write_rect(
        json, pixel(left), pixel(top), pixel(right) - pixel(left), pixel(bottom) - pixel(top)
    );
}

} // namespace

std::string_view control_kind_name(AutomationControlKind kind) noexcept {
    switch (kind) {
    case AutomationControlKind::button:
        return "button";
    case AutomationControlKind::check_box:
        return "check box";
    case AutomationControlKind::list:
        return "list";
    case AutomationControlKind::text_field:
        return "text field";
    case AutomationControlKind::slider:
        return "slider";
    case AutomationControlKind::label:
        return "label";
    case AutomationControlKind::area:
        return "area";
    case AutomationControlKind::image:
        return "image";
    }
    return "button";
}

void write_control_access(JsonWriter& json, const AutomationControl& control) {
    json.key("role");
    json.string(control_role_name(control.role));
    json.key("label");
    json.string(control.label);
    if (!control.description.empty()) {
        json.key("description");
        json.string(control.description);
    }
    if (!control.value_text.empty()) {
        json.key("value_text");
        json.string(control.value_text);
    }
    if (control.has_value) {
        json.key("value");
        json.integer(control.value);
    }
    if (control.has_range) {
        json.key("min");
        json.integer(control.range_least);
        json.key("max");
        json.integer(control.range_most);
        json.key("step");
        json.integer(control.step);
    }
    if (control.place > 0) {
        json.key("position");
        json.integer(control.place);
    }
    if (control.set_size > 0) {
        json.key("set_size");
        json.integer(control.set_size);
    }
    if (!control.shortcut.empty()) {
        json.key("shortcut");
        json.string(control.shortcut);
    }
    if (control.live != AutomationLive::off) {
        json.key("live");
        json.string(live_name(control.live));
    }
    json.key("hidden");
    json.boolean(control.hidden);
    json.key("expanded");
    json.boolean(control.expanded);
    json.key("pressed");
    json.boolean(control.pressed);
    json.key("modal");
    json.boolean(control.modal);
    // A list already wrote its integer selected. The boolean is the other controls'.
    if (control.kind != AutomationControlKind::list) {
        json.key("selected");
        json.boolean(control.chosen);
    }
}

void write_dialogs_and_focus(JsonWriter& json, const std::vector<AutomationControl>& controls) {
    const AutomationControl* focused = nullptr;
    for (const AutomationControl& control : controls) {
        // A hidden control stays in the tree. The focus the screen names is
        // the first one that is shown, so a kit screen's control wins over a
        // hidden control underneath it.
        if (!control.focused || control.hidden || focused != nullptr)
            continue;
        focused = &control;
    }
    // The family's ring can sit on a control the strip covers. When nothing
    // shown is focused, name the first hidden control whose ring is drawn.
    // At open that flag is clear, so the screen still names nothing.
    if (focused == nullptr) {
        for (const AutomationControl& control : controls) {
            if (!control.focused || !control.hidden || !control.focus_shown)
                continue;
            focused = &control;
            break;
        }
    }
    json.key("dialogs");
    json.begin_array();
    for (const std::string& dialog : dialog_names(controls))
        json.string(dialog);
    json.end_array();
    json.key("focused");
    if (focused != nullptr)
        json.string(focused->name);
    else
        json.null();
    json.key("focus_shown");
    json.boolean(focused != nullptr && focused->focus_shown);
}

void answer_controls(Endpoint& endpoint, const Request& request, Answer& answer) {
    const ServedGameHooks& game = endpoint.game();
    const std::string shown = game.screen(game.context);
    if (const Json* screen = request.fields.find("screen");
        screen != nullptr && screen->type() != JsonType::null) {
        if (screen->string() == nullptr) {
            answer.refuse("bad_request", "screen names a screen", "screen");
            return;
        }
        if (*screen->string() != shown) {
            answer.refuse(
                "screen_changed", "the screen is " + shown + ", not " + *screen->string()
            );
            return;
        }
    }
    std::vector<AutomationControl> controls;
    game.controls(game.context, controls);
    const WindowPlacement placement = placement_in(game.window(game.context));
    JsonWriter& json = answer.json;
    json.key("screen");
    json.string(shown);
    json.key("controls");
    json.begin_array();
    for (const AutomationControl& control : controls) {
        json.begin_object();
        json.key("name");
        json.string(control.name);
        json.key("kind");
        json.string(control_kind_name(control.kind));
        json.key("dialog");
        if (control.dialog.empty())
            json.null();
        else
            json.string(control.dialog);
        json.key("window");
        if (control.window.empty())
            json.null();
        else
            json.string(control.window);
        json.key("rect");
        write_rect(json, control.x, control.y, control.width, control.height);
        json.key("window_rect");
        write_window_rect(json, placement, control);
        json.key("enabled");
        json.boolean(control.enabled);
        json.key("visible");
        json.boolean(control.visible);
        json.key("text");
        if (control.masked)
            json.string("");
        else
            json.string(control.text);
        if (control.masked) {
            json.key("length");
            json.integer(control.text_length);
        }
        json.key("focused");
        json.boolean(control.focused);
        if (control.kind == AutomationControlKind::check_box) {
            json.key("checked");
            json.boolean(control.checked);
        }
        if (control.kind == AutomationControlKind::list) {
            json.key("items");
            json.begin_array();
            for (const std::string& item : control.items)
                json.string(item);
            json.end_array();
            if (!control.item_keys.empty() && control.item_keys.size() == control.items.size()) {
                json.key("item_keys");
                json.begin_array();
                for (const std::string& key : control.item_keys)
                    json.string(key);
                json.end_array();
            }
            json.key("first_visible");
            json.integer(control.first_visible);
            json.key("rows");
            json.integer(control.rows);
            json.key("row_height");
            json.integer(control.row_height);
            json.key("selected");
            json.integer(control.selected);
            // Empty when every row fits, or the list has no scroll bar.
            // A multiplayer list names its bar's arrows.
            json.key("scroll_up");
            if (control.scroll_up.empty())
                json.null();
            else
                json.string(control.scroll_up);
            json.key("scroll_down");
            if (control.scroll_down.empty())
                json.null();
            else
                json.string(control.scroll_down);
        }
        write_control_access(json, control);
        json.end_object();
    }
    json.end_array();
}

} // namespace oa::app::automation
