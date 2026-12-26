// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/boneyards/screens/battle_list.hpp"

#include "text.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>

namespace oa::boneyards::screens {
namespace {

// A record's game id is matched over at most this many characters.
constexpr std::size_t kGameIdCompared = 0x24;
constexpr int32_t kChangeAdded = 0;
constexpr int32_t kChangeRemoved = 1;
constexpr int32_t kInProgress = 0;
constexpr int32_t kForming = 1;
constexpr int32_t kDefaultOnDeath = 2;
// The single list's one category.
constexpr int32_t kSingleCategory = 0;
constexpr const char* kReportSeparator = ", ";
constexpr const char* kTitleSeparator = " ";
// Slots a growing table starts with.
constexpr std::size_t kFirstSlots = 8;

/// Makes room for at least `needed` items of `size` bytes in a heap table, doubling it; the new
/// items are zeroed.
///
/// @param[in,out] items the table; replaced when it moves
/// @param[in,out] capacity items the table holds
/// @param needed items it must hold
/// @param size bytes of one item
/// @param limit items the table may never exceed
/// @return false when `needed` is past `limit` or the table cannot grow; the table is then unchanged
bool reserve(
    void** items, std::size_t* capacity, std::size_t needed, std::size_t size, std::size_t limit
) {
    if (needed <= *capacity)
        return true;
    if (needed > limit)
        return false;
    std::size_t grown = *capacity != 0 ? *capacity : kFirstSlots;
    while (grown < needed)
        grown *= 2;
    if (grown > limit)
        grown = limit;
    void* moved = std::realloc(*items, grown * size);
    if (moved == nullptr)
        return false;
    std::memset(static_cast<char*>(moved) + *capacity * size, 0, (grown - *capacity) * size);
    *items = moved;
    *capacity = grown;
    return true;
}

void set_activity(const BattleList* list, bool running) {
    if (list->ui.activity != nullptr)
        list->ui.activity(list->ui.user, running);
}

// A request the service refuses gets no answer to stop the light.
void settle(const BattleList* list, ServiceResult result) {
    if (result != ServiceResult::ok && result != ServiceResult::pending)
        set_activity(list, false);
}

BattleEntry* entry_at(BattleList* list, int32_t index) {
    if (index < 0 || static_cast<std::size_t>(index) >= list->battle_slots ||
        !list->battles[index].used)
        return nullptr;
    return &list->battles[index];
}

void append_bounded(char* out, std::size_t capacity, const char* text) {
    const std::size_t used = std::strlen(out);
    copy_bounded(out + used, capacity - used, text);
}

/// Starts a battle record: forming, its host's side unknown, commander death 2, with no name,
/// intel, report rows or category.
///
/// @param[out] b record to start
/// @param game_id battle id
/// @param type game mode id
void battle_entry_init(BattleEntry* b, const char* game_id, int32_t type) {
    *b = BattleEntry{};
    b->used = true;
    b->category = kNoBattleCategory;
    b->type = type;
    b->forming = kForming;
    b->host_code = static_cast<int32_t>(BattleHost::unknown);
    copy_bounded(b->game_id, sizeof b->game_id, game_id);
    b->on_death = kDefaultOnDeath;
}

/// Sets a battle's name, forming flag and host side; the panels and the row showing it refresh.
///
/// @param[in,out] b battle record
/// @param name battle name
/// @param forming 1 while forming, 0 once in progress
/// @param host_code the host's side (BattleHost)
/// @param characters most characters the name keeps
void battle_entry_set_info(
    BattleEntry* b, const char* name, int32_t forming, int32_t host_code, int32_t characters
) {
    copy_chars(b->name, sizeof b->name, name, characters);
    b->forming = forming;
    b->host_code = host_code;
}

/// Lists a record at the end of a category, which holds a reference on it.
///
/// @param[in,out] list battle list
/// @param category category index
/// @param battle record index
void category_link(BattleList* list, int32_t category, int32_t battle) {
    BattleCategory* c = &list->categories[category];
    void* items = c->battles;
    if (!reserve(
            &items, &c->battle_capacity, c->battle_count + 1, sizeof c->battles[0], kMaxBattles
        ))
        return;
    c->battles = static_cast<int32_t*>(items);
    c->battles[c->battle_count++] = battle;
    BattleEntry* b = &list->battles[battle];
    ++b->references;
    b->category = category;
}

/// Takes a record off the category listing it, dropping that reference.
///
/// @param[in,out] list battle list
/// @param battle record index
void category_unlink(BattleList* list, int32_t battle) {
    BattleEntry* b = &list->battles[battle];
    if (b->category == kNoBattleCategory)
        return;
    BattleCategory* c = &list->categories[b->category];
    for (std::size_t i = 0; i < c->battle_count; ++i) {
        if (c->battles[i] != battle)
            continue;
        --b->references;
        std::memmove(
            &c->battles[i], &c->battles[i + 1], (c->battle_count - i - 1) * sizeof c->battles[0]
        );
        --c->battle_count;
        break;
    }
    b->category = kNoBattleCategory;
}

/// Moves a record of the single list: to the front while it forms, to the end once in progress.
///
/// @param[in,out] list battle list
/// @param battle record index
void place_battle(BattleList* list, int32_t battle) {
    BattleCategory* c = &list->categories[kSingleCategory];
    std::size_t at = 0;
    while (at < c->battle_count && c->battles[at] != battle)
        ++at;
    if (at == c->battle_count)
        return;
    if (list->battles[battle].forming == kForming) {
        std::memmove(&c->battles[1], &c->battles[0], at * sizeof c->battles[0]);
        c->battles[0] = battle;
    } else {
        std::memmove(
            &c->battles[at], &c->battles[at + 1], (c->battle_count - at - 1) * sizeof c->battles[0]
        );
        c->battles[c->battle_count - 1] = battle;
    }
}

// Drops one reference on a record and frees it when nothing holds it.
void release(BattleList* list, BattleEntry* b) {
    --b->references;
    char game_id[kBattleGameIdCapacity];
    copy_bounded(game_id, sizeof game_id, b->game_id);
    battle_list_remove(list, game_id);
}

/// Lets go of every record a category lists, freeing those nothing else holds, and empties it.
///
/// @param[in,out] list battle list
/// @param[in,out] c category to empty
void category_clear(BattleList* list, BattleCategory* c) {
    for (std::size_t i = 0; i < c->battle_count; ++i) {
        BattleEntry* b = &list->battles[c->battles[i]];
        b->category = kNoBattleCategory;
        release(list, b);
    }
    c->battle_count = 0;
}

/// Files a record under its game mode's category, listed for the current area.
///
/// A mode without a category leaves it unlisted.
///
/// @param[in,out] list battle list
/// @param area_id the session's current area
/// @param battle record index
void file_battle(BattleList* list, uint32_t area_id, int32_t battle) {
    BattleEntry* b = &list->battles[battle];
    b->area_id = area_id;
    if (list->rules.single_list) {
        category_link(list, kSingleCategory, battle);
        return;
    }
    for (std::size_t i = 0; i < list->category_count; ++i) {
        if (static_cast<int32_t>(list->categories[i].mode.mode) == b->type) {
            category_link(list, static_cast<int32_t>(i), battle);
            return;
        }
    }
}

/// Makes a battle's record, which no category lists.
///
/// The records grow as needed; the index of a free slot is reused.
///
/// @param[in,out] list battle list
/// @param game_id battle id
/// @param type game mode id
/// @return the record's index, or kNoBattle when the list holds kMaxBattles records or
///     cannot grow
int32_t make_battle(BattleList* list, const char* game_id, int32_t type) {
    std::size_t slot = 0;
    while (slot < list->battle_slots && list->battles[slot].used)
        ++slot;
    void* items = list->battles;
    if (!reserve(&items, &list->battle_slots, slot + 1, sizeof list->battles[0], kMaxBattles))
        return kNoBattle;
    list->battles = static_cast<BattleEntry*>(items);
    battle_entry_init(&list->battles[slot], game_id, type);
    return static_cast<int32_t>(slot);
}

/// Takes a record off its category and marks it unlisted.
///
/// @param[in,out] list battle list
/// @param battle record index
void unfile_battle(BattleList* list, int32_t battle) {
    category_unlink(list, battle);
    list->battles[battle].area_id = 0;
}

/// Shows a battle on the Join summary or the Scoreboard.
///
/// The panel drops the reference it held, freeing that record unless
/// something else holds it, and takes one on the new record.
///
/// @param[in,out] list battle list
/// @param[in,out] panel_battle the panel's record index
/// @param battle record index to show
void hold_battle(BattleList* list, int32_t* panel_battle, int32_t battle) {
    if (BattleEntry* old = entry_at(list, *panel_battle)) {
        if (*panel_battle == battle)
            --old->references;
        else
            release(list, old);
    }
    *panel_battle = battle;
    if (BattleEntry* b = entry_at(list, battle))
        ++b->references;
}

/// Closes the Join summary or the Scoreboard, which lets go of its record.
///
/// @param[in,out] list battle list
/// @param[out] visible the panel's visible flag, cleared
/// @param[in,out] panel_battle the panel's record index, set to kNoBattle
void close_battle_panel(BattleList* list, bool* visible, int32_t* panel_battle) {
    *visible = false;
    if (BattleEntry* b = entry_at(list, *panel_battle))
        release(list, b);
    *panel_battle = kNoBattle;
}

// A shown panel's battle asks the service for its intel and report with the
// light running until they arrive.
void request_intel(const BattleList* list, const BattleEntry* b) {
    set_activity(list, true);
    settle(list, list->service->get_battle(list->service->user, b->area_id, b->game_id));
}

/// Asks for a battle's intel and shows it on the panel of its state.
///
/// @param[in,out] list battle list
/// @param battle record index; a free slot does nothing
void open_battle(BattleList* list, int32_t battle) {
    const BattleEntry* b = entry_at(list, battle);
    if (b == nullptr)
        return;
    request_intel(list, b);
    switch (b->forming) {
    case kInProgress:
        battle_list_close_panels(list);
        battle_list_hold(list, BattlePanel::scoreboard, battle);
        break;
    case kForming:
        battle_list_close_panels(list);
        battle_list_hold(list, BattlePanel::join, battle);
        break;
    default:
        break;
    }
}

/// Closes or swaps the single list's panels as a battle's row asks.
///
/// @param[in,out] list battle list
/// @param battle record index
/// @param change kChangeAdded or kChangeRemoved
/// @param name the name the row gives the battle
/// @param was_forming the record's forming flag before the row
/// @quirk Any battle removed closes an open panel, not only the battle it shows.
void update_single_list_panels(
    BattleList* list, int32_t battle, int32_t change, const char* name, int32_t was_forming
) {
    if (!list->join_visible && !list->scoreboard_visible)
        return;
    if (change == kChangeRemoved) {
        battle_list_close_panels(list);
        if (list->ui.battle_gone != nullptr)
            list->ui.battle_gone(list->ui.user, name);
    } else {
        const int32_t shown = list->join_visible ? list->join_battle : list->scoreboard_battle;
        const int32_t forming = list->battles[battle].forming;
        if (shown != battle || forming == was_forming)
            return;
        // Held across the close, so the record outlives its old panel.
        ++list->battles[battle].references;
        battle_list_close_panels(list);
        battle_list_hold(
            list, forming == kForming ? BattlePanel::join : BattlePanel::scoreboard, battle
        );
        --list->battles[battle].references;
    }
    if (list->ui.panels_changed != nullptr)
        list->ui.panels_changed(list->ui.user);
}

} // namespace

void battle_list_init(BattleList* list, const BoneyardsService* service, BattleUi ui) {
    static GameModeEntry modes[kGameModeCount];
    BattleListRules rules{};
    rules.mode_count = game_mode_list(modes, kGameModeCount);
    rules.modes = modes;
    battle_list_init(list, service, ui, rules);
}

void battle_list_init(
    BattleList* list, const BoneyardsService* service, BattleUi ui, const BattleListRules& rules
) {
    battle_list_release(list);
    *list = BattleList{};
    list->service = service;
    list->ui = ui;
    list->join_battle = kNoBattle;
    list->scoreboard_battle = kNoBattle;
    list->rules = rules;
    list->category_count = rules.single_list ? 1 : rules.mode_count;
    for (std::size_t i = 0; i < list->category_count; ++i)
        battle_category_init(&list->categories[i], rules.modes[i]);
    list->rows_dirty = true;
    battle_list_rebuild_rows(list);
}

void battle_list_release(BattleList* list) {
    std::free(list->battles);
    list->battles = nullptr;
    list->battle_slots = 0;
    for (BattleCategory& category : list->categories) {
        std::free(category.battles);
        category.battles = nullptr;
        category.battle_count = 0;
        category.battle_capacity = 0;
    }
    std::free(list->rows);
    list->rows = nullptr;
    list->row_count = 0;
    list->row_capacity = 0;
    list->join_battle = kNoBattle;
    list->scoreboard_battle = kNoBattle;
}

void battle_category_init(BattleCategory* category, const GameModeEntry& mode) {
    category->mode = mode;
    category->expanded = true;
    category->battle_count = 0;
}

void battle_list_open(BattleList* list, uint32_t area_id) {
    list->area_id = area_id;
    set_activity(list, true);
    settle(list, list->service->enter_battles(list->service->user, area_id));
}

void battle_list_close(BattleList* list, uint32_t area_id) {
    if (list->host_visible)
        list->host_visible = false;
    else if (list->scoreboard_visible)
        close_battle_panel(list, &list->scoreboard_visible, &list->scoreboard_battle);
    else if (list->join_visible)
        close_battle_panel(list, &list->join_visible, &list->join_battle);
    battle_list_reset_categories(list);
    list->rows_dirty = true;
    set_activity(list, true);
    settle(list, list->service->leave_battles(list->service->user, area_id));
}

int32_t battle_list_find(const BattleList* list, const char* game_id) {
    if (game_id == nullptr)
        return kNoBattle;
    for (std::size_t i = 0; i < list->battle_slots; ++i)
        if (list->battles[i].used &&
            std::strncmp(list->battles[i].game_id, game_id, kGameIdCompared) == 0)
            return static_cast<int32_t>(i);
    return kNoBattle;
}

void battle_list_remove(BattleList* list, const char* game_id) {
    BattleEntry* b = entry_at(list, battle_list_find(list, game_id));
    if (b == nullptr || b->references > 0)
        return;
    *b = BattleEntry{};
    b->category = kNoBattleCategory;
}

const BattleEntry* battle_list_entry(const BattleList* list, int32_t index) {
    return entry_at(const_cast<BattleList*>(list), index);
}

void battle_list_reset_categories(BattleList* list) {
    for (std::size_t i = 0; i < list->category_count; ++i)
        category_clear(list, &list->categories[i]);
}

void battle_list_rebuild_rows(BattleList* list) {
    if (!list->rows_dirty)
        return;
    std::size_t needed = list->category_count;
    for (std::size_t ci = 0; ci < list->category_count; ++ci)
        needed += list->categories[ci].battle_count;
    void* items = list->rows;
    if (!reserve(
            &items, &list->row_capacity, needed, sizeof list->rows[0], kGameModeCount + kMaxBattles
        ))
        return;
    list->rows = static_cast<BattleRow*>(items);
    list->row_count = 0;
    for (std::size_t ci = 0; ci < list->category_count; ++ci) {
        const BattleCategory* c = &list->categories[ci];
        if (!list->rules.single_list)
            list->rows[list->row_count++] = BattleRow{true, ci, kNoBattle};
        if (!c->expanded)
            continue;
        for (std::size_t bi = 0; bi < c->battle_count; ++bi)
            list->rows[list->row_count++] = BattleRow{false, ci, c->battles[bi]};
    }
    list->rows_dirty = false;
}

void battle_list_close_panels(BattleList* list) {
    if (list->host_visible)
        list->host_visible = false;
    if (list->join_visible)
        close_battle_panel(list, &list->join_visible, &list->join_battle);
    if (list->scoreboard_visible)
        close_battle_panel(list, &list->scoreboard_visible, &list->scoreboard_battle);
}

void battle_list_request_intel(BattleList* list, int32_t battle) {
    if (const BattleEntry* b = entry_at(list, battle))
        request_intel(list, b);
}

void battle_list_hold(BattleList* list, BattlePanel panel, int32_t battle) {
    if (panel == BattlePanel::join) {
        hold_battle(list, &list->join_battle, battle);
        list->join_visible = true;
    } else if (panel == BattlePanel::scoreboard) {
        hold_battle(list, &list->scoreboard_battle, battle);
        list->scoreboard_visible = true;
    }
}

int32_t battle_list_show(BattleList* list, const GameLocateReport& report) {
    // Closed first: the battle a panel shows can go with it.
    battle_list_close_panels(list);
    int32_t battle = battle_list_find(list, report.game_id);
    if (battle == kNoBattle) {
        battle = make_battle(list, report.game_id, report.type);
        if (battle == kNoBattle)
            return kNoBattle;
        BattleEntry* b = &list->battles[battle];
        b->area_id = report.area_id;
        b->has_password = report.pass_required ? 1 : 0;
        battle_entry_set_info(
            b,
            report.name,
            report.forming ? kForming : kInProgress,
            b->host_code,
            list->rules.name_characters
        );
    }
    open_battle(list, battle);
    return battle;
}

void battle_list_close_panel(BattleList* list, BattlePanel panel) {
    switch (panel) {
    case BattlePanel::host:
        list->host_visible = false;
        break;
    case BattlePanel::join:
        close_battle_panel(list, &list->join_visible, &list->join_battle);
        break;
    case BattlePanel::scoreboard:
        close_battle_panel(list, &list->scoreboard_visible, &list->scoreboard_battle);
        break;
    }
}

bool battle_list_panel_shown(const BattleList* list, BattlePanel panel) {
    switch (panel) {
    case BattlePanel::host:
        return list->host_visible;
    case BattlePanel::join:
        return list->join_visible;
    case BattlePanel::scoreboard:
        return list->scoreboard_visible;
    }
    return false;
}

void battle_list_on_control(BattleList* list, BattleControl control, std::size_t row) {
    if (control == BattleControl::host_button) {
        const bool was_open = list->host_visible;
        battle_list_close_panels(list);
        if (!was_open) {
            list->host_visible = true;
            if (list->ui.open_host != nullptr)
                list->ui.open_host(list->ui.user);
        }
        return;
    }
    if (row >= list->row_count)
        return;
    const BattleRow r = list->rows[row];
    if (r.is_category) {
        list->rows_dirty = true;
        list->categories[r.category].expanded = !list->categories[r.category].expanded;
        return;
    }
    open_battle(list, r.battle);
}

void battle_list_on_done(BattleList* list) {
    set_activity(list, false);
}

void battle_list_on_battle_info(
    BattleList* list,
    uint32_t area_id,
    int32_t change,
    const char* game_id,
    const char* name,
    int32_t type,
    int32_t forming,
    int32_t host_code
) {
    int32_t battle = battle_list_find(list, game_id);
    const int32_t was_forming = battle != kNoBattle ? list->battles[battle].forming : forming;
    list->rows_dirty = true;
    if (change == kChangeAdded) {
        if (battle == kNoBattle)
            battle = make_battle(list, game_id, type);
        if (battle == kNoBattle)
            return;
        // One shown from a search is in its area without being listed.
        if (const BattleEntry& b = list->battles[battle];
            b.area_id != area_id || b.category == kNoBattleCategory)
            file_battle(list, area_id, battle);
        battle_entry_set_info(
            &list->battles[battle], name, forming, host_code, list->rules.name_characters
        );
        if (list->rules.single_list)
            place_battle(list, battle);
    } else if (battle != kNoBattle) {
        unfile_battle(list, battle);
    }
    if (battle == kNoBattle)
        return;
    if (list->rules.single_list) {
        // A removed battle's record went with its last reference.
        update_single_list_panels(list, battle, change, name, was_forming);
        return;
    }
    bool panels_changed = false;
    if (list->join_visible && list->join_battle == battle) {
        if (change == kChangeRemoved) {
            battle_list_close_panels(list);
            panels_changed = true;
        } else if (forming == kInProgress) {
            battle_list_close_panels(list);
            battle_list_hold(list, BattlePanel::scoreboard, battle);
            panels_changed = true;
        }
    }
    if (panels_changed && list->ui.panels_changed != nullptr)
        list->ui.panels_changed(list->ui.user);
    if (change == kChangeRemoved) {
        battle_list_remove(list, game_id);
        return;
    }
    if ((list->join_visible && list->join_battle == battle) ||
        (list->scoreboard_visible && list->scoreboard_battle == battle))
        request_intel(list, &list->battles[battle]);
}

void battle_list_on_battle_listed(BattleList* list, uint32_t area_id, const BattleListing* battle) {
    battle_list_on_battle_info(
        list,
        area_id,
        battle->change,
        battle->game_id,
        battle->name,
        battle->type,
        battle->forming,
        static_cast<int32_t>(BattleHost::unknown)
    );
    BattleEntry* b = entry_at(list, battle_list_find(list, battle->game_id));
    if (b == nullptr)
        return;
    b->type = battle->type;
    if (battle->has_password)
        b->has_password = 1;
    if (battle->player_count >= 0)
        b->player_count = battle->player_count;
    if (battle->side != 0)
        b->side = battle->side;
    if (battle->fifth_race)
        b->fifth_race = true;
}

void battle_list_on_intel(BattleList* list, const char* text) {
    if (list->ui.intel != nullptr)
        list->ui.intel(list->ui.user, text);
}

void battle_list_on_battle_intel(BattleList* list, const BattleIntel* intel) {
    set_activity(list, false);
    if (intel->failed)
        return;
    if (BattleEntry* b = entry_at(list, battle_list_find(list, intel->game_id)))
        battle_entry_set_intel(b, intel, list->rules);
}

void battle_list_on_battle_report(BattleList* list, const BattleReport* report) {
    const int32_t battle = battle_list_find(list, report->game_id);
    BattleEntry* b = entry_at(list, battle);
    if (b == nullptr)
        return;
    if (report->message != nullptr && report->message[0] != '\0') {
        if (list->scoreboard_visible && list->scoreboard_battle == battle &&
            list->ui.report_message != nullptr)
            list->ui.report_message(list->ui.user, report->message);
        return;
    }
    battle_entry_add_report(b, report, list->rules);
}

void battle_entry_set_intel(
    BattleEntry* b, const BattleIntel* intel, const BattleListRules& rules
) {
    b->host_user_id = intel->user_id;
    copy_chars(b->host_name, sizeof b->host_name, intel->user_name, rules.player_name_characters);
    b->has_password = intel->has_password;
    copy_bounded(b->mission, sizeof b->mission, intel->mission);
    b->report_count = 0;
    b->report_names[0] = '\0';
    b->skill = intel->skill;
    b->players = intel->players;
    b->on_death = intel->on_death;
    if (intel->fifth_race)
        b->fifth_race = true;
    b->game_time = intel->game_time;
    b->player_count = intel->player_count;
}

void battle_entry_add_report(
    BattleEntry* b, const BattleReport* report, const BattleListRules& rules
) {
    const std::span<BattlePlayer> scores =
        std::span(b->scores).first(std::min(rules.player_rows, kMostBattlePlayerRows));
    BattlePlayer* row = nullptr;
    for (BattlePlayer& p : scores)
        if (row == nullptr && p.user_id == report->user_id)
            row = &p;
    for (BattlePlayer& p : scores)
        if (row == nullptr && p.user_id == 0) {
            row = &p;
            row->user_id = report->user_id;
        }
    if (row == nullptr)
        return;
    ++b->report_count;
    char* names = b->report_names;
    if (names[0] != '\0')
        append_bounded(names, sizeof b->report_names, kReportSeparator);
    const char* title = rank_title(report->icon, false);
    if (title[0] != '\0') {
        append_bounded(names, sizeof b->report_names, title);
        append_bounded(names, sizeof b->report_names, kTitleSeparator);
    }
    append_bounded(names, sizeof b->report_names, report->user_name);
    copy_chars(row->name, sizeof row->name, report->user_name, rules.player_name_characters);
    row->icon = report->icon;
    std::snprintf(row->kills, sizeof row->kills, "%d", report->kills);
    std::snprintf(row->losses, sizeof row->losses, "%d", report->losses);
    std::snprintf(row->metal, sizeof row->metal, "%d", report->metal);
    std::snprintf(row->energy, sizeof row->energy, "%d", report->energy);
    std::snprintf(row->score, sizeof row->score, "%d", report->score);
}

} // namespace oa::boneyards::screens
