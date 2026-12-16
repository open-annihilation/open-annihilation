// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Selecting, marking and grouping units over a record the caller supplies.
// The record's size is the stride. The caller names each field, the selected
// bit, how many type ids the bit set holds, and which units may be chosen.
#pragma once

#include <cstdint>

namespace oa::sim::selection_shared {

/// Words of a type-bit set and how many type ids it holds.
///
/// The caller owns the words and clears them before gathering types. A null
/// word pointer sets and matches nothing.
struct TypeBits {
    uint32_t* words{};
    uint32_t bits{};
};

/// Inclusive screen rectangle of a drag, in pixels.
struct ScreenBox {
    int32_t min_x{};
    int32_t max_x{};
    int32_t min_y{};
    int32_t max_y{};
};

/// Walks the unit array in slot order, projecting model bounds with the
/// camera origin already adjusted for the game's screen margins.
///
/// @param units first unit in the range
/// @param count number of records to examine
/// @param view inclusive clip in screen pixels
/// @param camera_x world column at screen column zero
/// @param camera_y world row at screen row zero
/// @param visible tests the live unit, its projected box and ownership or sight
/// @param append receives each visible record and its output index
/// @return total number visible, including any beyond the output capacity
template <class Unit, class Rect, class Visible, class Append>
[[nodiscard]] int32_t collect_visible_units(
    const Unit* units,
    uint32_t count,
    const Rect& view,
    int32_t camera_x,
    int32_t camera_y,
    Visible visible,
    Append append
) {
    const auto screen = [](int32_t value, int32_t camera) {
        return static_cast<int32_t>(static_cast<uint32_t>(value) - static_cast<uint32_t>(camera));
    };
    // The lower edge extends to the ground when a model floats above it.
    const auto inside = [&](int32_t x,
                            int32_t y,
                            int32_t z,
                            int32_t min_x,
                            int32_t min_y,
                            int32_t min_z,
                            int32_t max_x,
                            int32_t max_y,
                            int32_t max_z,
                            const auto* ground) {
        int32_t bottom = min_y + y;
        if (ground && bottom > ground->height)
            bottom = ground->height;
        return screen(x + min_x, camera_x) <= view.x2 && screen(x + max_x, camera_x) >= view.x1 &&
               screen(z + min_z - ((max_y + y) >> 1), camera_y) <= view.y2 &&
               screen(z + max_z - (bottom >> 1), camera_y) >= view.y1;
    };
    int32_t total = 0;
    for (uint32_t slot = 0; slot < count; ++slot) {
        const auto& unit = units[slot];
        if (visible(unit, inside))
            append(unit, static_cast<uint32_t>(total++));
    }
    return total;
}

/// What a box or click selection changed.
///
/// @tparam Unit the caller's unit record
template <class Unit>
struct PickResult {
    bool changed{};     ///< a unit inside the test had its selected bit written
    int32_t selected{}; ///< units that carry the selected bit afterwards
    const Unit* last{}; ///< the last of those in walk order, or null
};

/// What recalling a squad changed, and where those units sit on the map.
///
/// @tparam Unit the caller's unit record
template <class Unit>
struct SquadRecall {
    bool already{};     ///< the selection was already exactly the squad's chosen units
    int32_t selected{}; ///< chosen units that ended selected
    int32_t sum_x{};    ///< sum of those units' whole map x
    int32_t sum_z{};    ///< sum of those units' whole map z
    int32_t members{};  ///< how many units were summed
};

/// Tests whether an id is among the first entries of a list.
///
/// A null list or a count of zero or less matches nothing. The walk stops at
/// the count and at the capacity, whichever is smaller.
///
/// @param ids listed unit ids, or null
/// @param count entries in use; zero or less matches nothing
/// @param capacity entries the buffer holds
/// @param id unit id to look for
/// @return true when the id is listed
[[nodiscard]] inline bool
id_listed(const uint16_t* ids, int32_t count, uint32_t capacity, uint16_t id) noexcept {
    if (ids == nullptr || count <= 0)
        return false;
    const auto limit = static_cast<uint32_t>(count);
    for (uint32_t i = 0; i < limit && i < capacity; ++i)
        if (ids[i] == id)
            return true;
    return false;
}

/// Sets the bit of one type id.
///
/// A null word pointer, or a type id at or past `bits.bits`, changes nothing.
///
/// @param[in,out] bits the caller's type-bit words and how many type ids they hold
/// @param type_id type id, used as a bit index
inline void type_bit_set(TypeBits& bits, uint32_t type_id) noexcept {
    if (bits.words == nullptr || type_id >= bits.bits)
        return;
    bits.words[type_id >> 5] |= 1u << (type_id & 31u);
}

/// Tests the bit of one type id.
///
/// A null word pointer, or a type id at or past `bits.bits`, does not match.
///
/// @param bits the caller's type-bit words and how many type ids they hold
/// @param type_id type id, used as a bit index
/// @return true when that type's bit is set
[[nodiscard]] inline bool type_bit_test(const TypeBits& bits, uint32_t type_id) noexcept {
    if (bits.words == nullptr || type_id >= bits.bits)
        return false;
    return (bits.words[type_id >> 5] >> (type_id & 31u) & 1u) != 0;
}

/// Clears flag bits on the units a caller keeps.
///
/// `Unit` is one record. `Access` reads and writes its flags through `flags`
/// and `set_flags`. The stride is `sizeof(Unit)`.
///
/// @tparam Unit the caller's unit record
/// @tparam Access static `flags` and `set_flags` for that record
/// @tparam Keep returns true when this unit's bits are cleared
/// @param[in,out] units unit records, one per slot
/// @param count records to visit
/// @param clear_mask bits to drop
/// @param keep whether this unit is visited
template <class Unit, class Access, class Keep>
void clear_flag_bits(Unit* units, uint32_t count, uint32_t clear_mask, Keep keep) noexcept {
    for (uint32_t i = 0; i < count; ++i) {
        if (!keep(units[i]))
            continue;
        Access::set_flags(units[i], Access::flags(units[i]) & ~clear_mask);
    }
}

/// Counts the units a caller accepts.
///
/// @tparam Unit the caller's unit record
/// @tparam Pred returns true when this unit counts
/// @param units unit records
/// @param count records to visit
/// @param pred whether this unit counts
/// @return how many were accepted
template <class Unit, class Pred>
[[nodiscard]] int32_t count_where(const Unit* units, uint32_t count, Pred pred) noexcept {
    int32_t found = 0;
    for (uint32_t i = 0; i < count; ++i)
        if (pred(units[i]))
            ++found;
    return found;
}

/// Reports whether any unit is one a caller accepts, and stops at the first.
///
/// @tparam Unit the caller's unit record
/// @tparam Pred returns true when this unit is the one looked for
/// @param units unit records
/// @param count records to visit
/// @param pred whether this unit is the one looked for
/// @return true when one is accepted
template <class Unit, class Pred>
[[nodiscard]] bool any_where(const Unit* units, uint32_t count, Pred pred) noexcept {
    for (uint32_t i = 0; i < count; ++i)
        if (pred(units[i]))
            return true;
    return false;
}

/// Selects units whose type matches a gathered unit.
///
/// The first walk sets a bit for each unit `gather` accepts, indexed by
/// `Access::type_id`. A type id at or past the bit count is ignored. The
/// second walk sets `selected_bit` on each unit that is selectable, whose
/// type bit is set, and that `shown` accepts. Units that are not chosen are
/// left as they are. The caller clears the words first.
///
/// @tparam Unit the caller's unit record
/// @tparam Access static `type_id`, `flags` and `set_flags` for that record
/// @tparam Gather returns true when this unit contributes its type
/// @tparam Selectable returns true when this unit may be selected
/// @tparam Shown returns true when this unit is on screen, or always
/// @param[in,out] units the player's units
/// @param count units in the player's range
/// @param bits type-bit words and how many type ids they hold
/// @param selected_bit flag bit set on a chosen unit
/// @param gather whether this unit contributes its type
/// @param selectable whether this unit may be selected
/// @param shown whether this unit is shown
template <class Unit, class Access, class Gather, class Selectable, class Shown>
void select_matching(
    Unit* units,
    uint32_t count,
    TypeBits bits,
    uint32_t selected_bit,
    Gather gather,
    Selectable selectable,
    Shown shown
) noexcept {
    for (uint32_t i = 0; i < count; ++i)
        if (gather(units[i]))
            type_bit_set(bits, Access::type_id(units[i]));
    for (uint32_t i = 0; i < count; ++i) {
        if (selectable(units[i]) && shown(units[i]) &&
            type_bit_test(bits, Access::type_id(units[i])))
            Access::set_flags(units[i], Access::flags(units[i]) | selected_bit);
    }
}

/// Selects units by a type mask.
///
/// A selectable unit whose type bit is set and that `shown` accepts gains
/// `selected_bit`. When `additive` is false, every other selectable unit
/// loses it. A unit that is not selectable is left as it is. A type id at
/// or past the bit count is not in the mask.
///
/// @tparam Unit the caller's unit record
/// @tparam Access static `type_id`, `flags` and `set_flags` for that record
/// @tparam Selectable returns true when this unit may be selected
/// @tparam Shown returns true when this unit is on screen, or always
/// @param[in,out] units the player's units
/// @param count units in the player's range
/// @param bits type-bit words and how many type ids they hold
/// @param additive true adds to the selection; false also clears the rest
/// @param selected_bit flag bit set on a chosen unit
/// @param selectable whether this unit may be selected
/// @param shown whether this unit is shown
template <class Unit, class Access, class Selectable, class Shown>
void apply_type_mask(
    Unit* units,
    uint32_t count,
    const TypeBits& bits,
    bool additive,
    uint32_t selected_bit,
    Selectable selectable,
    Shown shown
) noexcept {
    for (uint32_t i = 0; i < count; ++i) {
        if (!selectable(units[i]))
            continue;
        if (shown(units[i]) && type_bit_test(bits, Access::type_id(units[i])))
            Access::set_flags(units[i], Access::flags(units[i]) | selected_bit);
        else if (!additive)
            Access::set_flags(units[i], Access::flags(units[i]) & ~selected_bit);
    }
}

/// Sets the selected bit on listed units a caller accepts.
///
/// A count of zero or less selects nothing. The walk stops at the count and
/// at the capacity. A missing unit is skipped.
///
/// @tparam Unit the caller's unit record
/// @tparam Access static `flags` and `set_flags` for that record
/// @tparam Find returns the unit an id names, or null
/// @tparam Accept returns true when this unit may be selected
/// @param ids listed unit ids
/// @param count entries in use; zero or less selects nothing
/// @param capacity entries the buffer holds
/// @param selected_bit flag bit set on an accepted unit
/// @param find the unit an id names, or null
/// @param accept whether this unit may be selected
/// @return how many units were accepted
template <class Unit, class Access, class Find, class Accept>
int32_t select_listed(
    const uint16_t* ids,
    int32_t count,
    uint32_t capacity,
    uint32_t selected_bit,
    Find find,
    Accept accept
) noexcept {
    if (count <= 0)
        return 0;
    int32_t selected = 0;
    for (int32_t i = 0; i < count && static_cast<uint32_t>(i) < capacity; ++i) {
        Unit* unit = find(ids[i]);
        if (unit == nullptr || !accept(*unit))
            continue;
        Access::set_flags(*unit, Access::flags(*unit) | selected_bit);
        ++selected;
    }
    return selected;
}

/// Returns the next selected unit after a start id, wrapping the id range.
///
/// Searching forward walks from the id after the start through the last id,
/// then from the first id through the start. Searching backward walks the
/// other way. The search ends on the start id. `find` returns the unit when
/// that id is selected, and null otherwise.
///
/// @tparam Unit the caller's unit record
/// @tparam Find returns the selected unit of an id, or null
/// @param first first id of the player's range
/// @param last last id of the player's range
/// @param start id to start after; already clamped into the range
/// @param backward true searches before the start
/// @param find the selected unit of an id, or null
/// @return the unit, or null when none is selected
template <class Unit, class Find>
[[nodiscard]] Unit*
next_selected(uint16_t first, uint16_t last, uint16_t start, bool backward, Find find) noexcept {
    if (!backward) {
        for (uint16_t id = start; id != last;)
            if (Unit* unit = find(++id))
                return unit;
        for (uint16_t id = first;; ++id) {
            if (Unit* unit = find(id))
                return unit;
            if (id == start)
                break;
        }
    } else {
        for (uint16_t id = start; id != first;)
            if (Unit* unit = find(--id))
                return unit;
        for (uint16_t id = last;; --id) {
            if (Unit* unit = find(id))
                return unit;
            if (id == start)
                break;
        }
    }
    return nullptr;
}

/// Marks listed units a caller accepts as visited.
///
/// `count` is already unsigned: a caller that casts a negative count visits
/// a huge range, bounded by the capacity. An accepted unit loses `skip_bit`
/// and gains `visited_bit`.
///
/// @tparam Unit the caller's unit record
/// @tparam Access static `flags` and `set_flags` for that record
/// @tparam Find returns the unit an id names, or null
/// @tparam Accept returns true when this unit is marked
/// @param ids listed unit ids
/// @param count entries in use, already unsigned
/// @param capacity entries the buffer holds
/// @param skip_bit flag bit cleared on an accepted unit
/// @param visited_bit flag bit set on an accepted unit
/// @param find the unit an id names, or null
/// @param accept whether this unit is marked
template <class Unit, class Access, class Find, class Accept>
void mark_listed(
    const uint16_t* ids,
    uint32_t count,
    uint32_t capacity,
    uint32_t skip_bit,
    uint32_t visited_bit,
    Find find,
    Accept accept
) noexcept {
    for (uint32_t i = 0; i < count && i < capacity; ++i) {
        Unit* unit = find(ids[i]);
        if (unit != nullptr && accept(*unit))
            Access::set_flags(*unit, (Access::flags(*unit) & ~skip_bit) | visited_bit);
    }
}

/// Moves selected units into a squad and drops the squad's other members.
///
/// A unit `present` rejects is left alone. A present selected unit joins
/// `squad`. A present unselected unit that already belongs to `squad` joins
/// squad 0. `set_squad` writes the membership.
///
/// @tparam Unit the caller's unit record
/// @tparam Access static `flags` and `squad` for that record
/// @tparam Present returns true when this unit is in play
/// @tparam SetSquad writes one unit's squad number
/// @param[in,out] units the player's units
/// @param count units in the player's range
/// @param squad squad number the selected units join
/// @param selected_bit flag bit of a selected unit
/// @param present whether this unit is in play
/// @param set_squad writes one unit's squad number
template <class Unit, class Access, class Present, class SetSquad>
void assign_squad(
    Unit* units,
    uint32_t count,
    int32_t squad,
    uint32_t selected_bit,
    Present present,
    SetSquad set_squad
) noexcept {
    for (uint32_t i = 0; i < count; ++i) {
        if (!present(units[i]))
            continue;
        if ((Access::flags(units[i]) & selected_bit) != 0)
            set_squad(units[i], squad);
        else if (Access::squad(units[i]) == squad)
            set_squad(units[i], 0);
    }
}

/// Selects a squad's units, and sums the map position of the ones that belong.
///
/// The first walk decides whether the selection is already exactly the chosen
/// members. A chosen member is selectable, belongs to `squad`, and is not one
/// `skip_member` rejects. A selectable unit whose selected bit disagrees is
/// enough to say the selection was not already that squad. Chosen members add
/// their whole map x and z. The second walk selects the chosen members, clears
/// a skipped member of the squad, and, unless `additive`, clears every
/// selectable unit outside the squad.
///
/// @tparam Unit the caller's unit record
/// @tparam Access static `flags`, `set_flags`, `squad`, `map_x` and `map_z`
/// @tparam Selectable returns true when this unit may be selected
/// @tparam Skip returns true when this squad member is left out
/// @param[in,out] units the player's units
/// @param count units in the player's range
/// @param squad squad number
/// @param additive true keeps units outside the squad selected
/// @param selected_bit flag bit of a selected unit
/// @param selectable whether this unit may be selected
/// @param skip_member whether this squad member is left out
/// @return whether the selection already matched, how many ended selected, and the map sums
template <class Unit, class Access, class Selectable, class Skip>
[[nodiscard]] SquadRecall<Unit> recall_squad(
    Unit* units,
    uint32_t count,
    int32_t squad,
    bool additive,
    uint32_t selected_bit,
    Selectable selectable,
    Skip skip_member
) noexcept {
    SquadRecall<Unit> result;
    result.already = true;
    for (uint32_t i = 0; i < count; ++i) {
        const Unit& unit = units[i];
        const bool live = selectable(unit);
        const bool in_squad = Access::squad(unit) == squad;
        const bool skipped = skip_member(unit);
        const bool chosen = live && in_squad && !skipped;
        const bool selected_now = (Access::flags(unit) & selected_bit) != 0;
        if (live && selected_now != chosen)
            result.already = false;
        if (chosen) {
            result.sum_x += Access::map_x(unit);
            result.sum_z += Access::map_z(unit);
            ++result.members;
        }
    }
    for (uint32_t i = 0; i < count; ++i) {
        Unit& unit = units[i];
        if (!selectable(unit))
            continue;
        if (Access::squad(unit) == squad) {
            if (skip_member(unit))
                Access::set_flags(unit, Access::flags(unit) & ~selected_bit);
            else {
                Access::set_flags(unit, Access::flags(unit) | selected_bit);
                ++result.selected;
            }
        } else if (!additive)
            Access::set_flags(unit, Access::flags(unit) & ~selected_bit);
    }
    return result;
}

/// Builds the inclusive screen rectangle of a drag.
///
/// Each corner is map x, and map z minus half of map y, minus the camera,
/// plus the view origin. The corners are swapped when the end is above or
/// left of the start. The map numbers are already whole.
///
/// @param start_x drag start, whole map x
/// @param start_y drag start, whole map y
/// @param start_z drag start, whole map z
/// @param end_x drag end, whole map x
/// @param end_y drag end, whole map y
/// @param end_z drag end, whole map z
/// @param camera_x camera, whole map x
/// @param camera_y camera, whole map y of the view
/// @param origin_x horizontal view margin, in pixels
/// @param origin_y vertical view margin, in pixels
/// @return the inclusive pixel rectangle
[[nodiscard]] inline ScreenBox screen_box(
    int32_t start_x,
    int32_t start_y,
    int32_t start_z,
    int32_t end_x,
    int32_t end_y,
    int32_t end_z,
    int32_t camera_x,
    int32_t camera_y,
    int32_t origin_x,
    int32_t origin_y
) noexcept {
    ScreenBox box;
    box.min_x = start_x - camera_x + origin_x;
    box.max_x = end_x - camera_x + origin_x;
    box.min_y = start_z - (start_y >> 1) - camera_y + origin_y;
    box.max_y = end_z - (end_y >> 1) - camera_y + origin_y;
    if (box.max_x < box.min_x) {
        const int32_t swap = box.min_x;
        box.min_x = box.max_x;
        box.max_x = swap;
    }
    if (box.max_y < box.min_y) {
        const int32_t swap = box.min_y;
        box.min_y = box.max_y;
        box.max_y = swap;
    }
    return box;
}

/// Tests whether a unit's map point lies in a screen rectangle.
///
/// The point is the unit's whole map x, and its whole map z minus half of
/// its whole map y, minus the camera, plus the view origin. The test is
/// inclusive. `Access::map_x`, `map_y` and `map_z` return those whole numbers.
///
/// @tparam Unit the caller's unit record
/// @tparam Access static `map_x`, `map_y` and `map_z` for that record
/// @param unit the unit
/// @param box inclusive pixel rectangle
/// @param camera_x camera, whole map x
/// @param camera_y camera, whole map y of the view
/// @param origin_x horizontal view margin, in pixels
/// @param origin_y vertical view margin, in pixels
/// @return true when the point lies inside the rectangle
template <class Unit, class Access>
[[nodiscard]] bool unit_in_screen_box(
    const Unit& unit,
    const ScreenBox& box,
    int32_t camera_x,
    int32_t camera_y,
    int32_t origin_x,
    int32_t origin_y
) noexcept {
    const int32_t x = Access::map_x(unit) - camera_x + origin_x;
    const int32_t y = Access::map_z(unit) - (Access::map_y(unit) >> 1) - camera_y + origin_y;
    return box.min_x <= x && x <= box.max_x && box.min_y <= y && y <= box.max_y;
}

/// Selects the units a test takes.
///
/// A unit the caller does not allow is skipped. A unit the test takes gains
/// `selected_bit`, or loses it when `toggle` is set and the bit was already
/// there. `changed` is set whenever the test takes a unit, even when the bit
/// was already set. Afterwards every unit that carries the bit is counted,
/// and `last` is the last of them in walk order.
///
/// @tparam Unit the caller's unit record
/// @tparam Access static `flags` and `set_flags` for that record
/// @tparam Selectable returns true when this unit may be selected
/// @tparam InBox returns true when this unit is inside the test
/// @param[in,out] units the player's units
/// @param count units in the player's range
/// @param toggle true flips the selected bit; false sets it
/// @param selected_bit flag bit of a selected unit
/// @param selectable whether this unit may be selected
/// @param in_box whether this unit is inside the test
/// @return whether a unit was written, how many ended selected, and the last
template <class Unit, class Access, class Selectable, class InBox>
[[nodiscard]] PickResult<Unit> select_where(
    Unit* units,
    uint32_t count,
    bool toggle,
    uint32_t selected_bit,
    Selectable selectable,
    InBox in_box
) noexcept {
    PickResult<Unit> result;
    for (uint32_t i = 0; i < count; ++i) {
        Unit& unit = units[i];
        if (!selectable(unit))
            continue;
        if (in_box(unit)) {
            const uint32_t flags = Access::flags(unit);
            Access::set_flags(unit, toggle ? flags ^ selected_bit : flags | selected_bit);
            result.changed = true;
        }
        if ((Access::flags(unit) & selected_bit) != 0) {
            ++result.selected;
            result.last = &unit;
        }
    }
    return result;
}

} // namespace oa::sim::selection_shared
