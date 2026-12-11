// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One matcher for a movement class name. map:passable and a passable grid
// layer both use it, so a class name matches the same way in both places.
#pragma once

#include "oa/sim/match_runtime.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::sim::brains {

/// Most movement classes one match lists. A later class is not named.
inline constexpr std::size_t most_classes = 32;

/// One movement class the unit types use. `type` is the first type of `handle`.
struct KnownClass {
    /// The movement handle the type carries.
    uint32_t handle{};
    /// The first unit type that uses `handle`. Its definition names the class.
    uint16_t type{};
};

/// Compares two class names, ignoring ASCII case.
///
/// A null pointer does not match. The lengths must be equal.
///
/// @param left the first name
/// @param left_length how many bytes `left` holds
/// @param right the second name
/// @param right_length how many bytes `right` holds
/// @return true when the names are the same, ignoring ASCII case
inline bool names_equal(
    const char* left, std::size_t left_length, const char* right, std::size_t right_length
) noexcept {
    if (left == nullptr || right == nullptr || left_length != right_length)
        return false;
    for (std::size_t i = 0; i < left_length; ++i) {
        auto a = static_cast<unsigned char>(left[i]);
        auto b = static_cast<unsigned char>(right[i]);
        if (a >= 'A' && a <= 'Z')
            a = static_cast<unsigned char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = static_cast<unsigned char>(b - 'A' + 'a');
        if (a != b)
            return false;
    }
    return true;
}

/// Lists the movement classes `map:classes()` would name.
///
/// Each movement handle the unit types use is kept once, in handle order.
/// The first type of that handle stands for its name. A handle of 0 is
/// skipped. Past `room` the later classes are left out.
///
/// @param match the match whose unit types are read
/// @param out the classes, in handle order
/// @param room how many classes `out` can hold
/// @return how many classes were written
inline uint32_t
collect_classes(const match_runtime::Match& match, KnownClass* out, uint32_t room) noexcept {
    const oa::World& world = match.state();
    uint32_t count = 0;
    if (world.unit_defs == nullptr || out == nullptr)
        return 0;
    for (uint32_t type = 1; type < world.unit_def_count; ++type) {
        const uint32_t handle = world.unit_defs[type].move_class;
        if (handle == 0)
            continue;
        bool seen = false;
        for (uint32_t held = 0; held < count; ++held) {
            if (out[held].handle == handle)
                seen = true;
        }
        if (seen || count >= room)
            continue;
        out[count].handle = handle;
        out[count].type = static_cast<uint16_t>(type);
        ++count;
    }
    for (uint32_t i = 1; i < count; ++i) {
        const KnownClass item = out[i];
        uint32_t slot = i;
        while (slot > 0 && out[slot - 1].handle > item.handle) {
            out[slot] = out[slot - 1];
            --slot;
        }
        out[slot] = item;
    }
    return count;
}

} // namespace oa::sim::brains
