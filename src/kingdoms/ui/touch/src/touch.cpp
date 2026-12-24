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
#include <cmath>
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

/// The tablet screen's controls on the flow map's 640 by 480 canvas, in its order. The build
/// buttons are one row of 48 over the bottom bar, from row 383, so everything beside it ends
/// above that.
constexpr std::array<hud::DesignPlace, 15> tablet_places{{
    {hud::Control::menu, 0, {8, 8, 56, 28}},
    {hud::Control::pause, 0, {8, 40, 56, 28}},
    {hud::Control::speed, 0, {8, 72, 56, 28}},
    {hud::Control::chat, 0, {8, 104, 56, 28}},
    {hud::Control::centre, 0, {8, 136, 56, 28}},
    {hud::Control::follow, 0, {8, 168, 56, 28}},
    {hud::Control::next_unit, 0, {8, 200, 56, 28}},
    {hud::Control::times_five, 0, {448, 255, 56, 28}},
    {hud::Control::clear, 0, {448, 287, 56, 28}},
    {hud::Control::add, 0, {448, 319, 56, 28}},
    {hud::Control::queue, 0, {448, 351, 56, 28}},
    {hud::Control::group_chip, 1, {72, 351, 48, 28}},
    {hud::Control::group_chip, 2, {124, 351, 48, 28}},
    {hud::Control::group_chip, 3, {176, 351, 48, 28}},
    {hud::Control::group_store, 0, {228, 351, 56, 28}},
}};

/// The phone screen's controls: the order rail on the left, and beside the match's side panel
/// MENU and PAUSE, then the latches and CLEAR by the thumb. They end above two rows of build
/// buttons. SPEED and CHAT are in MENU's sheet, and the build buttons need none of their own:
/// the match shows them.
constexpr std::array<hud::DesignPlace, 12> phone_places{{
    {hud::Control::queue, 0, {420, 196, 84, 42}},
    {hud::Control::add, 0, {420, 243, 84, 42}},
    {hud::Control::clear, 0, {420, 290, 84, 42}},
    {hud::Control::order_slot, 0, {8, 8, 64, 42}},
    {hud::Control::order_slot, 1, {8, 55, 64, 42}},
    {hud::Control::order_slot, 2, {8, 102, 64, 42}},
    {hud::Control::order_slot, 3, {8, 149, 64, 42}},
    {hud::Control::order_slot, 4, {8, 196, 64, 42}},
    {hud::Control::order_slot, 5, {8, 243, 64, 42}},
    {hud::Control::more, 0, {8, 290, 64, 42}},
    {hud::Control::pause, 0, {420, 55, 84, 42}},
    {hud::Control::menu, 0, {420, 8, 84, 42}},
}};

/// The pad HUD's chips.
constexpr std::array<hud::DesignPlace, 3> pad_places{{
    {hud::Control::queue, 0, {8, 351, 70, 28}},
    {hud::Control::add, 0, {82, 351, 62, 28}},
    {hud::Control::force, 0, {148, 351, 72, 28}},
}};

/// The first row whose controls make way for more rows of build buttons.
constexpr int lifted_row = 250;

/// Where the battle draws its side panel and bottom bar on the canvas.
constexpr hud::Rect side_panel_place{512, 128, 128, 352};
constexpr hud::Rect bottom_bar_place{0, 431, 512, 49};

/// The flow map's three screens. A place grows with the window at most twice, and the thumb
/// column, the phone's right column and the side panel (columns of 400 or more) stay against
/// the right edge.
constexpr hud::DesignTable design_table{
    640,  // the canvas across
    480,  // the canvas down
    400,  // the first column that stays against the right edge
    2000, // the largest scale, in thousandths
    // Each screen: its controls, then the minimap, the status pill, the side panel and the
    // bottom bar, empty where the screen has none, and the first row that is lifted.
    {tablet_places, {}, {}, side_panel_place, bottom_bar_place, lifted_row},
    {phone_places, {}, {}, side_panel_place, bottom_bar_place, 0},
    {pad_places, {}, {140, 8, 232, 18}, side_panel_place, bottom_bar_place, lifted_row},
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

/// The phone menu's items: the game menu, Slower, Faster and the chat line. Kingdoms has no photo
/// mode, which is the last.
constexpr uint8_t phone_menu_items = static_cast<uint8_t>(hud::PhoneMenuItem::photo_mode);

/// What Kingdoms changes of the shared touch HUD: the order ring's twelve items, clockwise
/// from the top, which may open anywhere on the battle window; MONARCH; the phone's orders and
/// menu; and the flow map's places.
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
    phone_menu_items,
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
    overlay.hud.latches.press(latch, overlay.clock_ms);
}

