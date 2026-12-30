// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit build restrictions (RESTRICT2.GUI).
#include "oa/ui/frontend_multiplayer/restrict.hpp"
#include "oa/base/text/line_break.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/data/languages/unit_texts.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::frontend_multiplayer {

namespace {

// Room to format an entry's text before it is cut to the entry's bytes.
constexpr std::size_t kRestrictRowBytes = 0x200;

constexpr uint32_t kPictureInterval = 2;
// The limit of a unit that may be built without one.
constexpr int32_t kUnlimited = -1;
// A unit's row in PICLIST and DESCLIST is this many pixels tall, as in 3.1c:
// as tall as the count slider beside it.
constexpr int32_t kRestrictRowHeight = 32;

bool hosting(Lobby& lobby) noexcept {
    const auto host = lobby_host_slot(lobby);
    if (host == kNoSlot)
        return false;
    const auto status = slot_player(lobby, host).status;
    return slot_player(lobby, host).in_use != 0 &&
           (status == kSlotLocal || status == kSlotComputer);
}

uint32_t now(Lobby& lobby) noexcept {
    return lobby.services.tick != nullptr ? lobby.services.tick(lobby.services.context) : 0;
}

void play(Lobby& lobby, const char* name) noexcept {
    if (lobby.services.play_sound != nullptr)
        lobby.services.play_sound(lobby.services.context, name);
}

// UnitDef.abilities bit 15 (OA_UNIT_DEF_ABILITY_NO_RESTRICT): the unit has no restriction row.
bool unrestricted(const LobbyUnit& unit) noexcept {
    return (unit.abilities & kUnitNoRestrict) != 0;
}

uint32_t unit_key(Lobby& lobby, const RestrictEntry& entry) noexcept {
    if (entry.unit <= 0 || entry.unit >= lobby.unit_count)
        return 0;
    return lobby.units[entry.unit].fbi_hash;
}

void set_row_flags(RestrictPanel& restrict, int32_t row) noexcept {
    const auto& entry = restrict.entries[row];
    uint8_t flags = entry.available == 0 ? kRestrictRowUnavailable : 0;
    if (entry.limit == 0)
        flags |= kRestrictRowDisabled;
    restrict.flags[row] = flags;
}

int32_t visible_row(const RestrictPanel& restrict, int32_t slider) noexcept {
    return restrict.first_visible + slider;
}

/// Shows SCROLLSLIDER when the units do not all fit in DESCLIST's 32-pixel
/// rows, and sizes its knob from PICLIST's, as 3.1c sizes a list of pictures:
/// knob = whole rows * bar height / units and range = bar height - knob,
/// in whole numbers. The knob starts at the first row, and its moves reach
/// restrict_handle_event.
void bind_scroll_bar(const RestrictPanel& restrict, Panel& panel) noexcept {
    auto* bar = panel_control(panel, "SCROLLSLIDER");
    if (bar == nullptr)
        return;
    const auto* descriptions = panel_control(panel, "DESCLIST");
    const auto* pictures = panel_control(panel, "PICLIST");
    const int32_t shown = descriptions != nullptr ? descriptions->height : 0;
    bar->active = restrict.count * kRestrictRowHeight > shown ? 1 : 0;
    bar->scroll.knob = 0;
    bar->notifies_panel = true;
    if (restrict.count <= 0)
        return;
    const int32_t rows = pictures != nullptr ? pictures->height / kRestrictRowHeight : 0;
    bar->scroll.knob_size = static_cast<int16_t>(rows * bar->height / restrict.count);
    bar->scroll.range = static_cast<int16_t>(bar->height - bar->scroll.knob_size);
}

/// Gives a list one row a unit, as tall as a count slider's, that no press highlights.
///
/// @param[in,out] panel RESTRICT2.GUI's panel
/// @param name the list; a missing one is ignored
/// @param rows the rows' texts, one a unit
void set_unit_rows(Panel& panel, std::string_view name, std::vector<std::string> rows) {
    auto* list = panel_control(panel, name);
    if (list == nullptr)
        return;
    const auto units = static_cast<int32_t>(rows.size());
    panel_set_items(panel, name, std::move(rows));
    list->attributes |= oa::ui::gui_layout::attribute::cycle_frames;
    list->list_item_height = kRestrictRowHeight;
    list->list_first = 0;
    list->list_last_first = static_cast<int16_t>(std::max(0, units - kRestrictSliders));
    list->item_flags.clear();
    list->item_pictures.clear();
}

/// Fills DESCLIST with the units' names and costs, two lines split at '\r' in
/// one row, and PICLIST with a row for each of their pictures.
void list_rows(RestrictPanel& restrict, Panel& panel) {
    const auto units = static_cast<std::size_t>(restrict.count);
    std::vector<std::string> rows;
    rows.reserve(units);
    for (int32_t row = 0; row < restrict.count; ++row)
        rows.emplace_back(
            restrict.entries[row].text, ::strnlen(restrict.entries[row].text, kRestrictTextBytes)
        );
    set_unit_rows(panel, "DESCLIST", std::move(rows));
    set_unit_rows(panel, "PICLIST", std::vector<std::string>(units));
    if (auto* pictures = panel_control(panel, "PICLIST"))
        pictures->item_pictures.assign(units, 0);
}

/// Shows the rows' flags in both lists, which 3.1c gives one table of them.
void show_row_flags(const RestrictPanel& restrict, Panel& panel) {
    for (const char* name : {"DESCLIST", "PICLIST"})
        if (auto* list = panel_control(panel, name))
            list->item_flags.assign(restrict.flags, restrict.flags + restrict.count);
}

} // namespace

