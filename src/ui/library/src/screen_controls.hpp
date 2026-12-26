// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What layout.cpp and input.cpp share: the numbers of the screen's controls,
// its two scroll areas, and the items each drop-down holds.
#pragma once

#include "oa/ui/kit/layout.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/screen.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace oa::ui::library::controls {

/// The first tab's control; the others follow in Tab's order.
inline constexpr kit::ControlId first_tab = 1;
/// The tab strip's arrow toward the earlier tabs. It is not a tab.
/// The tabs occupy 1 through tab_total, below the tags menu (13). These sit
/// after MORE ▾ (14) and before the filters (20), so no tab shares a number
/// with them.
inline constexpr kit::ControlId tab_scroll_left = 15;
/// The tab strip's arrow toward the later tabs. It is not a tab.
inline constexpr kit::ControlId tab_scroll_right = 16;

/// A populated tab keeps its search even when no row matches the query.
///
/// @param library the model
/// @return whether the catalogue or replay page has a search field
[[nodiscard]] inline bool has_search(const Library& library) {
    if (library.tab == Tab::games || library.tab == Tab::registries || library.tab == Tab::active)
        return false;
    if (library.tab == Tab::replays)
        return library.replays.source != ReplaySource::computer ||
               !library.inputs.replays.rows.empty();
    // Blocked updates are searchable even when Update all cannot run.
    if (library.tab == Tab::updates)
        return filter_count(library, shown_filter(library)) > 0;
    return tab_count(library, library.tab) > 0;
}

