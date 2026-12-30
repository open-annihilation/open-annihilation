// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every place, in order, of Kingdoms' tablet, phone and pad screens on the
// shared touch HUD, in both hands, clear of the build buttons; the order
// ring, the shared pad map, a finger's gestures, the sheets, and what the
// overlay asks the battle to do.
#include "oa/kingdoms/ui/touch.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/pad_controls.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <optional>
#include <span>
#include <vector>

namespace {

namespace hud = oa::ui::touch_hud;
namespace pad = oa::ui::pad_controls;
using oa::kingdoms::ui::touch::Decision;
using oa::kingdoms::ui::touch::Effect;
using oa::kingdoms::ui::touch::Mark;
using oa::kingdoms::ui::touch::Overlay;
using oa::kingdoms::ui::touch::Step;
using oa::kingdoms::ui::touch::View;

const hud::ControlRect* find(const hud::Frame& frame, hud::Control control, uint8_t index = 0) {
    for (uint8_t at = 0; at < frame.control_count; ++at) {
        const hud::ControlRect& laid = frame.controls[at];
        const bool indexed =
            control == hud::Control::group_chip || control == hud::Control::order_slot;
        if (laid.control == control && (!indexed || laid.index == index))
            return &laid;
    }
    return nullptr;
}

void expect_rect(const hud::Rect& rect, int x, int y, int w, int h) {
    OA_CHECK(rect.x == x);
    OA_CHECK(rect.y == y);
    OA_CHECK(rect.width == w);
    OA_CHECK(rect.height == h);
}

/// The hold delay these presses are timed by, in milliseconds.
constexpr uint32_t delay = 350;
/// The row of the bottom bar's top at 480 rows, and the height of a row of build buttons.
constexpr int bar_top = 431;
constexpr int build_row = 48;

Overlay laid(int width, int height, bool finger, bool pad_on, bool left = false) {
    Overlay overlay{};
    const View view{
        .width = width,
        .height = height,
        .left_handed = left,
        .finger = finger,
        .pad = pad_on,
        .faction = "veringame"
    };
    oa::kingdoms::ui::touch::refresh(overlay, view);
    return overlay;
}

/// Returns what the game lays a phone's battle out on: an 852 by 393 window's frame, whose
/// shorter side is as long as a tablet's.
View phone_view(bool left = false) {
    return {
        .width = 1040,
        .height = 480,
        .left_handed = left,
        .finger = true,
        .faction = "veringame",
        .phone = true
    };
}

Overlay laid_phone(bool left = false) {
    Overlay overlay{};
    oa::kingdoms::ui::touch::refresh(overlay, phone_view(left));
    return overlay;
}

/// One control an overlay must hold: its place in the window and the text drawn on it.
struct Place {
    hud::Control control{hud::Control::none};
    uint8_t index{};
    hud::Rect at{};
    const char* label{}; ///< null where the battle chooses the text: BUILD or ORDERS
};

// The places are the flow map's, in its order, less INFO and SELECT, which the overlay leaves
// out. A place grows with the window from the 640 by 480 canvas by truncation, at most twice, and
// a column of 400 or more keeps its distance from the right edge.

/// The tablet screen in a 640 by 480 window, at 1000 thousandths.
constexpr std::array<Place, 12> tablet_places{{
    {hud::Control::menu, 0, {8, 8, 56, 28}, "MENU"},
    {hud::Control::pause, 0, {8, 40, 56, 28}, "PAUSE"},
    {hud::Control::speed, 0, {8, 72, 56, 28}, "SPEED"},
    {hud::Control::chat, 0, {8, 104, 56, 28}, "CHAT"},
    {hud::Control::centre, 0, {8, 136, 56, 28}, "MONARCH"},
    {hud::Control::follow, 0, {8, 168, 56, 28}, "FOLLOW"},
    {hud::Control::next_unit, 0, {8, 200, 56, 28}, "NEXT"},
    {hud::Control::times_five, 0, {448, 255, 56, 28}, "x5"},
    {hud::Control::clear, 0, {448, 287, 56, 28}, "CLEAR"},
    {hud::Control::add, 0, {448, 319, 56, 28}, "ADD"},
    {hud::Control::queue, 0, {448, 351, 56, 28}, "QUEUE"},
    {hud::Control::group_store, 0, {72, 351, 56, 28}, "STORE"},
}};
/// The tablet screen in a 640 by 480 window, left-handed, at 1000 thousandths.
constexpr std::array<Place, 12> tablet_left_places{{
    {hud::Control::menu, 0, {448, 8, 56, 28}, "MENU"},
    {hud::Control::pause, 0, {448, 40, 56, 28}, "PAUSE"},
    {hud::Control::speed, 0, {448, 72, 56, 28}, "SPEED"},
    {hud::Control::chat, 0, {448, 104, 56, 28}, "CHAT"},
    {hud::Control::centre, 0, {448, 136, 56, 28}, "MONARCH"},
    {hud::Control::follow, 0, {448, 168, 56, 28}, "FOLLOW"},
    {hud::Control::next_unit, 0, {448, 200, 56, 28}, "NEXT"},
    {hud::Control::times_five, 0, {8, 255, 56, 28}, "x5"},
    {hud::Control::clear, 0, {8, 287, 56, 28}, "CLEAR"},
    {hud::Control::add, 0, {8, 319, 56, 28}, "ADD"},
    {hud::Control::queue, 0, {8, 351, 56, 28}, "QUEUE"},
    {hud::Control::group_store, 0, {384, 351, 56, 28}, "STORE"},
}};
/// The tablet screen in a 1920 by 1080 window, at 2000 thousandths.
constexpr std::array<Place, 12> tablet_wide_places{{
    {hud::Control::menu, 0, {16, 16, 112, 56}, "MENU"},
    {hud::Control::pause, 0, {16, 80, 112, 56}, "PAUSE"},
    {hud::Control::speed, 0, {16, 144, 112, 56}, "SPEED"},
    {hud::Control::chat, 0, {16, 208, 112, 56}, "CHAT"},
    {hud::Control::centre, 0, {16, 272, 112, 56}, "MONARCH"},
    {hud::Control::follow, 0, {16, 336, 112, 56}, "FOLLOW"},
    {hud::Control::next_unit, 0, {16, 400, 112, 56}, "NEXT"},
    {hud::Control::times_five, 0, {1536, 510, 112, 56}, "x5"},
    {hud::Control::clear, 0, {1536, 574, 112, 56}, "CLEAR"},
    {hud::Control::add, 0, {1536, 638, 112, 56}, "ADD"},
    {hud::Control::queue, 0, {1536, 702, 112, 56}, "QUEUE"},
    {hud::Control::group_store, 0, {144, 702, 112, 56}, "STORE"},
}};
/// The phone screen in the frame of an 852 by 393 window, at 1000 thousandths.
constexpr std::array<Place, 13> phone_places{{
    {hud::Control::queue, 0, {820, 196, 84, 42}, "QUEUE"},
    {hud::Control::add, 0, {820, 243, 84, 42}, "ADD"},
    {hud::Control::clear, 0, {820, 290, 84, 42}, "CLEAR"},
    {hud::Control::order_slot, 0, {8, 8, 64, 42}, "MOVE"},
    {hud::Control::order_slot, 1, {8, 55, 64, 42}, "ATTACK"},
    {hud::Control::order_slot, 2, {8, 102, 64, 42}, "PATROL"},
    {hud::Control::order_slot, 3, {8, 149, 64, 42}, "GUARD"},
    {hud::Control::order_slot, 4, {8, 196, 64, 42}, "STOP"},
    {hud::Control::order_slot, 5, {8, 243, 64, 42}, "HEAL"},
    {hud::Control::more, 0, {8, 290, 64, 42}, "MORE"},
    {hud::Control::pause, 0, {820, 55, 84, 42}, "PAUSE"},
    {hud::Control::menu, 0, {820, 8, 84, 42}, "MENU"},
    {hud::Control::group_store, 0, {80, 290, 84, 42}, "STORE"},
}};
/// The phone screen in the frame of an 852 by 393 window, left-handed, at 1000 thousandths.
constexpr std::array<Place, 13> phone_left_places{{
    {hud::Control::queue, 0, {8, 196, 84, 42}, "QUEUE"},
    {hud::Control::add, 0, {8, 243, 84, 42}, "ADD"},
    {hud::Control::clear, 0, {8, 290, 84, 42}, "CLEAR"},
    {hud::Control::order_slot, 0, {840, 8, 64, 42}, "MOVE"},
    {hud::Control::order_slot, 1, {840, 55, 64, 42}, "ATTACK"},
    {hud::Control::order_slot, 2, {840, 102, 64, 42}, "PATROL"},
    {hud::Control::order_slot, 3, {840, 149, 64, 42}, "GUARD"},
    {hud::Control::order_slot, 4, {840, 196, 64, 42}, "STOP"},
    {hud::Control::order_slot, 5, {840, 243, 64, 42}, "HEAL"},
    {hud::Control::more, 0, {840, 290, 64, 42}, "MORE"},
    {hud::Control::pause, 0, {8, 55, 84, 42}, "PAUSE"},
    {hud::Control::menu, 0, {8, 8, 84, 42}, "MENU"},
    {hud::Control::group_store, 0, {748, 290, 84, 42}, "STORE"},
}};
/// The pad HUD in a 640 by 480 window, at 1000 thousandths.
constexpr std::array<Place, 3> pad_places{{
    {hud::Control::queue, 0, {8, 351, 70, 28}, "QUEUE"},
    {hud::Control::add, 0, {82, 351, 62, 28}, "ADD"},
    {hud::Control::force, 0, {148, 351, 72, 28}, "FORCE"},
}};
/// The pad HUD in a 640 by 480 window, left-handed, at 1000 thousandths.
constexpr std::array<Place, 3> pad_left_places{{
    {hud::Control::queue, 0, {434, 351, 70, 28}, "QUEUE"},
    {hud::Control::add, 0, {368, 351, 62, 28}, "ADD"},
    {hud::Control::force, 0, {292, 351, 72, 28}, "FORCE"},
}};

/// Checks that an overlay holds exactly these controls, in this order, with these texts.
void expect_places(const Overlay& overlay, std::span<const Place> places) {
    const hud::Frame& frame = overlay.frame;
    OA_CHECK(frame.control_count == places.size());
    for (std::size_t at = 0; at < places.size() && at < frame.control_count; ++at) {
        const hud::ControlRect& laid = frame.controls[at];
        const Place& place = places[at];
        const bool same = laid.control == place.control && laid.index == place.index &&
                          laid.rect.x == place.at.x && laid.rect.y == place.at.y &&
                          laid.rect.width == place.at.width && laid.rect.height == place.at.height;
        if (!same)
            std::fprintf(
                stderr,
                "control %zu of %s is %d[%d] at %d,%d %dx%d\n",
                at,
                overlay.screen,
                static_cast<int>(laid.control),
                static_cast<int>(laid.index),
                laid.rect.x,
                laid.rect.y,
                laid.rect.width,
                laid.rect.height
            );
        OA_CHECK(same);
        if (place.label != nullptr)
            OA_CHECK(hud::control_label(laid.control, laid.index, overlay.hud) == place.label);
    }
}

void tablet_uses_the_design_places() {
    const Overlay overlay = laid(640, 480, true, false);
    OA_CHECK(std::strcmp(overlay.screen, "oa_touch_tablet") == 0);
    OA_CHECK(overlay.scale_milli == 1000);
    expect_places(overlay, tablet_places);
    OA_CHECK(find(overlay.frame, hud::Control::info) == nullptr);
    OA_CHECK(find(overlay.frame, hud::Control::select_menu) == nullptr);
    expect_rect(overlay.frame.side_panel, 512, 128, 128, 352);
    expect_rect(overlay.frame.bottom_bar, 0, 431, 512, 49);
    OA_CHECK(overlay.frame.minimap.width == 0);
    OA_CHECK(overlay.frame.status.width == 0);

    // A left hand mirrors the controls beside the side panel, which stays with the bottom bar.
    const Overlay mirror = laid(640, 480, true, false, true);
    expect_places(mirror, tablet_left_places);
    expect_rect(mirror.frame.side_panel, 512, 128, 128, 352);
    expect_rect(mirror.frame.bottom_bar, 0, 431, 512, 49);

    // A window more than twice the canvas grows the places twice, and the thumb column and
    // the side panel keep their distance from the right edge.
    const Overlay wide = laid(1920, 1080, true, false);
    OA_CHECK(std::strcmp(wide.screen, "oa_touch_tablet") == 0);
    OA_CHECK(wide.scale_milli == 2000);
    expect_places(wide, tablet_wide_places);
    expect_rect(wide.frame.side_panel, 1664, 256, 256, 704);
    expect_rect(wide.frame.bottom_bar, 0, 862, 1024, 98);
}

void phone_and_pad_use_their_screens() {
    const Overlay phone = laid_phone();
    OA_CHECK(std::strcmp(phone.screen, "oa_touch_phone") == 0);
    OA_CHECK(phone.scale_milli == 1000);
    expect_places(phone, phone_places);
    // The match draws its own minimap and side panel, whole.
    OA_CHECK(phone.frame.minimap.width == 0);
    OA_CHECK(phone.frame.status.width == 0);
    expect_rect(phone.frame.side_panel, 912, 128, 128, 352);
    expect_rect(phone.frame.bottom_bar, 0, 431, 512, 49);
    OA_CHECK(find(phone.frame, hud::Control::select_menu) == nullptr);
    // The window says what a phone is, not the frame, which is the same for a tablet's.
    OA_CHECK(std::strcmp(laid(1040, 480, true, false).screen, "oa_touch_tablet") == 0);

    // A left hand mirrors the controls.
    expect_places(laid_phone(true), phone_left_places);

    const Overlay deck = laid(640, 480, false, true);
    OA_CHECK(std::strcmp(deck.screen, "oa_pad_hud") == 0);
    expect_places(deck, pad_places);
    expect_rect(deck.frame.status, 140, 8, 232, 18);
    expect_rect(deck.frame.side_panel, 512, 128, 128, 352);
    expect_rect(deck.frame.bottom_bar, 0, 431, 512, 49);
    OA_CHECK(deck.frame.minimap.width == 0);
    OA_CHECK(find(deck.frame, hud::Control::menu) == nullptr);

    const Overlay deck_left = laid(640, 480, false, true, true);
    expect_places(deck_left, pad_left_places);
    expect_rect(deck_left.frame.status, 140, 8, 232, 18);
    expect_rect(deck_left.frame.side_panel, 512, 128, 128, 352);

    const Overlay idle = laid(640, 480, false, false);
    OA_CHECK(std::strcmp(idle.screen, "veringame") == 0);
    OA_CHECK(!idle.active);
    OA_CHECK(idle.frame.control_count == 0);
}

void the_ring_and_the_pad_map_are_the_shared_ones() {
    Overlay overlay = laid(640, 480, false, true);
    hud::RadialAvailability availability{};
    availability.orders.fill(true);
    availability.info = true;
    availability.type = true;
    oa::kingdoms::ui::touch::set_orders(overlay, availability);
    // R1 opens the order ring at the pointer.
    (void)oa::kingdoms::ui::touch::on_pad(overlay, 10, true, 320, 200);
    OA_CHECK(overlay.hud.radial.has_value());
    if (!overlay.hud.radial.has_value())
        return;
    const hud::Radial radial = *overlay.hud.radial;
    // The order wheel's twelve places, clockwise from the top.
    constexpr std::array<hud::RadialItem, hud::radial_slot_count> wheel{
        hud::RadialItem::move,
        hud::RadialItem::patrol,
        hud::RadialItem::attack,
        hud::RadialItem::special,
        hud::RadialItem::heal,
        hud::RadialItem::load,
        hud::RadialItem::stop,
        hud::RadialItem::info,
        hud::RadialItem::type,
        hud::RadialItem::unload,
        hud::RadialItem::cloak,
        hud::RadialItem::guard,
    };
    for (std::size_t slot = 0; slot < wheel.size(); ++slot)
        OA_CHECK(radial.wedges[slot].item == wheel[slot]);
    OA_CHECK(hud::radial_slot(radial, hud::RadialItem::heal) == 4U);
    OA_CHECK(hud::radial_slot(radial, hud::RadialItem::cloak) == 10U);
    OA_CHECK(!hud::radial_slot(radial, hud::RadialItem::repair).has_value());
    OA_CHECK(radial.centre.x == 320 && radial.centre.y == 200);
    const auto aimed = hud::radial_hit(radial, radial.wedges[6].label, overlay.viewport);
    OA_CHECK(aimed.has_value() && *aimed == hud::RadialItem::stop);
    (void)oa::kingdoms::ui::touch::on_pointer(overlay, 0, 0, 0);
    (void)oa::kingdoms::ui::touch::on_pad(overlay, 10, false, 0, 0);
    OA_CHECK(!overlay.hud.radial.has_value());

    // The ring stays on the battle window: opened in a corner, it is moved in by its outer
    // radius, 128 points, and no further.
    (void)oa::kingdoms::ui::touch::on_pad(overlay, 10, true, 10, 10);
    OA_CHECK(overlay.hud.radial.has_value());
    if (overlay.hud.radial.has_value())
        OA_CHECK(overlay.hud.radial->centre.x == 128 && overlay.hud.radial->centre.y == 128);
    (void)oa::kingdoms::ui::touch::on_pointer(overlay, 0, 0, 0);
    (void)oa::kingdoms::ui::touch::on_pad(overlay, 10, false, 0, 0);

    pad::MapContext context{};
    context.scheme = pad::Scheme::trackpads;
    context.fallback = false;
    OA_CHECK(
        pad::binding_for(context, pad::Layer::base, pad::PadButton::r1).action ==
        pad::Action::order_ring
    );
    OA_CHECK(
        pad::binding_for(context, pad::Layer::base, pad::PadButton::l1).action ==
        pad::Action::build_ring
    );
    OA_CHECK(
        pad::binding_for(context, pad::Layer::base, pad::PadButton::r4).action == pad::Action::queue
    );
    OA_CHECK(
        pad::binding_for(context, pad::Layer::base, pad::PadButton::r5).action ==
        pad::Action::standing_layer
    );
}

void commands_and_events_follow_the_installed_table() {
    OA_CHECK(
        std::strcmp(oa::kingdoms::ui::touch::command_for(hud::Control::menu, 0), "F2Menu") == 0
    );
    OA_CHECK(
        std::strcmp(
            oa::kingdoms::ui::touch::command_for(hud::Control::centre, 0), "SelectUnits Monarch"
        ) == 0
    );
    OA_CHECK(
        std::strcmp(
            oa::kingdoms::ui::touch::command_for(hud::Control::order_slot, 4), "UnitCommand Stop"
        ) == 0
    );
    OA_CHECK(
        std::strcmp(
            oa::kingdoms::ui::touch::command_for(hud::Control::group_chip, 1), "RetrieveSquad 1"
        ) == 0
    );
    // The installed table has both under UnitCommand.
    const auto of_ring = [](hud::RadialItem item) {
        return oa::kingdoms::ui::touch::command_for(
            hud::Control::radial_item, static_cast<uint8_t>(item)
        );
    };
    OA_CHECK(std::strcmp(of_ring(hud::RadialItem::cloak), "UnitCommand ToggleCloak") == 0);
    OA_CHECK(std::strcmp(of_ring(hud::RadialItem::special), "UnitCommand SpecialWeapon") == 0);
    OA_CHECK(oa::kingdoms::ui::touch::command_for(hud::Control::info, 0) == nullptr);
    OA_CHECK(oa::kingdoms::ui::touch::command_for(hud::Control::select_menu, 0) == nullptr);
    // SPEED and CHAT open something of their own.
    OA_CHECK(oa::kingdoms::ui::touch::command_for(hud::Control::speed, 0) == nullptr);
    OA_CHECK(oa::kingdoms::ui::touch::command_for(hud::Control::chat, 0) == nullptr);

    Overlay finger_only = laid(640, 480, true, false);
    OA_CHECK(!finger_only.pad_open);
    const Decision keyboard_grip = oa::kingdoms::ui::touch::on_key(finger_only, 1073741928, true);
    OA_CHECK(!keyboard_grip.shift);
    OA_CHECK(!finger_only.pad_open);
    OA_CHECK(std::strcmp(finger_only.screen, "oa_touch_tablet") == 0);

    Overlay overlay = laid(640, 480, false, true);
    OA_CHECK(overlay.pad_open);
    const Decision passed = oa::kingdoms::ui::touch::on_pad(overlay, 1, true, 0, 0);
    OA_CHECK(passed.effect == Effect::none);
    const Decision start = oa::kingdoms::ui::touch::on_pad(overlay, 6, true, 0, 0);
    OA_CHECK(start.effect == Effect::none);
    const Decision select = oa::kingdoms::ui::touch::on_pad(overlay, 13, true, 0, 0);
    OA_CHECK(select.effect == Effect::none);
    const Decision monarch = oa::kingdoms::ui::touch::on_pad(overlay, 11, true, 0, 0);
    OA_CHECK(monarch.effect == Effect::key);
    OA_CHECK(std::strcmp(monarch.command, "SelectUnits Monarch") == 0);

    const Decision queue = oa::kingdoms::ui::touch::on_key(overlay, 1073741928, true);
    OA_CHECK(queue.effect == Effect::consume);
    OA_CHECK(queue.shift);
    const Decision force = oa::kingdoms::ui::touch::on_key(overlay, 1073741929, true);
    OA_CHECK(force.control);
    const Decision groups = oa::kingdoms::ui::touch::on_key(overlay, 1073741931, true);
    OA_CHECK(groups.effect == Effect::consume);
    oa::kingdoms::ui::touch::refresh(
        overlay, View{.width = 640, .height = 480, .pad = true, .faction = "veringame"}
    );
    OA_CHECK(overlay.hud.pad.group_ring.has_value());
    (void)oa::kingdoms::ui::touch::on_key(overlay, 1073741931, false);

    hud::RadialAvailability orders{};
    orders.orders[static_cast<std::size_t>(hud::Order::stop)] = true;
    orders.orders[static_cast<std::size_t>(hud::Order::move)] = true;
    oa::kingdoms::ui::touch::set_orders(overlay, orders);
    const Decision opened = oa::kingdoms::ui::touch::on_pad(overlay, 10, true, 320, 200);
    OA_CHECK(opened.effect == Effect::consume);
    OA_CHECK(overlay.hud.radial.has_value());
    OA_CHECK(overlay.hud.radial->wedges[6].item == hud::RadialItem::stop);
    OA_CHECK(overlay.hud.radial->wedges[6].available);
    OA_CHECK(!overlay.hud.radial->wedges[4].available);
    (void)oa::kingdoms::ui::touch::on_pointer(overlay, 0, 320, 286);
    const Decision given = oa::kingdoms::ui::touch::on_pad(overlay, 10, false, 320, 286);
    OA_CHECK(given.effect == Effect::key);
    OA_CHECK(std::strcmp(given.command, "UnitCommand Stop") == 0);

    const Decision grey_open = oa::kingdoms::ui::touch::on_pad(overlay, 10, true, 320, 200);
    OA_CHECK(grey_open.effect == Effect::consume);
    const hud::Point heal = overlay.hud.radial->wedges[4].label;
    (void)oa::kingdoms::ui::touch::on_pointer(overlay, 0, heal.x, heal.y);
    const Decision grey = oa::kingdoms::ui::touch::on_pad(overlay, 10, false, heal.x, heal.y);
    OA_CHECK(grey.effect == Effect::consume);
    OA_CHECK(grey.command == nullptr);
    OA_CHECK(overlay.hud.radial.has_value());
    // Releasing the ring off every wedge closes it, which the base layer needs.
    (void)oa::kingdoms::ui::touch::on_pointer(overlay, 0, 0, 0);
    const Decision shut = oa::kingdoms::ui::touch::on_pad(overlay, 10, false, 0, 0);
    OA_CHECK(shut.effect == Effect::consume);
    OA_CHECK(!overlay.hud.radial.has_value());

    // Without a builder there is nothing to build, so no ring.
    const Decision build = oa::kingdoms::ui::touch::on_pad(overlay, 9, true, 320, 200);
    OA_CHECK(build.effect == Effect::consume);
    OA_CHECK(!overlay.hud.build_ring.has_value());
    const Decision closed = oa::kingdoms::ui::touch::on_pad(overlay, 9, false, 320, 200);
    OA_CHECK(closed.effect == Effect::consume);
    OA_CHECK(closed.command == nullptr);
}

/// The buttons the keys panel takes, by their SDL numbers.
constexpr int north = 3;
constexpr int back = 4;
constexpr int left_shoulder = 9;
constexpr int right_shoulder = 10;
/// The grip that is FORCE, as the key Steam Input reports.
constexpr int32_t force_grip = 1073741929;

/// Offers a button to a screen over the battle, then gives it to the overlay.
pad::Action offer(Overlay& overlay, int button, bool down, uint64_t now) {
    const auto action = oa::kingdoms::ui::touch::pad_action(overlay, button, down, now, delay);
    (void)oa::kingdoms::ui::touch::on_pad(overlay, button, down, 320, 200);
    return action;
}

/// View's tap and its layer, as Total Annihilation's battles read them.
void view_has_a_tap_and_holds_a_layer() {
    Overlay overlay = laid(640, 480, false, true);
    // Without grips View holds the groups layer, and its release ends it.
    OA_CHECK(offer(overlay, back, true, 1000) == pad::Action::none);
    OA_CHECK(overlay.groups_held);
    OA_CHECK(offer(overlay, back, false, 1100) == pad::Action::unit_info);
    OA_CHECK(!overlay.groups_held);
    OA_CHECK(offer(overlay, north, true, 1200) == pad::Action::select_type);
    OA_CHECK(offer(overlay, north, false, 1250) == pad::Action::none);
    // A long hold is no tap.
    OA_CHECK(offer(overlay, back, true, 2000) == pad::Action::none);
    OA_CHECK(offer(overlay, back, false, 2000 + delay) == pad::Action::none);
    OA_CHECK(!overlay.groups_held);

    // With grips it holds the game layer, where R1 is the keys panel's.
    (void)oa::kingdoms::ui::touch::on_key(overlay, force_grip, true);
    (void)oa::kingdoms::ui::touch::on_key(overlay, force_grip, false);
    OA_CHECK(offer(overlay, right_shoulder, true, 3000) == pad::Action::order_ring);
    (void)offer(overlay, right_shoulder, false, 3010);
    OA_CHECK(offer(overlay, left_shoulder, true, 3020) == pad::Action::build_ring);
    (void)offer(overlay, left_shoulder, false, 3030);
    OA_CHECK(offer(overlay, back, true, 4000) == pad::Action::none);
    OA_CHECK(offer(overlay, right_shoulder, true, 4010) == pad::Action::keys_overlay);
    OA_CHECK(!overlay.hud.radial.has_value());
    OA_CHECK(offer(overlay, right_shoulder, false, 4020) == pad::Action::none);
    // The other button used View's press, so its release is no tap.
    OA_CHECK(offer(overlay, back, false, 4030) == pad::Action::none);
    OA_CHECK(offer(overlay, right_shoulder, true, 4040) == pad::Action::order_ring);
    (void)offer(overlay, right_shoulder, false, 4050);

    // The left-handed layout mirrors the shoulders.
    overlay.viewport.left_handed = true;
    (void)offer(overlay, back, true, 5000);
    OA_CHECK(offer(overlay, left_shoulder, true, 5010) == pad::Action::keys_overlay);
}

/// Returns nine groups of one unit each, none of them selected.
hud::GroupTally nine_groups() {
    hud::GroupTally groups{};
    for (std::size_t group = 1; group <= 9; ++group)
        groups.add(group, false);
    return groups;
}

/// Checks that nothing of a screen lies over the build buttons, however many rows they fill:
/// a row fills up from the left, over the bottom bar.
void nothing_lies_over_the_build_buttons() {
    struct Screen {
        const char* name{};
        View view{};
        int rows{}; ///< the most rows it makes way for
    };

    const auto tablet = [](int width, int height, bool left) {
        return View{
            .width = width,
            .height = height,
            .left_handed = left,
            .finger = true,
            .faction = "veringame"
        };
    };
    const View deck{.width = 640, .height = 480, .pad = true, .faction = "veringame"};
    const std::array<Screen, 8> screens{{
        {"tablet", tablet(640, 480, false), 3},
        {"tablet, left", tablet(640, 480, true), 3},
        {"tablet at 1280x800", tablet(1280, 800, false), 3},
        {"tablet at 1920x1080", tablet(1920, 1080, false), 3},
        {"pad", deck, 3},
        {"phone", phone_view(), 2},
        {"phone, left", phone_view(true), 2},
        {"phone at 640x360",
         {.width = 853, .height = 480, .finger = true, .faction = "veringame", .phone = true},
         2},
    }};
    for (const Screen& screen : screens) {
        for (int rows = 0; rows <= screen.rows; ++rows) {
            View view = screen.view;
            view.floor = view.height - (480 - bar_top) - rows * build_row;
            Overlay overlay{};
            oa::kingdoms::ui::touch::set_groups(overlay, nine_groups());
            oa::kingdoms::ui::touch::refresh(overlay, view);
            for (uint8_t group = 1; group <= 9; ++group)
                OA_CHECK(find(overlay.frame, hud::Control::group_chip, group) != nullptr);
            for (uint8_t at = 0; at < overlay.frame.control_count; ++at) {
                const hud::ControlRect& laid_out = overlay.frame.controls[at];
                const bool clear = laid_out.rect.y + laid_out.rect.height <= view.floor;
                if (!clear)
                    std::fprintf(
                        stderr,
                        "%s, %d rows: control %d ends at %d, under %d\n",
                        screen.name,
                        rows,
                        static_cast<int>(laid_out.control),
                        laid_out.rect.y + laid_out.rect.height,
                        view.floor
                    );
                OA_CHECK(clear);
                for (uint8_t other = 0; other < at; ++other) {
                    const hud::Rect& under = overlay.frame.controls[other].rect;
                    const hud::Rect& over = laid_out.rect;
                    OA_CHECK(
                        over.x >= under.x + under.width || under.x >= over.x + over.width ||
                        over.y >= under.y + under.height || under.y >= over.y + over.height
                    );
                }
            }
        }
        // The first row moves nothing, so a selection does not shift the buttons.
        View bar = screen.view;
        bar.floor = bar.height - (480 - bar_top);
        View row = bar;
        row.floor -= build_row;
        Overlay without{};
        Overlay with{};
        oa::kingdoms::ui::touch::refresh(without, bar);
        oa::kingdoms::ui::touch::refresh(with, row);
        for (uint8_t at = 0; at < without.frame.control_count; ++at)
            OA_CHECK(without.frame.controls[at].rect.y == with.frame.controls[at].rect.y);
    }
}

/// Checks that no button lies on the match's side panel, on its minimap over that or on another
/// button, on each screen in either hand, with the panel at either side, every group stored and
/// each sheet open. The match draws both 128 columns wide in a frame of any size.
void no_button_lies_on_the_panel() {
    constexpr int panel = 128;

    struct Size {
        int width{};
        int height{};
        bool phone{};
    };

    // The second is the frame of an 852 by 393 window.
    constexpr std::array<Size, 4> sizes{{
        {640, 480},
        {1040, 480, true},
        {1024, 768},
        {1366, 1024},
    }};
    const auto walk = [](const Size& size, bool pad_on, bool left, bool panel_left) {
        const View view{
            .width = size.width,
            .height = size.height,
            .left_handed = left,
            .finger = !pad_on,
            .pad = pad_on,
            .faction = "veringame",
            .phone = size.phone,
            .floor = size.height - (480 - bar_top) - build_row,
            .panel_left = panel_left
        };
        int most = 0;
        for (const hud::Sheet sheet :
             {hud::Sheet::none, hud::Sheet::speed, hud::Sheet::phone_menu}) {
            Overlay overlay{};
            oa::kingdoms::ui::touch::set_groups(overlay, nine_groups());
            overlay.hud.sheet = sheet;
            overlay.groups_held = pad_on;
            oa::kingdoms::ui::touch::refresh(overlay, view);
            const hud::Frame& frame = overlay.frame;
            const int first = panel_left ? panel : 0;
            const int end = panel_left ? size.width : size.width - panel;
            for (uint8_t at = 0; at < frame.control_count; ++at) {
                const hud::Rect& rect = frame.controls[at].rect;
                const bool clear = rect.x >= first && rect.x + rect.width <= end;
                if (!clear)
                    std::fprintf(
                        stderr,
                        "%dx%d, %s hand, panel %s: control %d is at %d to %d\n",
                        size.width,
                        size.height,
                        left ? "left" : "right",
                        panel_left ? "left" : "right",
                        static_cast<int>(frame.controls[at].control),
                        rect.x,
                        rect.x + rect.width
                    );
                OA_CHECK(clear);
                for (uint8_t other = 0; other < at; ++other) {
                    // The wedges of one ring may share corners.
                    if (frame.controls[at].control == hud::Control::group_wedge &&
                        frame.controls[other].control == hud::Control::group_wedge)
                        continue;
                    const hud::Rect& under = frame.controls[other].rect;
                    OA_CHECK(
                        rect.x >= under.x + under.width || under.x >= rect.x + rect.width ||
                        rect.y >= under.y + under.height || under.y >= rect.y + rect.height
                    );
                }
            }
            if (sheet == hud::Sheet::none)
                most = frame.control_count;
        }
        return most;
    };
    for (const Size& size : sizes)
        for (const bool pad_on : {false, true}) {
            const int usual = walk(size, pad_on, false, false);
            OA_CHECK(usual > 0);
            // Neither the hand nor the panel's side costs a button.
            OA_CHECK(walk(size, pad_on, true, false) == usual);
            OA_CHECK(walk(size, pad_on, false, true) == usual);
            OA_CHECK(walk(size, pad_on, true, true) == usual);
        }
}

/// One player's touch of an overlay, with the time and what lies under the point.
struct Hand {
    Overlay overlay{};
    View view{};