int restrict_compare(const RestrictEntry& a, const RestrictEntry& b) noexcept {
    return std::strncmp(a.text, b.text, kRestrictTextBytes);
}

void restrict_open(Lobby& lobby, RestrictPanel& restrict, Panel& panel) noexcept {
    restrict.host = (local_info(lobby).role & kRoleHost) != 0;
    restrict_free_pictures(lobby, restrict);
    for (auto& entry : restrict.entries)
        entry = RestrictEntry{};
    restrict.count = 0;
    restrict.anim_tick = 0;
    restrict.first_visible = 0;
    for (int32_t type = 1;
         type < lobby.unit_count&& restrict.count < static_cast<int32_t>(kMaxSyncUnits);
         ++type) {
        const auto& unit = lobby.units[type];
        if (unrestricted(unit) || unit.name == nullptr)
            continue;
        auto& entry = restrict.entries[restrict.count];
        entry = RestrictEntry{};
        // The unit's name in the player's language, as its file gives it there.
        const std::string_view name = oa::data::languages::unit_display_name(
            unit.unit_name != nullptr ? unit.unit_name : "", unit.name
        );
        // The entry keeps the whole characters that fit.
        char row[kRestrictRowBytes] = {};
        std::snprintf(
            row,
            sizeof(row),
            "%.*s\r%s %dM  %dE",
            static_cast<int>(name.size()),
            name.data(),
            unit.side != nullptr ? unit.side : "",
            static_cast<int>(unit.cost_metal),
            static_cast<int>(unit.cost_energy)
        );
        const std::string_view formatted(row);
        const std::size_t kept =
            oa::base::text::whole_character_bytes(formatted, sizeof(entry.text) - 1);
        std::memcpy(entry.text, formatted.data(), kept);
        entry.text[kept] = '\0';
        entry.unit = type;
        UnitSyncRecord record{};
        (void)unit_sync_lookup(lobby, unit.fbi_hash, &record);
        entry.limit = record.limit == -1 ? kRestrictNoLimit : record.limit;
        restrict.saved[restrict.count] = entry.limit;
        entry.available = record.remote;
        ++restrict.count;
    }
    std::stable_sort(
        restrict.entries,
        restrict.entries + restrict.count,
        [](const RestrictEntry& a, const RestrictEntry& b) { return restrict_compare(a, b) < 0; }
    );
    for (int32_t row = 0; row < restrict.count; ++row)
        set_row_flags(restrict, row);
    list_rows(restrict, panel);
    for (int32_t slider = 0; slider < kRestrictSliders; ++slider) {
        char name[kControlNameBytes];
        std::snprintf(name, sizeof(name), "SLIDER%d", static_cast<int>(slider));
        if (auto* control = panel_control(panel, name)) {
            control->scroll.maximum = kRestrictNoLimit;
            control->notifies_panel = true;
        }
    }
    bind_scroll_bar(restrict, panel);
    restrict_update_sliders(lobby, restrict, panel);
    restrict_update_totals(lobby, restrict, panel);
    const bool client = !restrict.host;
    panel_set_grayed(panel, "Load", client);
    panel_set_grayed(panel, "Save", client);
    panel_set_grayed(panel, "Reset", client);
}

