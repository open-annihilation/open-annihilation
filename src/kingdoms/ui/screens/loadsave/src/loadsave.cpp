// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opening, filtering and rebuilding the saved-game list.
#include "oa/kingdoms/ui/screens_loadsave.hpp"

#include "oa/kingdoms/ui/gui/dialog.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>

namespace oa::kingdoms::ui::screens_loadsave {
namespace {
using ingame_menus::Menus;
using ingame_menus::SaveLoadGame;

constexpr int32_t load_mode = 1;
constexpr int32_t campaign_mode = 1;
constexpr int32_t ok_only = 1;
constexpr int32_t row_style = 1;
constexpr uint32_t name_bytes = 256;
constexpr std::string_view extension = ".tak";
using namespace std::string_view_literals;
constexpr auto forbidden = "/\\\0"sv;

/// Requires each service reached by this menu.
template <class T>
T need(T fn, const char* name) {
    if (!fn)
        ingame_menus::not_implemented(name);
    return fn;
}

/// Resolves the chooser and its controls in the same desktop.
gui::ToolkitAccess access(const Menus& menus) {
    return {menus.desktop.store, menus.desktop.hooks, menus.desktop.desktop};
}

/// Reserves a block owned by the desktop.
oa_ref32 reserve(const Menus& menus, uint32_t bytes) {
    const auto& store = menus.desktop.store;
    return need(store.allocate, "allocate")(store.context, bytes);
}

/// Constructs a dialog in its final location.
template <class T>
T* create(const Menus& menus) {
    const auto slot = reserve(menus, sizeof(T));
    return slot ? std::construct_at(access(menus).resolve<T>(slot)) : nullptr;
}

/// Shows the same one-button notice before opening or after filtering.
void no_saves(const Menus& menus) {
    if (auto* box = create<frontend::KingdomsMesgBox>(menus)) {
        const auto& screen = menus.screen;
        const auto* message = need(screen.lookup, "lookup")(screen.context, "NO_SAVED_GAMES");
        frontend::ui_construct_message_box(*box, message, ok_only, nullptr, menus.dialogs);
    }
}

/// Builds the same wildcard path for the initial check and every refresh.
uint32_t count_files(
    const Menus& menus, const FileHooks& files, const char* folder, char (&pattern)[name_bytes]
) {
    const auto& hooks = menus.hooks;
    need(hooks.save_path, "save path")(hooks.context, pattern, folder, "*", "tak");
    return need(files.count, "count saved games")(files.context, pattern);
}

/// Compares a filename with a progress filename or prefix, ignoring ASCII case.
bool matches(std::string_view name, std::string_view lower) {
    return std::ranges::equal(name, lower, {}, [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    });
}

/// Closes a chooser which held only campaign progress files.
void hide_empty(SaveLoadGame& dialog, Menus& menus) {
    auto& base = dialog.dialog;
    KingdomsIWindow window{};
    window.window = base.help.window;
    window.filled = base.count_when_open;
    gui::OpenWindowCounts counts{menus.counts.open_dialogs, menus.counts.counted_dialogs};
    gui::gui_close_window(window, counts, menus.desktop.store);
    menus.counts.open_dialogs = counts.shown;
    menus.counts.counted_dialogs = counts.covering;
    base.help.window.enabled = window.window.enabled;
    no_saves(menus);
    base.help.window.close = 1;
}

/// Restores a fresh group for each row. The filename keeps the extension in storage only.
void append_row(
    std::istream& rows, KingdomsListBox& list, std::string_view filename, Menus& menus
) {
    rows.clear();
    rows.seekg(0);
    auto& row = need(menus.hooks.read_row, "read row")(menus.hooks.context, rows);
    auto* label = need(gui::window_named(menus.desktop, row, "FileName", "Static"), "FileName");
    const std::string stem(filename.substr(0, filename.size() - extension.size()));
    const auto& screen = menus.screen;
    need(screen.set_caption, "set caption")(screen.context, *label, stem.c_str(), row_style);
    need(screen.place_row, "place row")(screen.context, list, row);
}
} // namespace

bool is_campaign_progress_name(std::string_view stem) {
    constexpr std::string_view expansion = "highwaterexp";
    return matches(stem, "highwater") || matches(stem.substr(0, expansion.size()), expansion);
}

SaveLoadGame* save_open_saved_games_list(int32_t mode, Menus& menus, const FileHooks& files) {
    if (mode == load_mode) {
        char folder[name_bytes] = "SavedGames";
        const auto& dialogs = menus.dialogs;
        if (need(dialogs.mission_kind, "mission kind")(dialogs.context, menus.game.mission) ==
            campaign_mode)
            std::snprintf(
                folder, sizeof folder, "SavedGames\\%s", menus.campaign ? menus.campaign : ""
            );
        char pattern[name_bytes]{};
        if (!count_files(menus, files, folder, pattern)) {
            no_saves(menus);
            return nullptr;
        }
    }
    auto* dialog = create<SaveLoadGame>(menus);
    if (dialog)
        ingame_menus::ui_prepare_save_load_list(*dialog, mode, menus);
    return dialog;
}

void fill_saved_game_list(
    SaveLoadGame& dialog, std::istream& rows, Menus& menus, const FileHooks& files
) {
    const auto& store = menus.desktop.store;
    if (dialog.names) {
        need(store.release, "release")(store.context, dialog.names);
        dialog.names = 0;
    }
    auto& list = *access(menus).resolve<KingdomsListBox>(dialog.list);
    const auto selection = list.selection;
    const auto& screen = menus.screen;
    const auto clear = need(screen.prepare_list, "prepare list");
    clear(screen.context, list);
    char pattern[name_bytes]{};
    const auto count = count_files(menus, files, dialog.folder, pattern);
    if (!count)
        return;
    if (count > std::numeric_limits<uint32_t>::max() / name_bytes)
        ingame_menus::not_implemented("saved game names too large");
    const auto bytes = count * name_bytes;
    dialog.names = reserve(menus, bytes);
    if (!dialog.names)
        return;
    auto* const names = access(menus).resolve<char>(dialog.names);
    std::memset(names, 0, bytes);
    auto* next = names;
    const auto entries = need(files.list, "list saved games")(files.context, pattern);
    for (const auto name : entries.first(std::min<size_t>(entries.size(), count))) {
        if (name.size() < extension.size() || name.size() >= name_bytes ||
            name.find_first_of(forbidden) != std::string_view::npos ||
            !matches(name.substr(name.size() - extension.size()), extension) ||
            is_campaign_progress_name(name.substr(0, name.size() - extension.size())))
            continue;
        std::memcpy(next, name.data(), name.size());
        need(files.capitalise, "capitalise save name")(files.context, next);
        next += name.size() + 1;
    }
    if (next == names && !dialog.loading) {
        clear(screen.context, list);
        return;
    }
    for (auto* entry = names; entry != next;) {
        const std::string_view filename(entry);
        append_row(rows, list, filename, menus);
        entry += filename.size() + 1;
    }
    gui::gui_select_list_index(list, selection, menus.selection);
    if (next == names)
        hide_empty(dialog, menus);
}

} // namespace oa::kingdoms::ui::screens_loadsave
