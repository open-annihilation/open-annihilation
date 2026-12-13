// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The toolkit's shared bodies as plain calls over a desktop of Kingdoms
// window records (desktop_routing.hpp).

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

namespace oa::kingdoms::ui::gui {

namespace ops = oa::boneyards::ops;

namespace {

[[nodiscard]] ToolkitAccess access_of(const DesktopRecords& records) noexcept {
    return ToolkitAccess(records.store, records.hooks, records.desktop);
}

[[nodiscard]] KingdomsUiBlock* desk_of(const DesktopRecords& records) {
    return access_of(records).resolve<KingdomsUiBlock>(records.desktop);
}

} // namespace

WindowCodes window_codes() noexcept {
    const auto codes = toolkit_rules::dispatch_codes();
    WindowCodes made;
    made.key_down = codes.key_down;
    made.key_up = codes.key_up;
    made.mouse_move = codes.mouse_move;
    made.left_down = codes.left_down;
    made.left_up = codes.left_up;
    return made;
}

int32_t activated_code() noexcept {
    return toolkit_rules::activated_code;
}

bool route_desktop_message(const DesktopRecords& records, const WindowMessage& message) {
    return ops::desktop_route(
        desk_of(records), &message, ToolkitAccess::codes(), access_of(records)
    );
}

bool release_button(
    const DesktopRecords& records, KingdomsWindow& button, const WindowMessage& message
) {
    return ops::button_left_up(
        &button, &message, toolkit_rules::button_press_rule, access_of(records)
    );
}

void activate_button(const DesktopRecords& records, KingdomsWindow& button) {
    access_of(records).activate(&button);
}

void play_window_sound(const DesktopRecords& records, KingdomsWindow& window, int32_t index) {
    ops::window_play_sound(&window, index, access_of(records));
}

KingdomsWindow*
window_hit(const DesktopRecords& records, KingdomsWindow& window, int32_t x, int32_t y) {
    return ops::window_hit_test(&window, x, y, access_of(records));
}

KingdomsWindow*
window_child_at(const DesktopRecords& records, KingdomsWindow& window, int32_t x, int32_t y) {
    return ops::window_default_child_at(&window, x, y, access_of(records));
}

bool window_contains(const DesktopRecords& records, KingdomsWindow& window, int32_t x, int32_t y) {
    return ops::window_default_contains(&window, x, y, access_of(records));
}

KingdomsWindow* window_focus_target(
    const DesktopRecords& records, KingdomsWindow& window, KingdomsWindow* from, bool backwards
) {
    return ops::window_default_focus_target(
        &window, from, backwards, toolkit_rules::focus_parent_ask, access_of(records)
    );
}

KingdomsWindow* window_named(
    const DesktopRecords& records, KingdomsWindow& root, const char* name, const char* kind
) {
    return ops::window_find_named(&root, name, kind, access_of(records));
}

bool window_key_down(
    const DesktopRecords& records, KingdomsWindow& window, const WindowMessage& message
) {
    return ops::window_default_key_down(
        &window, &message, toolkit_rules::keys(), access_of(records)
    );
}

bool window_key_up(
    const DesktopRecords& records, KingdomsWindow& window, const WindowMessage& message
) {
    return ops::window_default_key_up(&window, &message, access_of(records));
}

KingdomsWindow* desktop_captured(const DesktopRecords& records) {
    return access_of(records).captured();
}

void desktop_capture(const DesktopRecords& records, KingdomsWindow* window) {
    if (window == nullptr)
        access_of(records).release_capture();
    else
        access_of(records).capture(window);
}

KingdomsWindow* desktop_hover(const DesktopRecords& records) {
    KingdomsUiBlock* desk = desk_of(records);
    return desk == nullptr ? nullptr : access_of(records).hover(desk);
}

} // namespace oa::kingdoms::ui::gui
