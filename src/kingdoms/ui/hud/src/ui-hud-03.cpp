// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/unit_card.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/hud.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

namespace oa::kingdoms::ui::hud {
namespace {

/// Calls a required screen service or stops with the missing operation's name.
template <class Function, class... Args>
decltype(auto) hud_call(Function function, const char* name, Args&&... args) {
    return present::core::require_hook(function, name, not_implemented)(
        std::forward<Args>(args)...
    );
}

/// Finds the battle desktop while the caller owns the text lock.
SelectionDesktop* lock_selection_desktop(const SelectionHooks& hooks) {
    const auto lock = hud_call(hooks.get_lock, "text_get_lock_singleton", hooks.context);
    hud_call(hooks.acquire, "text_acquire_thread_lock", hooks.context, lock);
    return hud_call(
        hooks.find_desktop, "gui_find_desktop_window", hooks.context, "InGameDesktop", "Panel"
    );
}

/// Releases the current text lock.
void unlock_selection_desktop(const SelectionHooks& hooks) {
    const auto lock = hud_call(hooks.get_lock, "text_get_lock_singleton", hooks.context);
    hud_call(hooks.release, "text_release_thread_lock", hooks.context, lock);
}

/// Switches to the help display and removes the build buttons.
void show_selection_help(SelectionDesktop& desktop, const SelectionHooks& hooks) {
    hud_call(
        hooks.help, "ui_hud_set_unit_menu_help", hooks.context, desktop.commands, desktop.panel
    );
    hud_call(hooks.clear, "ui_hud_refresh_build_menu", hooks.context, desktop.menu, desktop.panel);
}

/// Resets the orders before clearing both menus.
void clear_selection_menus(SelectionDesktop& desktop, const SelectionHooks& hooks) {
    hud_call(hooks.reset, "reset command summary", hooks.context, desktop.commands, desktop.panel);
    show_selection_help(desktop, hooks);
}
} // namespace

void ui_hud_find_group_box(
    const HudGroupPanel& groups, KingdomsWindow* parent, const gui::DesktopRecords& records
) {
    constexpr int group_count = 10;
    constexpr uint8_t opacity = 128;
    constexpr uint8_t black = 0;
    const auto panel = [&]() {
        const oa_ref32 window = groups.window;
        return reinterpret_cast<KingdomsWindow*>(
            hud_call(records.store.bytes, "ToolkitStore::bytes", records.store.context, window)
        );
    };
    gui::util_set_active_child(records, *panel(), parent);
    for (int index = 0; index < group_count; ++index) {
        char number[12]{};
        std::snprintf(number, sizeof number, "%d", index);
        if (auto* box = gui::window_named(records, *panel(), number, "GroupBox")) {
            gui::gui_set_brush(records, *box, black, black, black, opacity);
        }
    }
}

void ui_hud_initialize_selection(
    SelectionDesktop& desktop, const gui::DesktopRecords& records, const SelectionHooks& hooks
) {
    ui_hud_find_group_box(desktop.groups, &desktop.panel, records);
    hud_call(hooks.hide, "ui_hud_close_build_menu", hooks.context, desktop.menu, desktop.panel);
    clear_selection_menus(desktop, hooks);
}

uint32_t ui_hud_has_selection(const HudSelection& selection) noexcept {
    constexpr uint32_t upper_bytes = 0xffffff00u;
    return (selection.count & upper_bytes) | static_cast<uint32_t>(selection.count != 0);
}

void ui_hud_reset_selection(
    SelectionDesktop& desktop, HudSelection& selection, const SelectionHooks& hooks
) {
    clear_selection_menus(desktop, hooks);
    selection.count = 0;
    selection.last_slot = 0;
}

void ui_hud_query_desktop_layer(HudSelection& selection, const SelectionHooks& hooks) {
    if (auto* desktop = lock_selection_desktop(hooks)) {
        ui_hud_reset_selection(*desktop, selection, hooks);
    }
    unlock_selection_desktop(hooks);
}

void ui_hud_add_selected_unit(
    SelectionDesktop& desktop,
    HudSelection& selection,
    const KingdomsUnit& unit,
    const SelectionHooks& hooks
) {
    hud_call(
        hooks.merge,
        "ui_hud_merge_selected_orders",
        hooks.context,
        desktop.commands,
        desktop.panel,
        unit
    );
    ++selection.count;
    selection.last_slot = unit.slot_index;
}

void ui_hud_finish_selection(
    SelectionDesktop& desktop,
    const HudSelection& selection,
    const KingdomsGame& game,
    const SelectionHooks& hooks
) {
    hud_call(
        hooks.commands, "ui_hud_build_command_menu", hooks.context, desktop.commands, desktop.panel
    );
    if (selection.count == 0) {
        show_selection_help(desktop, hooks);
    }
    if (selection.count != 1 || selection.last_slot == 0) {
        return;
    }
    constexpr uint32_t unit_size = sizeof(KingdomsUnit);
    const oa_ref32 slot = game.unit_array_begin + selection.last_slot * unit_size;
    if (slot == 0 || slot < game.unit_array_begin || slot > game.unit_array_end) {
        return;
    }
    const auto& unit = hud_call(hooks.unit, "selected unit", hooks.context, slot);
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
        return;
    }
    const auto builder = [&]() -> const KingdomsUnitDef& {
        const oa_ref32 ref = unit.def;
        return hud_call(hooks.definition, "builder definition", hooks.context, ref);
    };
    const auto* definition = &builder();
    if (definition->build_list_b == 0) {
        return;
    }
    constexpr uint32_t type_size = sizeof(KingdomsUnitDef);
    for (int32_t index = 0; index < static_cast<int32_t>(definition->build_list_a); ++index) {
        const oa_ref32 list = definition->build_list_b;
        const uint16_t id =
            hud_call(hooks.build_id, "build list entry", hooks.context, list, index);
        const oa_ref32 type = game.unit_defs + id * type_size;
        const auto& build = hud_call(hooks.definition, "build definition", hooks.context, type);
        hud_call(
            hooks.append,
            "text_load_build_buttons",
            hooks.context,
            desktop.menu,
            desktop.panel,
            build
        );
        definition = &builder();
    }
}