    explicit Hand(const View& shown) : view(shown) {
        view.now_ms = 1000;
        view.hold_ms = delay;
        oa::kingdoms::ui::touch::refresh(overlay, view);
        hud::RadialAvailability orders{};
        orders.orders.fill(true);
        orders.special = orders.cloak = orders.type = true;
        orders.orders[static_cast<std::size_t>(hud::Order::heal)] = false;
        oa::kingdoms::ui::touch::set_orders(overlay, orders);
    }

    /// Gives one event as the game does, laid out before it and after it.
    Decision finger(int phase, int x, int y, uint64_t which = 0) {
        oa::kingdoms::ui::touch::refresh(overlay, view);
        const Decision answer = oa::kingdoms::ui::touch::on_finger(overlay, phase, which, x, y);
        oa::kingdoms::ui::touch::refresh(overlay, view);
        return answer;
    }

    /// Presses a point, waits and lifts there. Returns what the lift gives.
    Decision tap(int x, int y, uint64_t wait = 50) {
        (void)finger(1, x, y);
        view.now_ms += wait;
        const Decision up = finger(2, x, y);
        view.now_ms += 1000;
        return up;
    }

    /// Lets time pass with no event, as the game's next frame does.
    Decision later(uint64_t wait) {
        view.now_ms += wait;
        oa::kingdoms::ui::touch::refresh(overlay, view);
        const Decision due = oa::kingdoms::ui::touch::tick(overlay);
        oa::kingdoms::ui::touch::refresh(overlay, view);
        return due;
    }

