// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' profile for the shared touch HUD (the flow map's places, the order
// ring, MONARCH and the phone's orders), the shared pad map, and the commands
// the installed key table already names.
#include "oa/kingdoms/ui/touch.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/present/output.hpp"
#include "oa/ui/pad_controls.hpp"
#include "oa/ui/paint/painter.hpp"
#include "oa/ui/touch_hud/touch_hud_paint.hpp"

#include <algorithm>
#include <array>
#include <exception>
#include <memory>
#include <optional>
#include <string>

namespace oa::kingdoms::ui::touch {
namespace {

namespace hud = oa::ui::touch_hud;
namespace pad = oa::ui::pad_controls;
namespace gestures = oa::ui::touch_gestures;

namespace paint = oa::ui::paint;
namespace text_font = oa::platform::text_font;
namespace output = oa::present::output;

/// The tablet screen's controls on the flow map's 640 by 480 canvas, in its order.
constexpr std::array<hud::DesignPlace, 15> tablet_places{{
    {hud::Control::menu, 0, {8, 8, 56, 28}},
    {hud::Control::pause, 0, {8, 40, 56, 28}},
    {hud::Control::speed, 0, {8, 72, 56, 28}},
    {hud::Control::chat, 0, {8, 104, 56, 28}},
    {hud::Control::centre, 0, {8, 136, 56, 28}},
    {hud::Control::follow, 0, {8, 168, 56, 28}},
    {hud::Control::next_unit, 0, {8, 200, 56, 28}},
    {hud::Control::times_five, 0, {448, 271, 56, 28}},
    {hud::Control::clear, 0, {448, 303, 56, 28}},
    {hud::Control::add, 0, {448, 335, 56, 28}},
    {hud::Control::queue, 0, {448, 367, 56, 28}},
    {hud::Control::group_chip, 1, {72, 397, 48, 28}},
    {hud::Control::group_chip, 2, {124, 397, 48, 28}},
    {hud::Control::group_chip, 3, {176, 397, 48, 28}},
    {hud::Control::group_store, 0, {228, 397, 56, 28}},
}};

/// The phone screen's controls: the right column, the order rail, PAUSE and MENU.
constexpr std::array<hud::DesignPlace, 13> phone_places{{
    {hud::Control::build_drawer, 0, {548, 162, 84, 28}},
    {hud::Control::queue, 0, {548, 194, 84, 28}},
    {hud::Control::add, 0, {548, 226, 84, 28}},
    {hud::Control::clear, 0, {548, 258, 84, 28}},
    {hud::Control::order_slot, 0, {8, 98, 64, 34}},
    {hud::Control::order_slot, 1, {8, 138, 64, 34}},
    {hud::Control::order_slot, 2, {8, 178, 64, 34}},
    {hud::Control::order_slot, 3, {8, 218, 64, 34}},
    {hud::Control::order_slot, 4, {8, 258, 64, 34}},
    {hud::Control::order_slot, 5, {8, 298, 64, 34}},
    {hud::Control::more, 0, {8, 338, 64, 34}},
    {hud::Control::pause, 0, {470, 98, 70, 18}},
    {hud::Control::menu, 0, {470, 120, 70, 18}},
}};

/// The pad HUD's chips.
constexpr std::array<hud::DesignPlace, 3> pad_places{{
    {hud::Control::queue, 0, {8, 397, 70, 28}},
    {hud::Control::add, 0, {82, 397, 62, 28}},
    {hud::Control::force, 0, {148, 397, 72, 28}},
}};

/// Where the battle draws its side panel and bottom bar on the canvas.
constexpr hud::Rect side_panel_place{512, 128, 128, 352};
constexpr hud::Rect bottom_bar_place{0, 431, 512, 49};

/// The flow map's three screens. A place grows with the window at most twice, and the thumb
/// column, the phone's right column and the side panel (columns of 400 or more) stay against
/// the right edge. The phone draws no side column: it places the minimap and the status pill.
constexpr hud::DesignTable design_table{
    640,  // the canvas across
    480,  // the canvas down
    400,  // the first column that stays against the right edge
    2000, // the largest scale, in thousandths
    // Each screen: its controls, then the minimap, the status pill, the side panel and the
    // bottom bar, empty where the screen has none.
    {tablet_places, {}, {}, side_panel_place, bottom_bar_place},
    {phone_places, {548, 100, 84, 56}, {150, 98, 300, 18}, {}, {}},
    {pad_places, {}, {140, 8, 232, 18}, side_panel_place, bottom_bar_place},
};

/// CENTRE selects the Monarch here, and says so.
constexpr std::array<hud::LabelOverride, 1> label_overrides{{
    {hud::Control::centre, "MONARCH"},
}};

/// The orders the phone's rail shows, by slot. command_for gives their commands.
constexpr std::array<hud::Order, 6> phone_orders{
    hud::Order::move,
    hud::Order::attack,
    hud::Order::patrol,
    hud::Order::guard,
    hud::Order::stop,
    hud::Order::heal,
};

/// What Kingdoms changes of the shared touch HUD: the order ring's twelve items, clockwise
/// from the top, which may open anywhere on the battle window; MONARCH; the phone's orders;
/// and the flow map's places.
constexpr hud::HudProfile hud_profile{
    {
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
    },
    label_overrides,
    phone_orders,
    hud::RingArea::safe_area,
    &design_table,
};

/// The gilt, ink and edge the Kingdoms controls are drawn with.
hud::Tones kingdoms_tones() noexcept {
    const auto colour = [](int red, int green, int blue) {
        return paint::Rgba{
            static_cast<uint8_t>(red), static_cast<uint8_t>(green), static_cast<uint8_t>(blue), 255
        };
    };
    hud::Tones tones{};
    tones.panel = colour(206, 173, 107);
    tones.sheet = colour(132, 107, 66);
    tones.cell = colour(168, 140, 86);
    tones.pressed = colour(230, 196, 130);
    tones.edge = colour(90, 70, 40);
    tones.lit = colour(255, 255, 165);
    tones.lit_pressed = colour(255, 236, 150);
    tones.ink = colour(20, 16, 8);
    tones.label = colour(40, 28, 12);
    tones.quiet = colour(90, 70, 40);
    tones.danger = colour(168, 48, 32);
    tones.danger_panel = colour(96, 32, 24);
    tones.danger_label = colour(96, 24, 16);
    tones.wedge_gap = colour(90, 70, 40);
    tones.on_accent = colour(20, 16, 8);
    return tones;
}

/// The bundled fonts, opened once. Null when the game has none beside it.
text_font::FontStack* label_fonts() noexcept {
    static std::unique_ptr<text_font::FontStack> opened;
    static bool tried = false;
    if (!tried) {
        tried = true;
        try {
            opened = text_font::FontStack::open(text_font::bundled_font_directory());
        } catch (const std::exception&) {
            opened.reset();
        }
    }
    return opened.get();
}

void modifiers(const Overlay& overlay, Decision& decision) noexcept {
    const hud::Latches& latches = overlay.hud.latches;
    decision.shift = latches.active(hud::Latch::queue) || latches.active(hud::Latch::add) ||
                     latches.active(hud::Latch::times_five);
    decision.control = overlay.force_held;
}

void press_latch(Overlay& overlay, hud::Latch latch) noexcept {
    overlay.clock_ms += 16;
    overlay.hud.latches.press(latch, overlay.clock_ms);
}

void release_latch(Overlay& overlay, hud::Latch latch) noexcept {
    overlay.clock_ms += 16;
    overlay.hud.latches.release(latch, overlay.clock_ms, 350);
}

void note_finger(Overlay& overlay, int phase, int finger, int x, int y) noexcept {
    gestures::FingerPhase reported = gestures::FingerPhase::move;
    if (phase == 1)
        reported = gestures::FingerPhase::down;
    else if (phase == 2)
        reported = gestures::FingerPhase::up;
    gestures::FingerSample sample{};
    sample.id.finger = static_cast<uint64_t>(finger);
    sample.x = static_cast<float>(x);
    sample.y = static_cast<float>(y);
    sample.time_ns = overlay.clock_ms * 1000000ULL;
    const gestures::GestureBatch batch = overlay.gestures.finger(reported, sample);
    for (uint8_t index = 0; index < batch.count; ++index) {
        const gestures::GestureKind kind = batch.items[index].kind;
        if (kind == gestures::GestureKind::pinch_began ||
            kind == gestures::GestureKind::pinch_moved ||
            kind == gestures::GestureKind::pinch_ended)
            overlay.saw_pinch = true;
    }
}

pad::MapContext map_context(const Overlay& overlay) noexcept {
    pad::MapContext context{};
    context.scheme = pad::Scheme::trackpads;
    context.fallback = !overlay.grips_seen;
    context.left_handed = overlay.viewport.left_handed;
    return context;
}

pad::Layer layer_now(const Overlay& overlay) noexcept {
    pad::Held held{};
    held.in_match = true;
    held.order_ring = overlay.hud.radial.has_value();
    held.build_ring = overlay.hud.build_ring.has_value();
    held.groups = overlay.groups_held;
    held.game = overlay.game_held;
    return pad::layer_for(held);
}

/// Ends the layer a button holds. A grip's groups layer stays while View held the game layer.
void end_layer(Overlay& overlay) noexcept {
    if (overlay.game_held)
        overlay.game_held = false;
    else
        overlay.groups_held = false;
    overlay.layer_button = -1;
}

void aim_order(Overlay& overlay, int x, int y) noexcept {
    overlay.hud.pad.radial_aim.reset();
    if (!overlay.hud.radial.has_value())
        return;
    const hud::Point point{x, y};
    const std::optional<hud::RadialItem> item =
        hud::radial_hit(*overlay.hud.radial, point, overlay.viewport);
    if (!item.has_value())
        return;
    // A grey wedge can be aimed. Giving it keeps the ring and issues nothing.
    if (const auto slot = hud::radial_slot(*overlay.hud.radial, *item))
        overlay.hud.pad.radial_aim = static_cast<uint8_t>(*slot);
}

void aim_build(Overlay& overlay, int x, int y) noexcept {
    overlay.hud.pad.build_aim.reset();
    if (!overlay.hud.build_ring.has_value())
        return;
    overlay.hud.pad.build_aim =
        hud::build_ring_hit(*overlay.hud.build_ring, hud::Point{x, y}, overlay.viewport);
}

void open_order(Overlay& overlay, int x, int y) noexcept {
    overlay.hud.radial = hud::make_radial(hud::Point{x, y}, overlay.orders, overlay.viewport);
    overlay.hud.pad.radial_aim.reset();
}

void open_build(Overlay& overlay, int x, int y) noexcept {
    hud::BuildRingContent content{};
    for (std::size_t slot = 0; slot < hud::build_ring_slot_count; ++slot) {
        content.kinds[slot] = hud::BuildWedgeKind::build;
        content.gadgets[slot] = -1;
        content.available[slot] = true;
    }
    overlay.hud.build_ring = hud::make_build_ring(hud::Point{x, y}, content, overlay.viewport);
    overlay.hud.pad.build_aim.reset();
}

Decision give_order(Overlay& overlay) noexcept {
    Decision decision{};
    const char* command = nullptr;
    bool grey = false;
    if (overlay.hud.radial.has_value() && overlay.hud.pad.radial_aim.has_value()) {
        const uint8_t slot = *overlay.hud.pad.radial_aim;
        const auto& wedges = overlay.hud.radial->wedges;
        if (slot < wedges.size() && !wedges[slot].available)
            grey = true;
        else if (slot < wedges.size())
            command =
                command_for(hud::Control::radial_item, static_cast<uint8_t>(wedges[slot].item));
    }
    // A grey wedge stays open and gives no command.
    if (grey) {
        overlay.hud.pad.radial_aim.reset();
        decision.effect = Effect::consume;
        modifiers(overlay, decision);
        return decision;
    }
    overlay.hud.radial.reset();
    overlay.hud.pad.radial_aim.reset();
    overlay.order_button = -1;
    modifiers(overlay, decision);
    if (command == nullptr) {
        decision.effect = Effect::consume;
        return decision;
    }
    decision.effect = Effect::key;
    decision.command = command;
    return decision;
}

Decision close_build(Overlay& overlay) noexcept {
    overlay.hud.build_ring.reset();
    overlay.hud.pad.build_aim.reset();
    overlay.build_button = -1;
    Decision decision{};
    decision.effect = Effect::consume;
    modifiers(overlay, decision);
    return decision;
}

Decision from_action(Overlay& overlay, pad::Action action, bool down, int x, int y) noexcept {
    Decision decision{};
    modifiers(overlay, decision);
    switch (action) {
    case pad::Action::order_ring:
        if (!down)
            return decision;
        open_order(overlay, x, y);
        decision.effect = Effect::consume;
        return decision;
    case pad::Action::build_ring:
        if (!down)
            return decision;
        open_build(overlay, x, y);
        decision.effect = Effect::consume;
        return decision;
    case pad::Action::queue:
        if (down)
            press_latch(overlay, hud::Latch::queue);
        else
            release_latch(overlay, hud::Latch::queue);
        decision.effect = Effect::consume;
        modifiers(overlay, decision);
        return decision;
    case pad::Action::add:
        if (down)
            press_latch(overlay, hud::Latch::add);
        else
            release_latch(overlay, hud::Latch::add);
        decision.effect = Effect::consume;
        modifiers(overlay, decision);
        return decision;
    case pad::Action::force:
    case pad::Action::standing_layer:
        overlay.force_held = down;
        decision.effect = Effect::consume;
        modifiers(overlay, decision);
        return decision;
    case pad::Action::groups_layer:
        overlay.groups_held = down;
        decision.effect = Effect::consume;
        return decision;
    case pad::Action::game_layer:
        overlay.game_held = down;
        decision.effect = Effect::consume;
        return decision;
    case pad::Action::commander:
        if (!down)
            return decision;
        decision.effect = Effect::key;
        decision.command = "SelectUnits Monarch";
        return decision;
    case pad::Action::next_unit:
        if (!down)
            return decision;
        decision.effect = Effect::key;
        decision.command = "MoveToNextUnit";
        return decision;
    case pad::Action::stop:
        if (!down)
            return decision;
        decision.effect = Effect::key;
        decision.command = "UnitCommand Stop";
        return decision;
    case pad::Action::select_type:
        if (!down)
            return decision;
        decision.effect = Effect::key;
        decision.command = "SelectAllUnitsSelectedType";
        return decision;
    case pad::Action::left_button:
    case pad::Action::right_button:
        decision.effect = Effect::click;
        decision.right = action == pad::Action::right_button;
        decision.down = down;
        return decision;
    case pad::Action::select_menu:
    case pad::Action::unit_info:
    case pad::Action::game_menu:
    case pad::Action::clear:
    case pad::Action::none:
        return decision;
    default:
        return decision;
    }
}

const char* radial_command(hud::RadialItem item) noexcept {
    switch (item) {
    case hud::RadialItem::move:
        return "UnitCommand Move";
    case hud::RadialItem::patrol:
        return "UnitCommand Patrol";
    case hud::RadialItem::attack:
        return "UnitCommand Attack";
    case hud::RadialItem::load:
        return "UnitCommand Load";
    case hud::RadialItem::stop:
        return "UnitCommand Stop";
    case hud::RadialItem::type:
        return "SelectAllUnitsSelectedType";
    case hud::RadialItem::unload:
        return "UnitCommand Unload";
    case hud::RadialItem::guard:
        return "UnitCommand Guard";
    case hud::RadialItem::heal:
        return "UnitCommand Heal";
    case hud::RadialItem::cloak:
        return "ToggleCloak";
    case hud::RadialItem::special:
    case hud::RadialItem::info:
    case hud::RadialItem::blast:
    case hud::RadialItem::capture:
    case hud::RadialItem::reclaim:
    case hud::RadialItem::repair:
        return nullptr;
    }
    return nullptr;
}

} // namespace

void set_orders(Overlay& overlay, const hud::RadialAvailability& orders) noexcept {
    overlay.orders = orders;
}

void refresh(Overlay& overlay, const View& view) noexcept {
    overlay.viewport.profile = &hud_profile;
    overlay.viewport.width = view.width;
    overlay.viewport.height = view.height;
    overlay.scale_milli = hud::design_scale(overlay.viewport);
    overlay.viewport.px_per_point = static_cast<float>(overlay.scale_milli) / 1000.0f;
    overlay.viewport.device = hud::classify_device(view.width, view.height);
    if (view.pad)
        overlay.pad_open = true;
    overlay.viewport.left_handed = view.left_handed;
    overlay.viewport.safe = {};
    overlay.hud.profile = &hud_profile;
    overlay.hud.in_match = view.finger || view.pad;
    overlay.hud.pad.hud = view.pad && !view.finger;
    overlay.hud.pad.badges = view.pad && view.finger;
    overlay.hud.pad.force_shown = view.pad;
    overlay.hud.pad.force_active = overlay.force_held;
    overlay.hud.pad.groups_layer = overlay.groups_held;
    if (overlay.groups_held)
        overlay.hud.pad.group_ring = hud::make_group_ring(overlay.viewport);
    else
        overlay.hud.pad.group_ring.reset();
    overlay.frame = hud::lay_out(overlay.viewport, overlay.hud);
    overlay.active = view.finger || view.pad;
    if (!overlay.active)
        overlay.screen = view.faction != nullptr ? view.faction : "";
    else if (view.finger && overlay.viewport.device == hud::DeviceClass::phone)
        overlay.screen = "oa_touch_phone";
    else if (view.finger)
        overlay.screen = "oa_touch_tablet";
    else
        overlay.screen = "oa_pad_hud";
}

const char* command_for(hud::Control control, uint8_t index) noexcept {
    switch (control) {
    case hud::Control::menu:
        return "F2Menu";
    case hud::Control::pause:
        return "TogglePause";
    case hud::Control::centre:
        return "SelectUnits Monarch";
    case hud::Control::follow:
        return "TrackUnit";
    case hud::Control::next_unit:
        return "MoveToNextUnit";
    case hud::Control::clear:
        return "UnitCommand Clear";
    case hud::Control::group_store:
        return "CreateSquad 1";
    case hud::Control::group_chip:
        if (index == 1)
            return "RetrieveSquad 1";
        if (index == 2)
            return "RetrieveSquad 2";
        if (index == 3)
            return "RetrieveSquad 3";
        return nullptr;
    case hud::Control::order_slot:
        switch (index) {
        case 0:
            return "UnitCommand Move";
        case 1:
            return "UnitCommand Attack";
        case 2:
            return "UnitCommand Patrol";
        case 3:
            return "UnitCommand Guard";
        case 4:
            return "UnitCommand Stop";
        case 5:
            return "UnitCommand Heal";
        default:
            return nullptr;
        }
    case hud::Control::radial_item:
        return radial_command(static_cast<hud::RadialItem>(index));
    default:
        return nullptr;
    }
}

bool grip_key(int32_t keycode) noexcept {
    return pad::grip_of_key(keycode).has_value();
}

Decision on_finger(Overlay& overlay, int phase, int finger, int x, int y) noexcept {
    overlay.clock_ms += 16;
    note_finger(overlay, phase, finger, x, y);
    Decision decision{};
    modifiers(overlay, decision);
    if (phase == 0)
        return on_pointer(overlay, phase, x, y);
    const std::optional<hud::ControlRect> found = hud::hit(overlay.frame, hud::Point{x, y}, 0);
    if (!found.has_value())
        return decision;
    if (found->control == hud::Control::force) {
        overlay.force_held = phase == 1;
        decision.effect = Effect::consume;
        modifiers(overlay, decision);
        return decision;
    }
    // The ring's hub is QUEUE.
    const auto latch = found->control == hud::Control::radial_hub
                           ? std::optional(hud::Latch::queue)
                           : hud::control_latch(found->control);
    if (latch) {
        if (phase == 1)
            press_latch(overlay, *latch);
        else
            release_latch(overlay, *latch);
        decision.effect = Effect::consume;
        modifiers(overlay, decision);
        return decision;
    }
    if (phase != 1) {
        decision.effect = Effect::consume;
        return decision;
    }
    const char* command = command_for(found->control, found->index);
    if (command == nullptr) {
        decision.effect = Effect::consume;
        return decision;
    }
    decision.effect = Effect::key;
    decision.command = command;
    return decision;
}

Decision on_pointer(Overlay& overlay, int phase, int x, int y) noexcept {
    Decision decision{};
    modifiers(overlay, decision);
    if (overlay.order_button >= 0 || overlay.build_button >= 0) {
        if (overlay.order_button >= 0)
            aim_order(overlay, x, y);
        if (overlay.build_button >= 0)
            aim_build(overlay, x, y);
        if (phase == 0) {
            decision.effect = Effect::consume;
            return decision;
        }
    }
    return decision;
}

pad::Action pad_action(
    Overlay& overlay, int sdl_button, bool down, uint64_t now_ms, uint32_t hold_ms
) noexcept {
    const std::optional<pad::PadButton> button =
        pad::button_of(static_cast<uint8_t>(sdl_button), pad::PadType::standard);
    if (!button.has_value())
        return pad::Action::none;
    const pad::MapContext context = map_context(overlay);
    const pad::Binding tap = pad::tap_binding_for(context, pad::Layer::base, *button);
    if (!down) {
        if (sdl_button != overlay.layer_button ||
            overlay.layer_press.release(now_ms, hold_ms) != pad::HoldEvent::tap)
            return pad::Action::none;
        return tap.action;
    }
    // A press of the button that holds the layer follows a release that never came.
    if (sdl_button == overlay.layer_button)
        end_layer(overlay);
    else
        overlay.layer_press.use();
    const pad::Action action = pad::binding_for(context, layer_now(overlay), *button).action;
    if (action != pad::Action::groups_layer && action != pad::Action::game_layer)
        return action;
    overlay.layer_press.press(now_ms);
    return pad::Action::none;
}

Decision on_pad(Overlay& overlay, int sdl_button, bool down, int x, int y) noexcept {
    Decision decision{};
    modifiers(overlay, decision);
    if (!down && sdl_button == overlay.order_button)
        return give_order(overlay);
    if (!down && sdl_button == overlay.build_button)
        return close_build(overlay);
    // The held layer has no meaning for the button that holds it, so its release is known by
    // the button.
    if (!down && sdl_button == overlay.layer_button) {
        end_layer(overlay);
        decision.effect = Effect::consume;
        return decision;
    }
    const std::optional<pad::PadButton> button =
        pad::button_of(static_cast<uint8_t>(sdl_button), pad::PadType::standard);
    if (!button.has_value())
        return decision;
    // B and Start keep the meanings the battle already has.
    if (*button == pad::PadButton::b || *button == pad::PadButton::menu)
        return decision;
    const pad::Binding binding =
        pad::binding_for(map_context(overlay), layer_now(overlay), *button);
    if (binding.action == pad::Action::order_ring && down)
        overlay.order_button = sdl_button;
    if (binding.action == pad::Action::build_ring && down)
        overlay.build_button = sdl_button;
    const bool holds_layer =
        binding.action == pad::Action::groups_layer || binding.action == pad::Action::game_layer;
    if (holds_layer && down)
        overlay.layer_button = sdl_button;
    if (binding.action == pad::Action::select_menu || binding.action == pad::Action::unit_info)
        return decision;
    return from_action(overlay, binding.action, down, x, y);
}

Decision on_key(Overlay& overlay, int32_t keycode, bool down) noexcept {
    Decision decision{};
    modifiers(overlay, decision);
    // F13–F16 are grips only while a gamepad is open. A keyboard alone keeps those keys.
    if (!overlay.pad_open)
        return decision;
    const std::optional<pad::PadButton> grip = pad::grip_of_key(keycode);
    if (!grip.has_value())
        return decision;
    overlay.grips_seen = true;
    return from_action(
        overlay, pad::binding_for(map_context(overlay), pad::Layer::base, *grip).action, down, 0, 0
    );
}

int marks(const Overlay& overlay, Mark* out, int cap) noexcept {
    if (!overlay.active || out == nullptr || cap <= 0)
        return 0;
    int count = 0;
    const auto push = [&](const hud::Rect& rect, uint8_t tone) {
        if (count >= cap || rect.width <= 0 || rect.height <= 0)
            return;
        out[count] = {rect.x, rect.y, rect.width, rect.height, tone};
        ++count;
    };
    push(overlay.frame.side_panel, 2);
    push(overlay.frame.bottom_bar, 2);
    push(overlay.frame.status, 2);
    push(overlay.frame.minimap, 2);
    const auto aimed = [&](const hud::ControlRect& control) {
        if (!overlay.hud.pad.radial_aim.has_value() || !overlay.hud.radial.has_value())
            return false;
        if (control.control != hud::Control::radial_item)
            return false;
        const uint8_t slot = *overlay.hud.pad.radial_aim;
        if (slot >= overlay.hud.radial->wedges.size())
            return false;
        return static_cast<uint8_t>(overlay.hud.radial->wedges[slot].item) == control.index;
    };
    const uint8_t laid = overlay.frame.control_count;
    for (uint8_t index = 0; index < laid && count < cap; ++index) {
        const hud::ControlRect& control = overlay.frame.controls[index];
        push(control.rect, aimed(control) ? 1 : 0);
    }
    return count;
}

void paint_frame(
    const Overlay& overlay,
    uint16_t* pixels,
    int width,
    int height,
    int stride,
    uint32_t* picture,
    int picture_count
) noexcept {
    if (!overlay.active || pixels == nullptr || width <= 0 || height <= 0 || stride < width)
        return;
    paint::Canvas canvas = paint::make_canvas(width, height);
    paint::Painter painter(canvas);
    const hud::Translate translate = [](std::string_view text) {
        return std::string(oa::data::languages::interface_text(text));
    };
    const float point = overlay.viewport.px_per_point > 0.0F ? overlay.viewport.px_per_point : 1.0F;
    // The pointer aims the order ring, so its wedge is lit as a pointer-aimed one.
    std::optional<std::size_t> aim{};
    if (overlay.hud.pad.radial_aim.has_value())
        aim = *overlay.hud.pad.radial_aim;
    const hud::PaintContext context{
        painter,
        label_fonts(),
        1.0F,
        1.0F,
        point,
        translate,
        overlay.hud,
        overlay.frame,
        kingdoms_tones(),
        nullptr,
        nullptr,
        aim
    };
    hud::paint_controls(context);
    hud::paint_radial(context);
    const bool write_picture = picture != nullptr && picture_count == width * height;
    const uint8_t* rgba = canvas.rgba.data();
    for (int y = 0; y < height; ++y) {
        uint16_t* row = pixels + static_cast<std::ptrdiff_t>(y) * stride;
        for (int x = 0; x < width; ++x) {
            const std::size_t at = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                                   static_cast<std::size_t>(x);
            const uint8_t* src = rgba + at * 4U;
            if (src[3] == 0)
                continue;
            const uint32_t sample = row[x];
            const int was_r = static_cast<int>(output::widen_five_bits((sample >> 10) & 31u));
            const int was_g = static_cast<int>(output::widen_five_bits((sample >> 5) & 31u));
            const int was_b = static_cast<int>(output::widen_five_bits(sample & 31u));
            const int alpha = src[3];
            const int red = was_r + (static_cast<int>(src[0]) - was_r) * alpha / 255;
            const int green = was_g + (static_cast<int>(src[1]) - was_g) * alpha / 255;
            const int blue = was_b + (static_cast<int>(src[2]) - was_b) * alpha / 255;
            row[x] = static_cast<uint16_t>(((red >> 3) << 10) | ((green >> 3) << 5) | (blue >> 3));
            if (write_picture)
                picture[at] = output::rgb1555_display(row[x]);
        }
    }
}

bool pinch_zooms() noexcept {
    return false;
}

} // namespace oa::kingdoms::ui::touch
