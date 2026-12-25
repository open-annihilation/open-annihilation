// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle screen menus and selection commands.
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/ui/hud/commands.hpp"

#include "oa/base/text.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <algorithm>
#include <iterator>
#include <type_traits>
#include <bit>
#include <cstring>

namespace oa::kingdoms::ui::hud {
using base::text::iequals;

namespace {
using present::core::require_hook;

/// Acquires the desktop's service and enters the interface lock.
oa_ref32 lock_gui(CommandUi& ui) {
    return require_hook(ui.lock, "lock", not_implemented)(ui.context);
}

/// Leaves the interface lock.
void unlock_gui(CommandUi& ui) {
    require_hook(ui.unlock, "unlock", not_implemented)(ui.context);
}

/// Locates the battle screen among the desktop panels.
KingdomsWindow* find_desktop(CommandUi& ui) {
    return require_hook(ui.desktop, "InGameDesktop", not_implemented)(ui.context);
}

/// Searches descendants by exact name and optional class.
KingdomsWindow*
find_child(CommandUi& ui, KingdomsWindow& window, const char* name, const char* kind = nullptr) {
    return gui::toolkit_ops::window_find_named(
        &window, name, kind, gui::ToolkitAccess(ui.store, ui.hooks)
    );
}

/// Changes the state only if the window defines it.
void set_state(CommandUi& ui, KingdomsWindow& window, int32_t state) {
    gui::toolkit_ops::window_set_state(&window, state, gui::ToolkitAccess(ui.store, ui.hooks));
}

/// Gives up one image reference held by the selection.
void release_image(CommandUi& ui, int32_t image) {
    gui::ToolkitAccess(ui.store, ui.hooks).release_image(image);
}
} // namespace

std::span<const std::string_view> not_implemented_commands() noexcept {
    return {};
}

BuildMenu& ui_hud_load_build_buttons(BuildMenu& menu, const BuildMenuHooks& hooks) {
    menu.width = 0;
    menu.height = 0;
    menu.count = 0;
    menu.rows = 0;
    menu.span_x = 0;
    menu.span_y = 0;
    menu.bottom_up = 1;
    menu.art = {};
    require_hook(hooks.load_gaf, "gui_load_gaf", not_implemented)(
        hooks.context, menu.art, "anims\\buildbuttons.gaf"
    );
    return menu;
}

void ui_hud_open_build_menu(BuildMenu& menu, KingdomsWindow& desktop, CommandUi& ui) {
    auto* build = find_child(ui, desktop, "BuildMenu");
    if (!build)
        return;
    const gui::ToolkitAccess access(ui.store, ui.hooks);
    menu.count = 0;
    while (menu.count < access.child_count(build)) {
        auto& button = *access.child_at(build, menu.count);
        if (menu.bottom_up) {
            button.left = (menu.count % menu.columns) * menu.width;
            button.top = menu.span_y - (menu.count / menu.columns + 1) * menu.height;
        } else {
            button.left = (menu.count / menu.rows) * menu.width;
            button.top = (menu.count % menu.rows) * menu.height;
        }
        ++menu.count;
    }
    // A full row (or column) leaves room to start the next one.
    if (menu.bottom_up) {
        const int32_t columns =
            menu.count < menu.columns ? menu.count % menu.columns : menu.columns;
        gui::toolkit_ops::window_set_width(build, columns * menu.width, access);
        const int32_t height = (menu.count / menu.columns + 1) * menu.height;
        build->top = menu.span_y - height;
        gui::toolkit_ops::window_set_height(build, height, access);
    } else {
        gui::toolkit_ops::window_set_width(
            build, (menu.count / menu.rows + 1) * menu.width, access
        );
        const int32_t rows = menu.count < menu.rows ? menu.count % menu.rows : menu.rows;
        gui::toolkit_ops::window_set_height(build, rows * menu.height, access);
    }
}

void ui_hud_place_unit_menu(
    BuildMenu& menu, KingdomsWindow* desktop, CommandUi& ui, oa_ref32 screen
) {
    if (!desktop)
        return;
    const gui::ToolkitAccess access(ui.store, ui.hooks, screen);
    const auto* side = find_child(ui, *desktop, "UnitMenu");
    menu.span_x = side ? side->left : access.desktop_width();
    menu.columns = menu.span_x / menu.width;
    if (!menu.columns)
        menu.columns = 1;
    const auto* bar = find_child(ui, *desktop, "BottomBar");
    menu.span_y = bar ? bar->top : access.desktop_height();
    menu.rows = menu.span_y / menu.height;
    if (!menu.rows)
        menu.rows = 1;
    ui_hud_open_build_menu(menu, *desktop, ui);
}

bool ui_hud_align_unit_info_group(BottomBar& bar, const gui::DesktopRecords& records) {
    auto* group = gui::window_named(records, bar.panel, "UnitInfoGroup", nullptr);
    if (!group)
        return true;
    const int32_t centred = (bar.panel.width - group->width) / 2;
    gui::gui_clamp_widget_in_parent(records, *group, centred, group->top);
    if (auto* end = gui::window_named(records, bar.panel, "BottomEnd", nullptr)) {
        if (group->left < end->width)
            gui::gui_clamp_widget_in_parent(records, *group, end->width, group->top);
    }
    return true;
}

bool ui_hud_align_unit_menu(
    BuildMenu& menu, KingdomsWindow& desktop, CommandUi& ui, oa_ref32 screen
) {
    const gui::DesktopRecords records{ui.store, ui.hooks, screen};
    auto* bar = find_child(ui, desktop, "BottomBar");
    auto* side = find_child(ui, desktop, "UnitMenu");
    if (bar) {
        gui::gui_clamp_widget_in_parent(records, *bar, 0, desktop.height - bar->height);
        // The bottom bar takes the side panel's left edge before the panel moves.
        if (side)
            gui::toolkit_ops::window_set_width(
                bar, side->left, gui::ToolkitAccess(ui.store, ui.hooks, screen)
            );
    }
    if (side)
        gui::gui_clamp_widget_in_parent(
            records, *side, desktop.width - side->width, desktop.height - side->height
        );
    ui_hud_place_unit_menu(menu, &desktop, ui, screen);
    return false;
}

void ui_hud_close_build_menu(
    BuildMenu& menu, KingdomsWindow* desktop, CommandUi& ui, const BuildMenuHooks& hooks
) {
    if (!desktop)
        return;
    constexpr int32_t default_width = 64;
    constexpr int32_t default_height = 48;
    if (auto* build = find_child(ui, *desktop, "BuildMenu")) {
        menu.width = build->width;
        menu.height = build->height;
        build->enabled = 0;
    } else {
        menu.width = default_width;
        menu.height = default_height;
    }
    require_hook(hooks.place, "ui_hud_place_unit_menu", not_implemented)(
        hooks.context, menu, *desktop
    );
}

void ui_hud_refresh_build_menu(
    BuildMenu& menu, KingdomsWindow* desktop, CommandUi& ui, const gui::DesktopButtonHooks& hooks
) {
    if (!desktop)
        return;
    auto* build = find_child(ui, *desktop, "BuildMenu");
    const gui::ToolkitAccess access(ui.store, ui.hooks);
    if (build && access.child_count(build) > 0) {
        constexpr int32_t free_storage = 1;
        do {
            auto* child = access.child_at(build, 0);
            require_hook(hooks.detach_window, "detach_window", not_implemented)(
                hooks.context, *child
            );
            require_hook(hooks.destroy_window, "destroy_window", not_implemented)(
                hooks.context, *child, free_storage
            );
        } while (build->children_begin != build->children_end);
        build->enabled = 0;
    }
    menu.count = 0;
}

namespace {

/// Returns the mission mode of the battle the menu covers.
int32_t battle_mode(const ingame_menus::Menus& menus) {
    return require_hook(menus.dialogs.mission_kind, "mission_kind", not_implemented)(
        menus.dialogs.context, menus.game.mission
    );
}

constexpr int32_t multiplayer_mode = 3;

/// Resolves the named child after the window's Progress class check.
KingdomsProgress* battle_progress(CommandUi& ui, KingdomsWindow& owner) {
    auto* window = find_child(ui, owner, "ProgressBar", "Progress");
    if (!window)
        return nullptr;
    const gui::ToolkitAccess access(ui.store, ui.hooks);
    return access.resolve<KingdomsProgress>(access.reference(window));
}

} // namespace

void ui_hud_close_all_windows(CommandUi& ui, const KingdomsUiBlock& desktop) {
    lock_gui(ui);
    const gui::ToolkitAccess access(ui.store, ui.hooks);
    for (int32_t index = 0; index != access.window_count(&desktop); ++index)
        access.window_at(&desktop, index)->close = 1;
    unlock_gui(ui);
}

void BattleHold::pause(KingdomsGame& game) {
    paused = game.pause_bit & OA_KINGDOMS_PAUSE_BIT;
    game.pause_bit |= OA_KINGDOMS_PAUSE_BIT;
}

void BattleHold::restore(KingdomsGame& game) const {
    game.pause_bit = static_cast<uint16_t>(
        (game.pause_bit & ~OA_KINGDOMS_PAUSE_BIT) | (paused & OA_KINGDOMS_PAUSE_BIT)
    );
}

BattleHold& ui_hud_query_desktop_panel(
    CommandUi& ui,
    ingame_menus::Menus& menus,
    BattleHold& saved,
    uint8_t force_refresh,
    uint8_t hide_menu,
    uint8_t dismiss_menu,
    int32_t,
    const DesktopHooks& hooks
) {
    auto& game = menus.game;
    if (battle_mode(menus) != multiplayer_mode)
        saved.pause(game);
    saved.hidden_menu = ingame_menus::ui_f2_menu_enabled(menus) && hide_menu;
    if (saved.hidden_menu)
        ingame_menus::ui_hide_f2_menu(menus);
    saved.dismiss_menu = dismiss_menu;
    saved.refresh_selection =
        require_hook(hooks.has_selection, "has_selection", not_implemented)(hooks.context) ||
        force_refresh;
    if (saved.refresh_selection)
        require_hook(hooks.clear_selection_display, "clear_selection_display", not_implemented)(
            hooks.context
        );

    lock_gui(ui);
    const auto menu_cursor = require_hook(hooks.menu_cursor, "menu_cursor", not_implemented);
    if (auto* desktop = find_desktop(ui))
        require_hook(hooks.window_cursor, "window_cursor", not_implemented)(
            hooks.context, *desktop, menu_cursor(hooks.context, game)
        );
    gui::ToolkitAccess(ui.store, ui.hooks).apply_cursor(menu_cursor(hooks.context, game));
    unlock_gui(ui);
    return saved;
}

void ui_hud_query_desktop(
    CommandUi& ui, ingame_menus::Menus& menus, const BattleHold& saved, const DesktopHooks& hooks
) {
    auto& game = menus.game;
    if (battle_mode(menus) != multiplayer_mode)
        saved.restore(game);

    if (saved.dismiss_menu)
        ingame_menus::ui_close_f2_menu(menus);
    else if (saved.hidden_menu)
        ingame_menus::ui_show_f2_menu(menus);

    const oa_ref32 locked_ui = lock_gui(ui);
    auto* desktop = find_desktop(ui);
    if (desktop && !(game.link_flags & OA_KINGDOMS_LINK_LOCAL_LOST) && !game.restart &&
        saved.refresh_selection) {
        if (!desktop->close) {
            require_hook(hooks.refresh_selection, "refresh_selection", not_implemented)(
                hooks.context
            );
            if (!desktop->close) {
                constexpr int32_t no_cursor = -1;
                require_hook(hooks.window_cursor, "window_cursor", not_implemented)(
                    hooks.context, *desktop, no_cursor
                );
            }
        }
        require_hook(hooks.dispatch_view_input, "dispatch_view_input", not_implemented)(
            hooks.context
        );
        const auto cursor = require_hook(hooks.resting_cursor, "resting_cursor", not_implemented)(
            hooks.context, locked_ui
        );
        gui::ToolkitAccess(ui.store, ui.hooks).apply_cursor(cursor);
    }
    unlock_gui(ui);
}

void ui_hud_find_progress_bar(
    CommandUi& ui, KingdomsWindow& owner, int32_t value, const DesktopHooks& hooks
) {
    if (auto* bar = battle_progress(ui, owner))
        require_hook(hooks.progress_value, "progress_value", not_implemented)(
            hooks.context, *bar, value
        );
}

void ui_hud_find_progress(CommandUi& ui, KingdomsWindow& owner, int32_t setting) {
    if (auto* bar = battle_progress(ui, owner))
        bar->block_after_value = setting;
}

void ui_hud_find_progress_widget(CommandUi& ui, KingdomsWindow& owner, int32_t limit) {
    if (auto* bar = battle_progress(ui, owner))
        bar->range = limit;
}

namespace {

constexpr size_t summary_slots = std::extent_v<decltype(CommandSummary::images)>;
constexpr size_t summary_states = std::extent_v<decltype(CommandSummary::images), 1>;
constexpr uint32_t unset_order = 4;
constexpr uint32_t mixed_order = 3;
constexpr uint32_t unset_switch = 3;
constexpr uint32_t mixed_switch = 2;
constexpr uint16_t unset_unit_type = 0x200;

/// Combines a standing order with the orders already seen.
uint32_t merge_standing(uint32_t current, uint32_t value) {
    return current == unset_order || current == value ? value : mixed_order;
}

/// Clears all three sets of pictures without changing the labels.
void clear_summary_images(CommandSummary& summary) {
    for (size_t slot = 0; slot < summary_slots; ++slot) {
        for (size_t state = 0; state < summary_states; ++state)
            summary.images[slot][state] = -1;
    }
}

/// Replaces a counted label, reusing a short private buffer when it fits.
KingdomsStringObject
button_label(gui::ToolkitStore& store, KingdomsStringObject label, const KingdomsWeapon& weapon) {
    constexpr uint32_t group_mask = 31;
    constexpr uint8_t private_share = 255;
    const auto end = std::find(std::begin(weapon.name), std::end(weapon.name), '\0');
    const auto size = static_cast<uint32_t>(end - weapon.name);
    const oa_ref32 old = label.characters;
    auto bytes = require_hook(store.bytes, "button label storage", not_implemented);
    uint8_t* block = old ? bytes(store.context, old - 1) : nullptr;
    const bool shared = block && *block != 0 && *block != private_share;
    if (shared || !size || label.capacity > group_mask || size > label.capacity) {
        if (block && !shared)
            require_hook(store.release, "release button label", not_implemented)(
                store.context, old - 1
            );
        if (size) {
            label.capacity = size | group_mask;
            const oa_ref32 data =
                require_hook(store.allocate, "allocate button label", not_implemented)(
                    store.context, label.capacity + 2
                );
            if (!data)
                not_implemented("button label storage");
            label.characters = data + 1;
            *bytes(store.context, data) = 0;
        } else {
            label.characters = 0;
            label.capacity = 0;
        }
        if (shared)
            --*bytes(store.context, old - 1);
    }
    label.length = size;
    if (size) {
        uint8_t* dest = bytes(store.context, label.characters);
        std::memcpy(dest, weapon.name, size);
        dest[size] = 0;
    }
    return label;
}

/// Acquires pictures and labels for the first unit with a selectable slot.
void load_summary_images(
    CommandSummary& summary, const KingdomsUnit& unit, CommandUi& ui, const SummaryHooks& hooks
) {
    constexpr int32_t edge = 32;
    constexpr uint32_t image_flags = 0x12;
    const gui::ToolkitAccess access(ui.store, ui.hooks);
    const oa_ref32 display = lock_gui(ui);
    for (size_t slot = 0; slot < summary_slots; ++slot) {
        const oa_ref32 ref = unit.weapons[slot].weapon;
        if (!ref)
            continue;
        summary.weapons |= 1u << slot;
        const auto& weapon = *access.resolve<KingdomsWeapon>(ref);
        const oa_ref32 pictures[] = {
            weapon.button_up, weapon.button_down, weapon.button_disabled, weapon.button_selected
        };
        for (size_t state = 0; state < std::size(pictures); ++state) {
            summary.images[slot][state] =
                require_hook(hooks.image, "create button image", not_implemented)(
                    hooks.context, display, edge, edge, pictures[state], image_flags
                );
        }
        summary.labels[slot] = button_label(ui.store, summary.labels[slot], weapon);
    }
    summary.weapon = (unit.flags >> std::countr_zero(OA_KINGDOMS_UNIT_WEAPON_SELECT)) + 1;
    unlock_gui(ui);
}
} // namespace

void ui_hud_reset_selected_orders(CommandSummary& summary, const KingdomsWindow* desktop) {
    if (!desktop)
        return;
    summary.weapon = 0;
    summary.fire = unset_order;
    summary.move = unset_order;
    summary.stance = unset_order;
    summary.weapons = 0;
    summary.cloak = 0;
    summary.stop = 0;
    summary.attack = 0;
    summary.can_move = 0;
    summary.guard = 0;
    summary.patrol = 0;
    summary.load = 0;
    summary.capture = 0;
    summary.blast = 0;
    summary.count = 0;
    summary.active = unset_switch;
    summary.heal = 1;
    summary.clear = 1;
    clear_summary_images(summary);
    summary.unit_type = unset_unit_type;
}

void ui_hud_merge_selected_orders(
    CommandSummary& summary,
    const KingdomsWindow* desktop,
    const KingdomsUnit& unit,
    CommandUi& ui,
    const SummaryHooks& hooks
) {
    if (!desktop)
        return;
    if (summary.unit_type == unset_unit_type)
        summary.unit_type = unit.type_index;
    else if (summary.unit_type != unit.type_index)
        summary.unit_type = 0;

    const gui::ToolkitAccess access(ui.store, ui.hooks);
    const auto& definition = *access.resolve<KingdomsUnitDef>(unit.def);
    const uint32_t controls = definition.capability_flags;
    if (controls & OA_KINGDOMS_CAP_FIRE_STAND)
        summary.fire = merge_standing(
            summary.fire,
            (unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) >>
                std::countr_zero(OA_KINGDOMS_UNIT_FIRE_ORDER)
        );
    if (controls & OA_KINGDOMS_CAP_MOBILE_STAND)
        summary.move = merge_standing(
            summary.move,
            (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) >>
                std::countr_zero(OA_KINGDOMS_UNIT_MOVE_ORDER)
        );
    if (controls & OA_KINGDOMS_CAP_UNIT_STAND)
        summary.stance = merge_standing(
            summary.stance,
            (unit.flags & OA_KINGDOMS_UNIT_UNIT_ORDER) >>
                std::countr_zero(OA_KINGDOMS_UNIT_UNIT_ORDER)
        );
    if (controls & OA_KINGDOMS_CAP_ON_OFF) {
        constexpr uint8_t activated = 1;
        const uint32_t active = unit.activity & activated;
        if (summary.active == unset_switch)
            summary.active = active;
        else if (summary.active != active)
            summary.active = mixed_switch;
    }
    constexpr uint32_t no_slot = 3;
    constexpr uint32_t mixed_weapon = 4;
    const uint32_t slot = unit.flags >> std::countr_zero(OA_KINGDOMS_UNIT_WEAPON_SELECT);
    if (!(definition.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) || slot == no_slot ||
        !summary.unit_type) {
        summary.weapon = 0;
        lock_gui(ui);
        for (size_t index = 0; index < summary_slots; ++index) {
            for (size_t state = 0; state < summary_states; ++state) {
                const int32_t image = summary.images[index][state];
                if (image != -1)
                    release_image(ui, image);
            }
        }
        clear_summary_images(summary);
        unlock_gui(ui);
    } else if (!summary.weapon) {
        load_summary_images(summary, unit, ui, hooks);
    } else if (summary.weapon != slot + 1) {
        summary.weapon = mixed_weapon;
    }
    const uint32_t cloak = (unit.flags & OA_KINGDOMS_UNIT_CLOAKED) != 0;
    if (!(definition.cloak_cost > 0.0f) || summary.cloak == unset_switch)
        summary.cloak = unset_switch;
    else if (!summary.count)
        summary.cloak = cloak;
    else if (summary.cloak != cloak)
        summary.cloak = mixed_switch;
    const uint32_t caps = definition.capability_flags;
    if (caps & OA_KINGDOMS_CAP_CAN_MOVE)
        summary.can_move = 1;
    if (caps & OA_KINGDOMS_CAP_CAN_STOP)
        summary.stop = 1;
    if (caps & OA_KINGDOMS_CAP_WEAPON1)
        summary.attack = 1;
    if (caps & OA_KINGDOMS_CAP_CAN_GUARD)
        summary.guard = 1;
    if (caps & OA_KINGDOMS_CAP_CAN_PATROL)
        summary.patrol = 1;
    if (caps & OA_KINGDOMS_CAP_CAN_TRANSPORT)
        summary.load = 1;
    summary.heal = summary.heal && (caps & OA_KINGDOMS_CAP_BUILDER);
    if (caps & OA_KINGDOMS_CAP_CAN_CAPTURE)
        summary.capture = 1;
    summary.clear = summary.clear && (caps & OA_KINGDOMS_CAP_CAN_RECLAIM);
    if (caps & OA_KINGDOMS_CAP_CAN_DGUN)
        summary.blast = 1;
    ++summary.count;
}

void press_lamp(PressedLamps& lamps, std::string_view name, uint32_t tick) {
    struct Lamp {
        std::string_view button{};
        std::optional<uint32_t> PressedLamps::* order{};
        uint32_t value{};
    };

    constexpr Lamp buttons[] = {
        {"Offensive", &PressedLamps::stance, 2},
        {"Defensive", &PressedLamps::stance, 1},
        {"Passive", &PressedLamps::stance, 0},
        {"Active", &PressedLamps::active, 1},
        {"Inactive", &PressedLamps::active, 0},
        {"Cloaked", &PressedLamps::cloak, 1},
        {"Uncloaked", &PressedLamps::cloak, 0},
    };
    for (const auto& lamp : buttons) {
        if (!iequals(name, lamp.button))
            continue;
        lamps.*lamp.order = lamp.value;
        lamps.tick = tick;
    }
}

void show_pressed_lamps(PressedLamps& lamps, CommandSummary& summary, uint32_t tick) {
    const auto shown = [&](std::optional<uint32_t>& pressed, uint32_t units, uint32_t unset) {
        if (pressed && *pressed == units && tick != lamps.tick)
            pressed.reset();
        return pressed && units != unset ? *pressed : units;
    };
    summary.stance = shown(lamps.stance, summary.stance, unset_order);
    summary.active = shown(lamps.active, summary.active, unset_switch);
    summary.cloak = shown(lamps.cloak, summary.cloak, unset_switch);
}

namespace {
constexpr int32_t disabled_state = 0;
constexpr int32_t selected_state = 1;
constexpr int32_t ready_state = 2;

/// Sets a weapon choice's four faces and help text before giving up the temporary images.
void weapon_choice(
    CommandUi& ui, KingdomsWindow& menu, CommandSummary& summary, const char* name, uint32_t slot
) {
    auto* button = find_child(ui, menu, name);
    if (!button)
        return;
    if (summary.weapon && (summary.weapons & (1u << slot))) {
        const gui::ToolkitAccess access(ui.store, ui.hooks);
        constexpr int32_t alternate_state = 3;
        constexpr int32_t faces[] = {selected_state, ready_state, disabled_state, alternate_state};
        constexpr size_t pictures[] = {3, 0, 2, 1};
        for (size_t i = 0; i < std::size(faces); ++i)
            gui::toolkit_ops::window_set_state_image(
                button, faces[i], summary.images[slot][pictures[i]], access
            );
        const auto text = summary.labels[slot].characters;
        gui::gui_set_widget_text(
            *button, text ? access.resolve<char>(text) : "", {ui.store, ui.hooks}
        );
        for (size_t i = 0; i < std::size(faces); ++i) {
            release_image(ui, summary.images[slot][i]);
            summary.images[slot][i] = -1;
        }
        button->enabled = 1;
    } else {
        button->enabled = 0;
    }
    set_state(ui, *button, summary.weapon == slot + 1 ? selected_state : ready_state);
}

/// Updates the controls under UnitMenu in display order.
void update_commands(CommandUi& ui, KingdomsWindow& menu, CommandSummary& summary) {
    set_state(ui, menu, selected_state);
    const gui::ToolkitAccess access(ui.store, ui.hooks);
    for (int32_t i = 0; i < access.child_count(&menu); ++i)
        access.child_at(&menu, i)->enabled = 1;

    const auto find = [&](const char* name) { return find_child(ui, menu, name); };
    const auto show = [&](const char* name, bool visible) {
        if (auto* child = find(name))
            child->enabled = visible;
    };
    const auto command = [&](const char* name, bool available, bool hide = false) {
        if (auto* child = find(name)) {
            if (hide)
                child->enabled = available;
            set_state(ui, *child, available ? ready_state : disabled_state);
        }
    };
    command("MOVE", summary.can_move);
    command("PATROL", summary.patrol);
    command("ATTACK", summary.attack);
    command("GUARD", summary.guard);
    if (auto* stop = find("STOP")) {
        auto* backing = find("STOP_backing");
        set_state(ui, *stop, summary.stop ? ready_state : disabled_state);
        if (backing)
            backing->enabled = summary.stop != 0;
    }
    command("LOAD", summary.load, true);
    command("UNLOAD", summary.load, true);
    command("HEAL", summary.heal, true);
    command("CLEAR", summary.clear, true);
    show("LOAD_backing", summary.load || summary.heal);
    show("UNLOAD_backing", summary.load || summary.clear);

    const auto order = [&](const char* name, const char* panel, uint32_t value) {
        auto* button = find(name);
        auto* backing = find(panel);
        if (button)
            set_state(
                ui,
                *button,
                value == unset_order ? disabled_state : static_cast<int32_t>(value + ready_state)
            );
        if (backing)
            backing->enabled = value != unset_order;
    };
    order("MOVEORD", "MOVEORD_backing", summary.move);
    order("FIREORD", "FIREORD_backing", summary.fire);

    const auto choice = [&](const char* name, uint32_t value, uint32_t selected, uint32_t unset) {
        if (auto* button = find(name)) {
            set_state(ui, *button, value == selected ? selected_state : ready_state);
            button->enabled = value != unset;
        }
    };
    choice("Offensive", summary.stance, 2, unset_order);
    choice("Defensive", summary.stance, 1, unset_order);
    choice("Passive", summary.stance, 0, unset_order);

    const auto toggle = [&](const char* name, const char* on, const char* off, uint32_t value) {
        if (auto* button = find(name)) {
            button->enabled = value != unset_switch;
            set_state(
                ui,
                *button,
                value == unset_switch ? disabled_state : static_cast<int32_t>(value + ready_state)
            );
        }
        choice(on, value, 1, unset_switch);
        choice(off, value, 0, unset_switch);
    };
    toggle("ONOFF", "Active", "Inactive", summary.active);
    toggle("CLOAK", "Cloaked", "Uncloaked", summary.cloak);

    weapon_choice(ui, menu, summary, "PrimaryWeapon", 0);
    weapon_choice(ui, menu, summary, "SecondaryWeapon", 1);
    weapon_choice(ui, menu, summary, "SpecialWeapon", 2);
    show(
        "ONOFFCLOAK_backing",
        summary.cloak != unset_switch || summary.active != unset_switch || summary.weapon
    );
    if (!summary.clear)
        command("RECLAIM", false);
    if (!summary.heal)
        command("REPAIR", false);
    if (!summary.capture)
        command("CAPTURE", false);
}

/// Resolves the shortcut to the exact widget spelling. Paired buttons alternate.
const char* shortcut_button(CommandUi& ui, KingdomsWindow& menu, const char* name) {
    struct Shortcut {
        const char* action{};
        const char* button{};
    };

    constexpr Shortcut shortcuts[] = {
        {"Attack", "ATTACK"},
        {"Clear", "CLEAR"},
        {"Guard", "GUARD"},
        {"Heal", "HEAL"},
        {"Load", "LOAD"},
        {"MoveFight", "MOVE"},
        {"Move", "MOVE"},
        {"Patrol", "PATROL"},
        {"PrimaryWeapon", "PrimaryWeapon"},
        {"Stop", "STOP"},
        {"SecondaryWeapon", "SecondaryWeapon"},
        {"SpecialWeapon", "SpecialWeapon"}
    };
    for (const auto& shortcut : shortcuts)
        if (iequals(name, shortcut.action))
            return shortcut.button;
    const auto alternate = [&](const char* on, const char* off) -> const char* {
        const auto* button = find_child(ui, menu, on);
        if (!button)
            return nullptr;
        return button->state_index == ready_state ? on : off;
    };
    if (iequals(name, "ToggleCloak"))
        return alternate("Cloaked", "Uncloaked");
    if (iequals(name, "ToggleGateOpen"))
        return alternate("Active", "Inactive");
    return iequals(name, "Unload") ? "UNLOAD" : nullptr;
}
} // namespace

void ui_hud_build_command_menu(
    CommandSummary& summary, KingdomsWindow* desktop, CommandUi& ui, const CommandMenuHooks& hooks
) {
    if (!desktop)
        return;
    if (auto* menu = find_child(ui, *desktop, "UnitMenu"))
        update_commands(ui, *menu, summary);
    require_hook(hooks.set_weapon_buttons, "ui_hud_set_weapon_buttons", not_implemented)(
        hooks.context, summary, *desktop
    );
}

void ui_hud_set_unit_menu_help(KingdomsWindow* desktop, CommandUi& ui) {
    if (!desktop)
        return;
    auto* menu = find_child(ui, *desktop, "UnitMenu");
    if (!menu)
        return;
    set_state(ui, *menu, disabled_state);
    const gui::ToolkitAccess access(ui.store, ui.hooks);
    for (int32_t i = 0; i < access.child_count(menu); ++i) {
        auto* child = access.child_at(menu, i);
        const char* name = access.name(*child);
        if (iequals(name, "CrystalBall") || iequals(name, "HelpText") ||
            iequals(name, "PositiveM") || iequals(name, "NegativeM"))
            continue;
        child->enabled = 0;
        set_state(ui, *child, disabled_state);
    }
}

void ui_hud_click_command_button(KingdomsWindow* button, CommandUi& ui) {
    if (!button)
        return;
    const gui::ToolkitAccess access(ui.store, ui.hooks);
    constexpr auto codes = gui::toolkit_rules::dispatch_codes();
    gui::WindowMessage message{codes.left_down, 0, button->left, button->top, 0};
    (void)access.left_down(button, &message);
    message.code = codes.left_up;
    (void)access.left_up(button, &message);
}

const CommandSummary& ui_hud_query_desktop_page(CommandUi& ui, const SelectionDesktop& desktop) {
    lock_gui(ui);
    const auto* panel = find_desktop(ui);
    const auto* summary = panel == &desktop.panel ? &desktop.commands : nullptr;
    unlock_gui(ui);
    return *require_hook(summary, "InGameDesktop", not_implemented);
}

void ui_hud_sync_patrol_buttons(KingdomsGame& game, const char* command, CommandUi& ui) {
    lock_gui(ui);
    auto* menu = find_child(ui, *find_desktop(ui), "UnitMenu");
    if (const auto* name = shortcut_button(ui, *menu, command)) {
        constexpr uint32_t move_fight = 0x400;
        const bool fight = iequals(command, "MoveFight");
        ui_hud_click_command_button(find_child(ui, *menu, name), ui);
        if (fight)
            game.command_flags |= move_fight;
    }
    unlock_gui(ui);
}

namespace {

/// Resolves a unit using the same slot table that receives the order.
KingdomsUnit& command_unit(const sim::orders::IssueTables& tables, uint32_t slot) {
    if (tables.units == nullptr || slot >= tables.unit_count)
        not_implemented("unit pool");
    return tables.units[slot];
}

/// Selects one weapon on every live, selected and free unit of the local seat.
void switch_selected_weapons(
    const KingdomsGame& game,
    const sim::orders::IssueTables& tables,
    const DispatchHooks& hooks,
    uint32_t index
) {
    KingdomsUnit* first{};
    uint32_t count{};
    if (!sim::orders::seat_selection::seat_run(game, tables, first, count))
        return;
    for (auto& unit : std::span(first, count)) {
        const uint32_t flags = unit.flags;
        if ((flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (flags & sim::orders::k_order_held) == 0 &&
            (flags & sim::orders::k_order_selected) != 0)
            require_hook(hooks.switch_weapon, "sim_switch_weapon", not_implemented)(
                hooks.context, unit, index
            );
    }
}

/// Tests whether cycling past the current slot should start again at the first.
bool restart_weapon_cycle(const KingdomsUnit& unit, uint32_t next) {
    constexpr uint32_t after_special = 3;
    if (next == after_special)
        return true;
    // When no weapon is selected, the cycle tests the bank and heading pair.
    if (next > after_special)
        return unit.bank == 0 && unit.heading == 0;
    return unit.weapons[next].weapon == 0;
}

} // namespace

void ui_hud_sync_command_buttons(
    CommandUi& ui,
    CommandSummary& summary,
    const KingdomsWindow* desktop,
    const gui::WindowNotify* event,
    KingdomsGame& game,
    sim::orders::CommandIssue& issue,
    uint32_t& random_state,
    const DispatchHooks& hooks
) {
    if (desktop == nullptr || event == nullptr)
        return;
    gui::ToolkitAccess access(ui.store, ui.hooks);
    const auto source = [&] { return access.resolve<KingdomsWindow>(event->source); };
    const auto named = [&](const char* name) {
        return gui::toolkit_ops::window_is_named(source(), name, access);
    };
    const auto play = [&](const char* name) {
        constexpr int32_t command_priority = 7;
        constexpr int32_t full_volume = 127;
        require_hook(hooks.play_named_sound, "audio_play_named_sound", not_implemented)(
            hooks.context, name, command_priority, 0, full_volume
        );
    };
    const auto send = [&](const char* name, int32_t value = 0) {
        sim::orders::OrderGesture gesture{};
        gesture.flags = game.mouse_keys;
        uint8_t script{};
        require_hook(issue.hooks.script_id, "sim_find_named_index", not_implemented)(
            issue.hooks.context, &script, name
        );
        sim::orders::sim_issue_build_or_move(
            game,
            issue.tables,
            gesture,
            0,
            script,
            nullptr,
            value,
            0,
            0,
            issue.collected,
            issue.local_units,
            random_state,
            *require_hook(issue.crt_seed, "crt seed", not_implemented),
            issue.hooks
        );
    };

    enum Mode : uint8_t {
        stop = 1,
        move = 2,
        attack = 3,
        blast = 4,
        unload = 5,
        load = 6,
        guard = 7,
        heal = 8,
        patrol = 9,
        clear = 12,
        capture = 13
    };

    constexpr int32_t pressed = 1;
    constexpr int32_t first = 2;
    constexpr int32_t second = 3;
    constexpr int32_t third = 4;
    constexpr int32_t wrap_order = 5;
    constexpr uint32_t primary = 0, secondary = 1, special = 2;

    if (named("ATTACK"))
        sim::orders::sim_set_order_mode(game, attack);
    else if (named("GUARD"))
        sim::orders::sim_set_order_mode(game, guard);
    else if (named("LOAD"))
        sim::orders::sim_set_order_mode(game, load);
    else if (named("MOVE"))
        sim::orders::sim_set_order_mode(game, move);
    else if (named("PATROL"))
        sim::orders::sim_set_order_mode(game, patrol);
    else if (named("STOP")) {
        sim::orders::sim_set_order_mode(game, stop);
        send("STOP");
    } else if (named("UNLOAD")) {
        sim::orders::sim_set_order_mode(game, unload);
        play("specialorders");
    } else if (const bool moving = named("MOVEORD"); moving || named("FIREORD")) {
        const int32_t state = source()->state_index;
        if (state >= first && state <= wrap_order) {
            const int32_t order = state == wrap_order ? 0 : state - first;
            send(moving ? "STANDING_MOVEORDER" : "STANDING_FIREORDER", order);
            if (moving)
                summary.move = static_cast<uint32_t>(order);
            else
                summary.fire = static_cast<uint32_t>(order);
            if (state == wrap_order)
                set_state(ui, *source(), first);
        }
        play(moving ? "setmoveorders" : "setfireorders");
    } else if (named("Offensive")) {
        send("STANDING_UNITORDER", 2);
        summary.move = 2;
    } else if (named("Defensive")) {
        send("STANDING_UNITORDER", 1);
        summary.move = 1;
    } else if (named("Passive")) {
        send("STANDING_UNITORDER");
        summary.move = 0;
    } else if (named("STATUS") || named("ONOFF")) {
        const int32_t state = source()->state_index;
        if (state >= first && state <= third) {
            send(state == second ? "ACTIVATE" : "DEACTIVATE");
            summary.active = state == second;
            if (state == third)
                set_state(ui, *source(), first);
        }
        play("specialorders");
    } else if (named("Active")) {
        send("ACTIVATE");
        summary.active = 1;
    } else if (named("Inactive")) {
        send("DEACTIVATE");
        summary.active = 0;
    } else if (named("CLOAK")) {
        const int32_t state = source()->state_index;
        if (state >= first && state <= third) {
            send(state == second ? "CLOAK_ON" : "CLOAK_OFF");
            summary.cloak = state != first;
            if (state == third)
                set_state(ui, *source(), first);
        }
        play("specialorders");
    } else if (named("Cloaked")) {
        send("CLOAK_ON");
        summary.cloak = 1;
    } else if (named("Uncloaked")) {
        send("CLOAK_OFF");
        summary.cloak = 0;
    } else if (named("SELECTWEAPON")) {
        const auto selected = require_hook(hooks.selected_slot, "selected_slot", not_implemented);
        if (selected(hooks.context) != 0) {
            const uint16_t slot = selected(hooks.context);
            if (slot == 0)
                return;
            constexpr uint32_t stride = sizeof(KingdomsUnit);
            const uint32_t ref = game.unit_array_begin + slot * stride;
            if (ref == 0 || ref < game.unit_array_begin || ref > game.unit_array_end)
                return;
            auto& unit = command_unit(issue.tables, slot);
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
                return;
            constexpr int weapon_shift = 30;
            uint32_t next = (unit.flags >> weapon_shift) + 1;
            if (restart_weapon_cycle(unit, next))
                next = primary;
            require_hook(hooks.switch_weapon, "sim_switch_weapon", not_implemented)(
                hooks.context, unit, next
            );
            set_state(ui, *source(), static_cast<int32_t>(next) + first);
        }
    } else if (named("PrimaryWeapon"))
        switch_selected_weapons(game, issue.tables, hooks, primary);
    else if (named("SecondaryWeapon"))
        switch_selected_weapons(game, issue.tables, hooks, secondary);
    else if (named("SpecialWeapon"))
        switch_selected_weapons(game, issue.tables, hooks, special);

    if (named("BLAST")) {
        if (source()->state_index == pressed)
            sim::orders::sim_set_order_mode(game, blast);
        play("immediateorders");
        return;
    }
    if (named("HEAL")) {
        sim::orders::sim_set_order_mode(game, heal);
        return;
    }
    if (named("CLEAR")) {
        sim::orders::sim_set_order_mode(game, clear);
        return;
    }
    if (named("CAPTURE")) {
        if (source()->state_index == pressed)
            sim::orders::sim_set_order_mode(game, capture);
        play("specialorders");
    }
}
} // namespace oa::kingdoms::ui::hud
