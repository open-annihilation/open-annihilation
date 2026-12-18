// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' places on the shared touch HUD, the shared pad map, and the
// commands the overlay asks the battle to run.
#include "oa/kingdoms/ui/touch.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/pad_controls.hpp"

#include <cstring>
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

void tablet_uses_the_design_places() {
    const Overlay overlay = laid(640, 480, true, false);
    OA_CHECK(std::strcmp(overlay.screen, "oa_touch_tablet") == 0);
    OA_CHECK(overlay.scale_milli == 1000);
    const hud::ControlRect* menu = find(overlay.frame, hud::Control::menu);
    OA_CHECK(menu != nullptr);
    expect_rect(menu->rect, 8, 8, 56, 28);
    const hud::ControlRect* monarch = find(overlay.frame, hud::Control::centre);
    OA_CHECK(monarch != nullptr);
    expect_rect(monarch->rect, 8, 136, 56, 28);
    OA_CHECK(hud::control_label(hud::Control::centre, 0, overlay.hud) == "MONARCH");
    OA_CHECK(find(overlay.frame, hud::Control::info) == nullptr);
    OA_CHECK(find(overlay.frame, hud::Control::select_menu) == nullptr);
    expect_rect(overlay.frame.side_panel, 512, 128, 128, 352);
    expect_rect(overlay.frame.bottom_bar, 0, 431, 512, 49);
    const Overlay mirror = laid(640, 480, true, false, true);
    const hud::ControlRect* moved = find(mirror.frame, hud::Control::menu);
    OA_CHECK(moved != nullptr);
    expect_rect(moved->rect, 576, 8, 56, 28);
    expect_rect(mirror.frame.side_panel, 512, 128, 128, 352);
}

void phone_and_pad_use_their_screens() {
    const Overlay phone = laid(852, 393, true, false);
    OA_CHECK(std::strcmp(phone.screen, "oa_touch_phone") == 0);
    OA_CHECK(phone.scale_milli == 818);
    const hud::ControlRect* guard = find(phone.frame, hud::Control::order_slot, 3);
    OA_CHECK(guard != nullptr);
    expect_rect(guard->rect, 6, 178, 52, 27);
    OA_CHECK(hud::control_label(hud::Control::order_slot, 3, phone.hud) == "GUARD");
    const hud::ControlRect* build = find(phone.frame, hud::Control::build_drawer);
    OA_CHECK(build != nullptr);
    expect_rect(build->rect, 777, 132, 68, 22);
    OA_CHECK(phone.frame.side_panel.width == 0);
    OA_CHECK(find(phone.frame, hud::Control::select_menu) == nullptr);

    const Overlay deck = laid(640, 480, false, true);
    OA_CHECK(std::strcmp(deck.screen, "oa_pad_hud") == 0);
    const hud::ControlRect* queue = find(deck.frame, hud::Control::queue);
    OA_CHECK(queue != nullptr);
    expect_rect(queue->rect, 8, 397, 70, 28);
    expect_rect(deck.frame.status, 140, 8, 232, 18);
    OA_CHECK(find(deck.frame, hud::Control::menu) == nullptr);

    const Overlay idle = laid(640, 480, false, false);
    OA_CHECK(std::strcmp(idle.screen, "veringame") == 0);
    OA_CHECK(!idle.active);
    OA_CHECK(idle.frame.control_count == 0);
}

void the_ring_and_the_pad_map_are_the_shared_ones() {
    hud::Viewport viewport{};
    viewport.game = hud::Game::kingdoms;
    viewport.width = 640;
    viewport.height = 480;
    viewport.px_per_point = 1.0f;
    hud::RadialAvailability availability{};
    availability.orders.fill(true);
    availability.info = true;
    availability.type = true;
    const hud::Radial radial = hud::make_radial({320, 200}, availability, viewport);
    OA_CHECK(radial.wedges[0].item == hud::RadialItem::move);
    OA_CHECK(radial.wedges[3].item == hud::RadialItem::special);
    OA_CHECK(radial.wedges[4].item == hud::RadialItem::heal);
    OA_CHECK(radial.wedges[6].item == hud::RadialItem::stop);
    OA_CHECK(radial.wedges[10].item == hud::RadialItem::cloak);
    OA_CHECK(radial.wedges[11].item == hud::RadialItem::guard);
    const auto aimed = hud::radial_hit(radial, radial.wedges[6].label, viewport);
    OA_CHECK(aimed.has_value() && *aimed == hud::RadialItem::stop);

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
    oa::kingdoms::ui::touch::paint_frame(overlay, frame.data(), 852, 393, 852, nullptr, 0);
    const uint16_t gilt = static_cast<uint16_t>((25 << 10) | (21 << 5) | 13);
    const hud::ControlRect* guard = find(overlay.frame, hud::Control::order_slot, 3);
    OA_CHECK(guard != nullptr);
    bool filled = false;
    bool lettered = false;
    for (int y = guard->rect.y; y < guard->rect.y + guard->rect.height; ++y) {
        for (int x = guard->rect.x; x < guard->rect.x + guard->rect.width; ++x) {
            const uint16_t sample = frame[static_cast<std::size_t>(y * 852 + x)];
            if (sample == gilt)
                filled = true;
            else if (sample != 0)
                lettered = true;
        }
    }
    OA_CHECK(filled);
    OA_CHECK(lettered);
    OA_CHECK(frame[0] == 0);
}

} // namespace

int main() {
    tablet_uses_the_design_places();
    phone_and_pad_use_their_screens();
    the_ring_and_the_pad_map_are_the_shared_ones();
    commands_and_events_follow_the_installed_table();
    a_pinch_does_not_zoom_and_the_phone_picture_is_gilt();
    return oa::test::check_exit_status();
}
