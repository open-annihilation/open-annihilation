// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "brain_shadow.hpp"

#include "match_setup.hpp"

#include "oa/app/brain_match.hpp"
#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/sim/brains/shadow.hpp"
#include "oa/sim/trace/stream.hpp"
#include "oa/sim/unit_events/slot_targets.hpp"
#include "oa/ui/brain_picker/model.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {

namespace brains = oa::sim::brains;
namespace trace = oa::sim::trace;
using brains::LogEntry;
using brains::LogKind;
using match_calls::Setup;

/// The parts of the built-in player's tick. `start` and `schedule` come first
/// in every game's list.
constexpr std::array<const char*, 10> sections{
    "start",
    "schedule",
    "muster",
    "builder",
    "strike",
    "rally",
    "air-patrol",
    "rest",
    "retarget",
    "picture",
};

/// The one section of the log that holds a seat as its set-up left it. The
/// shared comparison passes over `start`, which it does not find in a turn.
constexpr std::array<const char*, 3> opening_sections{"start", "schedule", "records"};

/// Weapons a unit has.
constexpr uint32_t weapon_slots = 3;
/// Orders of one unit that a log names. A longer queue is cut there.
constexpr int32_t logged_orders = 16;
/// Draws counted between two points of a turn before the count is given up.
constexpr int32_t most_draws = 1 << 20;

/// Copies one of the match's lists, and puts it back into the same memory.
template <class List>
struct Kept {
    std::vector<typename List::value_type> held{};

    void take(const List& list) { held.assign(list.begin(), list.end()); }

    void put(List& list) const { std::copy(held.begin(), held.end(), list.begin()); }
};

/// Everything a computer player's turn can change, apart from the unit scripts,
/// which a trial turn does not start.
struct MatchCopy {
    KingdomsGame game{};
    uint32_t generator{};
    sim::orders::OrderStore orders{};
    sim::orders::GoalStore goals{};
    std::array<sim::orders::BuildSquadTable, OA_KINGDOMS_PLAYER_COUNT> tables{};
    std::array<sim::orders::SeatSquadStore, OA_KINGDOMS_PLAYER_COUNT> stores{};
    decltype(Setup::squads) squads{};
    decltype(Setup::members) members{};
    decltype(Setup::pools) pools{};
    decltype(Setup::picture_storage) pictures{};
    decltype(Setup::search) search{};
    decltype(Setup::searches) searches{};
    decltype(Setup::seat_walks) seat_walks{};
    decltype(Setup::active_paths) active_paths{};
    Kept<decltype(Setup::search_probes)> search_probes{};
    Kept<decltype(Setup::search_motions)> search_motions{};
    Kept<decltype(Setup::slots)> units{};
    Kept<decltype(Setup::nodes)> nodes{};
    Kept<decltype(Setup::used)> used{};
    Kept<decltype(Setup::goal_bytes)> goal_bytes{};
    Kept<decltype(Setup::goal_used)> goal_used{};
    Kept<decltype(Setup::member_slots)> member_slots{};
    Kept<decltype(Setup::motions)> motions{};
    Kept<decltype(Setup::free_motions)> free_motions{};
    Kept<decltype(Setup::paths)> paths{};
    Kept<decltype(Setup::remote_paths)> remote_paths{};
    Kept<decltype(Setup::local_flyers)> local_flyers{};
    Kept<decltype(Setup::remote_flyers)> remote_flyers{};

    template <class Each>
    void lists(Setup& match, Each&& each) {
        each(units, match.slots);
        each(search_probes, match.search_probes);
        each(search_motions, match.search_motions);
        each(nodes, match.nodes);
        each(used, match.used);
        each(goal_bytes, match.goal_bytes);
        each(goal_used, match.goal_used);
        each(member_slots, match.member_slots);
        each(motions, match.motions);
        each(free_motions, match.free_motions);
        each(paths, match.paths);
        each(remote_paths, match.remote_paths);
        each(local_flyers, match.local_flyers);
        each(remote_flyers, match.remote_flyers);
    }

