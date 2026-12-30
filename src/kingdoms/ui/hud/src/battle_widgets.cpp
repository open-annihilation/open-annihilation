// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build-button actions, shading, the hovered unit's name and the battle's end text.
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/text.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"

#include <algorithm>
#include <cstring>
#include <string>

namespace oa::kingdoms::ui::hud {
namespace {

namespace ops = gui::toolkit_ops;
namespace profiles = frontend::profiles;
constexpr uint8_t placement = 14;
constexpr uint32_t pending_command = 8;
constexpr uint32_t multi_placement = 0x100;
constexpr uint32_t selected_unit = 0x10;
constexpr uint32_t large_change = 8;
constexpr uint32_t small_change = 4;
constexpr int32_t small_step = 5;
constexpr int32_t resting = 2;

using present::core::require_hook;

/// Uses the desktop's own store for every window reference.
gui::ToolkitAccess access(const BattleDisplay& display) {
    const auto& r = display.records;
    return gui::ToolkitAccess(r.store, r.hooks, r.desktop);
}

/// Reserves a block in the screen's store.
oa_ref32 allocate(const BattleDisplay& display, uint32_t size) {
    const auto& store = display.records.store;
    return require_hook(store.allocate, "allocate", not_implemented)(store.context, size);
}

/// Holds the screen interface while changing pictures or windows.
class ScreenLock {
    const profiles::InterfaceHooks& hooks_;

  public:

    KingdomsUi& ui;

    explicit ScreenLock(const BattleDisplay& display)
        : hooks_(display.screens.cursor.interface),
          ui(require_hook(hooks_.acquire, "acquire interface", not_implemented)(hooks_.context)) {}

