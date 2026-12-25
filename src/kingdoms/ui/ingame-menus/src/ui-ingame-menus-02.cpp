// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/ingame_menus.hpp"

#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/ui/gui/desktop_services.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>

namespace oa::kingdoms::ui::ingame_menus {
namespace {
namespace ops = oa::boneyards::ops;
namespace screens = frontend::screens;

constexpr int32_t checked = 4;
constexpr int32_t unchecked = 3;
constexpr int max_rows = 8;
constexpr int peer_rows = 7;
constexpr uint8_t first_status = 1;
constexpr uint8_t last_status = 3;
constexpr uint8_t victory_toggle = 1;
constexpr char processed = 'R';
constexpr int32_t finish_control = 201;
constexpr int32_t yes_no = 4;
constexpr int32_t answer_ok = 1;
constexpr int32_t answer_yes = 4;
constexpr int32_t answer_no = 8;
constexpr int32_t story = 1;
constexpr int32_t skirmish = 2;
constexpr int32_t network = 3;
constexpr uint32_t bottom_bytes = 0x7b;
constexpr uint32_t briefing_bytes = 0xa5;
constexpr int32_t picture_option = 18;
constexpr int32_t empty_image = -1;
constexpr int32_t weapon_frames = 3;
constexpr uint32_t font_colors = 0xff000000u;
constexpr size_t path_bytes = 256;
constexpr size_t prompt_bytes = 512;
constexpr size_t filename_bytes = 516;
constexpr std::string_view allowed = " $%'-_@~`!(){}^#&+,;=[].";
constexpr std::string_view spaces = " \t\n\r";

/// Requires the operation at the point where its result or effects are needed.
template <class T>
T need(T value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// Uses the desktop owner's records and widget services.
gui::ToolkitAccess access_for(const ActionHooks& hooks) {
    const auto& w = hooks.widgets;
    return gui::ToolkitAccess(w.store, *need(w.toolkit, "widget services"), w.desktop);
}

/// Allocates a block in the same store as the window tree.
oa_ref32 allocate(const gui::ToolkitStore& store, uint32_t count) {
    return need(store.allocate, "allocate")(store.context, count);
}

/// Holds the interface while searching or changing the desktop.
void acquire(const screens::ScreenHooks& h) {
    const auto lock = need(h.text_lock, "text_lock")(h.context);
    need(h.text_acquire, "text_acquire")(h.context, lock);
}

/// Releases the interface through its current owner.
void release(const screens::ScreenHooks& h) {
    const auto lock = need(h.text_lock, "text_lock")(h.context);
    need(h.text_release, "text_release")(h.context, lock);
}

/// Finds a top-level dialog by its screen name.
KingdomsWindow* dialog_named(const frontend::DialogHooks& h, const char* name) {
    return need(h.find_window, "find_window")(h.context, name, "Dialog");
}

/// Restores the saved HUD state before disposing of the base dialog.
void close(screens::HelpDialog& dialog, oa_ref32 hold, ActionHooks& hooks) {
    if (hold) {
        need(hooks.restore, "restore")(hooks.context, hold);
        auto& store = hooks.widgets.store;
        need(store.release, "release")(store.context, hold);
    }
    screens::close_dialog(dialog, hooks.state, hooks.screens);
}

/// Checks the seat fields shared by the diplomacy and control lists.
bool occupied(const KingdomsPlayer& p) {
    return p.occupied && p.status >= first_status && p.status <= last_status &&
           p.index != OA_KINGDOMS_PLAYER_COUNT && (p.unit_limit || !p.units_built);
}

/// Looks up a numbered group, keeping the last decimal name in the supplied buffer.
KingdomsWindow* group(KingdomsWindow& root, char* text, int row, const gui::ToolkitAccess& access) {
    text[0] = static_cast<char>('0' + row);
    text[1] = '\0';
    return ops::window_find_named(&root, text, "GroupBox", access);
}

/// Requires a named check box within a displayed row.
KingdomsWindow* box(KingdomsWindow* row, const char* name, const gui::ToolkitAccess& access) {
    return need(ops::window_find_named(row, name, "CheckBox", access), name);
}

/// Copies one terminated string into the locale owner's store.
oa_ref32 copy_text(const gui::ToolkitStore& store, const char* text) {
    const auto bytes = static_cast<uint32_t>(std::strlen(text) + 1);
    const auto slot = need(allocate(store, bytes), "locale string");
    std::memcpy(need(store.bytes, "bytes")(store.context, slot), text, bytes);
    return slot;
}

/// Replaces a radio control after clearing the three weapon images where applicable.
void replace_radio(KingdomsWindow& panel, const char* name, bool weapon, ActionHooks& hooks) {
    const auto access = access_for(hooks);
    auto* source = ops::window_find_named(&panel, name, weapon ? nullptr : "RadioButton", access);
    if (!source || !access.is_class(source, "RadioButton"))
        return;
    if (weapon) {
        for (int32_t frame = 0; frame < weapon_frames; ++frame)
            ops::window_set_state_image(source, frame, empty_image, access);
    }
    if (auto* radio =
            access.resolve<KingdomsWindow>(allocate(access.store(), sizeof(KingdomsWindow))))
        gui::active_radio_button_construct(*radio, source, hooks.widgets);
}

/// Opens the matching pair of menu files and loads the large font.
void warm_panels(KingdomsGame& game, ActionHooks& hooks) {
    auto mode = [&] { return need(hooks.mode, "mode")(hooks.context, game.mission); };
    if (mode() == story) {
        ui_cycle_panel("F2MenuSinglePlayer.gui", game, hooks);
        ui_cycle_panel("SinglePlayerExitMenu.gui", game, hooks);
    } else if (mode() == skirmish) {
        ui_cycle_panel("F2MenuSkirmish.gui", game, hooks);
        ui_cycle_panel("SinglePlayerExitMenu.gui", game, hooks);
    } else if (mode() == network) {
        ui_cycle_panel("F2MenuMultiPlayer.gui", game, hooks);
        ui_cycle_panel("MultiPlayerExitMenu.gui", game, hooks);
    }
    (void)gui::gui_load_font_with_color(
        hooks.fonts, hooks.font_file, font_colors, hooks.widgets.services
    );
}
} // namespace

void ui_lookup_ingame_dialogs(ActionHooks& hooks) {
    const auto access = access_for(hooks);
    acquire(hooks.screens);
    bool blocked = false;
    for (const char* name : {"GameInformation", "Diplomacy", "SaveGame", "LoadGame"}) {
        auto* window = dialog_named(hooks.dialogs, name);
        const char* type =
            (std::string_view(name) == "SaveGame" || std::string_view(name) == "LoadGame")
                ? "SaveLoadGame"
                : name;
        if (window && access.is_class(window, type))
            blocked = true;
    }
    if (!blocked)
        need(hooks.open_menu, "ui_open_f2_menu")(hooks.context);
    release(hooks.screens);
}

BattleDesktop& ui_build_ingame_menu(
    BattleDesktop& desktop,
    oa_ref32 file,
    DesktopState& state,
    KingdomsGame& game,
    console::ConsoleDialog& console,
    ActionHooks& hooks
) {
    const auto access = access_for(hooks);
    screens::build_panel_from_file(
        desktop.panel, access.resolve<char>(file), 1, hooks.state, hooks.screens
    );
    need(hooks.build_buttons, "build_buttons")(hooks.context, desktop);
    for (auto* line : {&desktop.first_line, &desktop.second_line, &desktop.third_line}) {
        line->lead = static_cast<uint8_t>(file >> 24);
        line->characters = 0;
        line->length = 0;
        line->capacity = 0;
    }
    need(hooks.pause_banner, "pause_banner")(hooks.context, desktop);
    need(hooks.leaderboard, "ui_open_leaderboard")(hooks.context, desktop);
    auto& root = desktop.panel.window;
    root.calls = hooks.desktop_calls;
    state.counter = 0;
    state.state = 0;
    auto* bottom = ops::window_find_named(&root, "BottomBar", "Panel", access);
    if (bottom && access.is_class(bottom, "Panel")) {
        if (auto slot = allocate(access.store(), bottom_bytes))
            need(hooks.bottom_bar, "bottom_bar")(hooks.context, slot, *bottom);
    }
    need(hooks.bind_hud, "bind_hud")(hooks.context, desktop);
    gui::gui_clear_hittable(&root, hooks.widgets);
    gui::gui_set_cursor_on_children(&root, "cursors.gaf", "cursornormal", hooks.widgets);
    gui::gui_set_widget_cursor(root, nullptr, nullptr, nullptr, {});
    if (auto* chat = ops::window_find_named(&root, "ChatText", "Static", access)) {
        state.chat_font = chat->font_id;
        if (hooks.fonts)
            access.add_font(state.chat_font);
        chat->close = 1;
    }
    if (need(hooks.briefing, "briefing")(hooks.context, game.mission) &&
        need(hooks.mode, "mode")(hooks.context, game.mission) == story) {
        if (auto slot = allocate(access.store(), briefing_bytes))
            need(hooks.show_briefing, "show_briefing")(hooks.context, slot);
    }
    if (auto* units = ops::window_find_named(&root, "UnitMenu", "Panel", access)) {
        for (auto* name : {"Offensive", "Defensive", "Passive", "Cloaked", "UnCloaked"})
            replace_radio(*units, name, false, hooks);
        for (auto* name : {"PrimaryWeapon", "SecondaryWeapon", "SpecialWeapon"})
            replace_radio(*units, name, true, hooks);
    }
    acquire(hooks.screens);
    for (int32_t i = 1; i < game.unit_def_count; ++i) {
        char path[path_bytes]{};
        const auto* defs = access.resolve<KingdomsUnitDef>(game.unit_defs);
        std::snprintf(
            path,
            sizeof path,
            "anims\\buildpic\\%.*s.jpg",
            int(sizeof defs[i].unitname),
            defs[i].unitname
        );
        const auto size = need(hooks.screens.file_size, "file_size")(hooks.screens.context, path);
        if (static_cast<int32_t>(size) > 0) {
            std::snprintf(
                path,
                sizeof path,
                "buildpic\\%.*s.jpg",
                int(sizeof defs[i].unitname),
                defs[i].unitname
            );
            const auto id =
                need(hooks.load_picture, "load_picture")(hooks.context, path, picture_option);
            access.release_image(id);
        }
    }
    if (state.warm_menus)
        warm_panels(game, hooks);
    need(hooks.refresh, "refresh")(hooks.context, console);
    release(hooks.screens);
    return desktop;
}

void ui_cycle_panel(const char* file, KingdomsGame& game, ActionHooks& hooks) {
    auto& d = hooks.dialogs;
    const auto access = access_for(hooks);
    auto* panel =
        access.resolve<screens::HelpDialog>(allocate(access.store(), sizeof(screens::HelpDialog)));
    if (panel)
        screens::build_dialog_from_file(*panel, file, 1, 1, 1, game, hooks.state, hooks.screens);
    need(d.destroy_node, "destroy_node")(d.context, panel);
    if (panel)
        need(d.discard_window, "discard_window")(d.context, &panel->help.window, 1);
}

void Diplomacy::destroy(ActionHooks& hooks) {
    dialog.help.window.calls = hooks.diplomacy_calls;
    close(dialog, held, hooks);
}

void ChooseExitMenu::destroy(ActionHooks& hooks) {
    dialog.help.window.calls = hooks.exit_calls;
    close(dialog, held, hooks);
}

void ui_handle_diplomacy_buttons(
    Diplomacy& menu,
    const Click& note,
    KingdomsGame& game,
    console::ConsoleDialog& console,
    ActionHooks& hooks
) {
    const auto access = access_for(hooks);
    auto& root = menu.dialog.help.window;
    const auto* source = access.resolve<KingdomsWindow>(note.source);
    auto named = [&](const char* name) { return ops::window_is_named(source, name, access); };
    if (!named("Ok")) {
        if (named("Cancel")) {
            root.close = 1;
        } else if (named("TeamVictory")) {
            menu.team_victory ^= victory_toggle;
        } else if (!named("Ally") && named("ShareUnits")) {
            auto* parent = access.parent(source);
            if (parent && !access.is_class(parent, "GroupBox"))
                parent = nullptr;
            for (int i = 0; i < peer_rows; ++i) {
                auto* row = group(root, menu.group, i, access);
                if (!row)
                    return;
                if (row != parent)
                    ops::window_set_state(box(row, "ShareUnits", access), unchecked, access);
            }
        }
        return;
    }
    auto& local = game.players[game.local_seat];
    int index = 0;
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT && index < max_rows; ++i) {
        const auto& p = game.players[i];
        if (!occupied(p) ||
            (access.resolve<KingdomsPlayerInfo>(p.player_info)->flags_hi &
             OA_KINGDOMS_INFO_HI_OPEN) ||
            p.status == first_status)
            continue;
        auto* row = group(root, menu.group, index, access);
        if (!row)
            break;
        auto selected = [&](const char* name) {
            return box(row, name, access)->state_index == checked;
        };
        console.chat_recipients[i] = selected("Chat");
        if (selected("ShareUnits"))
            need(hooks.share_units, "share_units")(hooks.context, i);
        local.share_with[i] = selected("AutoShareMana");
        need(hooks.share_map, "share_map")(hooks.context, i, selected("ShareMapAndLOS"));
        ++index;
    }
    root.close = 1;
}

bool boot_candidate(const KingdomsPlayer& player, const ActionHooks& hooks) {
    return occupied(player) &&
           !access_for(hooks).resolve<KingdomsPlayerInfo>(player.player_info)->host;
}

void ui_checked_boot_seats(
    KingdomsWindow& panel, const KingdomsGame& game, BootQueue& queue, ActionHooks& hooks
) {
    const auto access = access_for(hooks);
    int index = 0;
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT && index < max_rows; ++i) {
        char text[12]{};
        auto* row = group(panel, text, index, access);
        if (!row)
            return;
        const auto& p = game.players[i];
        if (!boot_candidate(p, hooks))
            continue;
        if (box(row, "BootPlayer", access)->state_index == checked) {
            auto* end = std::find(std::begin(queue.seats), std::end(queue.seats), '\0');
            if (end == std::end(queue.seats))
                not_implemented("full boot queue");
            *end = static_cast<char>('0' + i);
            // Continue through any digits already following the old terminator.
            if (std::find(end, std::end(queue.seats), '\0') == std::end(queue.seats))
                not_implemented("unterminated boot queue");
        }
        ++index;
    }
}

