// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle menus, settings rows and the saved-game preview.
#include "oa/kingdoms/ui/ingame_menus.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/ui/gui/dialog.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

namespace oa::kingdoms::ui::ingame_menus {
namespace {
constexpr int32_t single_player = 1;
constexpr int32_t skirmish = 2;
constexpr int32_t multiplayer = 3;
constexpr int32_t battle_entry = 1;
constexpr int32_t match_start = 2;
constexpr int32_t handoff = 3;
constexpr uint32_t desktop_hold_bytes = 8;
constexpr uint32_t reject_cursor = 19;
constexpr int32_t ordinary = 0;
constexpr int32_t selected = 1;
constexpr int32_t attribute_style = 2;
constexpr int32_t value_style = 1;
constexpr int32_t load_mode = 1;
constexpr uint32_t double_click = 2;
constexpr char summary[] = "Summary";
constexpr gui::ListColour highlight{190, 175, 90, 100};

/// Requires each operation on the path the player chose.
template <class T>
T need(T fn, const char* name) {
    if (!fn)
        not_implemented(name);
    return fn;
}

/// Resolves window references against the current desktop.
gui::ToolkitAccess access(const Menus& m) {
    return {m.desktop.store, m.desktop.hooks, m.desktop.desktop};
}

/// Reserves storage visible to the same desktop that will destroy the object.
oa_ref32 allocate(const Menus& m, uint32_t size) {
    const auto& store = m.desktop.store;
    return need(store.allocate, "allocate")(store.context, size);
}

/// Begins a record in a block of the desktop.
template <class T>
T* create(const Menus& m) {
    const auto block = allocate(m, sizeof(T));
    if (!block)
        return nullptr;
    return std::construct_at(access(m).resolve<T>(block));
}

/// Returns a block to the desktop after its last use.
void release(const Menus& m, oa_ref32 block) {
    const auto& store = m.desktop.store;
    need(store.release, "release")(store.context, block);
}

/// Resolves the mission type anew after a screen load.
int32_t mode(const Menus& m) {
    return need(m.dialogs.mission_kind, "mission kind")(m.dialogs.context, m.game.mission);
}

const char* exit_file(const Menus& m) {
    return mode(m) == multiplayer ? "MultiPlayerExitMenu.gui" : "SinglePlayerExitMenu.gui";
}

/// Holds the desktop until the child dialog closes.
oa_ref32 hold(const Menus& m, int32_t show, int32_t hide_menu) {
    const auto block = allocate(m, desktop_hold_bytes);
    if (!block)
        return 0;
    return need(m.screen.query_desktop, "query desktop")(
        m.screen.context, block, show, hide_menu, 1, 1
    );
}

/// Restores the desktop before freeing the hold.
void drop(const Menus& m, oa_ref32 held) {
    if (held) {
        need(m.screen.release_desktop, "release desktop")(m.screen.context, held);
        release(m, held);
    }
}

/// Opens a screen whose class is installed after the controls load.
void build(screens::HelpDialog& base, const char* file, Menus& m) {
    screens::build_dialog_from_file(base, file, 1, 1, 1, m.game, m.counts, m.screen);
}

/// Constructs the help dialog at its final address so desktop references remain valid.
/// The frontend's closing records carry the help fields as an opaque prefix.
template <class T>
void build_frontend(T& record, const char* file, Menus& m) {
    static_assert(sizeof(T) >= sizeof(screens::HelpDialog));
    void* storage = &record;
    auto* base = std::construct_at(static_cast<screens::HelpDialog*>(storage));
    build(*base, file, m);
    const auto loaded = *base;
    std::construct_at(static_cast<T*>(storage));
    std::memcpy(storage, &loaded, sizeof loaded);
}

/// Opens a screen that needs its own methods while loading the controls.
void load(screens::HelpDialog& base, const char* file, Menus& m) {
    screens::ui_commit_help_text(base, file, m.game, m.counts, m.screen);
}

/// Looks up a required child in the screen's window tree.
KingdomsWindow& child(const Menus& m, KingdomsWindow& root, const char* name, const char* kind) {
    return *need(gui::window_named(m.desktop, root, name, kind), name);
}

/// Matches the exact name of the control sending a notification.
bool clicked(const Menus& m, const Click& click, const char* name) {
    auto a = access(m);
    return gui::toolkit_ops::window_is_named(a.resolve<KingdomsWindow>(click.source), name, a);
}

/// Takes the desktop lock, which may be nested by a screen loader.
void lock(const Menus& m) {
    const auto& s = m.screen;
    const auto ref = need(s.text_lock, "text lock")(s.context);
    need(s.text_acquire, "text acquire")(s.context, ref);
}

/// Releases one desktop lock.
void unlock(const Menus& m) {
    const auto& s = m.screen;
    const auto ref = need(s.text_lock, "text lock")(s.context);
    need(s.text_release, "text release")(s.context, ref);
}

/// Centers an information sheet inside the map view.
void center(KingdomsWindow& w, const Menus& m) {
    const auto view = need(m.screen.view_size, "view size")(m.screen.context);
    frontend::profiles::ui_center_in_play_area(w, view, m.screen.windows);
}

/// Gets a localized label before the next row is built.
const char* label(const Menus& m, const char* key) {
    return need(m.screen.lookup, "lookup")(m.screen.context, key);
}

/// Stores a caption and its alignment on a static control.
void caption(const Menus& m, KingdomsWindow& w, const char* text, int32_t style) {
    need(m.screen.set_caption, "set caption")(m.screen.context, w, text, style);
}

/// Retains a hidden group for building further rows.
void save_template(KingdomsWindow& pattern, std::stringstream& stream, const Menus& m) {
    stream = std::stringstream{};
    need(m.hooks.write_row, "write row")(m.hooks.context, stream, pattern);
    pattern.close = 1;
}
} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

KingdomsStatic& ui_open_paused_banner(KingdomsStatic& banner, const Menus& m) {
    const auto& s = m.screen;
    need(s.construct_static, "construct static")(s.context, banner);
    banner.calls = m.banner_calls;
    screens::ScreenFile file{};
    screens::open_named_screen_file(file, "PausedText.gui", s);
    int32_t scratch{};
    need(s.prepare_load, "prepare load")(s.context, file.stream, &scratch);
    need(s.load_static, "load static")(s.context, banner, file.stream);
    screens::close_screen_file(file, s);
    return banner;
}

LeaderBoard& ui_open_leaderboard(LeaderBoard& board, const Menus& m) {
    oa_ref32 root{};
    screens::open_widget_file(root, "LeaderBoard.gui", m.screen);
    board.root = root;
    board.count = 0;
    return board;
}

oa_ref32 ui_open_f2_menu(Menus& m) {
    if (m.f2_open)
        return m.f2_open;
    auto* menu = create<BattleMenu>(m);
    if (!menu)
        return 0;
    auto& base = menu->dialog;
    screens::build_empty_dialog(base, 1, 1, 1, m.screen);
    auto& window = base.help.window;
    window.calls = m.f2_calls;
    m.f2_open = 1;
    if (mode(m) == single_player)
        load(base, "F2MenuSinglePlayer.gui", m);
    else if (mode(m) == skirmish)
        load(base, "F2MenuSkirmish.gui", m);
    if (mode(m) == multiplayer) {
        load(base, "F2MenuMultiPlayer.gui", m);
        const auto& seat = m.game.players[m.game.local_seat];
        if (!seat.occupied || !access(m).resolve<KingdomsPlayerInfo>(seat.player_info)->host ||
            m.restrict_control) {
            if (auto* button = gui::window_named(m.desktop, window, "Control", "Button"))
                gui::toolkit_ops::window_set_state(button, ordinary, access(m));
        }
    }
    need(m.hooks.cancel_command, "cancel command")(m.hooks.context, m.game);
    menu->held = hold(m, 1, 0);
    return access(m).reference(menu);
}

void ui_destroy_f2_menu(BattleMenu& menu, Menus& m) {
    menu.dialog.help.window.calls = m.f2_calls;
    m.f2_open = 0;
    drop(m, menu.held);
    screens::close_dialog(menu.dialog, m.counts, m.screen);
}

void ui_bind_pause_menu(BattleMenu& menu, const Click& click, Menus& m) {
    if (clicked(m, click, "Control")) {
        if (auto* d = create<ControlDialog>(m))
            ui_open_multiplayer_control(*d, m);
    } else if (clicked(m, click, "Diplomacy")) {
        if (auto* d = create<Diplomacy>(m))
            ui_open_diplomacy(*d, m);
    } else if (clicked(m, click, "LoadGame")) {
        need(m.hooks.choose_save, "choose save")(m.hooks.context, load_mode);
    } else if (clicked(m, click, "SaveGame")) {
        need(m.hooks.choose_save, "choose save")(m.hooks.context, 0);
    } else if (clicked(m, click, "Options")) {
        if (m.hooks.open_settings)
            m.hooks.open_settings(m.hooks.context);
        else if (auto* d = create<frontend::OptionsDialog>(m))
            frontend::ui_open_options(
                *d,
                *need(m.options, "options"),
                m.options_saved,
                *need(m.option_hooks, "option hooks")
            );
    } else if (clicked(m, click, "GameInfo")) {
        ui_open_game_information(m);
    } else if (clicked(m, click, "Exit")) {
        if (m.hooks.open_exit)
            m.hooks.open_exit(m.hooks.context, exit_file(m));
        else if (auto* d = create<BattleMenu>(m))
            ui_open_exit_menu(*d, m);
    } else if (clicked(m, click, "Resume")) {
        menu.dialog.help.window.close = 1;
        need(m.hooks.resume, "resume")(m.hooks.context);
    }
}

BattleMenu* ui_open_f2_dialog(const Menus& m) {
    lock(m);
    auto* window =
        need(m.dialogs.find_window, "find window")(m.dialogs.context, "F2Menu", "Dialog");
    BattleMenu* menu = nullptr;
    if (window && access(m).is_class(window, "F2Menu"))
        menu = access(m).resolve<BattleMenu>(access(m).reference(window));
    unlock(m);
    return menu;
}

uint8_t ui_f2_menu_enabled(const Menus& m) {
    auto* menu = ui_open_f2_dialog(m);
    if (!menu)
        return 0;
    const auto& w = menu->dialog.help.window;
    return w.parent ? static_cast<uint8_t>(gui::toolkit_ops::window_is_shown(&w, access(m)))
                    : w.enabled;
}

void ui_hide_f2_menu(Menus& m) {
    if (auto* menu = ui_open_f2_dialog(m)) {
        auto& base = menu->dialog;
        KingdomsIWindow window{};
        window.window = base.help.window;
        window.filled = base.count_when_open;
        gui::OpenWindowCounts counts{m.counts.open_dialogs, m.counts.counted_dialogs};
        gui::gui_close_window(window, counts, m.desktop.store);
        base.help.window.enabled = window.window.enabled;
        m.counts.open_dialogs = counts.shown;
        m.counts.counted_dialogs = counts.covering;
    }
}

void ui_show_f2_menu(Menus& m) {
    if (auto* menu = ui_open_f2_dialog(m))
        screens::count_opening_dialog(menu->dialog, m.counts, m.screen);
}

void ui_close_f2_menu(const Menus& m) {
    if (auto* menu = ui_open_f2_dialog(m))
        menu->dialog.help.window.close = 1;
}

oa_ref32 ui_open_game_information(Menus& m) {
    if (m.info_open)
        return m.info_open;
    auto* info = create<frontend::GameInformation>(m);
    if (!info)
        return 0;
    build_frontend(*info, "GameInformation.gui", m);
    info->query = 0;
    info->clear_pause = 0;
    info->window.calls = m.dialogs.info_calls;
    m.info_open = 1;
    if (m.game.match_phase == handoff)
        info->query = hold(m, 1, 1);
    else {
        center(info->window, m);
        info->clear_pause = 1;
        m.game.pause_bit = static_cast<uint16_t>(m.game.pause_bit | OA_KINGDOMS_PAUSE_BIT);
    }
    const auto text = need(m.hooks.briefing, "briefing")(m.hooks.context, m.game.mission);
    const bool show = text && (mode(m) == single_player ||
                               (mode(m) == multiplayer && !m.settings.disable_map_script));
    const auto radio = [&](const char* name, int32_t state) {
        auto& button = child(m, info->window, name, "RadioButton");
        gui::toolkit_ops::window_set_state(&button, state, access(m));
    };
    if (show) {
        auto* page = create<screens::HelpPrefix>(m);
        info->page =
            page ? need(m.dialogs.open_briefing, "open briefing")(m.dialogs.context, page, info)
                 : 0;
        radio("Briefing", selected);
    } else {
        auto* page = create<frontend::InformationPage>(m);
        info->page = page ? access(m).reference(&ui_bind_game_settings(*page, *info, m)) : 0;
        radio("GameSettings", selected);
        radio("Briefing", ordinary);
    }
    center(info->window, m);
    return access(m).reference(info);
}

frontend::InformationPage&
ui_bind_game_settings(frontend::InformationPage& page, frontend::GameInformation& info, Menus& m) {
    auto& panel = page.panel;
    const auto& s = m.screen;
    screens::build_panel_from_file(panel, "GameSettings.gui", 1, m.counts, s);
    panel.window.calls = m.settings_calls;
    auto& guide = child(m, info.window, "PanelPlacementGuide", "GroupBox");
    gui::util_set_active_child(m.desktop, panel.window, &guide);
    gui::gui_clamp_widget_in_parent(m.desktop, panel.window, guide.left, guide.top);
    save_template(child(m, panel.window, "SettingTemplate", "GroupBox"), m.setting_rows, m);
    const auto kind = mode(m);
    auto& list = *access(m).resolve<KingdomsListBox>(
        access(m).reference(&child(m, panel.window, "SettingsListbox", "ListBox"))
    );
    list.hide_selection = 1;
    need(s.prepare_list, "prepare list")(s.context, list);
    const auto row = [&](const char* key, const char* value) {
        auto& item = ui_read_setting_row(m, label(m, key), value);
        need(s.place_row, "place row")(s.context, list, item);
    };
    const auto& options = m.settings;
    row("Line of Sight:", label(m, options.los_on ? "On" : "Off"));
    row("Map Revealed:", label(m, options.mapping_on ? "No" : "Yes"));
    if (kind != single_player) {
        if (options.monarch_death == OA_KINGDOMS_MONARCH_DEATH_OFF)
            row("Monarch Expendable:", label(m, "Yes"));
        else if (options.monarch_death == OA_KINGDOMS_MONARCH_DEATH_ON)
            row("Monarch Expendable:", label(m, "No"));
        row("Start Locations:", label(m, options.random_start_locations ? "Random" : "Fixed"));
    }
    row("Map:", label(m, need(m.hooks.map_name, "map name")(m.hooks.context, m.game.mission)));
    const auto units = std::to_string(options.unit_modulus);
    row("Max Units:", units.c_str());
    gui::gui_select_list_index(list, 0, m.selection);
    return page;
}

KingdomsWindow& ui_read_setting_row(Menus& m, const char* attribute, const char* setting) {
    auto& stream = m.setting_rows;
    if (!stream.fail())
        stream.seekg(0);
    auto& row = need(m.hooks.read_row, "read row")(m.hooks.context, stream);
    auto& left = child(m, row, "Attribute", "Static");
    auto& right = child(m, row, "Setting", "Static");
    caption(m, left, attribute, attribute_style);
    caption(m, right, setting, value_style);
    return row;
}

Diplomacy& ui_open_diplomacy(Diplomacy& d, Menus& m) {
    build(d.dialog, "Diplomacy.gui", m);
    d.dialog.help.window.calls = m.diplomacy_calls;
    d.held = hold(m, 1, 1);
    need(m.hooks.alliances, "alliances")(m.hooks.context, d);
    return d;
}

ControlDialog& ui_open_multiplayer_control(ControlDialog& d, Menus& m) {
    build(d.dialog, "MultiPlayerControl.gui", m);
    d.dialog.help.window.calls = m.dialogs.multiplayer_calls;
    m.control_open = 1;
    need(m.hooks.watchers, "watchers")(m.hooks.context, d);
    return d;
}

BattleMenu& ui_open_exit_menu(BattleMenu& d, Menus& m) {
    screens::build_empty_dialog(d.dialog, 1, 1, 1, m.screen);
    d.dialog.help.window.calls = m.exit_calls;
    load(d.dialog, exit_file(m), m);
    d.held = hold(m, 0, 1);
    return d;
}

frontend::RejectPlayer&
ui_open_reject_dialogue(frontend::RejectPlayer& d, uint32_t player, Menus& m) {
    build_frontend(d, "Reject.gui", m);
    d.owned = 0;
    d.window.calls = m.dialogs.reject_calls;
    d.selected = player;
    if (m.game.match_phase == battle_entry || m.game.match_phase == match_start) {
        const auto& s = m.screen;
        need(s.show_cursor, "show cursor")(s.context);
        const auto slot = allocate(m, sizeof(int32_t));
        if (slot) {
            int32_t previous{};
            frontend::profiles::ui_hold_cursor(
                previous, need(s.cursors, "cursors")(s.context), reject_cursor, s.cursor
            );
            std::memcpy(access(m).resolve<uint8_t>(slot), &previous, sizeof previous);
            d.owned = slot;
        }
    }
    return d;
}

SaveLoadGame& ui_prepare_save_load_list(SaveLoadGame& d, int32_t choice, Menus& m) {
    screens::build_empty_dialog(d.dialog, 1, 1, 1, m.screen);
    d.names = 0;
    d.row_position = 0;
    d.held = 0;
    auto& root = d.dialog.help.window;
    root.calls = m.save_calls;
    std::memset(d.folder, 0, sizeof d.folder);
    std::memcpy(d.folder, "SavedGames", sizeof "SavedGames");
    if (mode(m) == single_player)
        std::snprintf(d.folder, sizeof d.folder, "SavedGames\\%s", m.campaign ? m.campaign : "");
    d.loading = choice == load_mode;
    load(d.dialog, d.loading ? "LoadGame.gui" : "SaveGame.gui", m);
    save_template(child(m, root, "GameNameTemplate", "GroupBox"), m.save_rows, m);
    auto a = access(m);
    const auto bind = [&](const char* name, const char* kind) {
        return a.reference(&child(m, root, name, kind));
    };
    d.list = bind("GameList", "ListBox");
    d.side = bind("Side", "Static");
    d.map = bind("Map", "Static");
    d.time = bind("GameTime", "Static");
    d.radar = bind("RadarView", "Static");
    if (!d.loading)
        d.edit = bind("GameName", "SingleEdit");
    auto& list = *a.resolve<KingdomsListBox>(d.list);
    need(m.brushes.set_highlight, "set highlight")(m.brushes.context, list, highlight);
    need(m.brushes.set_focused_highlight, "set focused highlight")(
        m.brushes.context, list, highlight
    );
    ui_refresh_save_load_list(d, m);
    if (m.game.match_phase == handoff)
        d.held = hold(m, 1, 1);
    return d;
}

void SaveLoadGame::destroy(Menus& m) {
    dialog.help.window.calls = m.save_calls;
    if (names)
        release(m, names);
    drop(m, held);
    m.save_rows = std::stringstream{};
    screens::close_dialog(dialog, m.counts, m.screen);
}

void ui_refresh_save_load_list(SaveLoadGame& d, Menus& m) {
    need(m.hooks.fill_names, "fill names")(m.hooks.context, d, m.save_rows);
    ui_format_saved_game_row(d, m);
    ui_format_between_missions(d, m);
}

namespace {
/// Releases both the summary account and the bank that owns it.
void close_bank(bank::Bank* b) {
    bank::bank_destroy(b);
    delete b;
}

/// Gets the filename at the current selection, including its extension.
const char* filename(const SaveLoadGame& d, const Menus& m) {
    const auto index = access(m).resolve<KingdomsListBox>(d.list)->selection;
    return need(m.hooks.filename, "filename")(m.hooks.context, d.names, index);
}

/// Joins the current folder and list entry without changing the save extension.
std::string selected_path(const SaveLoadGame& d, const Menus& m) {
    return std::string(d.folder) + "\\" + filename(d, m);
}
} // namespace

SavedBank ui_read_saved_game_header(const char* path, const bank::FileSource& files) {
    SavedBank b(new (std::nothrow) bank::Bank{}, close_bank);
    if (!b)
        return b;
    bank::bank_init(b.get());
    need(files.read_file, "read file");
    bank::BankError error{};
    if (!bank::bank_read_file(
            b.get(),
            path,
            data::persist::savegame_description,
            summary,
            &files,
            &error,
            data::persist::bank_layout
        ))
        b.reset();
    else
        bank::bank_open_account(b.get(), summary);
    return b;
}

void ui_format_saved_game_row(const SaveLoadGame& d, const Menus& m) {
    const auto a = access(m);
    const auto write = [&](oa_ref32 w, const char* text, int32_t style) {
        caption(m, *a.resolve<KingdomsStatic>(w), text, style);
    };
    if (!a.resolve<KingdomsListBox>(d.list)->item_count) {
        write(d.side, "", ordinary);
        write(d.map, "", ordinary);
        write(d.time, "", ordinary);
        return;
    }
    auto b = ui_read_saved_game_header(selected_path(d, m).c_str(), m.files);
    if (!b)
        return;
    write(d.side, bank::bank_get_text(b.get(), "Side", nullptr), value_style);
    write(d.map, bank::bank_get_text(b.get(), "Map", nullptr), value_style);
    const int32_t ticks = bank::bank_get_int(b.get(), "Game Time", 0);
    constexpr int32_t ticks_per_second = 30;
    constexpr int32_t seconds_per_minute = 60;
    constexpr int32_t minutes_per_hour = 60;
    constexpr int32_t ticks_per_minute = ticks_per_second * seconds_per_minute;
    constexpr int32_t ticks_per_hour = ticks_per_minute * minutes_per_hour;
    char clock[64]{};
    std::snprintf(
        clock,
        sizeof clock,
        "%02d:%02d:%02d",
        ticks / ticks_per_hour,
        (ticks / ticks_per_minute) % minutes_per_hour,
        (ticks / ticks_per_second) % seconds_per_minute
    );
    write(d.time, clock, value_style);
}

void ui_format_between_missions(const SaveLoadGame& d, const Menus& m) {
    const auto a = access(m);
    auto* view = a.resolve<KingdomsWindow>(d.radar);
    if (!a.resolve<KingdomsListBox>(d.list)->item_count) {
        gui::toolkit_ops::window_set_state(view, ordinary, a);
        return;
    }
    auto b = ui_read_saved_game_header(selected_path(d, m).c_str(), m.files);
    if (!b)
        return;
    if (bank::bank_get_int(b.get(), "BetweenMissions", 0)) {
        gui::toolkit_ops::window_set_state(view, ordinary, a);
        return;
    }
    if (!bank::bank_open_blob_name(b.get(), "Radar Image"))
        return;
    bank::bank_blob_seek(b.get(), 0);
    constexpr uint32_t word_size = sizeof(uint32_t);
    std::array<uint8_t, word_size> word{};
    if (bank::bank_blob_read(b.get(), word.data(), word_size) != word_size)
        return;
    const auto width = base::bytes::load_le32(word.data());
    if (bank::bank_blob_read(b.get(), word.data(), word_size) != word_size)
        return;
    const auto height = base::bytes::load_le32(word.data());
    constexpr uint32_t bytes_per_pixel = 2;
    constexpr uint32_t radar_format = 0x12;
    const auto available = static_cast<uint32_t>(bank::bank_blob_size(b.get())) - 2 * word_size;
    if (!width || !height || width > available / bytes_per_pixel / height)
        return;
    const uint32_t bytes = width * height * bytes_per_pixel;
    const auto pixels = allocate(m, bytes);
    if (!pixels)
        return;
    if (bank::bank_blob_read(b.get(), a.resolve<uint8_t>(pixels), bytes) != bytes) {
        release(m, pixels);
        return;
    }
    lock(m);
    const int32_t image = present::core::render_claim_image_slot_from_lookup(
        *need(m.ui, "interface"), width, height, pixels, radar_format, m.images
    );
    gui::toolkit_ops::window_set_state_image(view, selected, image, a);
    gui::toolkit_ops::window_set_state(view, selected, a);
    b.reset();
    release(m, pixels);
    a.release_image(image);
    unlock(m);
}

namespace {
/// Shows a one-button message about the name in the edit.
void name_error(const Menus& m, const char* key) {
    if (auto* box = create<frontend::KingdomsMesgBox>(m))
        frontend::ui_construct_message_box(*box, label(m, key), 1, nullptr, m.dialogs);
}

/// Opens the selected save through the frontend's campaign and mission checks.
void load_selection(SaveLoadGame& d, Menus& m) {
    const auto a = access(m);
    const frontend::SavedGameInput input{
        d.folder, a.resolve<KingdomsListBox>(d.list), a.resolve<char>(d.names)
    };
    if (static_cast<uint8_t>(frontend::ui_open_main_menu(
            m.game, input, m.loaded_path, m.settings, m.profile, m.load_output, m.dialogs
        )))
        d.dialog.help.window.close = 1;
}

/// Validates the proposed name before asking for a path with the save extension.
void commit_edit(SaveLoadGame& d, const Menus& m) {
    const auto& edit = *access(m).resolve<KingdomsSingleEdit>(d.edit);
    if (!edit.text.length) {
        name_error(m, "YOU_MUST_ENTER_A_GAME_NAME");
        return;
    }
    const char* text = access(m).resolve<char>(edit.text.characters);
    const std::string name = text ? std::string(text, edit.text.length) : std::string{};
    const auto& h = m.hooks;
    need(h.make_folder, "make folder")(h.context, d.folder);
    constexpr size_t validation_bytes = 516;
    char check[validation_bytes]{};
    std::snprintf(check, sizeof check, "%s", name.c_str());
    if (!need(h.valid_name, "valid name")(h.context, check)) {
        name_error(m, "ENTER_VALID_FILENAME");
        return;
    }
    char path[frontend::k_saved_path_bytes]{};
    need(h.save_path, "save path")(h.context, path, d.folder, name.c_str(), "tak");
    need(h.write_summary, "write summary")(h.context, path, "No Description", 0);
    d.dialog.help.window.close = 1;
}
} // namespace

void ui_commit_save_name(SaveLoadGame& d, const Click& click, Menus& m) {
    const auto& h = m.hooks;
    const auto a = access(m);
    if (clicked(m, click, "Cancel")) {
        d.dialog.help.window.close = 1;
    } else if (clicked(m, click, "DeleteGame")) {
        if (!d.names || !a.resolve<KingdomsListBox>(d.list)->item_count)
            return;
        need(h.erase, "erase")(h.context, selected_path(d, m).c_str());
        ui_refresh_save_load_list(d, m);
    } else if (clicked(m, click, "SaveGame")) {
        commit_edit(d, m);
    } else if (clicked(m, click, "LoadGame")) {
        if (a.resolve<KingdomsListBox>(d.list)->item_count)
            load_selection(d, m);
    } else if (clicked(m, click, "GameList")) {
        const auto& list = *a.resolve<KingdomsListBox>(d.list);
        if (!d.loading && list.item_count) {
            constexpr size_t extension_bytes = sizeof(".tak") - 1;
            const auto length = std::strlen(filename(d, m));
            const auto stem = length > extension_bytes ? length - extension_bytes : 0;
            const std::string name(std::string_view(filename(d, m)).substr(0, stem));
            need(h.set_name, "set name")(
                h.context, *a.resolve<KingdomsSingleEdit>(d.edit), name.c_str()
            );
        }
        if (list.item_count) {
            ui_format_saved_game_row(d, m);
            ui_format_between_missions(d, m);
        }
        if (click.kind == double_click && d.loading)
            load_selection(d, m);
    }
}

} // namespace oa::kingdoms::ui::ingame_menus