    template <class Each>
    void records(Setup& match, Each&& each) {
        each(game, match.game);
        each(generator, match.clock.generator);
        each(orders, match.orders);
        each(goals, match.goal_store);
        each(tables, match.order_tables);
        each(stores, match.order_stores);
        each(squads, match.squads);
        each(members, match.members);
        each(pools, match.pools);
        each(pictures, match.picture_storage);
        each(search, match.search);
        each(searches, match.searches);
        each(seat_walks, match.seat_walks);
        each(active_paths, match.active_paths);
    }

    void take(Setup& match) {
        records(match, [](auto& copy, const auto& live) { copy = live; });
        lists(match, [](auto& copy, const auto& live) { copy.take(live); });
    }

    void put(Setup& match) {
        records(match, [](const auto& copy, auto& live) { live = copy; });
        lists(match, [](const auto& copy, auto& live) { copy.put(live); });
    }
};

/// Bytes looked at together when two lists are compared.
constexpr std::size_t compared_block = 256;

/// Folds the bytes of records that hold no gaps, four at a time.
template <class Record>
uint32_t fold(uint32_t value, std::span<const Record> records) {
    const auto bytes = std::as_bytes(records);
    for (std::size_t at = 0; at < bytes.size(); at += sizeof(uint32_t)) {
        uint32_t word = 0;
        std::memcpy(&word, bytes.data() + at, std::min(sizeof word, bytes.size() - at));
        value = trace::tick_fold(value, word);
    }
    return value;
}

template <class Record>
uint32_t fold_one(uint32_t value, const Record& record) {
    return fold(value, std::span<const Record>(&record, 1));
}

/// Folds the blocks of a list that are not as they were, with where they are.
template <class List>
uint32_t change_digest(const List& now, const Kept<List>& before) {
    const auto live = std::as_bytes(std::span(now));
    const auto kept = std::as_bytes(std::span(before.held));
    uint32_t value = 0;
    for (std::size_t at = 0; at < live.size(); at += compared_block) {
        const auto size = std::min(compared_block, live.size() - at);
        const auto block = live.subspan(at, size);
        if (std::memcmp(block.data(), kept.data() + at, size) == 0)
            continue;
        value = trace::tick_fold(value, static_cast<uint32_t>(at));
        value = fold(value, block);
    }
    return value;
}

/// A unit without what its own script changes as it starts: its script bits,
/// and the marks of what changed. A trial turn starts no script, and the logs
/// name the scripts that a turn starts.
KingdomsUnit without_script_marks(KingdomsUnit unit) {
    unit.script_bits = 0;
    unit.dirty_bits = 0;
    return unit;
}

/// Folds every seat's units that are not as they were.
uint32_t unit_changes(const Setup& match, const std::vector<KingdomsUnit>& before) {
    uint32_t value = 0;
    for (std::size_t slot = 0; slot < before.size(); ++slot) {
        if (std::memcmp(&match.slots[slot], &before[slot], sizeof(KingdomsUnit)) == 0)
            continue;
        const auto now = without_script_marks(match.slots[slot]);
        const auto was = without_script_marks(before[slot]);
        if (std::memcmp(&now, &was, sizeof now) == 0)
            continue;
        value = trace::tick_fold(value, static_cast<uint32_t>(slot));
        value = fold(value, std::span<const KingdomsUnit>(&now, 1));
    }
    return value;
}

/// One unit as the last section left it.
struct UnitMark {
    uint32_t squad{};
    uint32_t orders{};
    uint32_t weapons{};
    uint32_t flags{};
    /// The whole record.
    KingdomsUnit record{};
    std::array<uint16_t, weapon_slots> targets{};
};

/// The parts of the seat's own record, by the names the logs give them.
constexpr std::array<const char*, 14> seat_parts{
    "countdown",
    "opened",
    "ready",
    "cursor",
    "wakes",
    "squads",
    "weights",
    "priorities",
    "percent",
    "scores",
    "limits",
    "locks",
    "land-grid",
    "water-grid",
};

/// The seat as the last section left it.
struct SeatMark {
    std::vector<UnitMark> units{};
    uint32_t stream{};
    std::array<uint32_t, seat_parts.size()> parts{};
};

uint16_t slot_of(const Setup& match, const KingdomsUnit* unit) {
    return unit == nullptr ? uint16_t{0} : static_cast<uint16_t>(unit - match.env.units);
}