    /// Returns the middle of a laid-out control, or 0,0 where there is none.
    hud::Point middle(hud::Control control, uint8_t index = 0) {
        for (uint8_t at = 0; at < overlay.frame.control_count; ++at) {
            const hud::ControlRect& laid_out = overlay.frame.controls[at];
            if (laid_out.control == control && laid_out.index == index)
                return {
                    laid_out.rect.x + laid_out.rect.width / 2,
                    laid_out.rect.y + laid_out.rect.height / 2
                };
        }
        std::fprintf(stderr, "no control %d[%d]\n", static_cast<int>(control), index);
        OA_CHECK(false);
        return {};
    }

    /// Taps the middle of a laid-out control.
    Decision tap(hud::Control control, uint8_t index = 0) {
        const hud::Point at = middle(control, index);
        return tap(at.x, at.y);
    }

    /// Holds the middle of a laid-out control for the delay and lifts. Returns what the hold gives.
    Decision hold(hud::Control control, uint8_t index = 0) {
        const hud::Point at = middle(control, index);
        (void)finger(1, at.x, at.y);
        OA_CHECK(later(delay - 1).effect == Effect::none);
        const Decision due = later(1);
        OA_CHECK(finger(2, at.x, at.y).effect == Effect::consume);
        view.now_ms += 1000;
        return due;
    }

