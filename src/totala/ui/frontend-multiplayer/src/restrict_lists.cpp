// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Save List and Load List (SAVELIST.GUI and LOADLIST.GUI).
#include "oa/ui/frontend_multiplayer/restrict_lists.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::frontend_multiplayer {

using frontend::SaveDialogAction;
using frontend::SaveDialogContext;
using frontend::SaveDialogResult;

namespace {

void play(const Lobby& lobby, const char* name) {
    if (lobby.services.play_sound != nullptr)
        lobby.services.play_sound(lobby.services.context, name);
}

template <std::size_t N>
std::string_view view(const std::array<char, N>& text) noexcept {
    return {text.data(), ::strnlen(text.data(), N)};
}

/// Returns the picked GAMES entry's place in the listed files.
///
/// @param panel the list dialog
/// @param context the listed files
/// @return the place; past the last file when none is picked
std::size_t picked_list(const Panel& panel, const SaveDialogContext& context) noexcept {
    const auto* games = panel_control(panel, "GAMES");
    if (games == nullptr || games->list_selection < 0)
        return context.list.entries.size();
    return static_cast<std::size_t>(games->list_selection);
}

/// Lists the *.LST files and fills GAMES with their names, the first one picked.
///
/// @param[in,out] panel the list dialog
/// @param[in,out] context directory services; its list is replaced
/// @return the number of lists
std::size_t show_lists(Panel& panel, SaveDialogContext& context) {
    const std::size_t count = frontend::restrict_build_list(context);
    std::vector<std::string> names;
    names.reserve(count);
    for (const auto& entry : context.list.entries)
        names.emplace_back(view(entry.description));
    panel_fill_list(panel, "GAMES", std::move(names));
    return count;
}

/// Returns the hash that names each unit in a list file, by unit type.
std::vector<int32_t> unit_ids(const Lobby& lobby) {
    std::vector<int32_t> ids;
    ids.reserve(static_cast<std::size_t>(std::max(0, lobby.unit_count)));
    for (int32_t type = 0; type < lobby.unit_count; ++type)
        ids.push_back(static_cast<int32_t>(lobby.units[type].fbi_hash));
    return ids;
}

/// Returns the rows' units and limits as a list file is made from them.
std::vector<frontend::RestrictRow> limit_rows(const RestrictPanel& restrict) {
    std::vector<frontend::RestrictRow> rows;
    rows.reserve(static_cast<std::size_t>(std::max(0, restrict.count)));
    for (int32_t row = 0; row < restrict.count; ++row)
        rows.push_back({restrict.entries[row].unit, restrict.entries[row].limit});
    return rows;
}

} // namespace

void restrict_sync_name(Panel& panel, const SaveDialogContext& context) {
    const std::size_t index = picked_list(panel, context);
    if (index < context.list.entries.size())
        panel_set_text(panel, "GAMENAME", view(context.list.entries[index].description));
}

void restrict_enter_save(Panel& panel, SaveDialogContext& context) {
    if (context.files.make_directory != nullptr)
        context.files.make_directory(context.files.context, std::string(context.directory).c_str());
    if (show_lists(panel, context) == 0) {
        panel_set_active(panel, "DELETE", false);
        panel_set_text(panel, "GAMENAME", "");
    }
    if (const auto name = panel_find(panel, "GAMENAME"); name != kNoControl) {
        // On a text box this bit limits what is typed to a file name's characters.
        panel.controls[static_cast<std::size_t>(name)].attributes |=
            oa::ui::gui_layout::attribute::centered;
        panel.focus = name;
    }
    restrict_sync_name(panel, context);
}

bool restrict_enter_load(Panel& panel, SaveDialogContext& context) {
    if (show_lists(panel, context) == 0)
        return false;
    panel_set_active(panel, "DELETE", false);
    panel_set_active(panel, "GAMENAME", false);
    panel.focus = panel_find(panel, "GAMES");
    restrict_sync_name(panel, context);
    return true;
}

SaveDialogResult restrict_on_save_click(Lobby& lobby, Panel& panel, SaveDialogContext& context) {
    SaveDialogResult result;
    if (panel_selected_is(panel, "CANCEL")) {
        play(lobby, "Previous");
        result.action = SaveDialogAction::cancelled;
        return result;
    }
    if (panel_selected_is(panel, "DELETE")) {
        play(lobby, "SMLBUTTON");
        const std::size_t index = picked_list(panel, context);
        if (index < context.list.entries.size() && context.files.remove != nullptr) {
            frontend::savegame_entry_path(context, index, result.path.data(), result.path.size());
            (void)context.files.remove(context.files.context, result.path.data());
            result.path.fill('\0');
        }
        (void)show_lists(panel, context);
        restrict_sync_name(panel, context);
        panel.selected = kNoControl;
        result.action = SaveDialogAction::refreshed;
        return result;
    }
    if (!panel_selected_is(panel, "GAMES") && !panel_selected_is(panel, "LOAD") &&
        !panel_selected_is(panel, "GAMENAME")) {
        panel.selected = kNoControl;
        return result;
    }
    play(lobby, "Options");
    const std::string_view name = panel_text(panel, "GAMENAME");
    if (name.empty())
        return result;
    if (frontend::restrict_list_path(context, name, result.path.data(), result.path.size()))
        result.action = SaveDialogAction::save;
    else
        panel.selected = kNoControl;
    return result;
}

SaveDialogResult
restrict_on_load_click(Lobby& lobby, Panel& panel, const SaveDialogContext& context) {
    SaveDialogResult result;
    if (panel_selected_is(panel, "CANCEL")) {
        play(lobby, "Previous");
        result.action = SaveDialogAction::cancelled;
        return result;
    }
    if (!panel_selected_is(panel, "LOAD") && !panel_selected_is(panel, "GAMES")) {
        panel.selected = kNoControl;
        return result;
    }
    play(lobby, "Options");
    frontend::savegame_entry_path(
        context, picked_list(panel, context), result.path.data(), result.path.size()
    );
    result.action = SaveDialogAction::load;
    return result;
}

bool restrict_write_list(
    const Lobby& lobby,
    const RestrictPanel& restrict,
    const frontend::SaveFiles& files,
    const char* path
) {
    return files.write_file != nullptr &&
           files.write_file(
               files.context,
               path,
               frontend::restrict_list_encode(unit_ids(lobby), limit_rows(restrict))
           );
}

bool restrict_read_list(
    Lobby& lobby,
    RestrictPanel& restrict,
    Panel& panel,
    const frontend::SaveFiles& files,
    const char* path
) {
    std::vector<uint8_t> bytes;
    if (files.read_file == nullptr || !files.read_file(files.context, path, bytes))
        return false;
    auto rows = limit_rows(restrict);
    frontend::restrict_list_apply(bytes, unit_ids(lobby), rows);
    std::vector<int32_t> limits;
    limits.reserve(rows.size());
    for (const auto& row : rows)
        limits.push_back(row.limit);
    restrict_set_limits(lobby, restrict, panel, limits);
    return true;
}

} // namespace oa::ui::frontend_multiplayer