void ui_hud_load_ingame_desktop(
    HudSelection& selection, const KingdomsGame& game, const SelectionHooks& hooks
) {
    constexpr uint32_t held = 0x1000u;
    constexpr uint32_t selected = 0x10u;
    if (auto* desktop = lock_selection_desktop(hooks)) {
        ui_hud_reset_selection(*desktop, selection, hooks);
        const auto& player = game.players[game.local_seat];
        const oa_ref32 last = player.units_end;
        for (oa_ref32 slot = player.units_begin; slot <= last; slot += sizeof(KingdomsUnit)) {
            const auto& unit = hud_call(hooks.unit, "local unit", hooks.context, slot);
            const uint32_t flags = unit.flags;
            if ((flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (flags & held) == 0 &&
                (flags & selected) != 0) {
                ui_hud_add_selected_unit(*desktop, selection, unit, hooks);
            }
        }
        ui_hud_finish_selection(*desktop, selection, game, hooks);
    }
    unlock_selection_desktop(hooks);
}

BottomBar& BottomBar::construct(
    KingdomsPanel& loaded, const gui::DesktopRecords& records, UnitBarHooks& hooks
) {
    gui::Panel::construct(panel, hooks.panel_calls, hooks.panels);
    picture_type = 0;
    panel.calls = hooks.bar_calls;
    std::stringstream fields;
    auto& animation = hooks.animation;
    fields << hud_call(animation.widget_type, "widget_type", animation.context, loaded) << ' ';
    hud_call(animation.write_fields, "write_fields", animation.context, loaded, fields);
    int32_t kind{}, version{};
    fields >> kind >> version;
    // The panel consumes its version before the window reads the remaining fields.
    gui::PanelLoadStream prefix{&version, 1, 0};

    struct PanelReader {
        std::istream& fields;
        const gui::WindowLoadSource& resources;
        const gui::DesktopRecords& records;
    } reader{fields, hooks.resources, records};

    gui::PanelLoadHooks load{
        &reader, [](void* context, KingdomsPanel* target, gui::PanelLoadStream*) {
            auto& input = *static_cast<PanelReader*>(context);
            (void)gui::window_load_from_stream(
                *target, input.fields, input.resources, input.records
            );
        }
    };
    (void)gui::panel_load_from_stream(&panel, &prefix, load);
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    gui::util_set_active_child(records, panel, access.resolve<KingdomsWindow>(loaded.parent));
    loaded.close = 1;
    ui_hud_place_unit_bars(*this, records, hooks);
    return *this;
}

void ui_hud_place_unit_bars(
    BottomBar& bar, const gui::DesktopRecords& records, UnitBarHooks& hooks
) {
    const auto& store = records.store;
    const gui::ToolkitAccess access(store, records.hooks, records.desktop);
    for (const char* name : {"UnitInfo1", "UnitInfo2"}) {
        auto* card = gui::window_named(records, bar.panel, name, nullptr);
        if (!card)
            continue;
        for (const char* control : {"HealthBar", "ManaBar"}) {
            auto* label = gui::window_named(records, *card, control, "Static");
            if (!label)
                continue;
            constexpr uint32_t label_size = sizeof(gui::AnimStatic);
            const auto slot =
                hud_call(store.allocate, "progress label allocation", store.context, label_size);
            if (slot) {
                auto* widget = std::construct_at(access.resolve<gui::AnimStatic>(slot));
                const auto rows =
                    hud_call(hooks.storage, "progress label storage", hooks.context, *widget);
                gui::anim_progress_bar_construct(
                    *widget, *label, rows, hooks.animation, hooks.widgets
                );
            }
        }
    }
}

bool ui_hud_draw_bottom_bar(
    BottomBar& bar, const gui::DesktopRecords& records, const UnitBarHooks& hooks
) {
    constexpr int32_t tile_state = 1;
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    int32_t width{}, height{};
    hud_call(
        hooks.measure,
        "measure bar tile",
        hooks.context,
        access.image_at(bar.panel, tile_state),
        width,
        height
    );
    int32_t right = bar.panel.width;
    while (right > 0) {
        if (width <= 0)
            not_implemented("nonpositive bar tile width");
        right -= width;
        access.draw_image(
            right, bar.panel.top, width, height, access.image_at(bar.panel, tile_state)
        );
    }
    gui::toolkit_ops::window_draw_children(
        &bar.panel, gui::toolkit_rules::dispatch_codes(), access
    );
    return true;
}

PauseLabel& ui_hud_query_desktop_child(
    PauseLabel& holder,
    const ingame_menus::Menus& menus,
    const SelectionHooks& hooks,
    frontend::profiles::ViewSize display,
    const frontend::profiles::WindowHooks& windows
) {
    holder.paused = 0;
    const auto& records = menus.desktop;
    const auto& store = records.store;
    const gui::ToolkitAccess access(store, records.hooks, records.desktop);
    constexpr uint32_t banner_size = sizeof(KingdomsStatic);
    const auto slot =
        hud_call(store.allocate, "pause label allocation", store.context, banner_size);
    KingdomsStatic* banner = nullptr;
    if (slot) {
        auto* storage = std::construct_at(access.resolve<KingdomsStatic>(slot));
        banner = &ingame_menus::ui_open_paused_banner(*storage, menus);
    }
    holder.label = access.reference(banner);
    auto* desktop = lock_selection_desktop(hooks);
    if (!banner)
        not_implemented("pause label storage");
    gui::util_set_active_child(records, *banner, desktop ? &desktop->panel : nullptr);
    frontend::profiles::ui_center_in_play_area(*banner, display, windows);
    banner->enabled = 0;
    unlock_selection_desktop(hooks);
    return holder;
}

void ui_hud_query_desktop_slot(
    HudChat& chat,
    gui::OpenWindowCounts& counts,
    const gui::DesktopRecords& records,
    const SelectionHooks& hooks
) {
    gui::gui_close_window(chat.dialog, counts, records.store);
    chat.entering = 0;
    if (auto* desktop = lock_selection_desktop(hooks)) {
        const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
        access.desktop_focus(&desktop->panel);
    }
    unlock_selection_desktop(hooks);
}

bool ui_hud_cursor_in_drag_area(
    const KingdomsGame& game, const present::core::PictureRect& area, const HudDragHooks& hooks
) {
    const oa_ref32 handle = game.window;
    const auto window = hud_call(hooks.bounds, "window rectangle", hooks.context, handle);
    const auto point = hud_call(hooks.cursor, "cursor position", hooks.context);
    const int32_t x =
        static_cast<int32_t>(static_cast<uint32_t>(point.x) - static_cast<uint32_t>(window.x1));
    const int32_t y =
        static_cast<int32_t>(static_cast<uint32_t>(point.y) - static_cast<uint32_t>(window.y1));
    return hud_call(hooks.inside, "util_point_inside_rect", hooks.context, area, x, y) != 0;
}

void ui_hud_draw_drag_marker(const HudDrag& drag, const HudDragHooks& hooks) {
    constexpr uint32_t radius = 3;
    constexpr uint32_t dark_red = 0xff800000;
    constexpr uint32_t dark_green = 0xff008000;
    if (drag.down) {
        const auto x = static_cast<uint32_t>(drag.origin.x);
        const auto y = static_cast<uint32_t>(drag.origin.y);
        const present::core::PictureRect box{
            static_cast<int32_t>(x - radius),
            static_cast<int32_t>(y - radius),
            static_cast<int32_t>(x + radius),
            static_cast<int32_t>(y + radius)
        };
        hud_call(hooks.solid, "ui_hud_draw_cell_quad", hooks.context, box, dark_red);
        const auto from = drag.origin;
        const auto to = drag.pointer;
        hud_call(
            hooks.line,
            "draw drag line",
            hooks.context,
            int32_t(from.x),
            int32_t(from.y),
            int32_t(to.x),
            int32_t(to.y),
            dark_green
        );
    }
}

namespace {

struct CardWidgets {
    KingdomsWindow* label{};
    KingdomsWindow* health{};
    KingdomsWindow* mana{};
    KingdomsWindow* experience{};
    KingdomsWindow* health_back{};
    KingdomsWindow* mana_back{};
};

/// Finds controls in the same order on both unit cards.
CardWidgets card_widgets(KingdomsWindow& panel, const gui::DesktopRecords& records) {
    return {
        gui::window_named(records, panel, "UnitText", "Static"),
        gui::window_named(records, panel, "HealthBar", "AnimProgressBar"),
        gui::window_named(records, panel, "ManaBar", "AnimProgressBar"),
        gui::window_named(records, panel, "Experience", "Static"),
        gui::window_named(records, panel, "HealthBack", "Static"),
        gui::window_named(records, panel, "ManaBack", "Static")
    };
}

/// Updates an optional control when the card supplies it.
void card_enable(KingdomsWindow* control, bool enabled) {
    if (control)
        control->enabled = enabled;
}

/// A fixed game name can occupy the entire field.
template <std::size_t N>
std::string card_name(const char (&text)[N]) {
    return std::string(text, std::ranges::find(text, '\0'));
}

/// The card and the build buttons use the same portrait for all their states.
bool set_unit_portrait(
    KingdomsWindow& target, const KingdomsUnitDef& type, int32_t states, const CardHooks& hooks
) {
    const auto file = "buildpic\\" + card_name(type.unitname) + ".jpg";
    const auto path = "anims\\" + file;
    if (hud_call(hooks.picture_size, "picture_size", hooks.context, path.c_str()) <= 0)
        return false;
    constexpr int32_t picture_mode = 18;
    const int32_t image =
        hud_call(hooks.load_picture, "load_picture", hooks.context, file.c_str(), picture_mode);
    const gui::ToolkitAccess access(hooks.store, hooks.toolkit);
    for (int32_t i = 0; i < states; ++i)
        gui::toolkit_ops::window_set_state_image(&target, i, image, access);
    access.release_image(image);
    return true;
}

} // namespace

void text_load_build_buttons(
    BuildMenu& menu,
    KingdomsWindow* desktop,
    const KingdomsUnitDef* type,
    const BuildButtonHooks& hooks
) {
    if (!desktop || !type)
        return;
    const auto& info = hooks.info;
    const gui::DesktopRecords records{info.card.store, info.card.toolkit, info.desktop};
    auto* panel = gui::window_named(records, *desktop, "BuildMenu", nullptr);
    if (!panel)
        return;
    auto& button = hud_call(
        hooks.create,
        "build button",
        info.context,
        *panel,
        *type,
        int32_t(menu.width),
        int32_t(menu.height)
    );
    gui::gui_set_widget_cursor(button, "cursors.gaf", "cursornormal", nullptr, hooks.cursors);
    hud_call(
        hooks.font, "button font", info.context, button, "Times New Roman (100B).gaf", UINT32_MAX
    );
    button.enabled = 1;
    if (!set_unit_portrait(button, *type, 3, info.card)) {
        const auto name = card_name(type->unitname);
        const bool available =
            hud_call(info.load, "load", info.context, menu.art, "anims\\buildbuttons.gaf") &&
            hud_call(info.probe, "probe", info.context, menu.art, name.c_str());
        hud_call(
            info.image,
            "image",
            info.context,
            button,
            available ? "BuildButtons.gaf" : "gui.gaf",
            available ? name.c_str() : "DefaultButton",
            0,
            18
        );
    }
    CommandUi ui{};
    ui.store = info.card.store;
    ui.hooks = info.card.toolkit;
    ui_hud_open_build_menu(menu, *desktop, ui);
    panel->enabled = 1;
    gui::gui_set_widget_cursor(*panel, nullptr, nullptr, nullptr, hooks.cursors);
}

void ui_hud_set_weapon_buttons(
    KingdomsWindow& panel,
    const HudSelection& selection,
    std::span<const KingdomsUnit> units,
    const CardHooks& hooks
) {
    const gui::DesktopRecords records{hooks.store, hooks.toolkit};
    KingdomsWindow* menu = gui::window_named(records, panel, "UnitMenu", nullptr);
    if (!menu || !hud_call(hooks.selected_slot, "selected_slot", hooks.context, selection))
        return;
    const uint16_t slot = hud_call(hooks.selected_slot, "selected_slot", hooks.context, selection);
    if (!slot || slot >= units.size() || !(units[slot].flags & OA_KINGDOMS_UNIT_ALIVE))
        return;
    const auto& unit = units[slot];
    const gui::ToolkitAccess access(hooks.store, hooks.toolkit);
    constexpr const char* names[] = {"PrimaryWeapon", "SecondaryWeapon", "SpecialWeapon"};
    constexpr uint32_t choices[] = {0u, 0x40000000u, 0x80000000u};
    constexpr int32_t unavailable = 0, selected = 1, ready = 2;
    for (std::size_t i = 0; i < std::size(names); ++i) {
        const oa_ref32 weapon = unit.weapons[i].weapon;
        if (!weapon)
            continue;
        KingdomsWindow* button = gui::window_named(records, *menu, names[i], nullptr);
        if (!button)
            continue;
        const bool chosen = (unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) == choices[i];
        const double cost = hud_call(hooks.mana_cost, "mana_cost", hooks.context, weapon, unit);
        if (button->state_index == unavailable) {
            if (!(cost > unit.mana_current))
                gui::toolkit_ops::window_set_state(button, chosen ? selected : ready, access);
        } else if (cost > unit.mana_current) {
            gui::toolkit_ops::window_set_state(button, unavailable, access);
        } else if (chosen) {
            gui::toolkit_ops::window_set_state(button, selected, access);
        }
    }
}

void ui_hud_fill_selected_unit_card(
    BottomBar& bar, const KingdomsUnit* unit, KingdomsWindow& panel, const CardHooks& hooks
) {
    const gui::DesktopRecords records{hooks.store, hooks.toolkit};
    const gui::ToolkitAccess access(hooks.store, hooks.toolkit);
    const auto widgets = card_widgets(panel, records);
    constexpr uint8_t full = 255;
    if (!unit) {
        card_enable(widgets.label, false);
        card_enable(widgets.health, false);
        card_enable(widgets.health_back, false);
        card_enable(widgets.mana, false);
        card_enable(widgets.mana_back, false);
        card_enable(widgets.experience, false);
    } else {
        const auto& def =
            *hud_call(hooks.definition, "definition", hooks.context, oa_ref32(unit->def));
        constexpr uint32_t player_game = 3;
        constexpr uint32_t player_name =
            OA_KINGDOMS_CAP_SHOW_PLAYER_NAME | OA_KINGDOMS_CAP_COMMANDER;
        std::string label =
            hooks.game_mode == player_game && (def.capability_flags & player_name)
                ? card_name(
                      hud_call(hooks.owner, "owner", hooks.context, oa_ref32(unit->seat))->name
                  )
                : card_name(def.name);
        if (unit->heap_block) {
            label += ":  ";
            label += hud_call(hooks.suffix, "suffix", hooks.context, oa_ref32(unit->heap_block));
        }
        if (widgets.label) {
            hud_call(hooks.caption, "caption", hooks.context, *widgets.label, label.c_str(), 1);
            widgets.label->enabled = 1;
        }
        if (auto* health = widgets.health) {
            const uint32_t limit = def.max_damage;
            hud_call(
                hooks.progress_limit, "ui_hud_find_progress_widget", hooks.context, *health, limit
            );
            const uint32_t positive = unit->health > 0 ? static_cast<uint32_t>(unit->health) : 0u;
            hud_call(
                hooks.progress_amount,
                "ui_hud_find_progress_bar",
                hooks.context,
                *health,
                limit - std::min(positive, limit)
            );
            const uint32_t value = static_cast<uint32_t>(unit->health);
            const bool below_green = value < limit * 2u / 3u;
            const uint8_t red = below_green ? full : 0;
            const uint8_t green = below_green && value < limit / 3u ? 0 : full;
            gui::gui_set_brush(records, *health, red, green, 0, full);
            health->enabled = 1;
            card_enable(widgets.health_back, true);
        }
        if (auto* experience = widgets.experience) {
            constexpr double level_limit = 10.0, stages = 3.0;
            const int32_t level = hud_call(hooks.level, "level", hooks.context, *unit);
            const auto stage =
                static_cast<int32_t>(static_cast<double>(level) / level_limit * stages);
            if (stage != 0)
                gui::toolkit_ops::window_set_state(experience, stage - 1, access);
            experience->enabled = stage != 0;
        }
        if (auto* mana = widgets.mana) {
            const bool visible = def.max_mana > 0 || def.max_mana < 0;
            if (visible) {
                const auto limit =
                    static_cast<uint32_t>(oa::base::game_math::truncate_low32(def.max_mana));
                hud_call(
                    hooks.progress_limit, "ui_hud_find_progress_widget", hooks.context, *mana, limit
                );
                const auto current =
                    static_cast<uint32_t>(oa::base::game_math::truncate_low32(unit->mana_current));
                hud_call(
                    hooks.progress_amount,
                    "ui_hud_find_progress_bar",
                    hooks.context,
                    *mana,
                    limit - current
                );
                constexpr uint8_t tint = 96;
                gui::gui_set_brush(records, *mana, tint, tint, full, full);
            }
            mana->enabled = visible;
            card_enable(widgets.mana_back, visible);
        }
    }
    if (auto* picture = gui::window_named(records, panel, "UnitImage", "Static")) {
        if (unit && bar.picture_type != unit->type_index) {
            const auto* type =
                hud_call(hooks.type, "type", hooks.context, uint16_t(unit->type_index));
            constexpr int32_t empty_image = -1;
            gui::toolkit_ops::window_set_state_image(picture, 1, empty_image, access);
            set_unit_portrait(*picture, *type, 2, hooks);
            bar.picture_type = unit->type_index;
        }
        picture->enabled = unit != nullptr;
    }
    if (auto* kills = gui::window_named(records, panel, "KillCount", nullptr)) {
        if (unit) {
            const auto* owner = hud_call(hooks.owner, "owner", hooks.context, oa_ref32(unit->seat));
            constexpr uint8_t active_status = 1;
            if (owner->occupied && owner->status == active_status && unit->kill_count) {
                const auto count = std::to_string(unit->kill_count);
                hud_call(hooks.caption, "caption", hooks.context, *kills, count.c_str(), 0);
                kills->enabled = 1;
                return;
            }
        }
        kills->enabled = 0;
    }
}

void ui_hud_fill_unit_bars(
    const KingdomsFeature& feature,
    KingdomsWindow& panel,
    bool show_names,
    bool show_details,
    const CardHooks& hooks
) {
    const gui::DesktopRecords records{hooks.store, hooks.toolkit};
    const auto widgets = card_widgets(panel, records);
    card_enable(widgets.health, false);
    card_enable(widgets.health_back, false);
    card_enable(widgets.experience, false);
    card_enable(widgets.mana, false);
    card_enable(widgets.mana_back, false);
    if (!widgets.label)
        return;
    widgets.label->enabled = 1;
    const auto description = card_name(feature.description);
    std::string text = hud_call(hooks.lookup, "lookup", hooks.context, description.c_str());
    if (show_names && show_details) {
        const auto key = card_name(feature.name);
        const char* name = hud_call(hooks.lookup, "lookup", hooks.context, key.c_str());
        text = "(" + std::string(name) + ") " + text;
    }
    hud_call(hooks.caption, "caption", hooks.context, *widgets.label, text.c_str(), 1);
    card_enable(gui::window_named(records, panel, "KillCount", nullptr), false);
}

namespace {

constexpr std::size_t info_text_bytes = 256;
constexpr int32_t info_plain = 0;

/// Resource captions add one half before truncating, even below zero.
int32_t info_amount(double value) {
    return oa::base::game_math::truncate_low32(value + 0.5);
}

} // namespace

void info_resource_controls(
    KingdomsWindow& menu,
    const KingdomsPlayer& player,
    const gui::DesktopRecords& records,
    const InfoHooks& hooks
) {
    namespace pool = oa::kingdoms::sim::economy::pool;
    const auto history = [&]() -> const KingdomsPlayerPool& {
        return hud_call(
            hooks.pool, "mogrium history", hooks.context, oa_ref32(player.float_object)
        );
    };
    char text[info_text_bytes]{};
    if (auto* ball = gui::window_named(records, menu, "CrystalBall", "Static")) {
        const double cap = history().cap;
        double fraction = 0;
        if (cap > 0) {
            fraction = std::min(pool::sim_sum_sample_column_0(history()) / cap, 1.0);
        }
        const int32_t last = static_cast<int32_t>(uint32_t(ball->state_count) - 1u);
        const int32_t frame = oa::base::game_math::truncate_low32(last * fraction);
        const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
        gui::toolkit_ops::window_set_state(ball, frame, access);
        const int32_t used = info_amount(pool::sim_sum_sample_column_2(history()));
        const int32_t made = info_amount(pool::sim_sum_sample_column_1(history()));
        std::snprintf(text, sizeof text, "+%d\n-%d", made, used);
        gui::gui_set_widget_text(*ball, text, records);
    }
    const auto& card = hooks.card;
    if (auto* income = gui::window_named(records, menu, "PositiveM", nullptr)) {
        std::snprintf(
            text, sizeof text, "+%d", info_amount(pool::sim_sum_sample_column_1(history()))
        );
        hud_call(card.caption, "caption", card.context, *income, text, info_plain);
    }
    if (auto* expense = gui::window_named(records, menu, "NegativeM", nullptr)) {
        std::snprintf(
            text, sizeof text, "-%d", info_amount(pool::sim_sum_sample_column_2(history()))
        );
        hud_call(card.caption, "caption", card.context, *expense, text, info_plain);
    }
}

void info_desktop_help(
    KingdomsWindow& desktop,
    const KingdomsUnit* unit,
    const KingdomsGame& game,
    const gui::DesktopRecords& records,
    const InfoHooks& hooks
) {
    const auto& card = hooks.card;
    char text[info_text_bytes]{};
    if (unit) {
        const auto* def =
            hud_call(card.definition, "definition", card.context, oa_ref32(unit->def));
        if ((def->capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) != 0) {
            uint32_t count = 0;
            for (oa_ref32 link = unit->chain; link;) {
                link = hud_call(hooks.unit, "passenger", hooks.context, link)->chain_next;
                ++count;
            }
            if (count) {
                const char* title =
                    hud_call(card.lookup, "lookup", card.context, "TRANSPORT_CARRYING_HELPTEXT");
                std::snprintf(text, sizeof text, "%s %d", title, static_cast<int32_t>(count));
            }
        }
    }
    if (std::strlen(text) == 0) {
        const oa_ref32 ref = game.players[game.local_seat].float_object;
        const auto& pool = hud_call(hooks.pool, "mogrium history", hooks.context, ref);
        const int32_t amount =
            info_amount(oa::kingdoms::sim::economy::pool::sim_sum_sample_column_0(pool));
        const int32_t cap = info_amount(pool.cap);
        const char* title =
            hud_call(card.lookup, "lookup", card.context, "CRYSTALBALL_MOGRIUM_MESSAGE");
        std::snprintf(text, sizeof text, "%s\n%d/%d", title, std::min(amount, cap), cap);
    }
    gui::gui_set_widget_text(desktop, text, records);
}

const KingdomsUnit* info_order_target(
    const KingdomsUnit* unit,
    const KingdomsGame& game,
    KingdomsWindow* action,
    const InfoHooks& hooks
) {
    const auto& card = hooks.card;
    const KingdomsUnit* target = nullptr;
    if (unit && unit->seat_byte == game.periodic_seat) {
        if (action) {
            const char* title = hud_call(hooks.action, "order text", hooks.context, *unit);
            hud_call(card.caption, "caption", card.context, *action, title, info_plain);
        }
        target = hud_call(hooks.target, "order target", hooks.context, *unit);
    } else if (action) {
        hud_call(card.caption, "caption", card.context, *action, nullptr, info_plain);
    }
    return target;
}

const KingdomsFeature* info_hover_feature(const KingdomsGame& game, const InfoHooks& hooks) {
    constexpr uint16_t no_feature = 0xffff;
    constexpr uint32_t detailed_feature = 0x200;
    if (game.hover_feature == no_feature)
        return nullptr;
    const auto* feature = hud_call(
        hooks.feature,
        "hover feature",
        hooks.context,
        oa_ref32(game.feature_defs),
        uint16_t(game.hover_feature)
    );
    const bool details = hooks.show_names && hooks.show_details;
    if (feature && !details && (feature->flags & detailed_feature))
        return nullptr;
    return feature;
}

void ui_hud_update_unit_info_text(
    BottomBar& bar, const KingdomsGame& game, const InfoHooks& hooks
) {
    const auto& card = hooks.card;
    const gui::DesktopRecords records{card.store, card.toolkit, hooks.desktop};
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    const KingdomsUnit* unit = nullptr;
    const KingdomsFeature* feature = nullptr;
    if (!uint8_t(gui::gui_panels_are_open(hooks.panels))) {
        const auto* hovered = hud_call(hooks.hover, "hover unit", hooks.context);
        if (hovered &&
            hud_call(
                hooks.sight, "unit sight", hooks.context, game.players[game.periodic_seat], *hovered
            )) {
            if (hovered->carrier)
                hovered =
                    hud_call(hooks.unit, "carrier", hooks.context, oa_ref32(hovered->carrier));
            const auto* desk = access.resolve<KingdomsUiBlock>(hooks.desktop);
            const auto* window = desk ? access.hover(desk) : nullptr;
            if (window && gui::toolkit_ops::window_is_named(window, "InGameDesktop", access))
                unit = hovered;
        }
        if (!unit)
            feature = info_hover_feature(game, hooks);
        if (!unit && !feature) {
            const auto& local = game.players[game.local_seat];
            if (hud_call(hooks.count_selected, "count selected", hooks.context, local) == 1)
                unit = hud_call(
                    hooks.next_selected, "next selected", hooks.context, local, nullptr, false
                );
        }
    }
    if (auto* desktop = hud_call(
            hooks.find, "gui_find_desktop_window", hooks.context, "InGameDesktop", nullptr
        ))
        info_desktop_help(*desktop, unit, game, records, hooks);
    if (auto* panel = gui::window_named(records, bar.panel, "UnitInfo1", nullptr)) {
        if (feature)
            ui_hud_fill_unit_bars(*feature, *panel, hooks.show_names, hooks.show_details, card);
        else
            ui_hud_fill_selected_unit_card(bar, unit, *panel, card);
    }
    auto* action = gui::window_named(records, bar.panel, "ActionText", "Static");
    const auto* target = info_order_target(unit, game, action, hooks);
    if (auto* panel = gui::window_named(records, bar.panel, "UnitInfo2", nullptr))
        ui_hud_fill_selected_unit_card(bar, target, *panel, card);
    if (auto* back = gui::window_named(records, bar.panel, "ActionTextBack", "Static"))
        back->enabled = unit || target;
    if (auto* parent = access.parent(&bar.panel)) {
        if (auto* menu = gui::window_named(records, *parent, "UnitMenu", "Panel"))
            info_resource_controls(*menu, game.players[game.local_seat], records, hooks);
    }
}

UnitInfoDialog&
ui_hud_load_unit_info_art(UnitInfoDialog& dialog, KingdomsGame& game, const InfoHooks& hooks) {
    constexpr uint8_t enabled = 1;
    if (!hooks.menu || !hooks.screen)
        not_implemented("UnitInfo dialog services");
    frontend::screens::build_dialog_from_file(
        dialog.base, "UnitInfo.gui", enabled, enabled, enabled, game, *hooks.menu, *hooks.screen
    );
    dialog.pictures = {};
    dialog.base.help.window.calls = hooks.dialog_calls;
    hud_call(hooks.load, "gui_load_gaf", hooks.context, dialog.pictures, "anims\\buildbuttons.gaf");
    return dialog;
}

void ui_hud_format_motion_stats(UnitInfoDialog& dialog, uint16_t type, const InfoHooks& hooks) {
    const auto& card = hooks.card;
    const gui::DesktopRecords records{card.store, card.toolkit, hooks.desktop};
    const auto* def = hud_call(card.type, "type", card.context, type);
    auto* image = gui::window_named(records, dialog.base.help.window, "UnitImage", "Static");
    if (hud_call(hooks.probe, "ui_hud_probe_name", hooks.context, dialog.pictures, def->unitname)) {
        constexpr int32_t first = 0, mode = 9;
        hud_call(
            hooks.image,
            "unit image",
            hooks.context,
            *image,
            "buildbuttons.gaf",
            def->unitname,
            first,
            mode
        );
    }
    constexpr float fixed_scale = 1.0f / 65536.0f;
    constexpr double meters = 0.4;
    constexpr double degrees = 0.0054931640625;
    const auto stat = [&](const char* control,
                          const char* suffix,
                          const char* format,
                          double precision,
                          double raw,
                          double scale) {
        auto* label = gui::window_named(records, dialog.base.help.window, control, "Static");
        if (!def->bmcode) {
            const char* empty = hud_call(card.lookup, "lookup", card.context, "N\\A");
            hud_call(card.caption, "caption", card.context, *label, empty, info_plain);
            return;
        }
        const char* units = hud_call(card.lookup, "lookup", card.context, suffix);
        const double ticks = hud_call(hooks.scale, "motion scale", hooks.context);
        const double value = ticks * raw * scale;
        // Decimal ties round away from zero.
        const double rounded = std::round(value * precision) / precision;
        char text[info_text_bytes]{};
        std::snprintf(text, sizeof text, format, rounded, units);
        hud_call(card.caption, "caption", card.context, *label, text, info_plain);
    };
    stat(
        "MaxVelocity",
        "m/s",
        "%.1f %s ",
        10,
        static_cast<float>(def->max_velocity) * fixed_scale,
        meters
    );
    stat(
        "Acceleration",
        "m/s/s",
        "%.2f %s",
        100,
        static_cast<float>(def->acceleration) * fixed_scale,
        meters
    );
    stat("TurnRate", "deg/s", "%.0f %s ", 1, def->turn_rate, degrees);
}

void ui_hud_open_unit_info(KingdomsGame& game, const InfoHooks& hooks) {
    const auto lock = [&] {
        const auto ref = hud_call(hooks.get_lock, "text_get_lock_singleton", hooks.context);
        return hud_call(hooks.acquire, "text_acquire_thread_lock", hooks.context, ref);
    };
    const auto unlock = [&] {
        const auto ref = hud_call(hooks.get_lock, "text_get_lock_singleton", hooks.context);
        hud_call(hooks.release, "text_release_thread_lock", hooks.context, ref);
    };
    const auto display = lock();
    int32_t x{}, y{};
    hud_call(hooks.cursor, "cursor", hooks.context, display, x, y);
    auto* desktop =
        hud_call(hooks.find, "gui_find_desktop_window", hooks.context, "InGameDesktop", "Panel");
    const gui::DesktopRecords records{hooks.card.store, hooks.card.toolkit, hooks.desktop};
    uint16_t type{};
    if (auto* hit = gui::window_hit(records, *desktop, x, y))
        type =
            hud_call(hooks.type_id, "defs_find_unit_type_id", hooks.context, oa_ref32(hit->name));
    const auto* hovered = hud_call(hooks.hover, "hover unit", hooks.context);
    if (hovered && type == 0 &&
        hud_call(
            hooks.sight, "unit sight", hooks.context, game.players[game.periodic_seat], *hovered
        ))
        type = hovered->type_index;
    if (type) {
        lock();
        auto* window =
            hud_call(hooks.find, "gui_find_desktop_window", hooks.context, "UnitInfo", "Dialog");
        auto* dialog = reinterpret_cast<UnitInfoDialog*>(window);
        if (!dialog) {
            dialog = hud_call(
                hooks.allocate, "allocate UnitInfo", hooks.context, uint32_t(sizeof(UnitInfoDialog))
            );
            if (!dialog)
                not_implemented("UnitInfo allocation failed");
            ui_hud_load_unit_info_art(*dialog, game, hooks);
        }
        ui_hud_format_motion_stats(*dialog, type, hooks);
        unlock();
    }
    unlock();
}

void ui_hud_close_unit_info(
    UnitInfoDialog& dialog, const gui::WindowNotify& event, const CardHooks& hooks
) {
    const gui::ToolkitAccess access(hooks.store, hooks.toolkit);
    auto* control = access.resolve<KingdomsWindow>(event.source);
    if (gui::toolkit_ops::window_is_named(control, "Ok", access))
        dialog.base.help.window.close = 1;
}

} // namespace oa::kingdoms::ui::hud