/// The search field.
inline constexpr kit::ControlId search = 29;
/// The drop-down of the tab's tags (library.tags).
inline constexpr kit::ControlId tags_menu = 13;
/// The Compact details page's MORE ▾ (library.action).
inline constexpr kit::ControlId more_menu = 14;
/// The Replays section's kind menu (library.replays.kind).
inline constexpr kit::ControlId replay_kind_menu = 17;
/// The Replays section's sort menu (library.replays.sort).
inline constexpr kit::ControlId replay_sort_menu = 18;
/// Core Prime's planet menu (library.replays.planet).
inline constexpr kit::ControlId replay_planet_menu = 19;
/// On this computer, above the Replays list.
inline constexpr kit::ControlId replay_source_computer = 20000001;
/// On Core Prime, above the Replays list.
inline constexpr kit::ControlId replay_source_core = 20000002;
/// The line under the source switch when this system cannot sign in.
/// It takes no press.
inline constexpr kit::ControlId replay_sign_in_secure = 20000003;
/// The signed-in account or the result of signing out.
inline constexpr kit::ControlId replay_account_note = 20000004;
/// Core Prime's Latest filter; Longest, Most downloaded and By planet follow.
inline constexpr kit::ControlId first_core_filter = 21000000;
/// The All chip or nav entry; New, Installed and Updates follow in Filter's order.
inline constexpr kit::ControlId first_filter = 20;
/// The Replays section's This month entry; Older, Kept and Imported follow
/// in ReplayFilter's order, after the catalogue's four and before UPDATE ALL.
inline constexpr kit::ControlId first_replay_filter = 24;
/// UPDATE ALL.
inline constexpr kit::ControlId update_all = 30;
/// Try again, over a list no registry could be reached for.
inline constexpr kit::ControlId try_again = 31;
/// Change on the language and empty mod tiles opens the matching catalogue.
inline constexpr kit::ControlId active_language_change = 32;
inline constexpr kit::ControlId active_mod_change = 33;
/// The list pane.
inline constexpr kit::ControlId list = 40;
/// Compact's DETAILS.
inline constexpr kit::ControlId details = 50;
/// BACK on Compact's details page. It returns to the list.
inline constexpr kit::ControlId back = 51;
/// The shortcut still asks for Settings. The footer does not place this control.
inline constexpr kit::ControlId settings = 52;
/// CLOSE.
inline constexpr kit::ControlId close = 53;
/// The header's refresh icon.
inline constexpr kit::ControlId refresh = 54;
/// The header's close mark, to the right of the refresh icon. It asks for
/// the same close as the footer's CLOSE.
inline constexpr kit::ControlId close_x = 55;
/// The section list's tabs, one stop. The tab controls are its parts, in
/// the order they are shown. It is not a control of its own: Tab lands on
/// the open tab.
inline constexpr kit::ControlId tabs = -8001;
/// The open tab's filters, one stop. The catalogue's four, or the Replays
/// section's four, or Core Prime's four. Not a control of its own.
inline constexpr kit::ControlId filters = -8002;
/// The Active tab's expansion pills, one stop. A locked pill is not a part.
/// Not a control of its own.
inline constexpr kit::ControlId expansions = -8004;
/// A package's tag pills in the details, one stop. Not a control of its own.
inline constexpr kit::ControlId detail_tags = -8005;
/// The switch over the Replays list, On this computer and On Core Prime, one
/// stop. Not a control of its own: Tab lands on the side that is chosen.
inline constexpr kit::ControlId replay_source_stop = -8006;
/// The status line's label.
inline constexpr kit::ControlId status = 60;
/// The first queue line's label.
inline constexpr kit::ControlId queue = 61;
/// The playing note's label, and on the Replays card why the replay cannot
/// be watched.
inline constexpr kit::ControlId note = 62;
/// The From fact's label.
inline constexpr kit::ControlId from = 63;
/// The Rules fact's label.
inline constexpr kit::ControlId rules = 64;
/// The Active tab's tile for the mod being played, or for the base game.
inline constexpr kit::ControlId active_mod = 65;
/// The Active tab's tile for the language in use.
inline constexpr kit::ControlId active_language = 66;
/// UNLOAD MOD, at the bottom right of the Active tab's mod tile while a mod
/// is played. It asks for SWITCH OFF.
inline constexpr kit::ControlId active_unload = 67;
/// The Replays section's line in the footer: what the list shows, or how
/// far the folder has been read.
inline constexpr kit::ControlId replays_status = 68;
/// The result of checking a package with the played mod.
inline constexpr kit::ControlId checked = 69;
/// ADD REGISTRY… on the Registries tab. 70–73 sit between UNLOAD MOD (67)
/// and the action buttons (100); 73 is the Active tab's maps search.
inline constexpr kit::ControlId add_registry = 70;
/// The Registries tab's amber note, when a change was refused.
inline constexpr kit::ControlId registries_notice = 71;
/// The note under the Registries list.
inline constexpr kit::ControlId registries_note = 72;
/// The Active tab's maps search (library.active.search). It is not the
/// catalogue search: that one is absent on Active.
inline constexpr kit::ControlId active_search = 73;
/// CHANGE… on the base game tile. The host opens the chooser.
inline constexpr kit::ControlId active_change = 74;
/// The chooser's first base game row. The next rows follow, one per base game.
inline constexpr kit::ControlId first_base_row = 13000000;
/// The most base game rows the chooser names.
inline constexpr std::size_t most_base_rows = 8;
/// CANCEL on the chooser.
inline constexpr kit::ControlId base_cancel = 13000010;
/// USE THIS GAME on the chooser.
inline constexpr kit::ControlId base_use = 13000011;
/// The shade behind the chooser. It takes a press so the Library under it does not.
inline constexpr kit::ControlId base_blocker = 13000012;

/// Tells whether a control is one of the chooser's base game rows.
///
/// @param id the control
/// @return true when it is a row
[[nodiscard]] inline bool base_row_control(kit::ControlId id) noexcept {
    return id >= first_base_row &&
           id < first_base_row + static_cast<kit::ControlId>(most_base_rows);
}

