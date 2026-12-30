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
#include <utility>
#include <vector>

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
constexpr std::array<hud::DesignPlace, 11> tablet_places{{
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

/// The stored groups: between the left buttons and the thumb column, all nine with STORE after
/// them, on a phone between its rail and its right column, and over the pad HUD's chips.
constexpr hud::DesignGroups tablet_groups{{72, 351, 48, 28}, 4, 28, 444, 56};
constexpr hud::DesignGroups phone_groups{{80, 290, 48, 42}, 4, 28, 416, 84};
constexpr hud::DesignGroups pad_groups{{8, 319, 48, 28}, 4, 28, 504, 0};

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
    // bottom bar, empty where the screen has none, the first row that is lifted and the groups.
    {tablet_places, {}, {}, side_panel_place, bottom_bar_place, lifted_row, tablet_groups},
    {phone_places, {}, {}, side_panel_place, bottom_bar_place, 0, phone_groups},
    {pad_places, {}, {140, 8, 232, 18}, side_panel_place, bottom_bar_place, lifted_row, pad_groups},
};

/// CENTRE selects the Monarch here, and says so. The others do less or more than their usual
/// help says.
constexpr std::array<hud::LabelOverride, 4> label_overrides{{
    {hud::Control::centre, "MONARCH", "MONARCH: selects your monarch."},
    {hud::Control::group_chip, {}, "Group: tap to select it, hold to store the selection in it."},
    {hud::Control::order_slot, {}, "Order: tap to arm it, then tap where it goes."},
    {hud::Control::more, {}, "MORE: opens the ring of orders."},
}};

/// The commands that store the selection in a group, by group from 1.
constexpr std::array<const char*, 9> store_commands{
    "CreateSquad 1",
    "CreateSquad 2",
    "CreateSquad 3",
    "CreateSquad 4",
    "CreateSquad 5",
    "CreateSquad 6",
    "CreateSquad 7",
    "CreateSquad 8",
    "CreateSquad 9",
};

/// The commands that select a group, by group from 1.
constexpr std::array<const char*, 9> select_commands{
    "RetrieveSquad 1",
    "RetrieveSquad 2",
    "RetrieveSquad 3",
    "RetrieveSquad 4",
    "RetrieveSquad 5",
    "RetrieveSquad 6",
    "RetrieveSquad 7",
    "RetrieveSquad 8",
    "RetrieveSquad 9",
};

/// The commands that add a group to the selection, by group from 1.
constexpr std::array<const char*, 9> add_commands{
    "RetrieveSquadAdd 1",
    "RetrieveSquadAdd 2",
    "RetrieveSquadAdd 3",
    "RetrieveSquadAdd 4",
    "RetrieveSquadAdd 5",
    "RetrieveSquadAdd 6",
    "RetrieveSquadAdd 7",
    "RetrieveSquadAdd 8",
    "RetrieveSquadAdd 9",
};

/// How long a held button's help shows, in milliseconds.
constexpr uint64_t tip_ms = 2500;
/// The longest step of the map's coast, in milliseconds, for a frame that came late.
constexpr uint64_t longest_coast_ms = 100;

/// The orders the phone's rail shows, by slot. command_for gives their commands.
constexpr std::array<hud::Order, 6> phone_orders{
    hud::Order::move,
    hud::Order::attack,
    hud::Order::patrol,
    hud::Order::guard,
    hud::Order::stop,
    hud::Order::heal,
};

/// The phone menu's items: the game menu, Slower, Faster, the chat line and photo mode.
constexpr uint8_t phone_menu_items = hud::phone_menu_item_count;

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

/// Returns the command a table has for a group, or null for no group.
const char* group_command(const std::array<const char*, 9>& commands, uint8_t group) noexcept {
    return group == 0 || group > commands.size() ? nullptr : commands[group - 1U];
}

/// Selects a group, or adds it to the selection with ADD. An empty group selects nothing.
Decision select_group(Overlay& overlay, uint8_t group) noexcept {
    Decision decision{};
    decision.effect = Effect::consume;
    auto& look = overlay.hud;
    if (group >= look.group_counts.size() || look.group_counts[group] == 0)
        return decision;
    const bool adds = look.latches.active(hud::Latch::add);
    decision.effect = Effect::key;
    decision.command = group_command(adds ? add_commands : select_commands, group);
    look.latches.used(hud::ActionClass::selection, look.latch_mode);
    return decision;
}

/// Ends the layer a button holds. A grip's groups layer stays while View held the game layer.
void end_layer(Overlay& overlay) noexcept {
    if (overlay.game_held)
        overlay.game_held = false;
    else
        overlay.groups_held = false;
    overlay.layer_button = -1;
}

/// Ends the groups layer and selects the group the ring was aimed at.
Decision end_groups(Overlay& overlay) noexcept {
    overlay.groups_held = false;
    return select_group(overlay, std::exchange(overlay.group_aim, uint8_t{0}));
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

/// Tells whether a ring or a sheet waits for a press: one no held pad button keeps open.
bool overlay_waits(const Overlay& overlay) noexcept {
    return overlay.hud.sheet != hud::Sheet::none ||
           (overlay.hud.radial.has_value() && overlay.order_button < 0) ||
           (overlay.hud.build_ring.has_value() && overlay.build_button < 0);
}

/// Closes the build ring.
void shut_build(Overlay& overlay) noexcept {
    overlay.hud.build_ring.reset();
    overlay.hud.pad.build_aim.reset();
    overlay.build_button = -1;
}

/// Closes the ring and the sheet that wait for a press.
void close_waiting(Overlay& overlay) noexcept {
    overlay.hud.sheet = hud::Sheet::none;
    if (overlay.build_button < 0)
        shut_build(overlay);
    if (overlay.order_button >= 0)
        return;
    overlay.hud.radial.reset();
    overlay.hud.pad.radial_aim.reset();
}

/// Returns how many pages the build ring turns through.
std::size_t build_pages(const Overlay& overlay) noexcept {
    constexpr std::size_t each = hud::build_ring_button_slots.size();
    return (std::size_t{overlay.build.count} + each - 1) / each;
}

/// Lays the build ring out at a point with its page of the builder's buttons.
void lay_out_build(Overlay& overlay, const hud::Point& at) noexcept {
    const std::size_t pages = build_pages(overlay);
    if (overlay.build_page >= pages)
        overlay.build_page = 0;
    hud::BuildRingContent content{};
    content.gadgets.fill(-1);
    std::size_t button = overlay.build_page * hud::build_ring_button_slots.size();
    for (const uint8_t slot : hud::build_ring_button_slots) {
        if (button >= overlay.build.count)
            break;
        content.kinds[slot] = hud::BuildWedgeKind::build;
        content.gadgets[slot] = static_cast<int16_t>(button);
        content.available[slot] = overlay.build.buttons[button].available;
        ++button;
    }
    content.kinds[hud::build_ring_prev_slot] = hud::BuildWedgeKind::prev;
    content.kinds[hud::build_ring_next_slot] = hud::BuildWedgeKind::next;
    content.available[hud::build_ring_prev_slot] = pages > 1;
    content.available[hud::build_ring_next_slot] = pages > 1;
    overlay.hud.build_ring = hud::make_build_ring(at, content, overlay.viewport);
}

/// Opens the build ring at the pointer. Without a builder there is none.
void open_build(Overlay& overlay, int x, int y) noexcept {
    overlay.hud.pad.build_aim.reset();
    overlay.build_page = 0;
    if (overlay.build.count != 0)
        lay_out_build(overlay, {x, y});
}

/// Clicks a build button where the match shows it, and brings the pointer back.
void click_build(
    Overlay& overlay, Decision& decision, const hud::BuildWedge& wedge, hud::Point back, bool right
) noexcept {
    const auto index = static_cast<std::size_t>(wedge.gadget);
    if (wedge.gadget < 0 || index >= overlay.build.count)
        return;
    auto& latches = overlay.hud.latches;
    decision.five = latches.active(hud::Latch::queue) || latches.active(hud::Latch::times_five);
    const hud::Rect& at = overlay.build.buttons[index].at;
    const int x = at.x + at.width / 2;
    const int y = at.y + at.height / 2;
    add_step(decision, {.kind = Step::Kind::move, .x = x, .y = y});
    add_step(decision, {.kind = Step::Kind::press, .x = x, .y = y, .right = right});
    add_step(decision, {.kind = Step::Kind::release, .x = x, .y = y, .right = right});
    add_step(decision, {.kind = Step::Kind::move, .x = back.x, .y = back.y});
    latches.used(hud::ActionClass::build_button, overlay.hud.latch_mode);
}

/// Gives a wedge of the build ring, as Total Annihilation does: PREV and NEXT turn the page, a
/// builder's building is carried to its site and closes the ring, and a factory's joins its
/// queue. The release of the ring's own button closes a factory's ring and adds nothing.
///
/// @param[in,out] overlay the battle's overlay
/// @param slot the wedge, or none
/// @param pointer where the pointer is
/// @param released the ring's own button came up
Decision give_build(
    Overlay& overlay, std::optional<uint8_t> slot, hud::Point pointer, bool released
) noexcept {
    Decision decision{};
    decision.effect = Effect::consume;
    modifiers(overlay, decision);
    if (!overlay.hud.build_ring.has_value() || !slot || *slot >= hud::build_ring_slot_count) {
        if (released)
            shut_build(overlay);
        return decision;
    }
    const hud::BuildRing ring = *overlay.hud.build_ring;
    const hud::BuildWedge& wedge = ring.wedges[*slot];
    // A grey wedge, and a turned page, leave the ring open for the next press.
    const bool page =
        wedge.kind == hud::BuildWedgeKind::prev || wedge.kind == hud::BuildWedgeKind::next;
    if (released && (page || !wedge.available))
        overlay.build_button = -1;
    if (!wedge.available)
        return decision;
    if (page) {
        const std::size_t pages = build_pages(overlay);
        const std::size_t step = wedge.kind == hud::BuildWedgeKind::next ? 1 : pages - 1;
        overlay.build_page = static_cast<uint8_t>((overlay.build_page + step) % pages);
        lay_out_build(overlay, ring.anchor);
        decision.sound = true;
        return decision;
    }
    if (!overlay.build.factory || released)
        shut_build(overlay);
    if (!overlay.build.factory || !released)
        click_build(overlay, decision, wedge, pointer, false);
    return decision;
}

/// Takes one off a factory's queue, for the wedge the build ring is aimed at or held on.
Decision reduce_build(Overlay& overlay, std::optional<uint8_t> slot, hud::Point pointer) noexcept {
    Decision decision{};
    decision.effect = Effect::consume;
    modifiers(overlay, decision);
    if (!overlay.hud.build_ring.has_value() || !slot || *slot >= hud::build_ring_slot_count ||
        !overlay.build.factory)
        return decision;
    const hud::BuildWedge wedge = overlay.hud.build_ring->wedges[*slot];
    if (wedge.available)
        click_build(overlay, decision, wedge, pointer, true);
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
        if (!down)
            return end_groups(overlay);
        overlay.groups_held = true;
        overlay.group_aim = 0;
        decision.effect = Effect::consume;
        return decision;
    case pad::Action::ring_arm:
    case pad::Action::ring_give:
        if (down && overlay.hud.build_ring.has_value())
            return give_build(overlay, overlay.hud.pad.build_aim, {x, y}, false);
        if (down)
            return give_order(overlay);
        decision.effect = Effect::consume;
        return decision;
    case pad::Action::ring_reduce:
        if (down)
            return reduce_build(overlay, overlay.hud.pad.build_aim, {x, y});
        decision.effect = Effect::consume;
        return decision;
    case pad::Action::ring_close:
        if (down) {
            overlay.order_button = -1;
            overlay.build_button = -1;
            close_waiting(overlay);
        }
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
    } else if (item == hud::PhoneMenuItem::photo_mode) {
        overlay.hud.sheet = hud::Sheet::none;
        decision.effect = Effect::photo;
    } else
        decision.effect = Effect::consume;
    return decision;
}

/// Tells whether a point lies on a button or within a finger's reach of it.
bool reaches(const Overlay& overlay, const hud::Rect& rect, int x, int y) noexcept {
    const int reach =
        static_cast<int>(std::lround(hud::gadget_pick_points * overlay.viewport.px_per_point));
    return x >= rect.x - reach && x < rect.x + rect.width + reach && y >= rect.y - reach &&
           y < rect.y + rect.height + reach;
}

/// Lands a finger or the mouse on a button. A latch and FORCE are down at once, and a press
/// outside what is open closes it. Every other button waits for the lift.
Decision land_control(Overlay& overlay, Hold& hold, const hud::ControlRect& pressed) noexcept {
    hold.on = Landed::control;
    hold.control = pressed;
    hold.landed_ms = overlay.clock_ms;
    if (pressed.control == hud::Control::sheet_outside) {
        close_waiting(overlay);
        hold.slid = true;
    } else if (pressed.control == hud::Control::none) {
        hold.slid = true;
    } else if (pressed.control == hud::Control::force) {
        overlay.force_held = true;
    } else if (pressed.control == hud::Control::radial_hub && !overlay.ring_at_point) {
        // A pad's ring only arms the order, so its hub is the latch the next press reads.
        press_latch(overlay, hud::Latch::queue);
    } else if (const auto latch = hud::control_latch(pressed.control)) {
        press_latch(overlay, *latch);
    }
    Decision decision{};
    decision.effect = Effect::consume;
    modifiers(overlay, decision);
    return decision;
}

/// Lets go of what a press on a button holds down, without its lift's meaning.
void let_go(Overlay& overlay, const hud::ControlRect& pressed) noexcept {
    if (pressed.control == hud::Control::force)
        overlay.force_held = false;
    else if (pressed.control == hud::Control::radial_hub)
        overlay.hud.latches.cancel(hud::Latch::queue);
    else if (const auto latch = hud::control_latch(pressed.control))
        overlay.hud.latches.cancel(*latch);
}

/// Follows a press that moves. Off the button and its reach it is taken back.
void slide_control(Overlay& overlay, Hold& hold, int x, int y) noexcept {
    if (hold.slid || reaches(overlay, hold.control.rect, x, y))
        return;
    hold.slid = true;
    let_go(overlay, hold.control);
}

/// Does what one of the overlay's buttons does, for a finger or the mouse that lifted on it.
Decision press_control(Overlay& overlay, const hud::ControlRect& pressed, hud::Point at) noexcept {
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
    case hud::Control::sheet_outside:
        break;
    case hud::Control::force:
        overlay.force_held = false;
        break;
    case hud::Control::queue:
    case hud::Control::add:
    case hud::Control::times_five:
        release_latch(overlay, *hud::control_latch(pressed.control));
        break;
    case hud::Control::radial_hub:
        if (overlay.ring_at_point && overlay.hud.radial.has_value())
            overlay.hud.radial->queue_hub = !overlay.hud.radial->queue_hub;
        else
            release_latch(overlay, hud::Latch::queue);
        break;
    case hud::Control::group_chip:
    case hud::Control::group_wedge:
        // The groups' commands and the build buttons have sounds of their own.
        overlay.group_aim = 0;
        decision = select_group(overlay, pressed.index);
        modifiers(overlay, decision);
        return decision;
    case hud::Control::group_store:
        if (const uint8_t group = hud::group_to_store(overlay.hud)) {
            decision.effect = Effect::key;
            decision.command = command_for(pressed.control, group);
            modifiers(overlay, decision);
            return decision;
        }
        break;
    case hud::Control::build_wedge:
        return give_build(overlay, pressed.index, at, false);
    case hud::Control::radial_item:
        decision = pick_wedge(overlay, static_cast<hud::RadialItem>(pressed.index));
        decision.sound = true;
        return decision;
    case hud::Control::menu_item:
        decision = pick_menu_item(overlay, pressed.index);
        decision.sound = true;
        return decision;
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
        // A phone and a tablet open the same sheet. Photo mode is on it.
        // The sheet's game menu is still the battle's menu.
        if (overlay.viewport.device == hud::DeviceClass::phone ||
            overlay.viewport.device == hud::DeviceClass::tablet) {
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
    decision.sound = true;
    modifiers(overlay, decision);
    return decision;
}

/// Lifts what pressed a button, at a point. A press that left it, or was held for its help or
/// its group, does nothing more.
Decision lift_control(Overlay& overlay, Hold hold, int x, int y) noexcept {
    slide_control(overlay, hold, x, y);
    if (!hold.slid && !hold.held)
        return press_control(overlay, hold.control, {x, y});
    let_go(overlay, hold.control);
    Decision decision{};
    decision.effect = Effect::consume;
    modifiers(overlay, decision);
    return decision;
}

/// Stores the selection in a group a chip, a wedge or a pad's button was held for.
void hold_group(const Overlay& overlay, Decision& decision, uint8_t group) noexcept {
    const char* command = group_command(store_commands, group);
    if (command != nullptr && overlay.hud.has_selection)
        add_step(decision, {.kind = Step::Kind::command, .command = command});
}

/// Shows a held button's help over it. Once a pad was used, the help names its button too.
void show_help(Overlay& overlay, const hud::ControlRect& control) noexcept {
    auto& look = overlay.hud;
    look.tip.text =
        look.pad.badges
            ? hud::control_help_with_pad(
                  control.control, control.index, map_context(overlay), look.pad.glyphs, hud_profile
              )
            : std::string(hud::control_help(control.control, control.index, hud_profile));
    look.tip.anchor = {control.rect.x + control.rect.width / 2, control.rect.y};
    look.tip.until_ms = overlay.clock_ms + tip_ms;
}

/// Does what a button does that is held for the delay, once, as Total Annihilation's do.
void hold_control(Overlay& overlay, Hold& hold, Decision& decision) noexcept {
    if (hold.on != Landed::control || hold.slid || hold.held ||
        overlay.clock_ms < hold.landed_ms + overlay.hold_ms)
        return;
    const hud::ControlRect& control = hold.control;
    switch (control.control) {
    case hud::Control::group_chip:
    case hud::Control::group_wedge:
        hold_group(overlay, decision, control.index);
        overlay.group_aim = 0;
        break;
    case hud::Control::build_wedge: {
        const Decision reduced = reduce_build(
            overlay, control.index, {control.rect.x + control.rect.width / 2, control.rect.y}
        );
        if (reduced.step_count == 0)
            return;
        decision = reduced;
        break;
    }
    case hud::Control::clear:
    case hud::Control::group_store:
    case hud::Control::pause:
    case hud::Control::speed:
    case hud::Control::chat:
    case hud::Control::centre:
    case hud::Control::follow:
    case hud::Control::next_unit:
    case hud::Control::menu:
    case hud::Control::order_slot:
    case hud::Control::more:
        show_help(overlay, control);
        break;
    default:
        // A latch and FORCE are held for as long as the finger rests, and the items of a sheet
        // and of the order ring have no hold.
        return;
    }
    hold.held = true;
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
    const auto pan = [&](const gestures::Gesture& moved) {
        add_step(decision, {.kind = Step::Kind::pan, .dx = moved.dx, .dy = moved.dy});
    };
    // The map moves first and then grows about the fingers' new middle, so the ground under
    // them stays there.
    Step zoom{.kind = Step::Kind::zoom};
    for (uint8_t index = 0; index < batch.count; ++index) {
        const gestures::Gesture& gesture = batch.items[index];
        const int x = point(gesture.x);
        const int y = point(gesture.y);
        switch (gesture.kind) {
        case Kind::drag_moved:
            if (overlay.scrolling) {
                pan(gesture);
                break;
            }
            [[fallthrough]];
        case Kind::press:
        case Kind::rest_moved:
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
            if (gesture.role == gestures::DragRole::scroll) {
                overlay.scrolling = true;
                break;
            }
            overlay.dragging = true;
            overlay.haptic_pulse = 2;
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
            overlay.scrolling = false;
            break;
        case Kind::pan_moved:
            pan(gesture);
            break;
        case Kind::pan_ended:
            overlay.coast = {gesture.velocity_x, gesture.velocity_y};
            break;
        case Kind::pinch_moved:
            zoom.x = x;
            zoom.y = y;
            zoom.factor *= gesture.scale;
            break;
        case Kind::two_finger_tap:
            add_step(
                decision,
                {.kind = Step::Kind::command, .command = command_for(hud::Control::clear, 0)}
            );
            break;
        case Kind::hold_started:
            overlay.haptic_pulse = 1;
            break;
        case Kind::pan_began:
        case Kind::pinch_began:
        case Kind::pinch_ended:
        case Kind::twist_began:
        case Kind::twist_moved:
        case Kind::twist_ended:
            break;
        }
    }
    if (zoom.factor != 1.0F && zoom.factor > 0.0F)
        add_step(decision, zoom);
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

/// The build ring's portraits, copied from the battle's frame before the ring is painted over it.
struct RingPortraits {
    std::vector<uint8_t> rgb{}; ///< the portraits one under another
    int width{};
    int height{};
    std::array<hud::WedgeArt, hud::build_ring_slot_count> wedges{};
};

/// Copies the portraits of the wedges the open build ring shows.
///
/// @param overlay the battle's overlay
/// @param pixels the battle's 5-5-5 frame
/// @param width its columns
/// @param height its rows
/// @param stride samples from one row to the next
/// @return the portraits, none without a ring
RingPortraits
ring_portraits(const Overlay& overlay, const uint16_t* pixels, int width, int height, int stride) {
    RingPortraits made;
    if (!overlay.hud.build_ring.has_value())
        return made;
    const auto button_of = [&](const hud::BuildWedge& wedge) -> const hud::Rect* {
        const auto index = static_cast<std::size_t>(wedge.gadget);
        if (wedge.kind != hud::BuildWedgeKind::build || wedge.gadget < 0 ||
            index >= overlay.build.count)
            return nullptr;
        const hud::Rect& at = overlay.build.buttons[index].at;
        const bool inside = at.width > 0 && at.height > 0 && at.x >= 0 && at.y >= 0 &&
                            at.x + at.width <= width && at.y + at.height <= height;
        return inside ? &at : nullptr;
    };
    for (const hud::BuildWedge& wedge : overlay.hud.build_ring->wedges)
        if (const hud::Rect* at = button_of(wedge)) {
            made.width = std::max(made.width, at->width);
            made.height += at->height;
        }
    made.rgb.resize(
        static_cast<std::size_t>(made.width) * static_cast<std::size_t>(made.height) * 3
    );
    int top = 0;
    for (std::size_t slot = 0; slot < made.wedges.size(); ++slot) {
        const hud::BuildWedge& wedge = overlay.hud.build_ring->wedges[slot];
        const hud::Rect* at = button_of(wedge);
        if (at == nullptr)
            continue;
        for (int y = 0; y < at->height; ++y) {
            const uint16_t* row = pixels + static_cast<std::ptrdiff_t>(at->y + y) * stride + at->x;
            uint8_t* to = made.rgb.data() + static_cast<std::ptrdiff_t>(top + y) * made.width * 3;
            for (int x = 0; x < at->width; ++x)
                for (const unsigned shift : {10U, 5U, 0U})
                    *to++ = static_cast<uint8_t>(
                        output::widen_five_bits((static_cast<uint32_t>(row[x]) >> shift) & 31U)
                    );
        }
        // As large as the wedge's square lets it be, in the portrait's own shape.
        const hud::Rect& room = wedge.picture;
        const int longer = std::max(at->width, at->height);
        const int across = room.width * at->width / longer;
        const int down = room.height * at->height / longer;
        made.wedges[slot] = {
            {0, top, at->width, at->height},
            {room.x + (room.width - across) / 2, room.y + (room.height - down) / 2, across, down}
        };
        top += at->height;
    }
    return made;
}

/// The key that closes what waits for a press, as SDL numbers it.
constexpr int32_t escape_key = 27;

} // namespace

void open_order(Overlay& overlay, int x, int y, bool at_point) noexcept {
    overlay.hud.sheet = hud::Sheet::none;
    overlay.hud.radial = hud::make_radial(hud::Point{x, y}, overlay.orders, overlay.viewport);
    overlay.hud.pad.radial_aim.reset();
    overlay.ring_at_point = at_point;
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

void set_orders(Overlay& overlay, const hud::RadialAvailability& orders) noexcept {
    overlay.orders = orders;
}

void set_groups(Overlay& overlay, const hud::GroupTally& groups) noexcept {
    groups.put(overlay.hud);
}

void set_build(Overlay& overlay, const BuildMenu& menu) noexcept {
    overlay.build = menu;
    if (!overlay.hud.build_ring.has_value())
        return;
    if (menu.count == 0)
        shut_build(overlay);
    else
        lay_out_build(overlay, hud::Point{overlay.hud.build_ring->anchor});
}

Decision tick(Overlay& overlay) noexcept {
    Decision decision{};
    const uint64_t passed = overlay.clock_ms - std::min(overlay.clock_ms, overlay.ticked_ms);
    overlay.ticked_ms = overlay.clock_ms;
    for (Hold& finger : overlay.fingers)
        hold_control(overlay, finger, decision);
    // The pad's pointer holds the ring's ninth group, which no button is.
    hold_control(overlay, overlay.mouse, decision);
    if (overlay.group_press.advance(overlay.clock_ms, overlay.hold_ms) ==
        pad::HoldEvent::hold_started)
        hold_group(overlay, decision, overlay.group_number);
    if (overlay.gestures.fingers_down() != 0)
        overlay.coast = {};
    if (overlay.coast.moving() && passed != 0) {
        const auto moved = overlay.coast.step(
            static_cast<double>(std::min(passed, longest_coast_ms)) / 1000.0,
            overlay.viewport.px_per_point
        );
        add_step(decision, {.kind = Step::Kind::pan, .dx = moved[0], .dy = moved[1]});
    }
    return decision;
}

bool hides_pointer(const Overlay& overlay) noexcept {
    if (!overlay.finger_last)
        return false;
    // The box, the moving map and a building's outline show themselves.
    return overlay.dragging || overlay.placing || overlay.scrolling ||
           overlay.gestures.fingers_down() != 1;
}

void refresh(Overlay& overlay, const View& view) noexcept {
    overlay.viewport.profile = &hud_profile;
    overlay.viewport.width = view.width;
    overlay.viewport.height = view.height;
    overlay.scale_milli = hud::design_scale(overlay.viewport);
    // Control size grows the places, and still stops at the design's largest.
    const float factor = view.control_scale > 0.0F ? view.control_scale : 1.0F;
    if (factor != 1.0F) {
        int scaled = static_cast<int>(
            std::lround(static_cast<double>(overlay.scale_milli) * static_cast<double>(factor))
        );
        if (const hud::DesignTable* table = overlay.viewport.profile->design;
            table != nullptr && scaled > table->largest_scale_milli)
            scaled = table->largest_scale_milli;
        if (scaled < 1)
            scaled = 1;
        overlay.scale_milli = scaled;
    }
    overlay.viewport.px_per_point = static_cast<float>(overlay.scale_milli) / 1000.0f;
    overlay.hud.latch_mode =
        view.latch_one_action ? hud::LatchMode::one_action : hud::LatchMode::stay_on;
    overlay.viewport.device = view.phone ? hud::DeviceClass::phone : hud::DeviceClass::tablet;
    overlay.viewport.design_floor = view.floor;
    overlay.viewport.design_panel_left = view.panel_left;
    overlay.clock_ms = view.now_ms;
    overlay.hold_ms = view.hold_ms;
    overlay.on_panel = view.on_panel;
    overlay.placing = view.placing;
    gestures::Thresholds thresholds{};
    thresholds.px_per_point = overlay.viewport.px_per_point;
    thresholds.hold_ms = view.hold_ms;
    if (view.drag_scrolls)
        thresholds.one_finger_drag = gestures::OneFingerDrag::scroll;
    overlay.gestures.set_thresholds(thresholds);
    if (view.pad)
        overlay.pad_open = true;
    overlay.viewport.left_handed = view.left_handed;
    overlay.viewport.safe = {};
    overlay.hud.profile = &hud_profile;
    overlay.hud.in_match = view.finger || view.pad;
    overlay.hud.pad.hud = view.pad && !view.finger;
    overlay.hud.pad.badges =
        view.pad && view.finger && oa::ui::pad_controls::prompts_shown(view.prompts);
    overlay.hud.pad.glyphs = oa::ui::pad_controls::glyph_style_for(view.prompts, view.pad_type);
    overlay.hud.pad.map.scheme = view.scheme;
    overlay.hud.pad.map.left_handed = view.left_handed;
    overlay.hud.pad.force_shown = view.pad;
    overlay.hud.pad.force_active = overlay.force_held;
    overlay.hud.pad.groups_layer = overlay.groups_held;
    overlay.hud.pad.group_ring.reset();
    if (overlay.groups_held) {
        overlay.hud.pad.group_ring = hud::make_group_ring(overlay.viewport);
        if (overlay.group_aim != 0)
            overlay.hud.pad.group_ring->aim = overlay.group_aim;
    }
    // What the fingers and the mouse rest on is drawn pressed.
    overlay.hud.pressed = {};
    std::size_t resting = 0;
    const auto press_look = [&](const Hold& hold) {
        if (hold.on == Landed::control && !hold.slid && resting < overlay.hud.pressed.size())
            overlay.hud.pressed[resting++] = {hold.control.control, hold.control.index};
    };
    for (const Hold& hold : overlay.fingers)
        press_look(hold);
    press_look(overlay.mouse);
    if (overlay.hud.tip.until_ms != 0 && overlay.clock_ms >= overlay.hud.tip.until_ms)
        overlay.hud.tip = {};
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
        return group_command(store_commands, index);
    case hud::Control::group_chip:
    case hud::Control::group_wedge:
        return group_command(select_commands, index);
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

void drop_fingers(Overlay& overlay) noexcept {
    for (Hold& held : overlay.fingers) {
        if (held.on == Landed::control)
            let_go(overlay, held.control);
        held = {};
    }
    overlay.gestures.reset();
    overlay.coast = {};
    overlay.dragging = false;
    overlay.scrolling = false;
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
    overlay.finger_last = true;
    if (phase == 1) {
        *held = {.on = Landed::field, .finger = finger};
        if (const auto found = control_at(overlay, x, y))
            return land_control(overlay, *held, *found);
        if (overlay.on_panel)
            held->on = Landed::panel;
    }
    if (phase == 0 && held->on == Landed::control)
        slide_control(overlay, *held, x, y);
    const Hold now = *held;
    if (phase == 2)
        *held = {};
    if (now.on == Landed::control)
        return phase == 2 ? lift_control(overlay, now, x, y) : taken;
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
    overlay.finger_last = false;
    if (overlay.mouse.on == Landed::control && !secondary)
        slide_control(overlay, overlay.mouse, x, y);
    if (overlay.groups_held && phase != 2) {
        const auto under = hud::hit(overlay.frame, hud::Point{x, y}, 0);
        const bool wedge = under && under->control == hud::Control::group_wedge;
        overlay.group_aim = wedge ? under->index : uint8_t{0};
        // The button that holds the ring gives it on its release, which is then no tap.
        if (wedge)
            overlay.layer_press.use();
    }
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
        if (overlay.hud.build_ring.has_value())
            aim_build(overlay, x, y);
        return decision;
    }
    if (secondary) {
        if (phase == 1 && overlay.build.factory && overlay.hud.build_ring.has_value()) {
            // As on the factory's own buttons, it takes one off the queue.
            aim_build(overlay, x, y);
            if (overlay.hud.pad.build_aim)
                return reduce_build(overlay, overlay.hud.pad.build_aim, {x, y});
        }
        if (phase == 1 && overlay_waits(overlay)) {
            close_waiting(overlay);
            decision.effect = Effect::consume;
        }
        return decision;
    }
    if (phase == 2) {
        if (overlay.mouse.on != Landed::control)
            return decision;
        return lift_control(overlay, std::exchange(overlay.mouse, {}), x, y);
    }
    const auto found = control_at(overlay, x, y);
    if (!found)
        return decision;
    overlay.mouse = {};
    return land_control(overlay, overlay.mouse, *found);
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

pad::Action photo_pad_action(const Overlay& overlay, int sdl_button) noexcept {
    const auto button = pad::button_of(static_cast<uint8_t>(sdl_button), pad::PadType::standard);
    return button ? pad::binding_for(map_context(overlay), pad::Layer::photo, *button).action
                  : pad::Action::none;
}

Decision on_pad(Overlay& overlay, int sdl_button, bool down, int x, int y) noexcept {
    Decision decision{};
    modifiers(overlay, decision);
    if (!down && sdl_button == overlay.order_button)
        return give_order(overlay);
    if (down)
        overlay.finger_last = false;
    if (!down && sdl_button == overlay.build_button)
        return give_build(overlay, overlay.hud.pad.build_aim, {x, y}, true);
    if (!down && sdl_button == overlay.group_button) {
        overlay.group_button = -1;
        decision.effect = Effect::consume;
        if (overlay.group_press.release(overlay.clock_ms, overlay.hold_ms) != pad::HoldEvent::tap)
            return decision;
        return select_group(overlay, overlay.group_number);
    }
    // The held layer has no meaning for the button that holds it, so its release is known by
    // the button.
    if (!down && sdl_button == overlay.layer_button) {
        const bool groups = !overlay.game_held;
        end_layer(overlay);
        if (groups)
            return end_groups(overlay);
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
    // Else B and Start keep the meanings the battle already has, but for B in an open ring and
    // as a group's button.
    const pad::Binding binding =
        pad::binding_for(map_context(overlay), layer_now(overlay), *button);
    if (*button == pad::PadButton::menu ||
        (*button == pad::PadButton::b && binding.action != pad::Action::ring_close &&
         binding.action != pad::Action::group))
        return decision;
    if (binding.action == pad::Action::group && binding.index != 0 && down) {
        overlay.group_button = sdl_button;
        overlay.group_number = binding.index;
        overlay.group_press.press(overlay.clock_ms);
        overlay.group_aim = 0;
        decision.effect = Effect::consume;
        return decision;
    }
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
    const RingPortraits portraits = ring_portraits(overlay, pixels, width, height, stride);
    const hud::RgbLayer portrait_layer{portraits.rgb, portraits.width, portraits.height};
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
        &portrait_layer,
        &portraits.wedges,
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

} // namespace oa::kingdoms::ui::touch