/// Walks the orders of a unit, the building list first.
template <class Each>
void each_order(Setup& match, const KingdomsUnit& unit, Each&& each) {
    int32_t told = 0;
    for (const oa_ref32 head : {oa_ref32{unit.flagged_node_list}, oa_ref32{unit.node_list}}) {
        const auto* order = head == 0 ? nullptr : match.formations.order(head);
        for (; order != nullptr && told < logged_orders; ++told) {
            each(*order);
            order = order->next == 0 ? nullptr : match.formations.order(order->next);
        }
    }
}

uint32_t order_digest(Setup& match, const KingdomsUnit& unit) {
    uint32_t value = 0;
    each_order(match, unit, [&](const sim::orders::KingdomsOrder& order) {
        value = fold_one(value, order);
    });
    return value;
}

/// The unit a weapon is aimed at, or 0. The game's own question also clears an
/// aim whose unit is gone, which an onlooker must not do.
uint16_t target_of(const KingdomsWeaponSlot& weapon) {
    sim::combat::WeaponTarget target{};
    std::memcpy(&target, weapon.block_after_weapon, sizeof target);
    const oa::sim::unit_events::TargetWords aim{target.unit_or_x, target.marker_or_z};
    return static_cast<uint16_t>(aim.id());
}

UnitMark mark_of(Setup& match, const KingdomsUnit& unit) {
    UnitMark mark{};
    mark.squad = unit.squad_index;
    mark.orders = order_digest(match, unit);
    mark.weapons = fold_one(0, unit.weapons);
    mark.flags = unit.flags;
    mark.record = without_script_marks(unit);
    for (uint32_t slot = 0; slot < weapon_slots; ++slot)
        mark.targets[slot] = target_of(unit.weapons[slot]);
    return mark;
}

template <class List>
uint32_t list_digest(const List& list) {
    using Item = typename std::remove_cvref_t<List>::value_type;
    return fold(0, std::span<const Item>(list));
}

uint32_t grid_digest(const sim::map::BuildGrid& grid) {
    uint32_t value = 0;
    for (const int32_t part :
         {int32_t{grid.step_x},
          int32_t{grid.step_z},
          int32_t{grid.phase_x},
          int32_t{grid.phase_z},
          int32_t{grid.margin}})
        value = trace::tick_fold(value, static_cast<uint32_t>(part));
    return value;
}

std::array<uint32_t, seat_parts.size()> part_digests(const Setup& match, uint8_t seat) {
    const auto& table = match.order_tables[seat];
    const auto& rows = match.picture_storage[seat];
    uint32_t wakes = 0;
    for (const auto& squad : match.order_stores[seat].helpers)
        wakes = trace::tick_fold(wakes, squad.wake_tick);
    return {
        static_cast<uint32_t>(table.order_countdown),
        static_cast<uint32_t>(table.after_countdown),
        static_cast<uint32_t>(table.ready_tick),
        static_cast<uint32_t>(table.cursor),
        wakes,
        fold_one(0, match.squads[seat]),
        list_digest(rows.base_weights),
        list_digest(rows.priorities),
        list_digest(rows.weight_percent),
        list_digest(rows.scores),
        list_digest(rows.limits),
        fold(list_digest(rows.weight_locked), std::span<const uint32_t>(rows.limit_locked)),
        grid_digest(rows.search.land_grid),
        grid_digest(rows.search.water_grid),
    };
}

SeatMark mark_seat(Setup& match, uint8_t seat) {
    SeatMark mark{};
    const auto& player = match.game.players[seat];
    if (player.units_end >= player.units_begin)
        for (uint32_t slot = player.units_begin; slot <= player.units_end; ++slot)
            mark.units.push_back(mark_of(match, match.env.units[slot]));
    mark.stream = match.clock.generator;
    mark.parts = part_digests(match, seat);
    return mark;
}

/// Copies as much of a text as fits into a name whose bytes are all zero.
void copy_text(char (&out)[16], const char* text) {
    const std::string_view said = text == nullptr ? "?" : text;
    std::copy_n(said.data(), std::min(said.size(), sizeof out - 1), out);
}