/// The base game tile's label. It takes no press.
inline constexpr kit::ControlId active_base = 75;
/// The expansions heading's label. It takes no press.
inline constexpr kit::ControlId active_expansions = 76;
/// The label of the lock under the expansion pills, while a pill is locked.
/// It takes no press.
inline constexpr kit::ControlId active_lock = 77;
/// The Active tab's KEYS tile. It takes no press.
inline constexpr kit::ControlId active_keys = 78;
/// CHANGE… on the KEYS tile. It opens Keys with the layout in use selected.
inline constexpr kit::ControlId active_keys_change = 79;
/// The line under a replay card's buttons: where a Watch was left.
/// It takes no press.
inline constexpr kit::ControlId replays_watched = 80;
/// The name and the status of a running game that has no row of its own.
inline constexpr kit::ControlId running_game_name = 56;
inline constexpr kit::ControlId running_game_state = 57;
/// The first game name, status and action. Each set follows GameSlot order.
inline constexpr kit::ControlId first_game_name = 81;
inline constexpr kit::ControlId first_game_state = 85;
inline constexpr kit::ControlId first_game_action = 89;
/// The explanation when game switching is locked.
inline constexpr kit::ControlId game_lock = 93;
/// Keep a held Cancel distinct from Play when a download completes.
inline constexpr kit::ControlId first_game_cancel = 94;
/// The address and code the download asks the player to enter.
inline constexpr kit::ControlId game_verification = 98;
/// An entry's action button: this and the Action's value.
inline constexpr kit::ControlId first_action = 100;
/// The end of the actions' controls: every action's is below it.
inline constexpr kit::ControlId end_of_actions = 1000;
/// An open drop-down's item: this and the item's place among its items,
/// below first_active_map.
inline constexpr kit::ControlId first_menu_item = 3000;
/// The Active tab's line on a map: this and the map's place among the
/// tiles, from 0, below first_row. The label takes no press.
inline constexpr kit::ControlId first_active_map = 6000;
/// The most maps whose lines and From links are named; the tiles after
/// them are drawn but not named.
inline constexpr std::size_t most_active_maps = 4000;
/// The Active tab's From link: this and the map's place among the tiles,
/// from 0. Past the Registries-tab controls, so a link is never a row.
inline constexpr kit::ControlId first_active_from = 9000000;
/// A package's tag in the details: this and the tag's place in that
/// package's tags. Past the Active tab's From links.
inline constexpr kit::ControlId first_detail_tag = 11000000;
/// The most tags one package's details name.
inline constexpr std::size_t most_detail_tags = 256;
/// The Active tab's first expansion pill. The rest follow in the built-in
/// order of that base game's expansions.
inline constexpr kit::ControlId first_expansion = 12000000;
/// The most expansion pills named. A base game has fewer.
inline constexpr std::size_t most_expansions = 64;
/// The keyboard picture on a layout's details. An area, not a key.
inline constexpr kit::ControlId keys_picture = 14000000;
/// The first key of that picture. The keys that follow are drawn and take
/// no focus; the area above is what automation names.
inline constexpr kit::ControlId first_keys_picture_key = 14000001;
/// A fact whose value opens another entry: this and the fact's place.
inline constexpr kit::ControlId first_fact_link = 15000000;
/// The most such facts one details pane names.
inline constexpr std::size_t most_fact_links = 64;
/// USE's question. Keep them on top is marked until the player chooses
/// Start clean.
inline constexpr kit::ControlId use_keep = 16000001;
/// Start clean: the player's own changes stay with the layout they sit on.
inline constexpr kit::ControlId use_aside = 16000002;
/// Every game.
inline constexpr kit::ControlId use_for_game = 16000003;
/// Only with the mod being played.
inline constexpr kit::ControlId use_for_mod = 16000004;
/// CANCEL. Escape answers it, and it writes nothing.
inline constexpr kit::ControlId use_cancel = 16000005;
/// USE. Enter answers it.
inline constexpr kit::ControlId use_confirm = 16000006;
/// The shade behind the question. It takes a press so the Library under it does not.
inline constexpr kit::ControlId use_blocker = 16000007;
/// What moves: an area whose text names each command, its key now and afterwards.
inline constexpr kit::ControlId use_moves = 16000008;
/// The note under the own-changes choice: where those changes stay.
inline constexpr kit::ControlId use_saved = 16000009;
/// The helpers' note: they act in every game.
inline constexpr kit::ControlId use_helpers_note = 16000010;
/// A helper switch: this and the helper's place in the question.
inline constexpr kit::ControlId first_use_helper = 16000100;
/// The most helper switches one question names.
inline constexpr std::size_t most_use_helpers = 16;
/// A replay's row: this and the replay's place among the visible ones.
inline constexpr kit::ControlId first_replay_row = 17000000;
/// The most replay rows that are named; the rows after them are drawn and not named.
inline constexpr std::size_t most_replay_rows = 1000000;

/// A fact on a replay's card: this and the fact's place on the card, from 0.
inline constexpr kit::ControlId first_replay_fact = 18000000;