void restrict_on_count_slider(
    Lobby& lobby, RestrictPanel& restrict, Panel& panel, int32_t slider
) noexcept {
    const auto row = visible_row(restrict, slider);
    char name[kControlNameBytes];
    std::snprintf(name, sizeof(name), "SLIDER%d", static_cast<int>(slider));
    const auto* control = panel_control(panel, name);
    if (control == nullptr || row < 0 || row >= restrict.count)
        return;
    auto value = oa::ui::gui_input::scroll_value(control->scroll);
    char text[32];
    if (value < kRestrictNoLimit) {
        std::snprintf(text, sizeof(text), "%d", static_cast<int>(value));
    } else {
        // "No Limit" in the game's language, as gamedata\translate.tdf gives it.
        const char* no_limit = lobby.services.translate != nullptr
                                   ? lobby.services.translate(lobby.services.context, "No Limit")
                                   : nullptr;
        std::snprintf(text, sizeof(text), "%s", no_limit != nullptr ? no_limit : "No Limit");
        value = -1;
    }
    auto& entry = restrict.entries[row];
    entry.limit = value;
    unit_sync_set_limit(lobby, unit_key(lobby, entry), value);
    set_row_flags(restrict, row);
    show_row_flags(restrict, panel);
    std::snprintf(name, sizeof(name), "COUNT%d", static_cast<int>(slider));
    panel_set_text(panel, name, text);
}

void restrict_update_sliders(Lobby& lobby, RestrictPanel& restrict, Panel& panel) noexcept {
    if (const auto* list = panel_control(panel, "DESCLIST"))
        restrict.first_visible = list->list_first;
    const bool host = hosting(lobby);
    for (int32_t slider = 0; slider < kRestrictSliders; ++slider) {
        char name[kControlNameBytes];
        std::snprintf(name, sizeof(name), "SLIDER%d", static_cast<int>(slider));
        auto* control = panel_control(panel, name);
        if (control == nullptr)
            continue;
        const auto row = visible_row(restrict, slider);
        if (row < 0 || row >= restrict.count) {
            control->active = 0;
            continue;
        }
        const bool grayed = !host || restrict.entries[row].available == 0;
        restrict.flags[row] = grayed ? 1 : 0;
        const auto limit = restrict.entries[row].limit;
        oa::ui::gui_input::scroll_set_value(control->scroll, limit < 0 ? kRestrictNoLimit : limit);
        control->grayed = grayed;
        control->active = 1;
        restrict_on_count_slider(lobby, restrict, panel, slider);
    }
}

namespace {

/// Returns a limit as a slider stores it, every form of "No Limit" as one value.
int32_t stored_limit(int32_t limit) noexcept {
    return limit < 0 || limit >= kRestrictNoLimit ? kUnlimited : limit;
}

} // namespace

