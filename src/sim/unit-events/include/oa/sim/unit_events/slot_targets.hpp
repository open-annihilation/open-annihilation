// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::sim::unit_events {

inline constexpr uint32_t retained_dirty_bits = 0xfe08ffffu;
inline constexpr uint16_t unit_marker = 0x8000;
inline constexpr uint8_t all_weapon_slots = 3;

/// Holds the aim independently of the last resolved world position.
struct TargetWords {
    int16_t unit_or_x{};
    uint16_t marker_or_z{};

    /// Returns the unit id, or zero for an empty or ground target.
    /// @return unit slot number
    [[nodiscard]] uint16_t id() const noexcept {
        return marker_or_z == unit_marker ? static_cast<uint16_t>(unit_or_x) : 0;
    }
};

/// Encodes an aimed unit or the empty target.
/// @param id unit slot number, zero to clear
/// @return both aim words
[[nodiscard]] inline TargetWords unit_aim(uint16_t id) noexcept {
    return {static_cast<int16_t>(id), unit_marker};
}

/// Takes the integer coordinates, raising Z by one if it would select a unit.
/// @param point world point in 16.16 units
/// @return both aim words
template <class Point>
[[nodiscard]] TargetWords ground_aim(const Point& point) noexcept {
    constexpr int shift = 16;
    auto z = static_cast<uint16_t>(static_cast<uint32_t>(point.z) >> shift);
    if (z == unit_marker)
        ++z;
    return {static_cast<int16_t>(static_cast<uint32_t>(point.x) >> shift), z};
}

/// Reads the two target words from a weapon or its packed aim block.
/// @param weapon equipped slot
/// @return current aim
/// @param read decodes a packed aim block when the slot stores one
template <class Weapon, class Read = std::nullptr_t>
[[nodiscard]] TargetWords slot_aim(const Weapon& weapon, Read read = nullptr) noexcept {
    if constexpr (requires { weapon.target_a; }) {
        return {weapon.target_a, static_cast<uint16_t>(weapon.target_b)};
    } else {
        const auto target = read(weapon);
        return {target.unit_or_x, target.marker_or_z};
    }
}

/// Replaces the aim without disturbing the last resolved point.
/// @param[in,out] weapon equipped slot
/// @param aim new target
/// @param read decodes a packed aim block when the slot stores one
template <class Weapon, class Read = std::nullptr_t>
void write_aim(Weapon& weapon, TargetWords aim, Read read = nullptr) noexcept {
    if constexpr (requires { weapon.target_a; }) {
        weapon.target_a = aim.unit_or_x;
        weapon.target_b = static_cast<int16_t>(aim.marker_or_z);
    } else {
        auto target = read(weapon);
        target.unit_or_x = aim.unit_or_x;
        target.marker_or_z = aim.marker_or_z;
        std::memcpy(weapon.block_after_weapon, &target, sizeof target);
    }
}

/// Changes the aim of a selected slot and drops pending aim events.
/// @param[in,out] unit shooter
/// @param slot checked weapon index
/// @param aim new target
/// @param keep mask of events that survive the change
/// @param read decodes a packed aim block when the slot stores one
template <class Unit, class Mask, class Read = std::nullptr_t>
void retarget(Unit& unit, uint32_t slot, TargetWords aim, Mask keep, Read read = nullptr) noexcept {
    write_aim(unit.weapons[slot], aim, read);
    if constexpr (requires { unit.events; })
        unit.events &= keep;
    else
        unit.dirty_bits &= keep;
}

/// Clears a nonempty aim before notifying the script.
/// @param[in,out] weapon equipped slot
/// @param notify delivers TargetCleared for the slot
/// @return whether the aim changed
/// @param read decodes a packed aim block when the slot stores one
template <class Weapon, class Notify, class Read = std::nullptr_t>
bool clear_aim(Weapon& weapon, Notify notify, Read read = nullptr) {
    const auto aim = slot_aim(weapon, read);
    if (aim.unit_or_x == 0 && aim.marker_or_z == unit_marker)
        return false;
    write_aim(weapon, unit_aim(0), read);
    notify();
    return true;
}

/// Changes tracking on one slot or all slots in order, reading each after earlier callbacks.
/// @param slot weapon index or all_weapon_slots
/// @param change changes the flag and reports whether the aim cleared
/// @return bit mask of cleared slots
template <class Change>
uint8_t change_tracking(uint8_t slot, Change change) {
    uint8_t cleared = 0;
    for (uint8_t i = 0; i < all_weapon_slots; ++i) {
        if ((slot == all_weapon_slots || slot == i) && change(i))
            cleared = static_cast<uint8_t>(cleared | (1u << i));
    }
    return cleared;
}

enum class ParalyzeAction : uint8_t {
    none,   // not live, not locally simulated, or immune
    extend, // add the amount to the head paralyze order's duration
    insert, // push a new paralyze order carrying the amount to the head of the queue
};

/// Chooses whether paralysis extends the head order or inserts a new head.
/// @param live whether the victim is alive and staying in the match
/// @param local checks ownership
/// @param immune checks the unit definition
/// @param head checks for a paralysis order at the head
/// @return the action for the caller's queue
template <class Local, class Immune, class Head>
ParalyzeAction paralysis_entry(bool live, Local local, Immune immune, Head head) {
    if (!live || !local() || immune())
        return ParalyzeAction::none;
    return head() ? ParalyzeAction::extend : ParalyzeAction::insert;
}

} // namespace oa::sim::unit_events