/// The shade behind Export. It takes a press so the Library under it does not.
inline constexpr kit::ControlId export_blocker = 19000001;
/// The Open Annihilation replay choice.
inline constexpr kit::ControlId export_format_oademo = 19000002;
/// The TA Demo Recorder choice.
inline constexpr kit::ControlId export_format_tad = 19000003;
/// What only Open Annihilation reads.
inline constexpr kit::ControlId export_oa_sectors = 19000004;
/// CHOOSE… on the form.
inline constexpr kit::ControlId export_choose = 19000005;
/// CANCEL. Escape answers it. While the chooser is open it returns to the form.
inline constexpr kit::ControlId export_cancel = 19000006;
/// EXPORT. Enter answers it while a file can be written.
inline constexpr kit::ControlId export_confirm = 19000007;
/// SHOW IN FOLDER after the files are written. Enter answers it then.
inline constexpr kit::ControlId export_show = 19000008;
/// CLOSE after the files are written, or when nothing can be written.
inline constexpr kit::ControlId export_close = 19000009;
/// UP in the chooser.
inline constexpr kit::ControlId export_browse_up = 19000010;
/// USE THIS FOLDER. Enter answers it while the chooser is open.
inline constexpr kit::ControlId export_browse_use = 19000011;
/// The next page of folders.
inline constexpr kit::ControlId export_browse_more = 19000012;
/// The previous page of folders.
inline constexpr kit::ControlId export_browse_previous = 19000013;
/// Where the files are written, as a line a journey reads.
inline constexpr kit::ControlId export_where = 19000014;
/// The sentence the dialog is showing: a problem, progress, or where the files went.
inline constexpr kit::ControlId export_note = 19000015;
/// The previous page of compatibility warnings.
inline constexpr kit::ControlId export_warnings_previous = 19000016;
/// The next page of compatibility warnings.
inline constexpr kit::ControlId export_warnings_more = 19000017;
/// One compatibility warning: this and the warning's place in the list.
inline constexpr kit::ControlId first_export_warning = 19000020;
/// The most warnings the dialog names.
inline constexpr std::size_t most_export_warnings = 32;
/// A folder row: this and the folder's place in the list the chooser holds.
inline constexpr kit::ControlId first_export_row = 19000100;
/// The most folders the chooser names. The page shows fewer; the rest stay reachable.
inline constexpr std::size_t most_export_rows = 100000;
/// How many folder rows one page of the chooser shows.
inline constexpr int32_t export_browse_page = 6;

/// Tells whether a control is a replay's row.
///
/// @param id the control
/// @return true for a row of the Replays section
[[nodiscard]] constexpr bool replay_row_control(kit::ControlId id) noexcept {
    return id >= first_replay_row &&
           id < first_replay_row + static_cast<kit::ControlId>(most_replay_rows);
}

/// Returns a replay filter's nav entry's control.
///
/// @param filter the filter
/// @return its number
[[nodiscard]] constexpr kit::ControlId replay_filter_control(ReplayFilter filter) noexcept {
    return first_replay_filter + static_cast<kit::ControlId>(filter);
}

/// Tells whether a control is one of the Replays section's filters.
///
/// @param id the control
/// @return true for This month, Older, Kept or Imported
[[nodiscard]] constexpr bool replay_filter_entry(kit::ControlId id) noexcept {
    return id >= first_replay_filter &&
           id < first_replay_filter + static_cast<kit::ControlId>(replay_filter_total);
}

/// Returns one of Core Prime's filters.
///
/// @param filter the filter
/// @return its number
[[nodiscard]] constexpr kit::ControlId core_filter_control(CorePrimeFilter filter) noexcept {
    return first_core_filter + static_cast<kit::ControlId>(filter);
}

/// Tells whether a control is one of Core Prime's filters.
///
/// @param id the control
/// @return true for Latest, Longest, Most downloaded or By planet
[[nodiscard]] constexpr bool core_filter_entry(kit::ControlId id) noexcept {
    return id >= first_core_filter &&
           id < first_core_filter + static_cast<kit::ControlId>(core_prime_filter_total);
}

/// The shade behind the sign-in question.
inline constexpr kit::ControlId sign_in_blocker = 22000001;
/// The handle field.
inline constexpr kit::ControlId sign_in_handle = 22000002;
/// The password field. Its text is a mask.
inline constexpr kit::ControlId sign_in_password = 22000003;
/// SIGN IN. Enter answers it while the handle and the password are filled.
inline constexpr kit::ControlId sign_in_submit = 22000004;
/// CANCEL. Escape answers it.
inline constexpr kit::ControlId sign_in_cancel = 22000005;
/// The sentence under the fields.
inline constexpr kit::ControlId sign_in_note = 22000006;

