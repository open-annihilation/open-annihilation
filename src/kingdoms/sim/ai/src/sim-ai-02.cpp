// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Computer seats and local squad commands.
#include "oa/kingdoms/sim/ai.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/rand15.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/sim/ai_shared.hpp"
#include "oa/sim/ai_shared/placement.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace oa::kingdoms::sim::ai::knowledge {
namespace {
namespace shared = oa::sim::ai_shared;

constexpr uint32_t excluded = 0x1000;
constexpr uint32_t hidden_enemy = 0x2000;
constexpr uint32_t marked_enemy = 0x100;
constexpr uint8_t active = 1;
constexpr uint8_t computer = 2;
constexpr int32_t squad_phase = 33;
constexpr int32_t retarget_phase = 35;
constexpr int32_t no_squad = -1;

/// Stops at the first required service or record the match did not supply.
template <class T>
T required(T pointer, const char* name) {
    if (!pointer)
        not_implemented(name);
    return pointer;
}

/// Tests whether a slot contributes to the seat's live units.
bool included(const KingdomsUnit& unit) {
    return (unit.flags & (OA_KINGDOMS_UNIT_ALIVE | excluded)) == OA_KINGDOMS_UNIT_ALIVE;
}

/// Counts zero and unordered amounts as complete.
bool complete(float left) {
    return left == 0.0F || std::isnan(left);
}

/// Resolves an occupied slot when it is visited. Running a squad may replace later slots.
orders::BuildSquad& squad(const orders::SquadLinks& links, oa_ref32 ref) {
    return *required(required(links.squad_at, "squad_at")(links.context, ref), "squad");
}

/// Visits slot numbers so that the current packed reference is always read by value.
constexpr auto squad_slots = [] {
    std::array<uint32_t, orders::squad_table_slot_count> slots{};
    for (uint32_t i = 0; i < slots.size(); ++i)
        slots[i] = i;
    return slots;
}();

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

void sim_reset_def_side_rows(
    map::SeatSearch& seat, std::span<const KingdomsUnitDef> definitions, DefinitionRows rows
) noexcept {
    const auto size = definitions.size();
    if (size > UINT32_MAX || rows.owned_counts.size() < size ||
        rows.finished_counts.size() < size || rows.base_weights.size() < size ||
        rows.weight_percent.size() < size || rows.weight_locked.size() < size ||
        rows.limits.size() < size || rows.limit_locked.size() < size)
        not_implemented("per-seat definition storage");
    shared::reset_tables(rows, static_cast<uint32_t>(size), [definitions](uint32_t index) {
        const auto& def = definitions[index];
        return std::pair{def.bmcode == 0, def.build_list_b != 0};
    });
    seat.pending = 0;
}

void sim_clear_flagged_squads(map::UnitWindow units, const orders::BuildQueueHooks& hooks) {
    constexpr uint32_t flagged = OA_KINGDOMS_UNIT_ALIVE | excluded;
    for (auto* unit = units.begin; unit && unit <= units.end; ++unit) {
        if ((unit->flags & flagged) == flagged &&
            unit->squad_index != static_cast<uint32_t>(no_squad))
            required(hooks.assign_squad, "sim_assign_unit_squad")(hooks.context, *unit, no_squad);
    }
}

void sim_pump_ai_callbacks(
    orders::BuildSquadTable& roster,
    KingdomsGame& game,
    map::UnitWindow units,
    uint32_t& random_state,
    const SeatHooks& hooks
) {
    constexpr uint32_t spread = 7;
    constexpr uint32_t minimum_delay = 3;
    const auto& links = hooks.orders.sites.links;
    const auto pace = roster.order_countdown;
    // The minimum signed value wraps to the largest positive countdown.
    int32_t countdown = static_cast<int32_t>(pace);
    if (countdown == INT32_MIN)
        countdown = INT32_MAX;
    roster.order_countdown = pace - 1;
    bool cleared = false;
    const auto due = [&](uint32_t slot) {
        const auto ref = roster.squads[slot];
        return ref && squad(links, ref).wake_tick <= game.sim_tick;
    };
    const auto reset = [&](orders::BuildSquadTable& table) {
        const uint32_t next =
            oa::base::game_math::random_bounded(random_state, spread) + minimum_delay;
        table.order_countdown = next;
        sim_clear_flagged_squads(units, hooks.orders);
        cleared = true;
        orders::sim_assign_opening_squads(
            table, game, units, hooks.mission_kind, hooks.formation_ready_tick, hooks.orders
        );
    };
    const auto run = [&](orders::BuildSquadTable& table, uint32_t slot) {
        if (!cleared) {
            sim_clear_flagged_squads(units, hooks.orders);
            cleared = true;
        }
        required(hooks.run_squad, "run_squad")(hooks.context, squad(links, table.squads[slot]));
    };
    shared::tick_orders(
        roster,
        squad_slots.data(),
        static_cast<uint32_t>(orders::squad_table_slot_count),
        countdown,
        due,
        reset,
        run
    );
}

void sim_step_ai_seat(
    orders::BuildSquadTable& roster,
    KingdomsGame& game,
    map::UnitWindow units,
    uint32_t& random_state,
    const SeatHooks& hooks
) {
    const auto& links = hooks.orders.sites.links;
    const auto& player =
        *required(required(links.seat_at, "seat_at")(links.context, roster.seat), "seat");
    const bool automated = player.occupied && player.status == computer;
    const uint8_t seat_index = player.index;
    const bool seated = seat_index < OA_KINGDOMS_PLAYER_COUNT && hooks.brain_seated != nullptr &&
                        hooks.brain_seated(hooks.context, seat_index);
    if (seated) {
        if (hooks.play_brain != nullptr)
            hooks.play_brain(hooks.context, seat_index);
    } else if (automated && player.units_live && hooks.enabled) {
        sim_pump_ai_callbacks(roster, game, units, random_state, hooks);
        if (game.phase_timer.phase_marks)
            core::phases::sim_accumulate_phase_cycles(game.phase_timer, squad_phase, hooks.clock);
    }
    orders::sim_retarget_finished_units(
        roster,
        game,
        units,
        hooks.units_per_player,
        automated,
        hooks.readiness,
        random_state,
        hooks.orders
    );
    if (game.phase_timer.phase_marks)
        core::phases::sim_accumulate_phase_cycles(game.phase_timer, retarget_phase, hooks.clock);
}

namespace {
/// Running coordinates are rounded to float after each addition and division.
struct Centre {
    float sum_x{};
    float sum_y{};
    float sum_z{};
    float weights{};
};

/// Reads the three world coordinates in 16.16.
struct Position {
    /// Returns the eastward coordinate.
    static int32_t x(const KingdomsUnit& unit) { return unit.pos_x; }