/// How many draws lead from one state of the stream to another.
int32_t count_draws(uint32_t from, uint32_t to) {
    constexpr uint32_t least_drawing_bound = 2;
    int32_t count = 0;
    while (from != to && count < most_draws) {
        static_cast<void>(oa::base::game_math::random_bounded(from, least_drawing_bound));
        ++count;
    }
    return count;
}

/// Logs what changed since the last section began, and keeps the new marks.
void log_changes(Setup& match, uint8_t seat, SeatMark& last, brains::CallLog& log) {
    SeatMark now = mark_seat(match, seat);
    const auto record = [&log](const char* name, uint16_t slot, uint32_t value) {
        LogEntry entry{};
        entry.kind = LogKind::record;
        copy_text(entry.name, name);
        entry.slot = slot;
        entry.value = value;
        brains::log_push(log, entry);
    };
    if (now.stream != last.stream) {
        LogEntry entry{};
        entry.kind = LogKind::draws;
        entry.count = count_draws(last.stream, now.stream);
        entry.state_after = now.stream;
        // The comparison reads the value, so that it covers the state.
        entry.value = now.stream;
        brains::log_push(log, entry);
    }
    const auto first = match.game.players[seat].units_begin;
    for (std::size_t index = 0; index < now.units.size(); ++index) {
        const auto& was = last.units[index];
        const auto& is = now.units[index];
        const auto slot = static_cast<uint16_t>(first + index);
        if (is.squad != was.squad) {
            LogEntry entry{};
            entry.kind = LogKind::assign;
            entry.slot = slot;
            entry.extra = static_cast<uint16_t>(is.squad);
            brains::log_push(log, entry);
        }
        if (is.orders != was.orders) {
            uint8_t behind = 0;
            each_order(match, match.env.units[slot], [&](const sim::orders::KingdomsOrder& order) {
                LogEntry entry{};
                entry.kind = LogKind::order;
                entry.slot = slot;
                copy_text(
                    entry.name, ui::console::sim_named_record_at(match.labels, order.kind).name
                );
                entry.extra = slot_of(
                    match,
                    order.target == 0 ? nullptr
                                      : match.pieces.hooks.unit_for_ref(&match, order.target)
                );
                entry.x = order.pos_x;
                entry.y = order.pos_y;
                entry.z = order.pos_z;
                entry.count = order.count;
                entry.value = static_cast<uint32_t>(order.extra);
                entry.flag = behind++;
                brains::log_push(log, entry);
            });
            record("orders", slot, is.orders);
        }
        for (uint32_t weapon = 0; weapon < weapon_slots; ++weapon) {
            if (is.targets[weapon] == was.targets[weapon])
                continue;
            LogEntry entry{};
            entry.kind = LogKind::target;
            entry.slot = slot;
            entry.flag = static_cast<uint8_t>(weapon);
            entry.extra = is.targets[weapon];
            brains::log_push(log, entry);
        }
        if (is.weapons != was.weapons)
            record("weapons", slot, is.weapons);
        if (is.flags != was.flags)
            record("flags", slot, is.flags);
        if (std::memcmp(&is.record, &was.record, sizeof is.record) != 0)
            record("unit", slot, fold_one(0, is.record));
    }
    for (std::size_t part = 0; part < seat_parts.size(); ++part)
        if (now.parts[part] != last.parts[part])
            record(seat_parts[part], 0, now.parts[part]);
    last = std::move(now);
}

/// Logs what the whole turn changed in the tables that every seat shares.
void log_tables(const Setup& match, const MatchCopy& before, brains::CallLog& log) {
    const std::array tables{
        std::pair{"units", unit_changes(match, before.units.held)},
        std::pair{"orders", change_digest(match.nodes, before.nodes)},
        std::pair{"goals", change_digest(match.goal_bytes, before.goal_bytes)},
        std::pair{"motions", change_digest(match.motions, before.motions)},
        std::pair{"paths", change_digest(match.paths, before.paths)},
        std::pair{"flyers", change_digest(match.local_flyers, before.local_flyers)},
    };
    for (const auto& [name, value] : tables) {
        if (value == 0)
            continue;
        LogEntry entry{};
        entry.kind = LogKind::record;
        copy_text(entry.name, name);
        entry.value = value;
        brains::log_push(log, entry);
    }
}