/// The shade behind the share question.
inline constexpr kit::ControlId share_blocker = 23000001;
/// The title field.
inline constexpr kit::ControlId share_title = 23000002;
/// PUBLIC, offered first.
inline constexpr kit::ControlId share_public = 23000003;
/// UNLISTED.
inline constexpr kit::ControlId share_unlisted = 23000004;
/// SHARE. Enter answers it.
inline constexpr kit::ControlId share_submit = 23000005;
/// CANCEL. Escape answers it.
inline constexpr kit::ControlId share_cancel = 23000006;
/// The sentence under the fields.
inline constexpr kit::ControlId share_note = 23000007;
/// What is kept in the recording and what is removed.
inline constexpr kit::ControlId share_privacy = 23000008;

/// Tells whether a control is one of the sign-in question's.
///
/// @param id the control
/// @return true for the question or the shade behind it
[[nodiscard]] inline bool sign_in_control(kit::ControlId id) noexcept {
    return id >= sign_in_blocker && id <= sign_in_note;
}

/// Tells whether a control is one of the share question's.
///
/// @param id the control
/// @return true for the question or the shade behind it
[[nodiscard]] inline bool share_control(kit::ControlId id) noexcept {
    return id >= share_blocker && id <= share_privacy;
}

/// Tells whether a control is one of Export's.
///
/// @param id the control
/// @return true for the dialog, its chooser or the shade behind it
[[nodiscard]] inline bool export_control(kit::ControlId id) noexcept {
    if (id >= export_blocker && id <= export_warnings_more)
        return true;
    if (id >= first_export_warning &&
        id < first_export_warning + static_cast<kit::ControlId>(most_export_warnings))
        return true;
    return id >= first_export_row &&
           id < first_export_row + static_cast<kit::ControlId>(most_export_rows);
}

/// Tells whether a control is a folder row of Export's chooser.
///
/// @param id the control
/// @return true for a row the chooser names
[[nodiscard]] inline bool export_row_control(kit::ControlId id) noexcept {
    return id >= first_export_row &&
           id < first_export_row + static_cast<kit::ControlId>(most_export_rows);
}

/// Tells whether a control is a fact that opens a key layout.
///
/// @param id the control
/// @return true for a link the details name
[[nodiscard]] inline bool fact_link_control(kit::ControlId id) noexcept {
    return id >= first_fact_link &&
           id < first_fact_link + static_cast<kit::ControlId>(most_fact_links);
}

/// Tells whether a control is a helper switch on USE's question.
///
/// @param id the control
/// @return true for a switch the question names
[[nodiscard]] inline bool use_helper_control(kit::ControlId id) noexcept {
    return id >= first_use_helper &&
           id < first_use_helper + static_cast<kit::ControlId>(most_use_helpers);
}

/// Tells whether a control is an expansion pill.
///
/// @param id the control
/// @return true for a pill the Active tab names
[[nodiscard]] constexpr bool expansion_control(kit::ControlId id) noexcept {
    return id >= first_expansion &&
           id < first_expansion + static_cast<kit::ControlId>(most_expansions);
}

/// Tells whether a control is an Active tab From link.
///
/// @param id the control
/// @return true for a link the map tiles name
[[nodiscard]] constexpr bool active_from_control(kit::ControlId id) noexcept {
    return id >= first_active_from &&
           id < first_active_from + static_cast<kit::ControlId>(most_active_maps);
}

/// Tells whether a control is a tag in the details pane.
///
/// @param id the control
/// @return true for a tag the selected package's details name
[[nodiscard]] constexpr bool detail_tag_control(kit::ControlId id) noexcept {
    return id >= first_detail_tag &&
           id < first_detail_tag + static_cast<kit::ControlId>(most_detail_tags);
}

