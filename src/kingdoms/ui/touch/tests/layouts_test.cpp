// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every place, in order, of Kingdoms' tablet, phone and pad screens on the
// shared touch HUD, in both hands; the order ring, the shared pad map, and
// the commands the overlay asks the battle to run.
#include "oa/kingdoms/ui/touch.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/pad_controls.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <span>
#include <vector>

namespace {

namespace hud = oa::ui::touch_hud;
namespace pad = oa::ui::pad_controls;
using oa::kingdoms::ui::touch::Decision;
using oa::kingdoms::ui::touch::Effect;
using oa::kingdoms::ui::touch::Mark;
using oa::kingdoms::ui::touch::Overlay;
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

Overlay laid(int width, int height, bool finger, bool pad_on, bool left = false) {
    Overlay overlay{};
    const View view{width, height, left, finger, pad_on, "veringame"};
    oa::kingdoms::ui::touch::refresh(overlay, view);
    return overlay;
}

/// One control an overlay must hold: its place in the window and the text drawn on it.
struct Place {
    hud::Control control{hud::Control::none};
    uint8_t index{};
    hud::Rect at{};
    const char* label{}; ///< null where the battle chooses the text: a group, BUILD or ORDERS
};

// The places are the flow map's, in its order, less INFO and SELECT, which the overlay leaves
// out. A place grows with the window from the 640 by 480 canvas by truncation, at most twice, and
// a column of 400 or more keeps its distance from the right edge.

/// The tablet screen in a 640 by 480 window, at 1000 thousandths.
constexpr std::array<Place, 15> tablet_places{{
    {hud::Control::menu, 0, {8, 8, 56, 28}, "MENU"},
    {hud::Control::pause, 0, {8, 40, 56, 28}, "PAUSE"},
    {hud::Control::speed, 0, {8, 72, 56, 28}, "SPEED"},
    {hud::Control::chat, 0, {8, 104, 56, 28}, "CHAT"},
    {hud::Control::centre, 0, {8, 136, 56, 28}, "MONARCH"},
    {hud::Control::follow, 0, {8, 168, 56, 28}, "FOLLOW"},
    {hud::Control::next_unit, 0, {8, 200, 56, 28}, "NEXT"},
    {hud::Control::times_five, 0, {448, 271, 56, 28}, "x5"},
    {hud::Control::clear, 0, {448, 303, 56, 28}, "CLEAR"},
    {hud::Control::add, 0, {448, 335, 56, 28}, "ADD"},
    {hud::Control::queue, 0, {448, 367, 56, 28}, "QUEUE"},
    {hud::Control::group_chip, 1, {72, 397, 48, 28}, nullptr},
    {hud::Control::group_chip, 2, {124, 397, 48, 28}, nullptr},
    {hud::Control::group_chip, 3, {176, 397, 48, 28}, nullptr},
    {hud::Control::group_store, 0, {228, 397, 56, 28}, "STORE"},
}};
/// The tablet screen in a 640 by 480 window, left-handed, at 1000 thousandths.
constexpr std::array<Place, 15> tablet_left_places{{
    {hud::Control::menu, 0, {576, 8, 56, 28}, "MENU"},
    {hud::Control::pause, 0, {576, 40, 56, 28}, "PAUSE"},
    {hud::Control::speed, 0, {576, 72, 56, 28}, "SPEED"},
    {hud::Control::chat, 0, {576, 104, 56, 28}, "CHAT"},
    {hud::Control::centre, 0, {576, 136, 56, 28}, "MONARCH"},
    {hud::Control::follow, 0, {576, 168, 56, 28}, "FOLLOW"},
    {hud::Control::next_unit, 0, {576, 200, 56, 28}, "NEXT"},
    {hud::Control::times_five, 0, {136, 271, 56, 28}, "x5"},
    {hud::Control::clear, 0, {136, 303, 56, 28}, "CLEAR"},
    {hud::Control::add, 0, {136, 335, 56, 28}, "ADD"},
    {hud::Control::queue, 0, {136, 367, 56, 28}, "QUEUE"},
    {hud::Control::group_chip, 1, {520, 397, 48, 28}, nullptr},
    {hud::Control::group_chip, 2, {468, 397, 48, 28}, nullptr},
    {hud::Control::group_chip, 3, {416, 397, 48, 28}, nullptr},
    {hud::Control::group_store, 0, {356, 397, 56, 28}, "STORE"},
}};
/// The tablet screen in a 1920 by 1080 window, at 2000 thousandths.
constexpr std::array<Place, 15> tablet_wide_places{{
    {hud::Control::menu, 0, {16, 16, 112, 56}, "MENU"},
    {hud::Control::pause, 0, {16, 80, 112, 56}, "PAUSE"},
    {hud::Control::speed, 0, {16, 144, 112, 56}, "SPEED"},
    {hud::Control::chat, 0, {16, 208, 112, 56}, "CHAT"},
    {hud::Control::centre, 0, {16, 272, 112, 56}, "MONARCH"},
    {hud::Control::follow, 0, {16, 336, 112, 56}, "FOLLOW"},
    {hud::Control::next_unit, 0, {16, 400, 112, 56}, "NEXT"},
    {hud::Control::times_five, 0, {1536, 542, 112, 56}, "x5"},
    {hud::Control::clear, 0, {1536, 606, 112, 56}, "CLEAR"},
    {hud::Control::add, 0, {1536, 670, 112, 56}, "ADD"},
    {hud::Control::queue, 0, {1536, 734, 112, 56}, "QUEUE"},
    {hud::Control::group_chip, 1, {144, 794, 96, 56}, nullptr},
    {hud::Control::group_chip, 2, {248, 794, 96, 56}, nullptr},
    {hud::Control::group_chip, 3, {352, 794, 96, 56}, nullptr},
    {hud::Control::group_store, 0, {456, 794, 112, 56}, "STORE"},
}};
/// The phone screen in a 852 by 393 window, at 818 thousandths.
constexpr std::array<Place, 13> phone_places{{
    {hud::Control::build_drawer, 0, {777, 132, 68, 22}, nullptr},
    {hud::Control::queue, 0, {777, 158, 68, 22}, "QUEUE"},
    {hud::Control::add, 0, {777, 184, 68, 22}, "ADD"},
    {hud::Control::clear, 0, {777, 211, 68, 22}, "CLEAR"},
    {hud::Control::order_slot, 0, {6, 80, 52, 27}, "MOVE"},
    {hud::Control::order_slot, 1, {6, 112, 52, 27}, "ATTACK"},
    {hud::Control::order_slot, 2, {6, 145, 52, 27}, "PATROL"},
    {hud::Control::order_slot, 3, {6, 178, 52, 27}, "GUARD"},
    {hud::Control::order_slot, 4, {6, 211, 52, 27}, "STOP"},
    {hud::Control::order_slot, 5, {6, 243, 52, 27}, "HEAL"},
    {hud::Control::more, 0, {6, 276, 52, 27}, "MORE"},
    {hud::Control::pause, 0, {713, 80, 57, 14}, "PAUSE"},
    {hud::Control::menu, 0, {713, 98, 57, 14}, "MENU"},
}};
/// The phone screen in a 852 by 393 window, left-handed, at 818 thousandths.
constexpr std::array<Place, 13> phone_left_places{{
    {hud::Control::build_drawer, 0, {7, 132, 68, 22}, nullptr},
    {hud::Control::queue, 0, {7, 158, 68, 22}, "QUEUE"},
    {hud::Control::add, 0, {7, 184, 68, 22}, "ADD"},
    {hud::Control::clear, 0, {7, 211, 68, 22}, "CLEAR"},
    {hud::Control::order_slot, 0, {794, 80, 52, 27}, "MOVE"},
    {hud::Control::order_slot, 1, {794, 112, 52, 27}, "ATTACK"},
    {hud::Control::order_slot, 2, {794, 145, 52, 27}, "PATROL"},
    {hud::Control::order_slot, 3, {794, 178, 52, 27}, "GUARD"},
    {hud::Control::order_slot, 4, {794, 211, 52, 27}, "STOP"},
    {hud::Control::order_slot, 5, {794, 243, 52, 27}, "HEAL"},
    {hud::Control::more, 0, {794, 276, 52, 27}, "MORE"},
    {hud::Control::pause, 0, {82, 80, 57, 14}, "PAUSE"},
    {hud::Control::menu, 0, {82, 98, 57, 14}, "MENU"},
}};
/// The pad HUD in a 640 by 480 window, at 1000 thousandths.
constexpr std::array<Place, 3> pad_places{{
    {hud::Control::queue, 0, {8, 397, 70, 28}, "QUEUE"},
    {hud::Control::add, 0, {82, 397, 62, 28}, "ADD"},
    {hud::Control::force, 0, {148, 397, 72, 28}, "FORCE"},
}};
/// The pad HUD in a 640 by 480 window, left-handed, at 1000 thousandths.
constexpr std::array<Place, 3> pad_left_places{{
    {hud::Control::queue, 0, {562, 397, 70, 28}, "QUEUE"},
    {hud::Control::add, 0, {496, 397, 62, 28}, "ADD"},
    {hud::Control::force, 0, {420, 397, 72, 28}, "FORCE"},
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

    // A left hand mirrors the controls. The side panel and the bottom bar stay.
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
    const Overlay phone = laid(852, 393, true, false);
    OA_CHECK(std::strcmp(phone.screen, "oa_touch_phone") == 0);
    OA_CHECK(phone.scale_milli == 818);
    expect_places(phone, phone_places);
    expect_rect(phone.frame.minimap, 777, 81, 68, 45);
    expect_rect(phone.frame.status, 122, 80, 245, 14);
    OA_CHECK(phone.frame.side_panel.width == 0);
    OA_CHECK(phone.frame.bottom_bar.width == 0);
    OA_CHECK(find(phone.frame, hud::Control::select_menu) == nullptr);

    // A left hand mirrors the controls. The minimap and the status pill stay.
    const Overlay phone_left = laid(852, 393, true, false, true);
    expect_places(phone_left, phone_left_places);
    expect_rect(phone_left.frame.minimap, 777, 81, 68, 45);
    expect_rect(phone_left.frame.status, 122, 80, 245, 14);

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
    OA_CHECK(
        oa::kingdoms::ui::touch::command_for(
            hud::Control::radial_item, static_cast<uint8_t>(hud::RadialItem::cloak)
        ) != nullptr
    );
    OA_CHECK(oa::kingdoms::ui::touch::command_for(hud::Control::info, 0) == nullptr);
    OA_CHECK(oa::kingdoms::ui::touch::command_for(hud::Control::select_menu, 0) == nullptr);
    OA_CHECK(oa::kingdoms::ui::touch::command_for(hud::Control::speed, 0) == nullptr);
    OA_CHECK(!oa::kingdoms::ui::touch::pinch_zooms());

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

    OA_CHECK(oa::kingdoms::ui::touch::grip_key(1073741928));
    const Decision queue = oa::kingdoms::ui::touch::on_key(overlay, 1073741928, true);
    OA_CHECK(queue.effect == Effect::consume);
    OA_CHECK(queue.shift);
    const Decision force = oa::kingdoms::ui::touch::on_key(overlay, 1073741929, true);
    OA_CHECK(force.control);
    const Decision groups = oa::kingdoms::ui::touch::on_key(overlay, 1073741931, true);
    OA_CHECK(groups.effect == Effect::consume);
    oa::kingdoms::ui::touch::refresh(overlay, View{640, 480, false, false, true, "veringame"});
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

    const Decision build = oa::kingdoms::ui::touch::on_pad(overlay, 9, true, 320, 200);
    OA_CHECK(build.effect == Effect::consume);
    OA_CHECK(overlay.hud.build_ring.has_value());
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
/// The hold delay these presses are timed by, in milliseconds.
constexpr uint32_t delay = 350;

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

void a_pinch_does_not_zoom_and_the_phone_picture_is_gilt() {
    Overlay overlay = laid(852, 393, true, false);
    const int scale = overlay.scale_milli;
    (void)oa::kingdoms::ui::touch::on_finger(overlay, 1, 0, 200, 200);
    (void)oa::kingdoms::ui::touch::on_finger(overlay, 1, 1, 280, 200);
    // The spread is read once both fingers have moved, or one has moved twice.
    (void)oa::kingdoms::ui::touch::on_finger(overlay, 0, 1, 360, 200);
    (void)oa::kingdoms::ui::touch::on_finger(overlay, 0, 1, 420, 200);
    OA_CHECK(overlay.saw_pinch);
    OA_CHECK(overlay.scale_milli == scale);
    OA_CHECK(!oa::kingdoms::ui::touch::pinch_zooms());

    std::vector<uint16_t> frame(static_cast<std::size_t>(852 * 393));
    std::vector<uint32_t> picture(frame.size(), 0x12345678u);
    oa::kingdoms::ui::touch::paint_frame(
        overlay, frame.data(), 852, 393, 852, picture.data(), static_cast<int>(picture.size())
    );
    const uint16_t gilt = static_cast<uint16_t>((25 << 10) | (21 << 5) | 13);
    const hud::ControlRect* guard = find(overlay.frame, hud::Control::order_slot, 3);
    OA_CHECK(guard != nullptr);
    bool filled = false;
    bool lettered = false;
    for (int y = guard->rect.y; y < guard->rect.y + guard->rect.height; ++y) {
        for (int x = guard->rect.x; x < guard->rect.x + guard->rect.width; ++x) {
            const uint16_t sample = frame[static_cast<std::size_t>(y * 852 + x)];
            if (sample == gilt) {
                filled = true;
                OA_CHECK(picture[static_cast<std::size_t>(y * 852 + x)] == 0xffcead6bu);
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

} // namespace

int main() {
    tablet_uses_the_design_places();
    phone_and_pad_use_their_screens();
    the_ring_and_the_pad_map_are_the_shared_ones();
    commands_and_events_follow_the_installed_table();
    view_has_a_tap_and_holds_a_layer();
    a_pinch_does_not_zoom_and_the_phone_picture_is_gilt();
    return oa::test::check_exit_status();
}