    /// Returns height.
    static int32_t y(const KingdomsUnit& unit) { return unit.pos_y; }

    /// Returns the southward coordinate.
    static int32_t z(const KingdomsUnit& unit) { return unit.pos_z; }
};

/// Adds one reference to the bounded list and updates the seat's count.
void append_unit(
    orders::NearbyUnitList& list, map::ListHead& head, KingdomsUnit& unit, const char* name
) {
    if (!list.units || list.count >= list.capacity)
        not_implemented(name);
    list.units[list.count++] = &unit;
    head.count = list.count;
}

/// Clears a count span in definition order.
struct Counts {
    /// Clears the live total before the first table.
    static void clear_extras(Knowledge& data) { data.seat.pending = 0; }

    /// Clears the definition's live count.
    static void clear_type(Knowledge& data, uint32_t index) { data.live[index] = 0; }
};

/// Both count columns store a signed word indexed by definition.
int32_t read_count(const KingdomsGame& game, std::span<const uint16_t> counts, uint16_t index) {
    if (index == 0 || index >= game.unit_def_count)
        return 0;
    return static_cast<int16_t>(counts[index]);
}
} // namespace

int32_t sim_def_side_count(const KingdomsGame& game, const Knowledge& data, uint16_t index) {
    return read_count(game, data.finished, index);
}

int32_t sim_live_type_count(const KingdomsGame& game, const Knowledge& data, uint32_t type) {
    return read_count(game, data.live, static_cast<uint16_t>(type));
}

int32_t sim_def_side_limit(const KingdomsGame& game, const Knowledge& data, uint16_t index) {
    if (index == 0 || index >= game.unit_def_count)
        return 0;
    return static_cast<int32_t>(data.limits[index]);
}

bool sim_below_type_limit(
    const KingdomsGame& game, const Knowledge& data, uint32_t type, int32_t count
) {
    const auto index = static_cast<uint16_t>(type);
    if (!index || index >= game.unit_def_count)
        return false;
    const auto limit = sim_def_side_limit(game, data, index);
    return limit == -1 || count < limit;
}

int32_t sim_seat_allows_type(
    const KingdomsGame& game,
    std::span<const Knowledge* const> seats,
    uint32_t seat,
    uint32_t type,
    int32_t count
) {
    const auto index = static_cast<uint8_t>(seat);
    if (index >= OA_KINGDOMS_PLAYER_COUNT || !game.players[index].units_live)
        return 1;
    if (index >= seats.size())
        not_implemented("seat limits");
    return sim_below_type_limit(game, *required(seats[index], "seat limits"), type, count);
}

void sim_bucket_live_units(Knowledge& data) {
    auto& picture = *required(data.picture, "seat picture");
    auto& seat = data.seat;
    picture.primary.count = seat.opened.count = 0;
    picture.third.count = seat.second.count = 0;
    picture.yard.count = seat.fourth.count = 0;
    picture.second.count = seat.third.count = 0;
    seat.after_narrow = 0;
    picture.second_list_flag = 0;
    Centre sums{};
    const auto& hooks = data.sight;
    const auto pool = data.pool_units;
    if (pool.begin && pool.begin < pool.end) {
        for (auto* u = pool.begin + 1; u <= pool.end; ++u) {
            if (!included(*u))
                continue;
            const auto& owner =
                *required(required(hooks.owner, "unit_owner")(hooks.context, *u), "unit owner");
            const auto visible =
                required(hooks.visible, "unit sight")(hooks.context, data.player, *u);
            if (!data.player.allied[owner.index]) {
                if (visible && !(u->flags & hidden_enemy))
                    append_unit(picture.primary, seat.opened, *u, "visible enemies");
                if (u->flags & marked_enemy)
                    append_unit(picture.second, seat.third, *u, "marked enemies");
                continue;
            }
            if (visible)
                append_unit(picture.third, seat.second, *u, "visible allies");
            if (owner.index != data.player.index || !included(*u) || !complete(u->build_remaining))
                continue;
            const auto& def = *required(
                required(hooks.definition, "unit_definition")(hooks.context, *u), "unit definition"
            );
            if (def.build_list_b)
                ++seat.after_narrow;
            constexpr uint32_t yard = OA_KINGDOMS_TRAIT_BUILDER | OA_KINGDOMS_TRAIT_AIRBASE;
            if ((def.trait_flags & yard) == yard && (u->activity & active))
                append_unit(picture.yard, seat.fourth, *u, "active airbases");
            if ((def.trait_flags & OA_KINGDOMS_TRAIT_TARGETING_UPGRADE) && (u->activity & active))
                picture.second_list_flag = 1;
            shared::add_to_centre<Centre, KingdomsUnit, Position>(
                sums, *u, data.weights[u->type_index]
            );
        }
    }
    picture.stored_dword = seat.after_narrow;
    seat.targeting_upgrade = picture.second_list_flag;
    int32_t x{}, y{}, z{};
    shared::settle_centre(x, y, z, sums, oa::base::game_math::truncate_low32);
    seat.bare_a[0] = x;
    seat.bare_a[1] = y;
    seat.bare_a[2] = z;
    picture.anchor = {x, y, z};
}

void sim_count_live_by_def(Knowledge& data) {
    shared::clear_counts<Knowledge, Counts>(data, static_cast<uint32_t>(data.live.size()));
    std::fill(data.finished.begin(), data.finished.end(), uint16_t{0});
    for (auto* u = data.owned.begin; u && u <= data.owned.end; ++u) {
        if (!included(*u))
            continue;
        ++data.seat.pending;
        ++data.live[u->type_index];
        if (complete(u->build_remaining))
            ++data.finished[u->type_index];
    }
    if (data.picture)
        data.picture->build_dword = data.seat.pending;
}

void sim_refresh_ai_counts(Knowledge& data, const KingdomsGame& game, uint32_t& random_state) {
    constexpr uint32_t interval = 7;
    constexpr uint32_t priority_period = 30;
    if (static_cast<uint32_t>(data.seat.before_patrol) + interval <= game.sim_tick) {
        sim_bucket_live_units(data);
        data.seat.before_patrol = static_cast<int32_t>(game.sim_tick);
        if (oa::base::game_math::random_bounded(random_state, priority_period) == 0)
            sim_write_build_priority(data, game, random_state);
    }
    sim_count_live_by_def(data);
}

namespace {

/// Resolves a unit type's weapon references through the match's table.
struct Armament {
    const KingdomsUnitDef& def;
    std::span<const KingdomsWeapon> weapons{};