void release_latch(Overlay& overlay, hud::Latch latch) noexcept {
    overlay.hud.latches.release(latch, overlay.clock_ms, overlay.hold_ms);
}

/// Adds a step to a decision.
void add_step(Decision& decision, const Step& step) noexcept {
    decision.effect = Effect::steps;
    if (decision.step_count < decision.steps.size())
        decision.steps[decision.step_count++] = step;
}

/// Adds a click at a point: the pointer goes there first, so the battle has the point under it.
void add_click(Decision& decision, int x, int y, bool double_click = false) noexcept {
    add_step(decision, {.kind = Step::Kind::move, .x = x, .y = y});
    add_step(decision, {.kind = Step::Kind::press, .x = x, .y = y, .double_click = double_click});
    add_step(decision, {.kind = Step::Kind::release, .x = x, .y = y});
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

void open_order(Overlay& overlay, int x, int y, bool at_point) noexcept {
    overlay.hud.sheet = hud::Sheet::none;
    overlay.hud.radial = hud::make_radial(hud::Point{x, y}, overlay.orders, overlay.viewport);
    overlay.hud.pad.radial_aim.reset();
    overlay.ring_at_point = at_point;
}

/// Tells whether a ring or a sheet waits for a press: one no held pad button keeps open.
bool overlay_waits(const Overlay& overlay) noexcept {
    return overlay.hud.sheet != hud::Sheet::none ||
           (overlay.hud.radial.has_value() && overlay.order_button < 0);
}

/// Closes the ring and the sheet that wait for a press.
void close_waiting(Overlay& overlay) noexcept {
    overlay.hud.sheet = hud::Sheet::none;
    if (overlay.order_button >= 0)
        return;
    overlay.hud.radial.reset();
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
        open_order(overlay, x, y, false);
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
        return "UnitCommand ToggleCloak";
    case hud::RadialItem::special:
        return "UnitCommand SpecialWeapon";
    case hud::RadialItem::info:
    case hud::RadialItem::blast:
    case hud::RadialItem::capture:
    case hud::RadialItem::reclaim:
    case hud::RadialItem::repair:
        return nullptr;
    }
    return nullptr;
}

/// Tells whether an item's order is given at a place on the battlefield, rather than at once.
bool needs_place(hud::RadialItem item) noexcept {
    return hud::radial_order(item).has_value() && item != hud::RadialItem::stop;
}

/// Gives the order of a wedge that was pressed: at the held point for a held finger's ring, as
/// in Total Annihilation, else armed for the next press.
Decision pick_wedge(Overlay& overlay, hud::RadialItem item) noexcept {
    Decision decision{};
    decision.effect = Effect::consume;
    modifiers(overlay, decision);
    if (!overlay.hud.radial.has_value())
        return decision;
    const hud::Radial ring = *overlay.hud.radial;
    const auto slot = hud::radial_slot(ring, item);
    // A grey wedge leaves the ring open.
    if (!slot || !ring.wedges[*slot].available)
        return decision;
    const bool at_point = overlay.ring_at_point;
    overlay.hud.radial.reset();
    overlay.hud.pad.radial_aim.reset();
    const char* command = radial_command(item);
    if (command == nullptr)
        return decision;
    add_step(decision, {.kind = Step::Kind::command, .command = command});
    bool place = needs_place(item);
    // The special weapon is readied, and then the selection attacks with it.
    if (item == hud::RadialItem::special) {
        add_step(
            decision,
            {.kind = Step::Kind::command, .command = radial_command(hud::RadialItem::attack)}
        );
        place = true;
    }
    if (place && at_point) {
        decision.queue = ring.queue_hub;
        add_click(decision, ring.anchor.x, ring.anchor.y);
    }
    return decision;
}

/// Presses an item of the open sheet. Slower and Faster leave it open for the next press.
Decision pick_menu_item(Overlay& overlay, uint8_t index) noexcept {
    Decision decision{};
    decision.effect = Effect::key;
    modifiers(overlay, decision);
    const bool speed = overlay.hud.sheet == hud::Sheet::speed;
    const auto item = static_cast<hud::PhoneMenuItem>(index);
    if (speed ? index == static_cast<uint8_t>(hud::SpeedItem::slower)
              : item == hud::PhoneMenuItem::slower)
        decision.command = "DecreaseSpeed";
    else if (
        speed ? index == static_cast<uint8_t>(hud::SpeedItem::faster)
              : item == hud::PhoneMenuItem::faster
    )
        decision.command = "IncreaseSpeed";
    else if (item == hud::PhoneMenuItem::game_menu) {
        overlay.hud.sheet = hud::Sheet::none;
        decision.command = command_for(hud::Control::menu, 0);
    } else if (item == hud::PhoneMenuItem::chat) {
        overlay.hud.sheet = hud::Sheet::none;
        decision.effect = Effect::chat;
    } else
        decision.effect = Effect::consume;
    return decision;
}

