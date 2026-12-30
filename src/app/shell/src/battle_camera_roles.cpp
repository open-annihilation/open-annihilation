// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which button holds each pointer role for the bindings in use. The battle
// asks here instead of naming the left, right or middle button. The scheme's
// stock chords stand in until a layout has been taken, and whenever a role
// kept no chord of its own, but for Pan view, zoom and the minimap's
// roles, which answer nothing once unbound.
#include "oa/app/shell/battle_camera.hpp"

#include "oa/app/shell/battle_camera_state.hpp"
#include "oa/app/shell/camera_inversion.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/layout.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace oa::app {

namespace keys = ui::key_bindings;

namespace {

/// The roles a battle asks, in the order the role table stores them.
constexpr std::array<std::string_view, BattleCamera::State::role_count> kRoleNames{
    "pointer.select",
    "pointer.command",
    "pointer.select-type",
    "pointer.pan",
    "pointer.mouse-look",
    "pointer.minimap-jump",
    "pointer.minimap-scroll",
    "build.add",
    "build.remove",
    "pointer.camera-orbit",
    "pointer.camera-pan",
    "camera.zoom-in",
    "camera.zoom-out",
    "build.move-queued-site",
    "pointer.select-type-on-screen",
    "megamap.jump",
};

/// Returns a role's place in the table, or role_count for a role it does not hold.
constexpr std::size_t role_slot(std::string_view role) noexcept {
    std::size_t slot = 0;
    while (slot < kRoleNames.size() && kRoleNames[slot] != role)
        ++slot;
    return slot;
}

constexpr std::size_t kPan = role_slot("pointer.pan");
constexpr std::size_t kMinimapJump = role_slot("pointer.minimap-jump");
constexpr std::size_t kMinimapScroll = role_slot("pointer.minimap-scroll");
constexpr std::size_t kCameraOrbit = role_slot("pointer.camera-orbit");
constexpr std::size_t kCameraPan = role_slot("pointer.camera-pan");
constexpr std::size_t kZoomIn = role_slot("camera.zoom-in");
constexpr std::size_t kZoomOut = role_slot("camera.zoom-out");
constexpr std::size_t kSelectTypeOnScreen = role_slot("pointer.select-type-on-screen");
constexpr std::size_t kMegamapJump = role_slot("megamap.jump");

// The buttons as chords number them.
constexpr uint8_t kLeft = 1;
constexpr uint8_t kRight = 2;
constexpr uint8_t kMiddle = 3;

constexpr uint8_t kMouse = static_cast<uint8_t>(keys::TriggerKind::mouse);
constexpr uint8_t kWheel = static_cast<uint8_t>(keys::TriggerKind::wheel);
constexpr uint8_t kPress = static_cast<uint8_t>(keys::Gesture::press);
constexpr uint8_t kDouble = static_cast<uint8_t>(keys::Gesture::double_press);

using RoleChord = BattleCamera::State::RoleChord;

constexpr RoleChord press(uint8_t button, uint8_t modifiers = 0, uint8_t gesture = kPress) {
    return {modifiers, button, 0, kMouse, gesture};
}

constexpr RoleChord turn(int8_t way) {
    return {0, 0, way, kWheel, kPress};
}

} // namespace

/// The chords one role answers.
struct BattleCamera::Chords {
    std::array<RoleChord, State::role_chord_limit> all{};
    uint8_t count{};

    void add(const RoleChord& chord) { all[count++] = chord; }

    [[nodiscard]] const RoleChord* begin() const { return all.data(); }

    [[nodiscard]] const RoleChord* end() const { return all.data() + count; }
};

void BattleCamera::use_layout(const keys::Resolved& resolved, const keys::Platform& platform) {
    state_->platform = platform;
    State::RoleTable& roles = state_->roles;
    roles = {};
    for (const keys::Bound& bound : resolved.actions) {
        const std::size_t slot = role_slot(bound.id);
        if (slot == State::role_count)
            continue;
        uint8_t count = 0;
        for (const keys::BoundChord& item : bound.chords) {
            const keys::Chord& chord = item.chord;
            if (count == State::role_chord_limit)
                break;
            if (chord.kind != keys::TriggerKind::mouse && chord.kind != keys::TriggerKind::wheel)
                continue;
            roles.chords[slot][count] = {
                chord.modifiers,
                chord.button,
                chord.wheel,
                static_cast<uint8_t>(chord.kind),
                static_cast<uint8_t>(chord.gesture)
            };
            ++count;
        }
        roles.counts[slot] = count;
    }
    roles.ready = true;
}

bool BattleCamera::unbound(std::size_t role) const {
    return state_->roles.ready && state_->roles.counts[role] == 0;
}

