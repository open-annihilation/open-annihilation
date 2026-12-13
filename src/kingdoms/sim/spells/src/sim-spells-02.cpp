// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mana of the units the local player has selected. ManaMe fills it. NoMana
// spends the current value.

#include "oa/kingdoms/sim/spells.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::spells {
namespace {

/// Amount ManaMe adds to each selected unit's current mana. Exact as a float.
constexpr float mana_fill_amount = 999999.0f;

/// Prints `not implemented:` and the name, then ends the program.
[[noreturn]] void not_implemented(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Prints `list full:` and the name, then ends the program.
[[noreturn]] void list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Returns `call`, or ends the program when it is unset.
template <typename Fn>
Fn* need(Fn* call, const char* name) noexcept {
    if (call == nullptr)
        not_implemented(name);
    return call;
}

/// Rejects a selection that does not fit, then walks the stored pointers.
template <typename Visit>
void walk_selected(SelectedList& selected, Visit&& visit) noexcept {
    if (selected.count > selected.capacity)
        list_full("selected units");
    // The add and the spend are not given the list, so they cannot extend it.
    const uint32_t count = selected.count;
    for (uint32_t index = 0; index < count; ++index)
        visit(*selected.units[index]);
    selected.count = 0;
}

} // namespace

void append_selected_unit(SelectedList& list, KingdomsUnit* unit) noexcept {
    if (list.count >= list.capacity)
        list_full("selected units");
    list.units[list.count] = unit;
    list.count += 1;
}

void fill_selected_mana(SelectedList& selected, const ManaHooks& hooks) noexcept {
    selected.count = 0;
    need(hooks.collect, "selected units")(hooks.context, selected);
    walk_selected(selected, [&](KingdomsUnit& unit) {
        need(hooks.add_mana, "mana add")(hooks.context, unit, mana_fill_amount);
    });
}

void clear_selected_mana(SelectedList& selected, const ManaHooks& hooks) noexcept {
    selected.count = 0;
    need(hooks.collect, "selected units")(hooks.context, selected);
    walk_selected(selected, [&](KingdomsUnit& unit) {
        const float cost = unit.mana_current;
        (void)need(hooks.spend_mana, "mana spend")(hooks.context, unit, cost);
    });
}

} // namespace oa::kingdoms::sim::spells

static_assert(oa::kingdoms::sim::spells::mana_not_implemented.empty());