/// A row: this and the entry's place in the model's visible entries, below first_row_icon.
inline constexpr kit::ControlId first_row = 10000;
/// A row's state icon that is pressed as GET or UPDATE: this and the
/// entry's place in the model's visible entries, below first_registry.
inline constexpr kit::ControlId first_row_icon = 1000000;
/// A Registries-tab switch: this and the registry's place in the inputs.
/// Switches occupy 2000000 until 3000000, REMOVE 3000000 until 4000000,
/// ADD MIRROR… 4000000 until 5000000, REFRESH 5000000 until 6000000, the
/// key icon 6000000 until 7000000, the address 7000000 until 8000000 and
/// the refresh line 8000000 until 9000000, after the row icons at 1000000.
inline constexpr kit::ControlId first_registry = 2000000;
/// A Registries-tab REMOVE: this and the registry's place in the inputs.
inline constexpr kit::ControlId first_registry_remove = 3000000;
/// A Registries-tab ADD MIRROR…: this and the registry's place in the inputs.
inline constexpr kit::ControlId first_registry_mirror = 4000000;
/// A Registries-tab REFRESH: this and the registry's place in the inputs.
inline constexpr kit::ControlId first_registry_refresh = 5000000;
/// A Registries-tab key icon: this and the registry's place in the inputs.
inline constexpr kit::ControlId first_registry_key = 6000000;
/// A Registries-tab address label: this and the registry's place in the inputs.
inline constexpr kit::ControlId first_registry_address = 7000000;
/// A Registries-tab refresh-time label: this and the registry's place in the inputs.
inline constexpr kit::ControlId first_registry_refreshed = 8000000;
/// The first number after the Registries-tab controls.
inline constexpr kit::ControlId registry_controls_end = 9000000;

/// REMOVE beside one mirror, numbered across the cards in display order.
inline constexpr kit::ControlId first_mirror_remove = 24000000;
/// The first number after the individual mirror buttons.
inline constexpr kit::ControlId mirror_remove_end = 25000000;

/// The list's scroll area, the group of its rows.
inline constexpr int32_t list_group = 0;
/// The details' scroll area, the group of the controls in them.
inline constexpr int32_t details_group = 1;
/// The Active tab's maps pane. The mod tile, the language tile and the maps
/// search are not in it: they stay put while the maps scroll.
inline constexpr int32_t maps_group = 2;

/// The section list's tabs while the window cannot hold them all: they scroll.
inline constexpr int32_t sections_group = 3;

/// Returns an action's button's control.
///
/// @param action the action
/// @return its number
[[nodiscard]] constexpr kit::ControlId action_control(Action action) noexcept {
    return first_action + static_cast<kit::ControlId>(action);
}

/// Returns how far apart the list's rows lie, from their height: the row and
/// a gap of an eighth of it under it, 4 points under Compact's 36-point row,
/// so the tags of one row stand clear of the title of the next.
///
/// @param row_height the rows' height, in points
/// @return the step from one row's top to the next's, in points
[[nodiscard]] constexpr int32_t list_row_step(int32_t row_height) noexcept {
    return row_height + row_height / 8;
}

/// Returns the height of a list's rows together: a step for each, less the
/// gap under the last, so that the last row ends at the pane's foot.
///
/// @param rows how many rows
/// @param row_height the rows' height, in points
/// @return the height, in points; 0 for no row
[[nodiscard]] constexpr int32_t list_content_height(int32_t rows, int32_t row_height) noexcept {
    return rows <= 0 ? 0
                     : rows * list_row_step(row_height) - (list_row_step(row_height) - row_height);
}

/// Tells whether a control is a row's.
///
/// @param id the control
/// @return true from first_row up to first_row_icon
[[nodiscard]] constexpr bool row_control(kit::ControlId id) noexcept {
    return id >= first_row && id < first_row_icon;
}

/// Tells whether a control is a row's state icon.
///
/// @param id the control
/// @return true from first_row_icon up to the Registries-tab controls
[[nodiscard]] constexpr bool row_icon_control(kit::ControlId id) noexcept {
    return id >= first_row_icon && id < first_registry;
}

/// Tells whether a control is a registry's switch.
///
/// @param id the control
/// @return true for a Registries-tab switch
[[nodiscard]] constexpr bool registry_switch_control(kit::ControlId id) noexcept {
    return id >= first_registry && id < first_registry_remove;
}

/// Tells whether a control is a registry's REMOVE.
///
/// @param id the control
/// @return true for a Registries-tab REMOVE
[[nodiscard]] constexpr bool registry_remove_control(kit::ControlId id) noexcept {
    return id >= first_registry_remove && id < first_registry_mirror;
}

/// Tells whether a control is a registry's ADD MIRROR….
///
/// @param id the control
/// @return true for a Registries-tab ADD MIRROR…
[[nodiscard]] constexpr bool registry_mirror_control(kit::ControlId id) noexcept {
    return id >= first_registry_mirror && id < first_registry_refresh;
}

/// Tells whether a control is a registry's REFRESH.
///
/// @param id the control
/// @return true for a Registries-tab REFRESH
[[nodiscard]] constexpr bool registry_refresh_control(kit::ControlId id) noexcept {
    return id >= first_registry_refresh && id < first_registry_key;
}