void restrict_set_limits(
    Lobby& lobby, RestrictPanel& restrict, Panel& panel, std::span<const int32_t> limits
) noexcept {
    const auto rows = std::min(restrict.count, static_cast<int32_t>(limits.size()));
    for (int32_t row = 0; row < rows; ++row) {
        auto& entry = restrict.entries[row];
        const auto limit = limits[static_cast<std::size_t>(row)];
        entry.limit = stored_limit(limit);
        set_row_flags(restrict, row);
        const auto key = unit_key(lobby, entry);
        UnitSyncRecord record{};
        (void)unit_sync_lookup(lobby, key, &record);
        if (stored_limit(record.limit) != entry.limit)
            unit_sync_set_limit(lobby, key, entry.limit);
    }
    show_row_flags(restrict, panel);
    restrict_update_sliders(lobby, restrict, panel);
    panel.dirty = true;
}

void restrict_load_next_picture(Lobby& lobby, RestrictPanel& restrict, Panel& panel) noexcept {
    const auto row = restrict.picture_rows++;
    if (row >= lobby.unit_count || row >= static_cast<int32_t>(kMaxSyncUnits))
        return;
    const auto unit = restrict.entries[row].unit;
    if (unit < 0 || unit >= lobby.unit_count || unrestricted(lobby.units[unit]))
        return;
    const char* name = lobby.units[unit].unit_name != nullptr ? lobby.units[unit].unit_name : "";
    char path[data::campaign::kCampaignPathBytes];
    data::campaign::build_variant_path(
        lobby.services.files,
        path,
        sizeof path,
        oa::data::defs::directory_name(oa::data::defs::DataDirectory::unitpics),
        name,
        "PCX"
    );
    int32_t width = 0;
    int32_t height = 0;
    const oa_ref32 image =
        lobby.services.load_picture != nullptr
            ? lobby.services.load_picture(lobby.services.context, path, &width, &height)
            : 0;
    auto& picture = restrict.pictures[restrict.picture_count++];
    picture.image = image;
    if (image == 0) {
        const auto* list = panel_control(panel, "PICLIST");
        picture.width = static_cast<uint16_t>(list != nullptr ? list->width : 0);
        picture.height = kRestrictMissingPictureHeight;
    } else {
        picture.width = static_cast<uint16_t>(width);
        picture.height = static_cast<uint16_t>(height);
        picture.load_state = kRestrictPictureLoaded;
    }
    if (auto* list = panel_control(panel, "PICLIST");
        list != nullptr && static_cast<std::size_t>(row) < list->item_pictures.size())
        list->item_pictures[static_cast<std::size_t>(row)] = image;
    panel.dirty = true;
}

void restrict_free_pictures(Lobby& lobby, RestrictPanel& restrict) noexcept {
    for (int32_t index = 0; index < restrict.picture_count; ++index) {
        auto& picture = restrict.pictures[index];
        if (picture.image != 0 && lobby.services.free_picture != nullptr)
            lobby.services.free_picture(lobby.services.context, picture.image);
        picture = RestrictPicture{};
    }
    restrict.picture_count = 0;
    restrict.picture_rows = 0;
}

void restrict_tick(Lobby& lobby, RestrictPanel& restrict, Panel& panel) noexcept {
    const auto tick = now(lobby);
    if (lobby_clock_passed(tick, restrict.anim_tick)) {
        restrict.anim_tick = tick + kPictureInterval;
        restrict_load_next_picture(lobby, restrict, panel);
    }
    UnitSyncRecord record{};
    int32_t updates = 0;
    while (unit_sync_pop_changed(lobby, &record)) {
        ++updates;
        for (int32_t row = 0; row < restrict.count; ++row) {
            auto& entry = restrict.entries[row];
            if (unit_key(lobby, entry) != record.key)
                continue;
            entry.available = record.remote;
            entry.limit = record.limit;
            restrict.flags[row] = record.remote == 0 ? kRestrictRowUnavailable : 0;
            if (entry.limit == 0)
                restrict.flags[row] |= kRestrictRowDisabled;
        }
    }
    if (updates != 0) {
        show_row_flags(restrict, panel);
        restrict_update_sliders(lobby, restrict, panel);
        panel.dirty = true;
    }
}