    /// Taps a wedge of the open ring.
    Decision wedge(hud::RadialItem item) {
        OA_CHECK(overlay.hud.radial.has_value());
        if (!overlay.hud.radial)
            return {};
        const auto slot = hud::radial_slot(*overlay.hud.radial, item);
        OA_CHECK(slot.has_value());
        const hud::Point label = overlay.hud.radial->wedges[slot.value_or(0)].label;
        return tap(label.x, label.y);
    }
};

View tablet_view() {
    return {.width = 640, .height = 480, .finger = true, .faction = "veringame"};
}

/// Tells whether a decision's steps are exactly these.
bool steps_are(const Decision& decision, std::span<const Step> wanted) {
    if (decision.effect != Effect::steps || decision.step_count != wanted.size())
        return false;
    for (std::size_t at = 0; at < wanted.size(); ++at) {
        const Step& step = decision.steps[at];
        const char* command = step.command == nullptr ? "" : step.command;
        const char* named = wanted[at].command == nullptr ? "" : wanted[at].command;
        if (step.kind != wanted[at].kind || step.x != wanted[at].x || step.y != wanted[at].y ||
            step.double_click != wanted[at].double_click || step.right != wanted[at].right ||
            std::fabs(step.dx - wanted[at].dx) > 0.01F ||
            std::fabs(step.dy - wanted[at].dy) > 0.01F ||
            std::fabs(step.factor - wanted[at].factor) > 0.001F || std::strcmp(command, named) != 0)
            return false;
    }
    return true;
}

constexpr auto move = Step::Kind::move;
constexpr auto press = Step::Kind::press;
constexpr auto lift = Step::Kind::release;
constexpr auto command = Step::Kind::command;
constexpr auto pan = Step::Kind::pan;
constexpr auto zoom = Step::Kind::zoom;

/// A held finger's ring: it opens on the lift, presses nothing before, and a wedge gives its
/// order at the held point.
void a_held_finger_opens_the_order_ring() {
    for (const View& view : {tablet_view(), phone_view()}) {
        Hand hand(view);
        const Decision down = hand.finger(1, 300, 200);
        const std::array<Step, 1> hover{{{.kind = move, .x = 300, .y = 200}}};
        OA_CHECK(steps_are(down, hover));
        hand.view.now_ms += delay;
        const Decision up = hand.finger(2, 300, 200);
        OA_CHECK(up.effect == Effect::consume);
        OA_CHECK(hand.overlay.hud.radial.has_value());
        if (!hand.overlay.hud.radial)
            return;
        OA_CHECK(hand.overlay.hud.radial->anchor.x == 300);
        OA_CHECK(hand.overlay.hud.radial->anchor.y == 200);

        // A grey wedge leaves the ring open and gives nothing.
        OA_CHECK(hand.wedge(hud::RadialItem::heal).effect == Effect::consume);
        OA_CHECK(hand.overlay.hud.radial.has_value());

        const std::array<Step, 4> guard{{
            {.kind = command, .command = "UnitCommand Guard"},
            {.kind = move, .x = 300, .y = 200},
            {.kind = press, .x = 300, .y = 200},
            {.kind = lift, .x = 300, .y = 200},
        }};
        const Decision given = hand.wedge(hud::RadialItem::guard);
        OA_CHECK(steps_are(given, guard));
        OA_CHECK(!given.queue);
        OA_CHECK(!hand.overlay.hud.radial.has_value());

        // The hub queues that one order.
        (void)hand.tap(300, 200, delay);
        const hud::Point hub = hand.overlay.hud.radial->centre;
        (void)hand.tap(hub.x, hub.y);
        OA_CHECK(hand.overlay.hud.radial.has_value() && hand.overlay.hud.radial->queue_hub);
        const Decision queued = hand.wedge(hud::RadialItem::guard);
        OA_CHECK(steps_are(queued, guard));
        OA_CHECK(queued.queue);
        (void)hand.tap(300, 200, delay);
        OA_CHECK(!hand.overlay.hud.radial->queue_hub);

        // Stop and Cloak need no place. The special weapon attacks at it.
        const std::array<Step, 1> stop{{{.kind = command, .command = "UnitCommand Stop"}}};
        OA_CHECK(steps_are(hand.wedge(hud::RadialItem::stop), stop));
        (void)hand.tap(300, 200, delay);
        const std::array<Step, 1> cloak{{{.kind = command, .command = "UnitCommand ToggleCloak"}}};
        OA_CHECK(steps_are(hand.wedge(hud::RadialItem::cloak), cloak));
        (void)hand.tap(300, 200, delay);
        const std::array<Step, 5> special{{
            {.kind = command, .command = "UnitCommand SpecialWeapon"},
            {.kind = command, .command = "UnitCommand Attack"},
            {.kind = move, .x = 300, .y = 200},
            {.kind = press, .x = 300, .y = 200},
            {.kind = lift, .x = 300, .y = 200},
        }};
        OA_CHECK(steps_are(hand.wedge(hud::RadialItem::special), special));
    }
}

/// What closes an open ring and an open sheet and gives nothing: a press beside it, Escape, a
/// gamepad's B and the mouse's second button.
void an_open_ring_or_sheet_closes() {
    Hand hand(tablet_view());
    const auto open = [&] {
        return hand.overlay.hud.radial.has_value() || hand.overlay.hud.sheet != hud::Sheet::none;
    };
    const auto close = [&](int way) {
        switch (way) {
        case 0:
            return hand.finger(1, 505, 20);
        case 1:
            return oa::kingdoms::ui::touch::on_key(hand.overlay, 27, true);
        case 2:
            return oa::kingdoms::ui::touch::on_pad(hand.overlay, 1, true, 0, 0);
        default:
            return oa::kingdoms::ui::touch::on_pointer(hand.overlay, 1, 300, 200, true);
        }
    };
    for (int way = 0; way < 4; ++way) {
        for (const bool sheet : {false, true}) {
            if (sheet)
                (void)hand.tap(hud::Control::speed);
            else
                (void)hand.tap(200, 300, delay);
            OA_CHECK(open());
            OA_CHECK(close(way).effect == Effect::consume);
            OA_CHECK(!open());
            (void)hand.finger(2, 505, 20);
            hand.view.now_ms += 1000;
        }
    }
    // With nothing open each is the battle's.
    for (int way = 1; way < 4; ++way)
        OA_CHECK(close(way).effect == Effect::none);
}

/// A tap clicks, a drag draws the box, and a finger on the match's panels is a mouse.
void a_finger_on_the_field_makes_gestures() {
    Hand hand(tablet_view());
    const std::array<Step, 3> click{{
        {.kind = move, .x = 200, .y = 150},
        {.kind = press, .x = 200, .y = 150},
        {.kind = lift, .x = 200, .y = 150},
    }};
    OA_CHECK(steps_are(hand.tap(200, 150), click));
    // The second tap soon after is a double click.
    hand.view.now_ms -= 900;
    std::array<Step, 3> twice = click;
    twice[1].double_click = true;
    OA_CHECK(steps_are(hand.tap(200, 150), twice));

    const std::array<Step, 2> began{{
        {.kind = press, .x = 200, .y = 150},
        {.kind = move, .x = 240, .y = 180},
    }};
    (void)hand.finger(1, 200, 150);
    OA_CHECK(steps_are(hand.finger(0, 240, 180), began));
    const std::array<Step, 1> ended{{{.kind = lift, .x = 260, .y = 190}}};
    OA_CHECK(steps_are(hand.finger(2, 260, 190), ended));
    OA_CHECK(!hand.overlay.hud.radial.has_value());

    // A finger that drags after it was held draws the box too, and opens no ring.
    (void)hand.finger(1, 200, 150);
    hand.view.now_ms += delay;
    OA_CHECK(steps_are(hand.finger(0, 240, 180), began));
    OA_CHECK(steps_are(hand.finger(2, 260, 190), ended));
    OA_CHECK(!hand.overlay.hud.radial.has_value());

    // A second finger ends the box where the first was.
    (void)hand.finger(1, 200, 150);
    (void)hand.finger(0, 240, 180);
    const std::array<Step, 1> dropped{{{.kind = lift, .x = 240, .y = 180}}};
    OA_CHECK(steps_are(hand.finger(1, 300, 300, 1), dropped));
    (void)hand.finger(2, 240, 180);
    (void)hand.finger(2, 300, 300, 1);

    hand.view.on_panel = true;
    for (int phase : {1, 0, 2})
        OA_CHECK(hand.finger(phase, 560, 300).effect == Effect::none);
    hand.view.on_panel = false;

    // Two fingers move the map, and zoom it about their middle as they spread. Both have to
    // report before the spread is read.
    (void)hand.finger(1, 200, 200);
    (void)hand.finger(1, 280, 200, 1);
    const std::array<Step, 1> moved{{{.kind = pan, .dx = 20.0F}}};
    OA_CHECK(steps_are(hand.finger(0, 320, 200, 1), moved));
    const std::array<Step, 2> spread{{
        {.kind = pan, .dx = -20.0F},
        {.kind = zoom, .x = 240, .y = 200, .factor = 2.0F},
    }};
    OA_CHECK(steps_are(hand.finger(0, 160, 200), spread));
    hand.view.now_ms += 1000;
    (void)hand.finger(2, 160, 200);
    (void)hand.finger(2, 320, 200, 1);
    OA_CHECK(hand.later(100).effect == Effect::none);

    // A tap of both is CLEAR.
    const std::array<Step, 1> cleared{{{.kind = command, .command = "UnitCommand Clear"}}};
    (void)hand.finger(1, 200, 200);
    (void)hand.finger(1, 280, 200, 1);
    (void)hand.finger(2, 200, 200);
    OA_CHECK(steps_are(hand.finger(2, 280, 200, 1), cleared));

    // A finger the battle's menu took leaves nothing behind.
    (void)hand.finger(1, 200, 150);
    oa::kingdoms::ui::touch::drop_fingers(hand.overlay);
    OA_CHECK(hand.finger(2, 200, 150).effect == Effect::consume);
    OA_CHECK(steps_are(hand.tap(200, 150), click));
}

/// Where one finger's drag moves the map, as on a phone, a held finger's still draws the box.
/// Two fingers that let a moving map go leave it moving, and it slows down.
void a_drag_moves_the_map() {
    View view = phone_view();
    view.drag_scrolls = true;
    Hand hand(view);
    (void)hand.finger(1, 400, 200);
    const std::array<Step, 1> first{{{.kind = pan, .dx = 30.0F, .dy = -40.0F}}};
    OA_CHECK(steps_are(hand.finger(0, 430, 160), first));
    const std::array<Step, 1> next{{{.kind = pan, .dx = 5.0F, .dy = 6.0F}}};
    OA_CHECK(steps_are(hand.finger(0, 435, 166), next));
    OA_CHECK(oa::kingdoms::ui::touch::hides_pointer(hand.overlay));
    OA_CHECK(hand.finger(2, 435, 166).effect == Effect::consume);

    (void)hand.finger(1, 400, 200);
    hand.view.now_ms += delay;
    const std::array<Step, 2> box{{
        {.kind = press, .x = 400, .y = 200},
        {.kind = move, .x = 430, .y = 160},
    }};
    OA_CHECK(steps_are(hand.finger(0, 430, 160), box));
    (void)hand.finger(2, 430, 160);
    hand.view.now_ms += 1000;

    (void)hand.finger(1, 400, 200);
    (void)hand.finger(1, 500, 200, 1);
    for (int at = 1; at <= 4; ++at) {
        hand.view.now_ms += 10;
        (void)hand.finger(0, 400 + 20 * at, 200);
        (void)hand.finger(0, 500 + 20 * at, 200, 1);
    }
    (void)hand.finger(2, 480, 200);
    (void)hand.finger(2, 580, 200, 1);
    const Decision after = hand.later(16);
    OA_CHECK(after.step_count == 1 && after.steps[0].kind == pan && after.steps[0].dx > 10.0F);
    const Decision slower = hand.later(16);
    OA_CHECK(
        slower.step_count == 1 && slower.steps[0].dx > 0.0F &&
        slower.steps[0].dx < after.steps[0].dx
    );
    for (int frame = 0; frame < 200; ++frame)
        (void)hand.later(16);
    OA_CHECK(hand.later(16).effect == Effect::none);
}

/// While a building waits for its site a hold sets it down, and a drag carries its outline.
void a_finger_places_a_building() {
    Hand hand(tablet_view());
    hand.view.placing = true;
    const std::array<Step, 3> click{{
        {.kind = move, .x = 200, .y = 150},
        {.kind = press, .x = 200, .y = 150},
        {.kind = lift, .x = 200, .y = 150},
    }};
    OA_CHECK(steps_are(hand.tap(200, 150), click));
    OA_CHECK(steps_are(hand.tap(200, 150, delay), click));
    OA_CHECK(!hand.overlay.hud.radial.has_value());
    (void)hand.finger(1, 200, 150);
    const std::array<Step, 1> carried{{{.kind = move, .x = 240, .y = 180}}};
    OA_CHECK(steps_are(hand.finger(0, 240, 180), carried));
    OA_CHECK(hand.finger(2, 240, 180).effect == Effect::consume);
}

/// A latch held by one finger counts while another taps the field.
void a_held_latch_serves_another_finger() {
    Hand hand(tablet_view());
    const hud::ControlRect* queue = find(hand.overlay.frame, hud::Control::queue);
    OA_CHECK(queue != nullptr);
    const int x = queue->rect.x + 10;
    const int y = queue->rect.y + 10;
    (void)hand.finger(1, x, y, 7);
    OA_CHECK(hand.overlay.hud.latches.held(hud::Latch::queue));
    (void)hand.finger(1, 200, 150, 8);
    OA_CHECK(hand.finger(2, 200, 150, 8).shift);
    // It lets go wherever it lifts, and held that long it does not stay on.
    hand.view.now_ms += delay;
    (void)hand.finger(2, 300, 300, 7);
    OA_CHECK(!hand.overlay.hud.latches.active(hud::Latch::queue));
    // A short tap stays on until the next one.
    (void)hand.tap(hud::Control::queue);
    OA_CHECK(hand.overlay.hud.latches.latched(hud::Latch::queue));
    (void)hand.tap(hud::Control::queue);
    OA_CHECK(!hand.overlay.hud.latches.active(hud::Latch::queue));
}

/// Tells whether a decision runs a command.
bool runs(const Decision& decision, const char* wanted) {
    return decision.effect == Effect::key && decision.command != nullptr &&
           std::strcmp(decision.command, wanted) == 0;
}

/// SPEED's sheet gives Slower and Faster and stays open, and CHAT opens the chat line.
void speed_and_chat_do_what_they_say() {
    constexpr auto slower = static_cast<uint8_t>(hud::SpeedItem::slower);
    constexpr auto faster = static_cast<uint8_t>(hud::SpeedItem::faster);
    for (const bool left : {false, true}) {
        View view = tablet_view();
        view.left_handed = left;
        Hand hand(view);
        OA_CHECK(hand.tap(hud::Control::chat).effect == Effect::chat);
        OA_CHECK(hand.tap(hud::Control::speed).effect == Effect::consume);
        OA_CHECK(hand.overlay.hud.sheet == hud::Sheet::speed);
        // The sheet lies beside its button, inside the field.
        const hud::Rect& sheet = hand.overlay.frame.sheet;
        const hud::ControlRect* speed = find(hand.overlay.frame, hud::Control::speed);
        OA_CHECK(speed != nullptr);
        OA_CHECK(sheet.width > 0 && sheet.x >= 0 && sheet.x + sheet.width <= 640 && sheet.y >= 0);
        OA_CHECK(left ? sheet.x + sheet.width == speed->rect.x - 8 : sheet.x == 72);
        const hud::Frame& frame = hand.overlay.frame;
        int items = 0;
        for (uint8_t at = 0; at < frame.control_count; ++at)
            if (frame.controls[at].control == hud::Control::menu_item) {
                ++items;
                OA_CHECK(
                    hud::control_label(
                        hud::Control::menu_item, frame.controls[at].index, hand.overlay.hud
                    ) == (frame.controls[at].index == slower ? "SLOWER" : "FASTER")
                );
            }
        OA_CHECK(items == 2);
        OA_CHECK(runs(hand.tap(hud::Control::menu_item, faster), "IncreaseSpeed"));
        OA_CHECK(runs(hand.tap(hud::Control::menu_item, faster), "IncreaseSpeed"));
        OA_CHECK(runs(hand.tap(hud::Control::menu_item, slower), "DecreaseSpeed"));
        // Between the items the sheet takes the press and does nothing.
        OA_CHECK(hand.tap(sheet.x + 2, sheet.y + 2).effect == Effect::consume);
        OA_CHECK(hand.overlay.hud.sheet == hud::Sheet::speed);
        // The button closes what it opened.
        (void)hand.tap(hud::Control::speed);
        OA_CHECK(hand.overlay.hud.sheet == hud::Sheet::none);
    }
}

/// A phone has them in MENU's sheet, and MORE opens the ring, which only arms an order there.
void a_phone_reaches_every_command() {
    const auto item = [](hud::PhoneMenuItem named) { return static_cast<uint8_t>(named); };
    for (const bool left : {false, true}) {
        Hand hand(phone_view(left));
        const auto from_menu = [&](hud::PhoneMenuItem named) {
            if (hand.overlay.hud.sheet == hud::Sheet::none)
                OA_CHECK(hand.tap(hud::Control::menu).effect == Effect::consume);
            OA_CHECK(hand.overlay.hud.sheet == hud::Sheet::phone_menu);
            return hand.tap(hud::Control::menu_item, item(named));
        };
        OA_CHECK(runs(from_menu(hud::PhoneMenuItem::slower), "DecreaseSpeed"));
        OA_CHECK(runs(from_menu(hud::PhoneMenuItem::faster), "IncreaseSpeed"));
        int items = 0;
        for (uint8_t at = 0; at < hand.overlay.frame.control_count; ++at)
            if (hand.overlay.frame.controls[at].control == hud::Control::menu_item)
                ++items;
        OA_CHECK(items == 5);
        OA_CHECK(from_menu(hud::PhoneMenuItem::photo_mode).effect == Effect::photo);
        OA_CHECK(from_menu(hud::PhoneMenuItem::chat).effect == Effect::chat);
        OA_CHECK(hand.overlay.hud.sheet == hud::Sheet::none);
        OA_CHECK(runs(from_menu(hud::PhoneMenuItem::game_menu), "F2Menu"));
        OA_CHECK(hand.overlay.hud.sheet == hud::Sheet::none);

        (void)hand.tap(hud::Control::more);
        const std::array<Step, 1> armed{{{.kind = command, .command = "UnitCommand Load"}}};
        OA_CHECK(steps_are(hand.wedge(hud::RadialItem::load), armed));
    }
    // A tablet's MENU opens the same sheet as a phone's. Photo mode is on it.
    Hand tablet(tablet_view());
    OA_CHECK(tablet.tap(hud::Control::menu).effect == Effect::consume);
    OA_CHECK(tablet.overlay.hud.sheet == hud::Sheet::phone_menu);
    OA_CHECK(
        tablet.tap(hud::Control::menu_item, static_cast<uint8_t>(hud::PhoneMenuItem::photo_mode))
            .effect == Effect::photo
    );
}

/// The mouse presses the same buttons, and elsewhere is the battle's own.
void the_mouse_presses_the_buttons() {
    namespace touch = oa::kingdoms::ui::touch;
    Hand hand(tablet_view());
    OA_CHECK(touch::on_pointer(hand.overlay, 1, 300, 200).effect == Effect::none);
    OA_CHECK(touch::on_pointer(hand.overlay, 2, 300, 200).effect == Effect::none);
    OA_CHECK(touch::on_pointer(hand.overlay, 1, 36, 54).effect == Effect::consume);
    OA_CHECK(runs(touch::on_pointer(hand.overlay, 2, 36, 54), "TogglePause"));
    OA_CHECK(touch::on_pointer(hand.overlay, 1, 36, 86).effect == Effect::consume);
    (void)touch::on_pointer(hand.overlay, 2, 36, 86);
    OA_CHECK(hand.overlay.hud.sheet == hud::Sheet::speed);
    // The second button on a control is not its press.
    (void)touch::on_pointer(hand.overlay, 1, 300, 200, true);
    OA_CHECK(touch::on_pointer(hand.overlay, 1, 36, 54, true).effect == Effect::none);
    // Over a held finger's ring the mouse aims a wedge, and its press gives the order.
    (void)hand.tap(300, 200, delay);
    const hud::Point stop = hand.overlay.hud.radial->wedges[6].label;
    OA_CHECK(touch::on_pointer(hand.overlay, 0, stop.x, stop.y).effect == Effect::none);
    OA_CHECK(hand.overlay.hud.pad.radial_aim == uint8_t{6});
    const std::array<Step, 1> stopped{{{.kind = command, .command = "UnitCommand Stop"}}};
    OA_CHECK(touch::on_pointer(hand.overlay, 1, stop.x, stop.y).effect == Effect::consume);
    OA_CHECK(steps_are(touch::on_pointer(hand.overlay, 2, stop.x, stop.y), stopped));
}

/// A button is drawn pressed under the finger and acts as the finger lifts, once, with a sound.
/// A finger that slid off it takes the press back.
void a_button_acts_on_the_lift() {
    namespace touch = oa::kingdoms::ui::touch;
    Hand hand(tablet_view());
    const hud::Point pause = hand.middle(hud::Control::pause);
    const Decision down = hand.finger(1, pause.x, pause.y);
    OA_CHECK(down.effect == Effect::consume && !down.sound);
    OA_CHECK(hand.overlay.hud.pressed[0].control == hud::Control::pause);
    // The battle's pointer does not lie over it.
    OA_CHECK(touch::hides_pointer(hand.overlay));
    const Decision up = hand.finger(2, pause.x, pause.y);
    OA_CHECK(runs(up, "TogglePause"));
    OA_CHECK(up.sound);
    OA_CHECK(hand.overlay.hud.pressed[0].control == hud::Control::none);

    // A little beside the button is still on it: 22 points.
    (void)hand.finger(1, pause.x, pause.y);
    (void)hand.finger(0, 64 + 21, pause.y);
    OA_CHECK(runs(hand.finger(2, 64 + 21, pause.y), "TogglePause"));
    (void)hand.finger(1, pause.x, pause.y);
    (void)hand.finger(0, 64 + 22, pause.y);
    OA_CHECK(hand.overlay.hud.pressed[0].control == hud::Control::none);
    const Decision returned = hand.finger(2, pause.x, pause.y);
    OA_CHECK(returned.effect == Effect::consume && !returned.sound);

    // A latch is down with the finger, and one that slid off is not left on.
    const hud::Point queue = hand.middle(hud::Control::queue);
    OA_CHECK(!hand.finger(1, queue.x, queue.y).sound);
    OA_CHECK(hand.overlay.hud.latches.held(hud::Latch::queue));
    (void)hand.finger(0, 300, 200);
    OA_CHECK(!hand.overlay.hud.latches.active(hud::Latch::queue));
    (void)hand.finger(2, 300, 200);
    OA_CHECK(!hand.overlay.hud.latches.active(hud::Latch::queue));
    OA_CHECK(hand.tap(hud::Control::queue).sound);

    // One finger resting on the battlefield shows the pointer, and so does the mouse.
    OA_CHECK(touch::hides_pointer(hand.overlay));
    (void)hand.finger(1, 300, 200);
    OA_CHECK(!touch::hides_pointer(hand.overlay));
    (void)hand.finger(2, 300, 200);
    OA_CHECK(touch::hides_pointer(hand.overlay));
    (void)touch::on_pointer(hand.overlay, 0, 300, 200);
    OA_CHECK(!touch::hides_pointer(hand.overlay));
}

/// A held button shows what it does, in this game's words, and its lift does nothing.
void a_held_button_shows_its_help() {
    struct Help {
        hud::Control control{};
        const char* text{};
    };

    constexpr std::array<Help, 4> tablet{{
        {hud::Control::clear,
         "CLEAR: takes back the armed order or the building being placed, else clears the "
         "selection."},
        {hud::Control::centre, "MONARCH: selects your monarch."},
        {hud::Control::group_store, "STORE: stores the selection as the lowest free group."},
        {hud::Control::pause, "PAUSE: pauses or resumes the game."},
    }};
    Hand hand(tablet_view());
    for (const Help& help : tablet) {
        const hud::Point at = hand.middle(help.control);
        OA_CHECK(hand.hold(help.control).effect == Effect::none);
        const hud::Tip& tip = hand.overlay.hud.tip;
        if (tip.text != help.text)
            std::fprintf(stderr, "help: %s\n", tip.text.c_str());
        OA_CHECK(tip.text == help.text);
        OA_CHECK(tip.anchor.x == at.x && tip.anchor.y < at.y);
    }
    // It goes after two and a half seconds; one passed since the lift.
    OA_CHECK(hand.later(1499).effect == Effect::none);
    OA_CHECK(!hand.overlay.hud.tip.text.empty());
    (void)hand.later(1);
    OA_CHECK(hand.overlay.hud.tip.text.empty());
    // A latch held is held down, and shows none.
    (void)hand.hold(hud::Control::add);
    OA_CHECK(hand.overlay.hud.tip.text.empty());

    Hand phone(phone_view());
    OA_CHECK(phone.hold(hud::Control::order_slot, 1).effect == Effect::none);
    OA_CHECK(phone.overlay.hud.tip.text == "Order: tap to arm it, then tap where it goes.");
    (void)phone.hold(hud::Control::more);
    OA_CHECK(phone.overlay.hud.tip.text == "MORE: opens the ring of orders.");
    OA_CHECK(!phone.overlay.hud.radial.has_value());
}

/// The commands that store, select and add each group, from group 1.
struct GroupCommands {
    const char* store{};
    const char* select{};
    const char* add{};
};

constexpr std::array<GroupCommands, 9> group_commands{{
    {"CreateSquad 1", "RetrieveSquad 1", "RetrieveSquadAdd 1"},
    {"CreateSquad 2", "RetrieveSquad 2", "RetrieveSquadAdd 2"},
    {"CreateSquad 3", "RetrieveSquad 3", "RetrieveSquadAdd 3"},
    {"CreateSquad 4", "RetrieveSquad 4", "RetrieveSquadAdd 4"},
    {"CreateSquad 5", "RetrieveSquad 5", "RetrieveSquadAdd 5"},
    {"CreateSquad 6", "RetrieveSquad 6", "RetrieveSquadAdd 6"},
    {"CreateSquad 7", "RetrieveSquad 7", "RetrieveSquadAdd 7"},
    {"CreateSquad 8", "RetrieveSquad 8", "RetrieveSquadAdd 8"},
    {"CreateSquad 9", "RetrieveSquad 9", "RetrieveSquadAdd 9"},
}};

/// STORE fills the groups 1 to 9 in turn. Each then has a chip with its number of units: a tap
/// selects it, with ADD it joins the selection, and a hold stores the selection in it.
void the_chips_store_and_select_the_groups() {
    namespace touch = oa::kingdoms::ui::touch;
    for (const View& view : {tablet_view(), phone_view()}) {
        Hand hand(view);
        OA_CHECK(find(hand.overlay.frame, hud::Control::group_chip, 1) == nullptr);
        // With nothing selected there is nothing to store.
        OA_CHECK(hand.tap(hud::Control::group_store).effect == Effect::consume);
        hud::GroupTally groups{};
        for (uint8_t group = 1; group <= 9; ++group) {
            const GroupCommands& wanted = group_commands[group - 1U];
            // Two loose units are selected, which join the group.
            hud::GroupTally before = groups;
            before.add(0, true);
            before.add(0, true);
            touch::set_groups(hand.overlay, before);
            touch::refresh(hand.overlay, hand.view);
            const Decision stored = hand.tap(hud::Control::group_store);
            OA_CHECK(runs(stored, wanted.store));
            // The group's own sound is enough.
            OA_CHECK(!stored.sound);
            groups.add(group, false);
            groups.add(group, false);
            touch::set_groups(hand.overlay, groups);
            touch::refresh(hand.overlay, hand.view);
            OA_CHECK(hand.overlay.hud.group_counts[group] == 2);
            OA_CHECK(runs(hand.tap(hud::Control::group_chip, group), wanted.select));
            (void)hand.tap(hud::Control::add);
            OA_CHECK(runs(hand.tap(hud::Control::group_chip, group), wanted.add));
            if (hand.overlay.hud.latches.active(hud::Latch::add))
                (void)hand.tap(hud::Control::add);
            // A hold with nothing selected leaves the group as it is.
            OA_CHECK(hand.hold(hud::Control::group_chip, group).effect == Effect::none);
            touch::set_groups(hand.overlay, before);
            touch::refresh(hand.overlay, hand.view);
            if (group > 1) {
                const std::array<Step, 1> held{{{.kind = command, .command = "CreateSquad 1"}}};
                OA_CHECK(steps_are(hand.hold(hud::Control::group_chip, 1), held));
            }
        }
        // All nine are taken.
        groups.add(0, true);
        touch::set_groups(hand.overlay, groups);
        touch::refresh(hand.overlay, hand.view);
        OA_CHECK(hand.tap(hud::Control::group_store).effect == Effect::consume);
    }
}

/// While View is held the pad's face buttons and D-pad are the groups 1 to 8, and the ring has
/// all nine: the wedge under the pointer is selected as View comes up, or by a click.
void the_pad_stores_and_selects_the_groups() {
    namespace touch = oa::kingdoms::ui::touch;
    const View view{.width = 640, .height = 480, .pad = true, .faction = "veringame"};
    Hand hand(view);
    hud::GroupTally groups = nine_groups();
    groups.add(0, true);
    touch::set_groups(hand.overlay, groups);
    // Up, right, down, left, Y, B, A and X, by their SDL numbers.
    constexpr std::array<int, 8> buttons{11, 14, 12, 13, 3, 1, 0, 2};
    (void)touch::on_pad(hand.overlay, back, true, 0, 0);
    for (std::size_t at = 0; at < buttons.size(); ++at) {
        OA_CHECK(touch::on_pad(hand.overlay, buttons[at], true, 0, 0).effect == Effect::consume);
        (void)hand.later(20);
        OA_CHECK(
            runs(touch::on_pad(hand.overlay, buttons[at], false, 0, 0), group_commands[at].select)
        );
        (void)touch::on_pad(hand.overlay, buttons[at], true, 0, 0);
        const std::array<Step, 1> held{{{.kind = command, .command = group_commands[at].store}}};
        OA_CHECK(steps_are(hand.later(delay), held));
        OA_CHECK(touch::on_pad(hand.overlay, buttons[at], false, 0, 0).effect == Effect::consume);
    }
    OA_CHECK(touch::on_pad(hand.overlay, back, false, 0, 0).effect == Effect::consume);
    // Out of the layer B is the battle's again.
    OA_CHECK(touch::on_pad(hand.overlay, 1, true, 0, 0).effect == Effect::none);

    for (uint8_t group = 1; group <= 9; ++group) {
        (void)touch::on_pad(hand.overlay, back, true, 0, 0);
        (void)hand.later(delay);
        OA_CHECK(hand.overlay.hud.pad.group_ring.has_value());
        const hud::Point wedge = hand.middle(hud::Control::group_wedge, group);
        (void)touch::on_pointer(hand.overlay, 0, wedge.x, wedge.y);
        (void)hand.later(16);
        OA_CHECK(hand.overlay.hud.pad.group_ring->aim == group);
        const char* select = group_commands[group - 1U].select;
        OA_CHECK(runs(touch::on_pad(hand.overlay, back, false, wedge.x, wedge.y), select));
        OA_CHECK(!hand.overlay.groups_held);
        // The pointer's press held on it stores the selection there.
        (void)touch::on_pad(hand.overlay, back, true, 0, 0);
        (void)hand.later(delay);
        (void)touch::on_pointer(hand.overlay, 1, wedge.x, wedge.y);
        const std::array<Step, 1> held{
            {{.kind = command, .command = group_commands[group - 1U].store}}
        };
        OA_CHECK(steps_are(hand.later(delay), held));
        OA_CHECK(touch::on_pointer(hand.overlay, 2, wedge.x, wedge.y).effect == Effect::consume);
        OA_CHECK(
            touch::on_pad(hand.overlay, back, false, wedge.x, wedge.y).effect == Effect::consume
        );
        // A click selects it too, and then the release gives nothing more.
        (void)touch::on_pad(hand.overlay, back, true, 0, 0);
        (void)hand.later(delay);
        (void)touch::on_pointer(hand.overlay, 1, wedge.x, wedge.y);
        OA_CHECK(runs(touch::on_pointer(hand.overlay, 2, wedge.x, wedge.y), select));
        OA_CHECK(
            touch::on_pad(hand.overlay, back, false, wedge.x, wedge.y).effect == Effect::consume
        );
    }
}

/// Returns a builder's buttons, 48 pixels square from 8,400, in one row.
oa::kingdoms::ui::touch::BuildMenu builder(uint8_t count, bool factory) {
    oa::kingdoms::ui::touch::BuildMenu menu{.count = count, .factory = factory};
    for (int at = 0; at < count; ++at)
        menu.buttons[static_cast<std::size_t>(at)] = {
            .at = {8 + 48 * at, 400, 48, 48}, .available = true
        };
    return menu;
}

/// The build ring has the builder's own buttons, six to a page. A wedge clicks its button where
/// the match shows it and brings the pointer back.
void the_build_ring_presses_the_build_buttons() {
    namespace touch = oa::kingdoms::ui::touch;
    const View view{.width = 640, .height = 480, .pad = true, .faction = "veringame"};
    const auto click = [](int x, bool right = false) {
        return std::array<Step, 4>{{
            {.kind = move, .x = x, .y = 424},
            {.kind = press, .x = x, .y = 424, .right = right},
            {.kind = lift, .x = x, .y = 424, .right = right},
            {.kind = move, .x = 320, .y = 200},
        }};
    };
    const auto aim = [](Hand& hand, std::size_t slot) {
        const hud::Rect& at = hand.overlay.hud.build_ring->wedges[slot].picture;
        (void)touch::on_pointer(hand.overlay, 0, at.x + at.width / 2, at.y + at.height / 2);
    };
    Hand hand(view);
    touch::set_build(hand.overlay, builder(8, false));
    (void)touch::on_pad(hand.overlay, left_shoulder, true, 320, 200);
    OA_CHECK(hand.overlay.hud.build_ring.has_value());
    if (!hand.overlay.hud.build_ring)
        return;
    // Clockwise from the top, with the page's wedges to the left and the right.
    constexpr std::array<int16_t, 8> first{0, 1, -1, 2, 3, 4, -1, 5};
    for (std::size_t slot = 0; slot < first.size(); ++slot)
        OA_CHECK(hand.overlay.hud.build_ring->wedges[slot].gadget == first[slot]);
    OA_CHECK(hand.overlay.hud.build_ring->wedges[2].kind == hud::BuildWedgeKind::next);
    OA_CHECK(hand.overlay.hud.build_ring->wedges[2].available);
    // The release over a wedge picks up its building and closes the ring.
    aim(hand, 4);
    OA_CHECK(steps_are(
        touch::on_pad(hand.overlay, left_shoulder, false, 320, 200), click(8 + 48 * 3 + 24)
    ));
    OA_CHECK(!hand.overlay.hud.build_ring.has_value());

    // NEXT turns to the last two, and the ring stays open without its button.
    (void)touch::on_pad(hand.overlay, left_shoulder, true, 320, 200);
    aim(hand, 2);
    OA_CHECK(touch::on_pad(hand.overlay, left_shoulder, false, 320, 200).effect == Effect::consume);
    OA_CHECK(hand.overlay.hud.build_ring.has_value());
    constexpr std::array<int16_t, 8> second{6, 7, -1, -1, -1, -1, -1, -1};
    for (std::size_t slot = 0; slot < second.size(); ++slot)
        OA_CHECK(hand.overlay.hud.build_ring->wedges[slot].gadget == second[slot]);
    // An empty wedge gives nothing, A gives the aimed one, and B closes the ring.
    aim(hand, 3);
    OA_CHECK(touch::on_pad(hand.overlay, 0, true, 320, 200).effect == Effect::consume);
    OA_CHECK(hand.overlay.hud.build_ring.has_value());
    aim(hand, 1);
    OA_CHECK(steps_are(touch::on_pad(hand.overlay, 0, true, 320, 200), click(8 + 48 * 7 + 24)));
    OA_CHECK(!hand.overlay.hud.build_ring.has_value());
    (void)touch::on_pad(hand.overlay, left_shoulder, true, 320, 200);
    OA_CHECK(touch::on_pad(hand.overlay, 1, true, 320, 200).effect == Effect::consume);
    OA_CHECK(!hand.overlay.hud.build_ring.has_value());
    (void)touch::on_pad(hand.overlay, left_shoulder, false, 320, 200);

    // A factory's ring stays for more. The mouse's second button takes one back, and the ring's
    // own button closes it.
    touch::set_build(hand.overlay, builder(3, true));
    (void)touch::on_pad(hand.overlay, left_shoulder, true, 320, 200);
    OA_CHECK(!hand.overlay.hud.build_ring->wedges[2].available);
    aim(hand, 1);
    for (int times = 0; times < 2; ++times)
        OA_CHECK(steps_are(touch::on_pad(hand.overlay, 0, true, 320, 200), click(8 + 48 + 24)));
    const hud::Rect& wedge = hand.overlay.hud.build_ring->wedges[1].picture;
    std::array<Step, 4> less = click(8 + 48 + 24, true);
    less[3].x = wedge.x + 5;
    less[3].y = wedge.y + 5;
    OA_CHECK(steps_are(touch::on_pointer(hand.overlay, 1, wedge.x + 5, wedge.y + 5, true), less));
    (void)touch::on_key(hand.overlay, 1073741928, true);
    OA_CHECK(touch::on_pad(hand.overlay, 0, true, 320, 200).five);
    (void)touch::on_key(hand.overlay, 1073741928, false);
    OA_CHECK(touch::on_pad(hand.overlay, left_shoulder, false, 320, 200).effect == Effect::consume);
    OA_CHECK(!hand.overlay.hud.build_ring.has_value());
    // It closes with the builder's selection too.
    (void)touch::on_pad(hand.overlay, left_shoulder, true, 320, 200);
    touch::set_build(hand.overlay, builder(0, false));
    OA_CHECK(!hand.overlay.hud.build_ring.has_value());
}

/// The ring's wedges show the portraits the match drew on its buttons.
void the_build_ring_shows_the_portraits() {
    namespace touch = oa::kingdoms::ui::touch;
    Hand hand({.width = 640, .height = 480, .pad = true, .faction = "veringame"});
    touch::set_build(hand.overlay, builder(2, false));
    (void)touch::on_pad(hand.overlay, left_shoulder, true, 320, 200);
    touch::refresh(hand.overlay, hand.view);
    std::vector<uint16_t> frame(std::size_t{640} * 480);
    constexpr std::array<uint16_t, 2> colours{31U << 10U, 31U << 5U};
    for (std::size_t at = 0; at < colours.size(); ++at)
        for (std::size_t y = 400; y < 448; ++y)
            for (std::size_t x = 0; x < 48; ++x)
                frame[y * 640 + 8 + 48 * at + x] = colours[at];
    touch::paint_frame(hand.overlay, frame.data(), 640, 480, 640, nullptr, 0);
    for (std::size_t at = 0; at < colours.size(); ++at) {
        const hud::Rect& shown = hand.overlay.hud.build_ring->wedges[at].picture;
        const int middle = (shown.y + shown.height / 2) * 640 + shown.x + shown.width / 2;
        OA_CHECK(frame[static_cast<std::size_t>(middle)] == colours[at]);
    }
}

void a_pinch_leaves_the_buttons_and_the_phone_picture_is_gilt() {
    Overlay overlay = laid_phone();
    const int scale = overlay.scale_milli;
    (void)oa::kingdoms::ui::touch::on_finger(overlay, 1, 0, 200, 200);
    (void)oa::kingdoms::ui::touch::on_finger(overlay, 1, 1, 280, 200);
    // The spread is read once both fingers have moved, or one has moved twice.
    (void)oa::kingdoms::ui::touch::on_finger(overlay, 0, 1, 360, 200);
    (void)oa::kingdoms::ui::touch::on_finger(overlay, 0, 1, 420, 200);
    OA_CHECK(overlay.scale_milli == scale);

    constexpr int wide = 1040;
    constexpr int high = 480;
    std::vector<uint16_t> frame(static_cast<std::size_t>(wide * high));
    std::vector<uint32_t> picture(frame.size(), 0x12345678u);
    oa::kingdoms::ui::touch::paint_frame(
        overlay, frame.data(), wide, high, wide, picture.data(), static_cast<int>(picture.size())
    );
    const uint16_t gilt = static_cast<uint16_t>((25 << 10) | (21 << 5) | 13);
    const hud::ControlRect* guard = find(overlay.frame, hud::Control::order_slot, 3);
    OA_CHECK(guard != nullptr);
    bool filled = false;
    bool lettered = false;
    for (int y = guard->rect.y; y < guard->rect.y + guard->rect.height; ++y) {
        for (int x = guard->rect.x; x < guard->rect.x + guard->rect.width; ++x) {
            const uint16_t sample = frame[static_cast<std::size_t>(y * wide + x)];
            if (sample == gilt) {
                filled = true;
                OA_CHECK(picture[static_cast<std::size_t>(y * wide + x)] == 0xffcead6bu);
            } else if (sample != 0) {
                lettered = true;
            }
        }
    }
    OA_CHECK(filled);
    OA_CHECK(lettered);
    OA_CHECK(frame[0] == 0);
    // A pixel no control covers keeps the picture's own colour.
    OA_CHECK(picture[0] == 0x12345678u);
}

/// Control size grows the places, QUEUE and ADD can turn off after one action, and a hold or a
/// box asks for a haptic.
void control_size_latches_and_a_haptic() {
    Overlay grown{};
    View view{
        .width = 640,
        .height = 480,
        .finger = true,
        .faction = "veringame",
        .control_scale = 1.5F,
        .latch_one_action = true
    };
    oa::kingdoms::ui::touch::refresh(grown, view);
    OA_CHECK(grown.scale_milli == 1500);
    OA_CHECK(grown.hud.latch_mode == hud::LatchMode::one_action);
    const Overlay usual = laid(640, 480, true, false);
    OA_CHECK(usual.scale_milli == 1000);
    OA_CHECK(usual.hud.latch_mode == hud::LatchMode::stay_on);

    Hand hand(tablet_view());
    (void)hand.finger(1, 200, 150);
    hand.view.now_ms += delay;
    (void)hand.finger(0, 202, 150);
    OA_CHECK(hand.overlay.haptic_pulse == 1);
    (void)hand.finger(0, 240, 180);
    OA_CHECK(hand.overlay.haptic_pulse == 2);
}

/// Button prompts and Scheme change the pad HUD. Off hides the badges; Nintendo
/// changes the glyphs; Sticks changes the button map. The defaults stay Xbox.
void prompts_and_scheme_reach_the_pad_hud() {
    using oa::kingdoms::ui::touch::View;
    Overlay overlay{};
    View view{.width = 640, .height = 480, .finger = true, .pad = true, .faction = "veringame"};
    oa::kingdoms::ui::touch::refresh(overlay, view);
    OA_CHECK(overlay.hud.pad.badges);
    OA_CHECK(overlay.hud.pad.glyphs == pad::GlyphStyle::xbox);
    OA_CHECK(overlay.hud.pad.map.scheme == pad::Scheme::trackpads);
    view.prompts = pad::Prompts::off;
    oa::kingdoms::ui::touch::refresh(overlay, view);
    OA_CHECK(!overlay.hud.pad.badges);
    view.prompts = pad::Prompts::nintendo;
    view.scheme = pad::Scheme::sticks;
    oa::kingdoms::ui::touch::refresh(overlay, view);
    OA_CHECK(overlay.hud.pad.badges);
    OA_CHECK(overlay.hud.pad.glyphs == pad::GlyphStyle::nintendo);
    OA_CHECK(overlay.hud.pad.map.scheme == pad::Scheme::sticks);
}

} // namespace

int main() {
    control_size_latches_and_a_haptic();
    tablet_uses_the_design_places();
    phone_and_pad_use_their_screens();
    the_ring_and_the_pad_map_are_the_shared_ones();
    commands_and_events_follow_the_installed_table();
    view_has_a_tap_and_holds_a_layer();
    nothing_lies_over_the_build_buttons();
    no_button_lies_on_the_panel();
    a_held_finger_opens_the_order_ring();
    an_open_ring_or_sheet_closes();
    a_finger_on_the_field_makes_gestures();
    a_finger_places_a_building();
    a_held_latch_serves_another_finger();
    speed_and_chat_do_what_they_say();
    a_phone_reaches_every_command();
    the_mouse_presses_the_buttons();
    a_drag_moves_the_map();
    a_button_acts_on_the_lift();
    a_held_button_shows_its_help();
    the_chips_store_and_select_the_groups();
    the_pad_stores_and_selects_the_groups();
    the_build_ring_presses_the_build_buttons();
    the_build_ring_shows_the_portraits();
    a_pinch_leaves_the_buttons_and_the_phone_picture_is_gilt();
    prompts_and_scheme_reach_the_pad_hud();
    return oa::test::check_exit_status();
}