/// Logs every part of a seat's record as its set-up left it.
void log_seat(const Setup& match, uint8_t seat, brains::CallLog& log) {
    LogEntry section{};
    section.kind = LogKind::section;
    copy_text(section.name, opening_sections.back());
    brains::log_push(log, section);
    const auto parts = part_digests(match, seat);
    for (std::size_t part = 0; part < seat_parts.size(); ++part) {
        LogEntry entry{};
        entry.kind = LogKind::record;
        copy_text(entry.name, seat_parts[part]);
        entry.value = parts[part];
        brains::log_push(log, entry);
    }
}

/// One seat with a brain beside its player.
struct ShadowSeat {
    bool used{};
    /// The seat as each set-up left it, compared as one tick is.
    brains::ShadowTicks start{};
    brains::ShadowTicks ticks{};
};

} // namespace

struct BrainShadows {
    BrainShadowChoice choice{};
    std::unique_ptr<BrainMatch, BrainMatchDelete> brains{};
    std::array<ShadowSeat, OA_KINGDOMS_PLAYER_COUNT> seats{};
    MatchCopy copy{};
    /// The seat whose turn is being logged, or past the last seat for none.
    uint8_t playing{OA_KINGDOMS_PLAYER_COUNT};
    /// The log of the player whose turn it is.
    brains::CallLog* log{};
    SeatMark mark{};
};

void destroy_brain_shadows(BrainShadows* shadows) {
    delete shadows;
}

void try_in_match(match_calls::Setup& match, const std::function<void()>& trial) {
    const auto copy = std::make_unique<MatchCopy>();
    copy->take(match);
    const auto seats = match.brain_seats;
    const bool trial_before = std::exchange(match.trial_turn, true);
    trial();
    match.trial_turn = trial_before;
    match.brain_seats = seats;
    copy->put(match);
}

void open_brain_shadows(
    match_calls::Setup& match,
    BrainMatchSources sources,
    const BrainShadowChoice& choice,
    std::ostream& out
) {
    if (choice.brain.empty())
        return;
    match.brain_shadow.reset(new BrainShadows);
    auto& shadows = *match.brain_shadow;
    shadows.choice = choice;
    std::array<oa::ui::brain_picker::Choice, OA_KINGDOMS_PLAYER_COUNT> seats{};
    for (uint8_t seat = 0; seat < seats.size(); ++seat) {
        const auto& player = match.game.players[seat];
        if (player.occupied == 0 || player.status != sim::core::tick::seat_mode_remote ||
            brain_match_playing(match.brain_match.get(), seat))
            continue;
        seats[seat].brain = choice.brain;
        shadows.seats[seat].used = true;
    }
    sources.brain_match = {};
    sources.brain_levels = {};
    sources.battle = nullptr;
    sources.network = seats;
    sources.seating = BrainSeating::all;
    sources.classic_calls = true;
    for (uint8_t seat = 0; seat < seats.size(); ++seat)
        if (shadows.seats[seat].used)
            log_seat(match, seat, shadows.seats[seat].start.builtin_log);
    shadows.copy.take(match);
    std::string error;
    match.trial_turn = true;
    shadows.brains = open_brain_match(sources, out, error);
    match.trial_turn = false;
    for (uint8_t seat = 0; seat < seats.size(); ++seat) {
        auto& held = shadows.seats[seat];
        if (!held.used)
            continue;
        log_seat(match, seat, held.start.brain_log);
        held.start.names = opening_sections;
        held.start.mask = brains::shadow_section_mask("", opening_sections);
        held.ticks.names = sections;
        held.ticks.mask = brains::shadow_section_mask(choice.sections.c_str(), sections);
        if ((held.ticks.mask & brains::shadow_bit_start) != 0)
            brains::shadow_compare_tick(held.start, 0, seat);
    }
    shadows.copy.put(match);
    if (!shadows.brains)
        match.brain_shadow.reset();
}

void shadow_section(match_calls::Setup& match, const char* name) {
    auto* shadows = match.brain_shadow.get();
    if (shadows == nullptr || shadows->log == nullptr)
        return;
    log_changes(match, shadows->playing, shadows->mark, *shadows->log);
    LogEntry entry{};
    entry.kind = LogKind::section;
    copy_text(entry.name, name);
    brains::log_push(*shadows->log, entry);
}