void ui_open_control_or_reject(BootQueue& queue, const KingdomsGame& game, ActionHooks& hooks) {
    auto* next = queue.seats;
    while (*next == processed)
        ++next;
    if (!*next) {
        const gui::WindowNotify note{finish_control, 0};
        acquire(hooks.screens);
        if (auto* panel = dialog_named(hooks.dialogs, "MultiPlayerControl"))
            access_for(hooks).on_notify(panel, &note);
        release(hooks.screens);
        return;
    }
    const char digit[]{*next, '\0'};
    queue.selected = std::atoi(digit);
    const auto& d = hooks.dialogs;
    const auto& player = game.players[queue.selected];
    const char* format = need(d.lookup, "REJECT_PLAYER")(d.context, "REJECT_PLAYER");
    char message[prompt_bytes]{};
    std::snprintf(message, sizeof message, format, player.name);
    const auto access = access_for(hooks);
    if (auto* prompt = access.resolve<frontend::KingdomsMesgBox>(
            allocate(access.store(), sizeof(frontend::KingdomsMesgBox))
        ))
        frontend::ui_construct_message_box(
            *prompt, message, yes_no, need(hooks.reject_answer, "reject_answer"), d
        );
    *next = processed;
}

void ui_apply_watch_game_result(
    int32_t choice, const KingdomsGame& game, KingdomsMatchSettings& settings, ActionHooks& hooks
) {
    if (choice == answer_yes || choice == answer_ok) {
        settings.los_on = 0;
        settings.mapping_on = 0;
        need(hooks.refill_sight, "refill_sight")(hooks.context);
        need(hooks.close_defeat, "close_defeat")(hooks.context);
    } else if (choice == answer_no) {
        const auto& player = game.players[game.local_seat];
        access_for(hooks).resolve<KingdomsPlayerInfo>(player.player_info)->flags_hi &=
            static_cast<uint8_t>(~OA_KINGDOMS_INFO_HI_OPEN);
        need(hooks.send_setup, "net_send_player_setup")(hooks.context);
    }
}