    ~ScreenLock() {
        require_hook(hooks_.release, "release interface", not_implemented)(hooks_.context);
    }
};

/// Checks the selected slot against both the match interval and the live pool.
bool live_builder(const Desktop& desktop, uint16_t slot) {
    const auto& game = desktop.game;
    const uint32_t ref = game.unit_array_begin + uint32_t(slot) * uint32_t(sizeof(KingdomsUnit));
    return slot && ref && ref >= game.unit_array_begin && ref <= game.unit_array_end &&
           slot < desktop.units.size() && (desktop.units[slot].flags & OA_KINGDOMS_UNIT_ALIVE);
}

/// Releases a captured button before testing its state and the release point.
bool finish_button(
    BuildButton& button, const gui::WindowMessage* message, BuildControls& controls, uint8_t add
) {
    const auto& records = controls.display.records;
    auto& window = button.window;
    if (!message || controls.desktop.game.order_mode == placement ||
        gui::desktop_captured(records) != &window)
        return false;
    gui::desktop_capture(records, nullptr);
    if (window.state_index != 0) {
        const auto a = access(controls.display);
        ops::window_set_state(&window, resting, a);
        if (a.contains(&window, message->x, message->y))
            ui_hud_build_action(button, add, controls);
    }
    return true;
}

/// Holds the cursor once for both end panels.
void show_result(BattleDisplay& display, const char* filename) {
    constexpr uint32_t end_cursor = 20;
    const ScreenLock lock(display);
    auto& screens = display.screens;
    const auto& windows = screens.windows;
    auto* desktop = require_hook(windows.panel, "find desktop", not_implemented)(
        windows.context, "InGameDesktop", nullptr
    );
    if (!desktop)
        return;
    if (!display.saved_cursor) {
        const auto hold = allocate(display, sizeof(int32_t));
        if (hold) {
            const auto cursors =
                require_hook(screens.cursors, "cursors", not_implemented)(screens.context);
            if (cursors.size() <= end_cursor)
                not_implemented("end cursor");
            int32_t saved{};
            profiles::ui_hold_cursor(saved, cursors, end_cursor, screens.cursor);
            std::memcpy(access(display).resolve<uint8_t>(hold), &saved, sizeof saved);
            display.saved_cursor = hold;
        }
    }
    oa_ref32 panel{};
    frontend::screens::open_widget_file(panel, filename, screens);
    auto& text =
        *require_hook(access(display).resolve<KingdomsWindow>(panel), "end panel", not_implemented);
    gui::util_set_active_child(display.records, text, desktop);
    profiles::ui_center_in_play_area(
        text,
        require_hook(screens.view_size, "view size", not_implemented)(screens.context),
        windows
    );
}

} // namespace

void ui_hud_store_shade_pair(sim::core::cache::ObjectCache& cache, const BattleHooks& hooks) {
    constexpr int32_t first_token = 1;
    constexpr int32_t second_token = 2;
    auto token = require_hook(hooks.token, "token", not_implemented);
    const auto second = token(hooks.context, second_token, 0);
    const auto first = token(hooks.context, first_token, 0);
    require_hook(hooks.shades, "shades", not_implemented)(hooks.context, first, second);
    sim::core::cache::sim_rebuild_object_cache(cache);
}

void ui_hud_copy_hover_unit_name(
    std::span<char, 32> name, const Desktop& desktop, const BattleHooks& hooks
) {
    if (const auto* unit = hovered_unit(desktop)) {
        const auto& def =
            require_hook(hooks.definition, "definition", not_implemented)(hooks.context, unit->def);
        const auto& text = def.unitname;
        const auto* end = std::find(std::begin(text), std::end(text), '\0');
        base::text::copy_terminated(name, {text, static_cast<size_t>(end - text)});
    }
}

BuildButton& BuildButton::construct(const KingdomsUnitDef& unit, BattleDisplay& display) {
    (void)gui::construct(window, display.text);
    window.calls = display.button_calls;
    definition = access(display).reference(&unit);
    const auto cost = base::game_math::truncate_low32(unit.build_cost);
    const auto& h = display.hooks;
    const char* label =
        require_hook(h.label, "label", not_implemented)(h.context, "UNIT_COST_HELPTEXT");
    std::string caption(unit.name, std::find(std::begin(unit.name), std::end(unit.name), '\0'));
    caption += '\n';
    caption += label;
    caption += ' ';
    caption += std::to_string(cost);
    gui::gui_set_widget_text(window, caption.c_str(), display.records);
    return *this;
}

void BuildButton::update_quantity(
    const HudSelection& selection,
    const Desktop& desktop,
    const gui::UnitLinkReader& links,
    const gui::DesktopRecords& records
) {
    const gui::ToolkitAccess a(records.store, records.hooks, records.desktop);
    if (!ops::window_is_shown(&window, a))
        return;
    std::string label;
    if (selection.count == 1 && live_builder(desktop, selection.last_slot) && definition) {
        const auto& builder = desktop.units[selection.last_slot];
        const auto id = a.resolve<KingdomsUnitDef>(definition)->id;
        const auto amount = gui::gui_sum_flagged_links(builder, links, id);
        if (amount >= sim::orders::k_amount_cap)
            label = "+++";
        else if (amount && !builder.motion)
            label = "+" + std::to_string(amount);
    }
    a.button_set_caption(&window, label.empty() ? nullptr : label.c_str(), 0);
}

bool BuildButton::faded(
    const HudSelection& selection, const Desktop& desktop, bool dialog
) noexcept {
    return !dialog && desktop.game.order_mode == placement && selection.count == 1 &&
           live_builder(desktop, selection.last_slot) && desktop.units[selection.last_slot].motion;
}

bool BuildButton::class_name_is(const char* name) noexcept {
    return name && ops::names_equal("BuildButton", name);
}

bool ui_hud_build_button_press(
    BuildButton& button, const KingdomsGame& game, const gui::DesktopRecords& records
) {
    return game.order_mode != placement && gui::press_button(records, button.window);
}

bool ui_hud_build_button_add(
    BuildButton& button, const gui::WindowMessage* message, BuildControls& controls
) {
    return finish_button(button, message, controls, 1);
}

bool ui_hud_build_button_subtract(
    BuildButton& button, const gui::WindowMessage* message, BuildControls& controls
) {
    return finish_button(button, message, controls, 0);
}

void ui_hud_build_action(const BuildButton& button, uint8_t add, BuildControls& controls) {
    auto& desktop = controls.desktop;
    auto& game = desktop.game;
    const auto& h = controls.display.hooks;
    if (game.command_flags & pending_command) {
        cancel_hud_drag(&game, controls.drag_latch, desktop.hooks);
        return;
    }

    const int32_t step = add ? 1 : -1;
    const auto a = access(controls.display);
    const auto& orders = controls.orders;
    const uint16_t id = require_hook(orders.type_id, "type_id", not_implemented)(
        orders.context, a.name(button.window)
    );
    const auto slot = require_hook(h.selected, "selected", not_implemented)(h.context);
    if (!live_builder(desktop, slot))
        return;
    auto& unit = desktop.units[slot];
    if (!(unit.flags & selected_unit))
        return;
    if (id && id >= desktop.definitions.size())
        not_implemented("build definition");
    const auto queue = [&](int32_t amount) {
        sim::orders::sim_issue_build_by_name(
            a.name(button.window), unit, amount, game, controls.pieces, orders
        );
    };
    if (!id || (desktop.definitions[id].bmcode && (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE))) {
        if (game.mouse_keys & large_change)
            queue(step * sim::orders::k_amount_cap);
        else if (game.mouse_keys & small_change)
            queue(step * small_step);
        else
            queue(step);
        return;
    }
    if (!add) {
        queue(sim::orders::k_amount_force);
        cancel_hud_drag(&game, controls.drag_latch, desktop.hooks);
        reset_order(desktop);
        return;
    }
    if (desktop.order_object && id != game.order_def) {
        require_hook(desktop.hooks.release_order, "release_order", not_implemented)(
            desktop.hooks.context, desktop.order_object
        );
        desktop.order_object = 0;
    }
    game.order_mode = placement;
    if ((game.mouse_keys & large_change) && desktop.definitions[id].bmcode == 1)
        game.command_flags |= multi_placement;
    else
        game.command_flags &= ~multi_placement;
    game.order_def = id;
    constexpr int32_t build_group = 7;
    constexpr int32_t volume = 127;
    require_hook(h.play, "play", not_implemented)(h.context, "addbuild", build_group, 0, volume);
}

void ui_hud_show_victory_text(BattleDisplay& display) {
    show_result(display, victory_file);
}

void ui_hud_show_defeat_text(BattleDisplay& display) {
    show_result(display, defeat_file);
}

} // namespace oa::kingdoms::ui::hud