void shadow_note(
    match_calls::Setup& match, const char* name, oa_ref32 unit, std::span<const uint8_t> bytes
) {
    auto* shadows = match.brain_shadow.get();
    if (shadows == nullptr || shadows->log == nullptr)
        return;
    LogEntry entry{};
    entry.kind = LogKind::record;
    copy_text(entry.name, name);
    entry.slot = static_cast<uint16_t>(unit == 0 ? 0 : unit - 1);
    entry.value = fold(0, bytes);
    brains::log_push(*shadows->log, entry);
}

void shadow_note_script(
    match_calls::Setup& match, oa_ref32 unit, const char* script, std::span<const int32_t> arguments
) {
    if (!match.brain_shadow)
        return;
    std::string bytes(script);
    bytes.append(reinterpret_cast<const char*>(arguments.data()), arguments.size_bytes());
    shadow_note(
        match, "script", unit, {reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}
    );
}

void shadow_turn_begins(match_calls::Setup& match, uint8_t seat) {
    auto* shadows = match.brain_shadow.get();
    if (shadows == nullptr || !shadows->seats.at(seat).used)
        return;
    auto& held = shadows->seats[seat];
    // The built-in player leaves a mission's passive seats alone.
    if (match.game.players[seat].units_live == 0 ||
        !brain_match_playing(shadows->brains.get(), seat) ||
        brain_match_playing(match.brain_match.get(), seat))
        return;
    brains::log_clear(held.ticks.builtin_log);
    brains::log_clear(held.ticks.brain_log);
    shadows->playing = seat;
    shadows->mark = mark_seat(match, seat);
    const SeatMark opening = shadows->mark;
    shadows->copy.take(match);
    shadows->log = &held.ticks.brain_log;
    match.trial_turn = true;
    brain_match_play(shadows->brains.get(), seat);
    match.trial_turn = false;
    log_changes(match, seat, shadows->mark, held.ticks.brain_log);
    log_tables(match, shadows->copy, held.ticks.brain_log);
    shadows->copy.put(match);
    shadows->mark = opening;
    shadows->log = &held.ticks.builtin_log;
    shadow_section(match, "muster");
}

void shadow_turn_ends(match_calls::Setup& match, uint8_t seat) {
    auto* shadows = match.brain_shadow.get();
    if (shadows == nullptr || shadows->log == nullptr || shadows->playing != seat)
        return;
    auto& held = shadows->seats[seat];
    log_changes(match, seat, shadows->mark, held.ticks.builtin_log);
    log_tables(match, shadows->copy, held.ticks.builtin_log);
    shadows->log = nullptr;
    shadows->playing = OA_KINGDOMS_PLAYER_COUNT;
    if (brain_match_playing(shadows->brains.get(), seat))
        brains::shadow_compare_tick(held.ticks, match.game.sim_tick, seat);
}

void report_brain_shadows(const match_calls::Setup& match, std::ostream& out) {
    const auto* shadows = match.brain_shadow.get();
    if (shadows == nullptr)
        return;
    for (uint8_t seat = 0; seat < shadows->seats.size(); ++seat) {
        const auto& held = shadows->seats[seat];
        if (!held.used)
            continue;
        brains::ShadowReport report{};
        report.start = (held.ticks.mask & brains::shadow_bit_start) == 0
                           ? brains::ShadowStart::not_compared
                       : held.start.differ_count == 0 ? brains::ShadowStart::same
                                                      : brains::ShadowStart::differs;
        const auto& text = held.start.frozen ? held.start.frozen_ticks[0] : held.start.ring[0];
        report.start_builtin = text.builtin;
        report.start_brain = text.brain;
        brains::shadow_report_ticks(held.ticks, report);
        const auto stop = brain_match_stopped(shadows->brains.get(), seat);
        report.stopped = stop.stopped;
        report.stopped_tick = stop.tick;
        report.message = stop.reason.c_str();
        report.costs = brain_match_costs(shadows->brains.get(), seat);
        oa::app::write_brain_shadow_report(out, seat, report, shadows->choice.logs);
    }
}

} // namespace oa::kingdoms::app