BattleCamera::Chords BattleCamera::chords_of(std::size_t role) const {
    Chords chords;
    if (role == State::role_count)
        return chords;
    const State::RoleTable& roles = state_->roles;
    if (roles.ready && roles.counts[role] > 0) {
        chords.all = roles.chords[role];
        chords.count = roles.counts[role];
        return chords;
    }
    // The scheme's stock chords. The left-click scheme gives orders with the
    // left button, and its minimap moves the view with the other one.
    const bool left_click = state_->settings.left_click_orders;
    const std::string_view name = kRoleNames[role];
    if (name == "pointer.command") {
        chords.add(press(left_click ? kLeft : kRight));
    } else if (name == "pointer.select-type") {
        chords.add(press(kLeft, 0, kDouble));
    } else if (role == kPan) {
        if (!unbound(role))
            chords.add(press(kMiddle));
    } else if (name == "pointer.mouse-look") {
        chords.add(press(kRight, keys::ctrl));
    } else if (role == kMinimapJump || role == kMinimapScroll) {
        chords.add(press(left_click ? kRight : kLeft));
    } else if (name == "build.remove") {
        chords.add(press(kRight));
    } else if (role == kCameraOrbit) {
        chords.add(press(kLeft, keys::alt));
        chords.add(press(kMiddle, keys::alt));
    } else if (role == kCameraPan) {
        chords.add(press(kLeft, static_cast<uint8_t>(keys::alt | keys::shift)));
    } else if (role == kZoomIn) {
        chords.add(turn(1));
    } else if (role == kZoomOut) {
        chords.add(turn(-1));
    } else if (name == "build.move-queued-site") {
        chords.add(press(kLeft, keys::shift));
    } else if (role == kSelectTypeOnScreen || role == kMegamapJump) {
        // The scheme has no stock chord for either.
        return chords;
    } else { // pointer.select and build.add
        chords.add(press(kLeft));
    }
    return chords;
}

bool BattleCamera::modifiers_match(uint8_t chord, uint8_t held) const {
    uint8_t need = chord;
    if ((need & keys::primary) != 0) {
        const uint8_t key = state_->platform.primary_is_meta ? keys::meta : keys::ctrl;
        need = static_cast<uint8_t>((need & ~keys::primary) | key);
    }
    // More modifiers than the chord names are allowed.
    return (need & static_cast<uint8_t>(~held)) == 0;
}

uint8_t BattleCamera::role_button(std::string_view role) const {
    uint8_t doubled = 0;
    for (const RoleChord& chord : chords_of(role_slot(role))) {
        if (chord.kind != kMouse || chord.button == 0)
            continue;
        if (chord.gesture != kDouble)
            return chord.button;
        doubled = chord.button;
    }
    return doubled;
}

bool BattleCamera::role_modifiers_held(std::string_view role, uint8_t modifiers) const {
    const Chords chords = chords_of(role_slot(role));
    return std::any_of(chords.begin(), chords.end(), [&](const RoleChord& chord) {
        return chord.kind == kMouse && modifiers_match(chord.modifiers, modifiers);
    });
}

int BattleCamera::press_modifiers(
    std::size_t role, uint8_t button, uint8_t modifiers, uint8_t clicks
) const {
    int most = -1;
    for (const RoleChord& chord : chords_of(role)) {
        const bool gesture = chord.gesture == kPress || (chord.gesture == kDouble && clicks >= 2);
        if (chord.kind == kMouse && gesture && chord.button == button &&
            modifiers_match(chord.modifiers, modifiers))
            most = std::max(most, std::popcount(chord.modifiers));
    }
    return most;
}

int BattleCamera::role_press(
    std::string_view role, uint8_t button, uint8_t modifiers, uint8_t clicks
) const {
    const std::size_t slot = role_slot(role);
    if (slot == State::role_count || unbound(slot))
        return -1;
    return press_modifiers(slot, button, modifiers, clicks);
}

MinimapRole BattleCamera::minimap_role(uint8_t button, uint8_t modifiers) const {
    // The chord naming the most modifiers wins, and the scroll keeps a chord
    // it shares with the jump: its press jumps as well.
    const auto named = [&](std::size_t role) {
        return unbound(role) ? -1 : press_modifiers(role, button, modifiers);
    };
    const int scroll = named(kMinimapScroll);
    const int jump = named(kMinimapJump);
    if (jump > scroll)
        return MinimapRole::jump;
    return scroll >= 0 ? MinimapRole::scroll : MinimapRole::none;
}

BattleCamera::Drag BattleCamera::drag_for(uint8_t button, uint8_t modifiers) const {
    const int orbit = press_modifiers(kCameraOrbit, button, modifiers);
    const int pan = press_modifiers(kCameraPan, button, modifiers);
    if (pan > orbit)
        return Drag::pan;
    if (orbit >= 0)
        return Drag::orbit;
    // A plain pan is the pan role's button. It pans the turned view only
    // while Middle-click pans is on; the flat view's middle pan is separate.
    if (shows_turn() && state_->settings.middle_click_pan &&
        press_modifiers(kPan, button, modifiers) >= 0)
        return Drag::pan;
    return Drag::none;
}

float BattleCamera::zoom_amount(float amount, uint8_t modifiers) const {
    if (!std::isfinite(amount) || amount == 0.0F)
        return 0.0F;
    const auto way = static_cast<int8_t>(amount > 0.0F ? 1 : -1);
    const auto answers = [&](std::size_t role) {
        if (unbound(role))
            return false;
        const Chords chords = chords_of(role);
        return std::any_of(chords.begin(), chords.end(), [&](const RoleChord& chord) {
            return chord.kind == kWheel && chord.wheel == way &&
                   modifiers_match(chord.modifiers, modifiers);
        });
    };
    const bool zoom_in = answers(kZoomIn);
    const bool zoom_out = answers(kZoomOut);
    // A turn neither zoom's chord answers zooms not at all, as a turn no
    // chord of another action answers does nothing.
    if (!zoom_in && !zoom_out)
        return 0.0F;
    if (zoom_in != zoom_out)
        amount = zoom_in ? std::fabs(amount) : -std::fabs(amount);
    return camera_inversion::wheel_zoom(amount, {.zoom = state_->settings.invert_zoom});
}

} // namespace oa::app