/// Presses one of the overlay's buttons, with a finger or the mouse.
Decision press_control(Overlay& overlay, const hud::ControlRect& pressed) noexcept {
    Decision decision{};
    decision.effect = Effect::consume;
    const auto toggle = [&](hud::Sheet sheet) {
        const bool open = overlay.hud.sheet == sheet;
        close_waiting(overlay);
        if (!open)
            overlay.hud.sheet = sheet;
    };
    switch (pressed.control) {
    case hud::Control::none:
        break;
    case hud::Control::sheet_outside:
        close_waiting(overlay);
        break;
    case hud::Control::force:
        overlay.force_held = true;
        break;
    case hud::Control::queue:
    case hud::Control::add:
    case hud::Control::times_five:
        press_latch(overlay, *hud::control_latch(pressed.control));
        break;
    case hud::Control::radial_hub:
        // A pad's ring only arms the order, so its hub is the latch the next press reads.
        if (overlay.ring_at_point && overlay.hud.radial.has_value())
            overlay.hud.radial->queue_hub = !overlay.hud.radial->queue_hub;
        else
            press_latch(overlay, hud::Latch::queue);
        break;
    case hud::Control::radial_item:
        return pick_wedge(overlay, static_cast<hud::RadialItem>(pressed.index));
    case hud::Control::menu_item:
        return pick_menu_item(overlay, pressed.index);
    case hud::Control::speed:
        toggle(hud::Sheet::speed);
        break;
    case hud::Control::chat:
        decision.effect = Effect::chat;
        break;
    case hud::Control::more:
        // The orders the rail has no room for. No point is held, so they are armed.
        open_order(overlay, overlay.viewport.width / 2, overlay.viewport.height / 2, false);
        break;
    case hud::Control::menu:
        if (overlay.viewport.device == hud::DeviceClass::phone) {
            toggle(hud::Sheet::phone_menu);
            break;
        }
        [[fallthrough]];
    default:
        if (const char* command = command_for(pressed.control, pressed.index)) {
            decision.effect = Effect::key;
            decision.command = command;
        }
        break;
    }
    modifiers(overlay, decision);
    return decision;
}

/// Lifts what pressed a button, wherever it is now.
Decision release_control(Overlay& overlay, const hud::ControlRect& pressed) noexcept {
    if (pressed.control == hud::Control::force)
        overlay.force_held = false;
    else if (pressed.control == hud::Control::radial_hub)
        release_latch(overlay, hud::Latch::queue);
    else if (const auto latch = hud::control_latch(pressed.control))
        release_latch(overlay, *latch);
    Decision decision{};
    decision.effect = Effect::consume;
    modifiers(overlay, decision);
    return decision;
}

/// Finds the button at a point. On an open sheet away from its items it is none, which takes
/// the press and does nothing.
std::optional<hud::ControlRect> control_at(const Overlay& overlay, int x, int y) noexcept {
    const auto found = hud::hit(overlay.frame, hud::Point{x, y}, 0);
    if (found)
        return found;
    const hud::Rect& sheet = overlay.frame.sheet;
    if (x >= sheet.x && x < sheet.x + sheet.width && y >= sheet.y && y < sheet.y + sheet.height)
        return hud::ControlRect{};
    return std::nullopt;
}

/// Turns the battlefield's gestures into what a mouse would do, as Total Annihilation does.
Decision take_gestures(Overlay& overlay, const gestures::GestureBatch& batch) noexcept {
    using Kind = gestures::GestureKind;
    Decision decision{};
    decision.effect = Effect::consume;
    modifiers(overlay, decision);
    const auto point = [](float at) { return static_cast<int>(std::lround(at)); };
    for (uint8_t index = 0; index < batch.count; ++index) {
        const gestures::Gesture& gesture = batch.items[index];
        const int x = point(gesture.x);
        const int y = point(gesture.y);
        switch (gesture.kind) {
        case Kind::press:
        case Kind::rest_moved:
        case Kind::drag_moved:
            add_step(decision, {.kind = Step::Kind::move, .x = x, .y = y});
            break;
        case Kind::tap:
            add_click(decision, x, y, gesture.taps > 1);
            break;
        case Kind::hold_released:
            if (overlay.placing)
                add_click(decision, x, y);
            else
                open_order(overlay, x, y, true);
            break;
        case Kind::drag_began:
            // While a building waits for its site the finger only carries its outline.
            if (overlay.placing)
                break;
            overlay.dragging = true;
            add_step(
                decision,
                {.kind = Step::Kind::press,
                 .x = point(gesture.start_x),
                 .y = point(gesture.start_y)}
            );
            break;
        case Kind::drag_ended:
        case Kind::cancelled:
            if (overlay.dragging)
                add_step(decision, {.kind = Step::Kind::release, .x = x, .y = y});
            overlay.dragging = false;
            break;
        case Kind::pinch_began:
        case Kind::pinch_moved:
        case Kind::pinch_ended:
            overlay.saw_pinch = true;
            break;
        case Kind::hold_started:
        case Kind::pan_began:
        case Kind::pan_moved:
        case Kind::pan_ended:
        case Kind::twist_began:
        case Kind::twist_moved:
        case Kind::twist_ended:
        case Kind::two_finger_tap:
            break;
        }
    }
    return decision;
}