void restrict_update_totals(Lobby& lobby, RestrictPanel& restrict, Panel& panel) noexcept {
    const auto* list = panel_control(panel, "DESCLIST");
    const int32_t row = list != nullptr ? list->list_selection : 0;
    float energy = 0;
    float metal = 0;
    if (row >= 0 && row < restrict.count) {
        const auto unit = restrict.entries[row].unit;
        if (unit > 0 && unit < lobby.unit_count) {
            energy = lobby.units[unit].cost_energy;
            metal = lobby.units[unit].cost_metal;
        }
    }
    char text[32];
    std::snprintf(text, sizeof(text), "%d", static_cast<int>(energy));
    panel_set_text(panel, "ENERGYTEXT", text);
    std::snprintf(text, sizeof(text), "%d", static_cast<int>(metal));
    panel_set_text(panel, "METALTEXT", text);
}

RestrictAction restrict_handle_event(Lobby& lobby, RestrictPanel& restrict, Panel& panel) noexcept {
    auto action = RestrictAction::none;
    if (panel_selected_is(panel, "Load")) {
        play(lobby, "Options");
        action = RestrictAction::load_list;
    } else if (panel_selected_is(panel, "Save")) {
        play(lobby, "Options");
        action = RestrictAction::save_list;
    } else if (panel_selected_is(panel, "Reset")) {
        play(lobby, "Options");
        for (int32_t row = 0; row < restrict.count; ++row) {
            auto& entry = restrict.entries[row];
            if (entry.unit == 0)
                continue;
            const bool disabled = entry.unit < lobby.unit_count &&
                                  (lobby.units[entry.unit].abilities & kUnitDisabledDefault) != 0;
            entry.limit = disabled ? 0 : kRestrictResetLimit;
            if (entry.limit != entry.synced_limit)
                unit_sync_set_limit(lobby, unit_key(lobby, entry), entry.limit);
        }
        restrict_update_sliders(lobby, restrict, panel);
        panel.dirty = true;
    } else if (panel_selected_is(panel, "OK")) {
        play(lobby, "Options");
        panel.selected = kNoControl;
        return RestrictAction::close;
    } else if (panel_selected_is(panel, "Cancel")) {
        play(lobby, "Previous");
        // The saved limits are replayed in unit-type order, not row order.
        int32_t saved = 0;
        for (int32_t type = 1; type < lobby.unit_count; ++type) {
            const auto& unit = lobby.units[type];
            if (unrestricted(unit))
                continue;
            if (saved >= restrict.count)
                break;
            unit_sync_set_limit(lobby, unit.fbi_hash, restrict.saved[saved++]);
        }
        panel.selected = kNoControl;
        return RestrictAction::close;
    } else if (panel.selected != kNoControl) {
        const auto& control = panel.controls[static_cast<std::size_t>(panel.selected)];
        const auto name = control_name(control);
        if (name == "SCROLLSLIDER") {
            // Both lists show the same first unit, and the count sliders follow them.
            panel_sync_group(panel, panel.selected);
            restrict_update_sliders(lobby, restrict, panel);
        } else if (name.rfind("SLIDER", 0) == 0) {
            restrict_on_count_slider(
                lobby, restrict, panel, std::atoi(std::string(name.substr(6)).c_str())
            );
        } else if (name == "DESCLIST") {
            restrict_update_totals(lobby, restrict, panel);
        }
    }
    panel.selected = kNoControl;
    return action;
}

void restrict_close(Lobby& lobby, RestrictPanel& restrict) noexcept {
    restrict_free_pictures(lobby, restrict);
    if (!hosting(lobby))
        return;
    for (int32_t row = 0; row < restrict.count; ++row) {
        const auto& entry = restrict.entries[row];
        if (entry.unit == 0)
            continue;
        (void)unit_sync_set_enabled(lobby, unit_key(lobby, entry), entry.limit != 0);
    }
}

} // namespace oa::ui::frontend_multiplayer