/// Tells whether a control is a registry's key icon.
///
/// @param id the control
/// @return true for a Registries-tab key icon
[[nodiscard]] constexpr bool registry_key_control(kit::ControlId id) noexcept {
    return id >= first_registry_key && id < first_registry_address;
}

/// Returns the registry a Registries-tab control belongs to.
///
/// @param id a switch, REMOVE, ADD MIRROR…, REFRESH, key icon, address or refresh line
/// @return its place in the inputs, from 0
[[nodiscard]] constexpr std::size_t registry_index(kit::ControlId id) noexcept {
    if (id >= first_registry_refreshed)
        return static_cast<std::size_t>(id - first_registry_refreshed);
    if (id >= first_registry_address)
        return static_cast<std::size_t>(id - first_registry_address);
    if (id >= first_registry_key)
        return static_cast<std::size_t>(id - first_registry_key);
    if (id >= first_registry_refresh)
        return static_cast<std::size_t>(id - first_registry_refresh);
    if (id >= first_registry_mirror)
        return static_cast<std::size_t>(id - first_registry_mirror);
    if (id >= first_registry_remove)
        return static_cast<std::size_t>(id - first_registry_remove);
    return static_cast<std::size_t>(id - first_registry);
}

/// Returns a filter's chip's or nav entry's control.
///
/// @param filter the filter
/// @return its number
[[nodiscard]] constexpr kit::ControlId filter_control(Filter filter) noexcept {
    return first_filter + static_cast<kit::ControlId>(filter);
}

/// Returns a tab's control.
///
/// @param tab the tab
/// @return its number
[[nodiscard]] constexpr kit::ControlId tab_control(Tab tab) noexcept {
    return first_tab + static_cast<kit::ControlId>(tab);
}

/// One item of a drop-down: its caption, its automation word and what
/// choosing it does, one of a filter, a tag or an action.
struct MenuItem {
    std::string caption{};                      ///< the words shown, looked up
    std::string word{};                         ///< the word automation names it by
    std::optional<std::size_t> tag{};           ///< the tag it shows, its place in tags_in_tab
    bool every_tag{};                           ///< it lets the chosen tag go
    std::optional<Action> action{};             ///< the selected entry's action it asks for
    std::optional<std::string> replay_kind{};   ///< the kind of replay it shows; empty for all
    std::optional<ReplaySort> replay_sort{};    ///< the order of the replays it chooses
    std::optional<std::string> replay_planet{}; ///< the planet it shows
    /// A heading over the items after it, such as WORLD: not a choice, never
    /// marked, pressed or named.
    bool heading{};
};

/// Lists a drop-down's items.
///
/// The tags drop-down holds All, then every tag of the tab, the world tags
/// under the heading WORLD; MORE the selected entry's actions after its
/// first three.
///
/// @param library the model
/// @param menu the drop-down
/// @return the items, top to bottom
[[nodiscard]] std::vector<MenuItem> menu_items(const Library& library, MenuKind menu);

/// Returns what a row's state icon is pressed as: GET, GET WITH or UPDATE,
/// as the entry's first button asks for it, and only while that button is
/// enabled, so the icon keeps that button's rules and blocked state. A row
/// that is queued (CANCEL), that failed (RETRY), or that is installed and
/// up to date has none.
///
/// @param library the model
/// @param entry one of its entries
/// @return the action; none while the icon takes no press
[[nodiscard]] std::optional<Action> row_icon_action(const Library& library, const Entry& entry);

/// Returns the item a drop-down shows as chosen.
///
/// @param library the model
/// @param menu the drop-down
/// @param items its items
/// @return the item's place, or -1 for none
[[nodiscard]] int32_t
chosen_item(const Library& library, MenuKind menu, const std::vector<MenuItem>& items);

/// The rows a pane's parts take.
struct Extent {
    int32_t top{};    ///< the first part's top row
    int32_t bottom{}; ///< the row under the last part
};

/// Returns the rows taken by the items of a display list that a view clips,
/// from one item on: the parts of a pane that scrolls.
///
/// @param display the display list
/// @param view the pane's view, which clips its parts
/// @param first_item the first item to look at
/// @return the rows; none when no item from there is clipped by the view
[[nodiscard]] std::optional<Extent>
clipped_extent(const kit::DisplayList& display, const kit::Rect& view, std::size_t first_item);

} // namespace oa::ui::library::controls