std::ptrdiff_t ui_find_last_backslash(const char* path) {
    auto i = static_cast<std::ptrdiff_t>(std::strlen(path)) - 1;
    while (i > 0 && path[i - 1] != '\\')
        --i;
    return i;
}

bool ui_accept_filename_chars(const char* path) {
    const auto start = ui_find_last_backslash(path);
    if (start < 0)
        return false;
    const auto name = std::string_view(path + start).substr(0, filename_bytes - 1);
    for (auto it = name.rbegin(); it != name.rend(); ++it) {
        const char c = *it;
        if (!(c >= 'A' && c <= 'Z') && !(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') &&
            allowed.find(c) == std::string_view::npos)
            return false;
    }
    return spaces.find(name.front()) == std::string_view::npos &&
           spaces.find(name.back()) == std::string_view::npos;
}

void ui_apply_locale(MenuLocale& locale, const std::lconv& source, const gui::ToolkitStore& store) {
    locale.decimal = *source.decimal_point;
    locale.thousands = *source.thousands_sep;
    locale.grouping = copy_text(store, source.grouping);
    locale.false_text = copy_text(store, "false");
    locale.true_text = copy_text(store, ui_locale_true_text());
}

const char* ui_locale_true_text() {
    return "true";
}
} // namespace oa::kingdoms::ui::ingame_menus