/// Feeds a finger on the battlefield to the shared recogniser.
Decision field_finger(
    Overlay& overlay, gestures::FingerPhase phase, uint64_t finger, int x, int y
) noexcept {
    gestures::FingerSample sample{};
    sample.id.finger = finger;
    sample.x = static_cast<float>(x);
    sample.y = static_cast<float>(y);
    sample.time_ns = overlay.clock_ms * 1000000ULL;
    return take_gestures(overlay, overlay.gestures.finger(phase, sample));
}

/// The key that closes what waits for a press, as SDL numbers it.
constexpr int32_t escape_key = 27;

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
    overlay.viewport.device = view.phone ? hud::DeviceClass::phone : hud::DeviceClass::tablet;
    overlay.viewport.design_floor = view.floor;
    overlay.clock_ms = view.now_ms;
    overlay.hold_ms = view.hold_ms;
    overlay.on_panel = view.on_panel;
    overlay.placing = view.placing;
    gestures::Thresholds thresholds{};
    thresholds.px_per_point = overlay.viewport.px_per_point;
    thresholds.hold_ms = view.hold_ms;
    overlay.gestures.set_thresholds(thresholds);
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

void drop_fingers(Overlay& overlay) noexcept {
    for (Hold& held : overlay.fingers) {
        if (held.on == Landed::control)
            (void)release_control(overlay, held.control);
        held = {};
    }
    overlay.gestures.reset();
    overlay.dragging = false;
}

Decision on_finger(Overlay& overlay, int phase, uint64_t finger, int x, int y) noexcept {
    const auto down = [&](const Hold& held) {
        return held.on != Landed::nowhere && held.finger == finger;
    };
    // A second landing follows a lift that never came.
    if (phase == 1 && std::ranges::any_of(overlay.fingers, down))
        drop_fingers(overlay);
    const auto held = std::ranges::find_if(overlay.fingers, [&](const Hold& each) {
        return phase == 1 ? each.on == Landed::nowhere : down(each);
    });
    Decision taken{};
    taken.effect = Effect::consume;
    modifiers(overlay, taken);
    if (held == overlay.fingers.end())
        return taken;
    if (phase == 1) {
        *held = {.on = Landed::field, .finger = finger};
        if (const auto found = control_at(overlay, x, y)) {
            held->on = Landed::control;
            held->control = *found;
            return press_control(overlay, *found);
        }
        if (overlay.on_panel)
            held->on = Landed::panel;
    }
    const Hold now = *held;
    if (phase == 2)
        *held = {};
    if (now.on == Landed::control)
        return phase == 2 ? release_control(overlay, now.control) : taken;
    if (now.on == Landed::field) {
        const auto reported = phase == 1   ? gestures::FingerPhase::down
                              : phase == 2 ? gestures::FingerPhase::up
                                           : gestures::FingerPhase::move;
        return field_finger(overlay, reported, finger, x, y);
    }
    taken.effect = Effect::none;
    return taken;
}

Decision on_pointer(Overlay& overlay, int phase, int x, int y, bool secondary) noexcept {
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
    if (phase == 0) {
        if (overlay.hud.radial.has_value())
            aim_order(overlay, x, y);
        return decision;
    }
    if (secondary) {
        if (phase == 1 && overlay_waits(overlay)) {
            close_waiting(overlay);
            decision.effect = Effect::consume;
        }
        return decision;
    }
    if (phase == 2) {
        if (overlay.mouse.on != Landed::control)
            return decision;
        const Hold lifted = overlay.mouse;
        overlay.mouse = {};
        return release_control(overlay, lifted.control);
    }
    const auto found = control_at(overlay, x, y);
    if (!found)
        return decision;
    overlay.mouse = {.on = Landed::control, .control = *found};
    return press_control(overlay, *found);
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
    if (*button == pad::PadButton::b && down && overlay_waits(overlay)) {
        close_waiting(overlay);
        decision.effect = Effect::consume;
        return decision;
    }
    // Else B and Start keep the meanings the battle already has.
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
    if (keycode == escape_key && down && overlay_waits(overlay)) {
        close_waiting(overlay);
        decision.effect = Effect::consume;
        return decision;
    }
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