    /// Tests the attack trait independently of the three weapon references.
    static bool can_attack(const Armament& a) noexcept {
        return (a.def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0;
    }

    /// Reads a slot by value, since the references need not be aligned.
    static oa_ref32 slot_ref(const Armament& a, int slot) noexcept {
        return slot == 0 ? a.def.weapon_1 : (slot == 1 ? a.def.weapon_2 : a.def.weapon_3);
    }

    /// Checks whether the slot contributes to the threat score.
    static bool weapon_present(const Armament& a, int slot) noexcept {
        return slot_ref(a, slot) != 0;
    }

    /// Reads the signed range of an occupied slot.
    static int32_t range(const Armament& a, int slot) noexcept {
        return a.weapons[slot_ref(a, slot)].range;
    }

    /// Reads the default damage before category adjustments.
    static int damage(const Armament& a, int slot) noexcept {
        return a.weapons[slot_ref(a, slot)].damage_default;
    }
};

/// Resizes a seat list to one byte per definition, keeping its existing prefix.
void size_priorities(map::ListHead& head, std::span<uint8_t> bytes, uint32_t count) {
    map::ByteWords store{
        bytes.data(), head.live == 0 ? 0 : head.count, static_cast<int32_t>(bytes.size())
    };
    map::util_resize_byte_vector(store, count, 0);
    head.count = store.count;
    if (store.count > 0)
        head.live = 1;
    const auto room = head.room;
    head.room = std::max(room, store.count);
}

/// Weighs completed builders against the seat's limit.
int32_t builder_bonus(int32_t owned, int32_t limit, bool scarce) noexcept {
    constexpr int32_t small_limit = 2;
    constexpr int32_t small_bonus = 15;
    constexpr int32_t scarce_small_divisor = 3;
    constexpr int32_t low_bonus = 6;
    constexpr int32_t middle_bonus = 10;
    constexpr int32_t high_bonus = 30;
    if (limit <= small_limit)
        return small_bonus / (scarce ? scarce_small_divisor : 1);
    const int32_t bonus =
        owned > limit / 2 ? low_bonus : (owned > limit / 4 ? middle_bonus : high_bonus);
    return scarce ? bonus / 2 : bonus;
}

/// Draws a penalty for expensive types. Each deduction reduces the next draw's ceiling.
int32_t cost_penalty(
    uint32_t& state, int32_t priority, float cost, uint16_t unit_limit, bool builder
) noexcept {
    constexpr float cheap_cost = 500.0F;
    constexpr float cost_scale = 0.01F;
    constexpr uint32_t small_start = 10;
    constexpr uint32_t small_range = 30;
    constexpr uint32_t medium_start = 40;
    constexpr uint32_t medium_range = 40;
    constexpr uint32_t large_start = 80;
    constexpr uint32_t large_range = 80;
    if (!(cost > cheap_cost))
        return 0;
    const auto cost_bound =
        oa::base::game_math::truncate_low32((static_cast<double>(cost) - cheap_cost) * cost_scale);
    using oa::base::game_math::random_bounded;
    int32_t penalty = 0;
    const auto draw = [&]() {
        const int32_t bound = std::min(priority - penalty, cost_bound);
        return static_cast<int32_t>(random_bounded(state, static_cast<uint32_t>(bound)));
    };
    if (unit_limit < small_start + random_bounded(state, small_range)) {
        penalty += draw();
        penalty += draw();
        if (!builder)
            penalty += draw();
    } else if (unit_limit < medium_start + random_bounded(state, medium_range)) {
        penalty += draw();
        if (!builder)
            penalty += draw();
    } else if (unit_limit < large_start + random_bounded(state, large_range)) {
        penalty = draw() / 2;
    }
    return penalty;
}

} // namespace

int8_t sim_score_weapon_defs(const KingdomsUnitDef& def, std::span<const KingdomsWeapon> weapons) {
    return static_cast<int8_t>(
        oa::sim::ai_shared::threat_score<Armament, Armament>({def, weapons})
    );
}

int32_t sim_bump_weapon_score(const KingdomsUnitDef& def, std::span<const KingdomsWeapon> weapons) {
    constexpr int32_t base_score = 1;
    return oa::sim::ai_shared::classification(base_score, sim_score_weapon_defs(def, weapons));
}

void sim_write_build_priority(Knowledge& data, const KingdomsGame& game, uint32_t& random_state) {
    constexpr double pool_minimum = 0.01;
    constexpr float empty_ratio = 0.01F;
    constexpr float yard_cutoff = 0.3F;
    constexpr int32_t yard_bonus = 30;
    constexpr int32_t armed_base = 21;
    constexpr int32_t unarmed_base = 1;
    const auto count = static_cast<uint32_t>(game.unit_def_count);
    size_priorities(data.seat.spare, data.scores, count);
    size_priorities(data.seat.narrow, data.priorities, count);
    const auto& pool = *required(data.pool, "player mogrium pool");
    const auto& hooks = data.priority;
    const float produced =
        static_cast<float>(required(hooks.produced, "mogrium production")(hooks.context, pool));
    const double balance =
        produced - required(hooks.requested, "mogrium requests")(hooks.context, pool);
    const float ratio = pool.cap > pool_minimum
                            ? static_cast<float>(static_cast<double>(pool.level) / pool.cap)
                            : 0.0F;
    const bool scarce =
        !(balance >= -pool_minimum) || (balance < pool_minimum && !(pool.level >= pool_minimum));
    for (uint32_t i = 1; i < count; ++i) {
        const auto& def = data.definitions[static_cast<uint16_t>(i)];
        data.scores[i] = static_cast<uint8_t>(sim_bump_weapon_score(def, data.weapons));
        const auto owned = static_cast<int16_t>(data.live[i]);
        const auto finished = static_cast<int16_t>(data.finished[i]);
        const bool builder = (def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0;
        const bool yard = (def.capability_flags & OA_KINGDOMS_CAP_YARD_SOLID) != 0;
        oa::sim::ai_shared::PriorityTerms terms{};
        terms.can_attack = (def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0;
        if (builder && owned == finished)
            terms.bonus = builder_bonus(owned, static_cast<int32_t>(data.limits[i]), scarce);
        if (yard && !(ratio >= empty_ratio))
            terms.bonus += yard_bonus;
        if (yard && !(ratio >= yard_cutoff))
            terms.bonus += yard_bonus;
        // The draws use the full value before ownership, water and the final cap.
        const auto priority = (terms.can_attack ? armed_base : unarmed_base) + terms.bonus;
        terms.bonus -=
            cost_penalty(random_state, priority, def.build_cost, data.player.unit_limit, builder);
        terms.owned = owned;
        terms.in_water = def.min_water_depth >= 0;
        terms.suppress = (def.trait_flags & OA_KINGDOMS_TRAIT_FEATURE) != 0 ||
                         (yard && (ratio >= yard_cutoff || !scarce || owned > finished));
        data.priorities[i] = oa::sim::ai_shared::build_priority(terms);
    }
}

namespace {
constexpr uint32_t word_token = 256;
constexpr uint32_t number_token = 257;
constexpr uint32_t invalid_token = 258;

/// Recognizes the six space characters in the profile alphabet.
bool space(uint8_t c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

/// Tests for a decimal digit independently of the host locale.
bool digit(uint8_t c) {
    return c >= '0' && c <= '9';
}

/// Tests for letters and digits, the characters allowed within words.
bool word_char(uint8_t c) {
    return digit(c) || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

/// Scans one token. Punctuation and end of text leave the previous word intact.
uint32_t scan(AiReader& reader, std::span<const uint8_t> text) {
    const auto current = [&]() -> uint8_t {
        const auto index = reader.cursor - reader.start;
        return index < text.size() ? text[index] : 0;
    };
    while (reader.cursor != reader.end && space(current()))
        ++reader.cursor;
    const auto first = current();
    if (reader.cursor == reader.end || !first)
        return 0;
    if (first >= '!' && first <= '~' && !word_char(first)) {
        ++reader.cursor;
        return first;
    }
    const bool numeric = digit(first);
    constexpr size_t last = sizeof reader.word - 1;
    size_t length = 0;
    while (length < last) {
        const auto c = current();
        if (numeric ? (!digit(c) && c != '.') : (reader.cursor == reader.end || !word_char(c)))
            break;
        reader.word[length++] = static_cast<char>(c);
        ++reader.cursor;
    }
    reader.word[length] = 0;
    if (numeric)
        return number_token;
    return length && length != last ? word_token : invalid_token;
}
} // namespace

void sim_init_ai_reader(AiReader& reader, oa_ref32 start, uint32_t length) {
    reader.start = start;
    reader.cursor = start;
    reader.end = start + length;
    reader.error = 0;
    reader.cached = 0;
    reader.token = invalid_token;
    reader.word[0] = 0;
}

uint32_t sim_read_ai_token(AiReader& reader, std::span<const uint8_t> text) {
    if (reader.error)
        return invalid_token;
    if (reader.cached)
        reader.cached = 0;
    else
        reader.token = scan(reader, text);
    return reader.token;
}

void sim_report_ai_parse_error(
    AiReader& reader, const KingdomsGame& game, const char* message, const ProfileHooks& hooks
) {
    if (!reader.error) {
        constexpr int32_t profile_slot = 6;
        constexpr size_t diagnostic_size = 256;
        const char* path = required(hooks.mission_string, "sim_mission_string")(
            hooks.context, game.mission, profile_slot
        );
        char diagnostic[diagnostic_size]{};
        std::snprintf(
            diagnostic,
            sizeof diagnostic,
            "parse error reading AI profile %s\n%s\nlast string =",
            path ? path : "(null)",
            message
        );
    }
    reader.error = 1;
}

int32_t sim_read_ai_int(
    AiReader& reader,
    std::span<const uint8_t> text,
    const KingdomsGame& game,
    const ProfileHooks& hooks
) {
    if (sim_read_ai_token(reader, text) != number_token) {
        sim_report_ai_parse_error(reader, game, "expecting int", hooks);
        return 0;
    }
    const char* p = reader.word;
    while (space(static_cast<uint8_t>(*p)))
        ++p;
    const bool negative = *p == '-';
    if (negative || *p == '+')
        ++p;
    constexpr uint32_t radix = 10;
    uint32_t value = 0;
    while (digit(static_cast<uint8_t>(*p))) {
        value = value * radix + static_cast<uint32_t>(*p - '0');
        ++p;
    }
    return static_cast<int32_t>(negative ? 0u - value : value);
}

namespace {

/// Formats the language table's one string field in the space available for a seat label.
/// A zero flag pads on the left with zeroes. Unfinished fields add no characters.
void format_name(std::span<char> label, std::string_view pattern, std::string_view value) {
    auto out = label.first(label.size() - 1);
    const auto pad = [&](size_t count, char fill) {
        const auto size = std::min(count, out.size());
        std::fill_n(out.begin(), size, fill);
        out = out.subspan(size);
    };
    const auto number = [&] {
        size_t n = 0;
        // Once the padding alone fills the label, higher widths have the same effect.
        const auto bound = label.size() + value.size();
        constexpr size_t radix = 10;
        while (!pattern.empty() && digit(static_cast<uint8_t>(pattern.front()))) {
            n = std::min(bound, n * radix + static_cast<size_t>(pattern.front() - '0'));
            pattern.remove_prefix(1);
        }
        return n;
    };
    while (!pattern.empty() && !out.empty()) {
        if (!pattern.starts_with('%')) {
            out.front() = pattern.front();
            out = out.subspan(1);
            pattern.remove_prefix(1);
            continue;
        }
        pattern.remove_prefix(1);
        bool left = false;
        bool zero = false;
        while (pattern.find_first_of("-+ #0") == 0) {
            left |= pattern.front() == '-';
            zero |= pattern.front() == '0';
            pattern.remove_prefix(1);
        }
        const auto width = number();
        auto text = value;
        if (pattern.starts_with('.')) {
            pattern.remove_prefix(1);
            text = value.substr(0, number());
        }
        if (pattern.starts_with('h'))
            pattern.remove_prefix(1);
        if (pattern.empty())
            break;
        const auto specifier = pattern.front();
        pattern.remove_prefix(1);
        if (specifier != 's') {
            out.front() = specifier;
            out = out.subspan(1);
            continue;
        }
        const auto padding = width > text.size() ? width - text.size() : 0;
        if (!left)
            pad(padding, zero ? '0' : ' ');
        const auto used = text.copy(out.data(), out.size());
        out = out.subspan(used);
        if (left)
            pad(padding, ' ');
    }
    label[label.size() - 1 - out.size()] = 0;
}

/// Stops a load whose owner has not reserved enough name slots or text blocks.
[[noreturn]] void name_list_full() {
    std::fputs("AI_NAMES list full\n", stderr);
    std::abort();
}

} // namespace

void sim_load_ai_names(
    AiNameList& list, AiNameStore store, uint32_t& seed, const AiNameHooks& hooks
) {
    constexpr uint32_t slot_bytes = sizeof(KingdomsStringObject);
    const uint32_t old_count = (list.end - list.begin) / slot_bytes;
    if (old_count > store.slots.size())
        name_list_full();
    for (auto& slot : store.slots.first(old_count)) {
        slot.characters = 0;
        slot.length = 0;
        slot.capacity = 0;
    }
    list.end = list.begin;

    constexpr uint32_t path_bytes = 256;
    char path[path_bytes]{};
    data::tdf::reader::DefinitionDocument document{};
    const char* variant = required(hooks.variant, "definition_variant")(hooks.context);
    required(hooks.build_path, "vfs_build_variant_path")(
        hooks.context, variant, std::span<char>{path, path_bytes}, "GameData", "AINames", "tdf"
    );
    constexpr uint32_t archived = 0;
    if (data::tdf::reader::open_path(document, path, archived, hooks.file) &&
        required(hooks.section, "select_section")(hooks.context, document, "AI_NAMES")) {
        constexpr uint32_t key_bytes = 32;
        constexpr uint32_t value_bytes = 13;
        constexpr uint32_t label_bytes = 16;
        uint32_t count = 0;
        uint32_t texts = 0;
        for (uint32_t i = 0;; ++i) {
            char key[key_bytes]{};
            char value[value_bytes]{};
            std::snprintf(key, sizeof key, "Name%d", static_cast<int32_t>(i));
            if (!required(hooks.read_text, "read_text")(
                    hooks.context, document, value, key, sizeof value, ""
                ))
                break;
            if (!*value)
                continue;
            const char* pattern =
                required(hooks.lookup, "lookup_sorted_string")(hooks.context, "AI_NAME");
            char label[label_bytes]{};
            format_name(label, pattern, value);
            if (count >= store.slots.size() || list.end == list.limit)
                name_list_full();
            auto& slot = store.slots[count++];
            slot = {};
            if (*label) {
                if (texts >= store.text.size())
                    name_list_full();
                auto& block = store.text[texts];
                block.shares = 0;
                const auto length = std::strlen(label);
                std::memcpy(block.text, label, length + 1);
                slot.characters =
                    store.text_begin +
                    static_cast<uint32_t>(texts * sizeof(AiNameText) + offsetof(AiNameText, text));
                slot.length = static_cast<uint32_t>(length);
                slot.capacity = sizeof block.text - 1;
                ++texts;
            }
            list.end += slot_bytes;
        }
        for (uint32_t i = 1; i < count; ++i) {
            constexpr uint32_t draw_bits = 15;
            constexpr uint32_t draw_mask = oa::base::rand15::kRand15Max;
            uint32_t draw = static_cast<uint32_t>(oa::base::rand15::rand15_step(&seed));
            for (uint32_t range = draw_mask; range < i; range = (range << draw_bits) | draw_mask)
                draw = (draw << draw_bits) | draw_mask;
            std::swap(store.slots[i], store.slots[draw % i]);
        }
        list.cursor = list.begin;
    }
    required(hooks.release, "release_document")(hooks.context, document);
}

void sim_number_ai_seats(KingdomsGame& game) {
    constexpr uint8_t computer_status = 2;
    int ordinal = 1;
    for (int i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        auto& seat = game.players[i];
        if (seat.occupied && seat.status == computer_status) {
            std::memset(seat.name, 0, sizeof seat.name);
            std::snprintf(seat.name, sizeof seat.name, "AI %d", ordinal++);
        }
    }
}

namespace {

constexpr int32_t squad_number_token = 1;
constexpr int32_t squad_option_token = 2;
constexpr int32_t squad_sound_priority = 7;
constexpr int32_t squad_sound_volume = 127;

/// Retrieves a numbered squad with or without clearing the rest of the selection.
void retrieve_squad(void* console, const SquadCommandHooks& hooks, int32_t additive) {
    const auto slot = required(hooks.token_int, "console_get_token_int")(
        hooks.context, console, squad_number_token, 0
    );
    if (slot < 1 || slot >= seat_squad_count)
        return;
    required(hooks.recall_squad, "recall_squad")(hooks.context, slot, additive);
    required(hooks.play_named_sound, "audio_play_named_sound")(
        hooks.context, "SelectSquad", squad_sound_priority, 0, squad_sound_volume
    );
}

} // namespace

void sim_command_create_squad(void* console, KingdomsGame& game, const SquadCommandHooks& hooks) {
    const auto slot = required(hooks.token_int, "console_get_token_int")(
        hooks.context, console, squad_number_token, 0
    );
    if (slot < 1 || slot >= seat_squad_count)
        return;
    const auto* option = required(hooks.token_text, "console_get_token")(
        hooks.context, console, squad_option_token, ""
    );
    const bool formation = *option == 'f' || *option == 'F';
    required(hooks.set_formation, "set_formation")(
        hooks.context, game.players[game.local_seat], slot, formation
    );
    required(hooks.assign_selection, "assign_selection")(hooks.context, slot);
    required(hooks.play_named_sound, "audio_play_named_sound")(
        hooks.context, "CreateSquad", squad_sound_priority, 0, squad_sound_volume
    );
}

void sim_command_select_squad(void* console, const SquadCommandHooks& hooks) {
    retrieve_squad(console, hooks, 0);
}

void sim_command_add_squad(void* console, const SquadCommandHooks& hooks) {
    retrieve_squad(console, hooks, 1);
}

void sim_alloc_squads(
    KingdomsPlayer& player,
    oa_ref32 seat,
    oa_ref32 base,
    std::span<orders::SquadState, seat_squad_count> slots
) {
    player.squads = base;
    uint32_t offset = 0;
    for (int32_t slot = 0; slot < seat_squad_count; ++slot) {
        if (player.squads + offset != 0) {
            squads::sim_init_squad_record(slots[static_cast<uint32_t>(slot)], seat, slot);
        }
        offset += sizeof(orders::SquadState);
    }
}

} // namespace oa::kingdoms::sim::ai::knowledge
