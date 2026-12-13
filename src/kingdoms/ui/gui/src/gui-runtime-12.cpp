// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/room_lists.hpp"

#include "oa/kingdoms/ui/gui.hpp"

#include "oa/boneyards/routing.hpp"
#include "oa/boneyards/toolkit.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

template <class T>
T required(T service, const char* name) {
    if (!service) {
        not_implemented(name);
    }
    return service;
}

constexpr uint32_t static_bytes = 0x79;
constexpr int32_t slider_height = 20;
constexpr int32_t no_parent = 0;
constexpr uint8_t slider_disabled = 0;
constexpr int32_t bind_mode = 1;
constexpr int32_t range_adjust = 1;
constexpr int32_t space_byte = 32;
constexpr uint32_t decimal_base = 10;
constexpr char digit_zero = '0';
constexpr char digit_nine = '9';
constexpr char minus_sign = '-';

/// Drops one decimal integer at `position`. A sign without digits, or no digits, leaves it.
void discard_leading_integer(ControlText& text) {
    uint32_t index = text.position;
    if (index < text.size && text.bytes[index] == minus_sign) {
        index += 1u;
    }
    const uint32_t first_digit = index;
    while (index < text.size && text.bytes[index] >= digit_zero &&
           text.bytes[index] <= digit_nine) {
        index += 1u;
    }
    if (index != first_digit) {
        text.position = index;
    }
}

/// Writes `value` in decimal with a leading minus when it is negative, and no padding.
void append_decimal(ControlText& text, int32_t value) {
    const uint32_t start = text.size;
    uint32_t magnitude = value < 0 ? 0u - uint32_t(value) : uint32_t(value);
    do {
        append_control_byte(text, char(digit_zero + magnitude % decimal_base));
        magnitude /= decimal_base;
    } while (magnitude != 0u);
    if (value < 0) {
        append_control_byte(text, minus_sign);
    }
    const uint32_t count = text.size - start;
    for (uint32_t i = 0; i < count / 2u; ++i) {
        const uint32_t other = start + count - 1u - i;
        const char saved = text.bytes[start + i];
        text.bytes[start + i] = text.bytes[other];
        text.bytes[other] = saved;
    }
}

} // namespace

void append_control_byte(ControlText& text, char byte) {
    if (text.size == control_text_limit) {
        not_implemented("control text");
    }
    text.bytes[text.size] = byte;
    text.size += 1u;
}

void load_window_from_control(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
) {
    ControlText text{};
    const int32_t code = required(hooks.type_code, "control type code")(hooks.context, source);
    append_decimal(text, code);
    append_control_byte(text, char(space_byte));
    required(hooks.write_record, "control record")(hooks.context, source, text);
    discard_leading_integer(text);
    required(hooks.load_record, "control load")(hooks.context, destination, text);
}

void gui_load_chat_room_list(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
) {
    load_window_from_control(destination, source, hooks);
}

void gui_load_battle_list(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
) {
    load_window_from_control(destination, source, hooks);
}

void gui_load_locator_list(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
) {
    load_window_from_control(destination, source, hooks);
}

void gui_add_slider_child(uint32_t label, KingdomsListBox& list, const SliderChildHooks& hooks) {
    KingdomsStatic* slider =
        required(hooks.allocate, "slider storage")(hooks.context, static_bytes);
    if (slider != nullptr) {
        slider = required(hooks.construct, "static control")(hooks.context, *slider);
    }
    required(hooks.place, "place slider")(
        hooks.context,
        slider,
        list.window.left,
        list.window.top,
        list.window.width,
        slider_height,
        no_parent,
        slider_disabled
    );
    if (slider == nullptr) {
        not_implemented("slider");
    }
    required(hooks.bind, "bind slider")(hooks.context, *slider, label, bind_mode);
    required(hooks.attach, "attach slider")(hooks.context, list, *slider);
    const int32_t index = list.item_count - range_adjust;
    required(hooks.set_range, "slider range")(hooks.context, list, index);
    required(hooks.clamp, "clamp slider")(hooks.context, list);
}

bool dialog_class_name_is(const char* name) {
    return oa::boneyards::ops::is_class_named(name, oa::boneyards::class_name::dialog);
}

} // namespace oa::kingdoms::ui::gui
