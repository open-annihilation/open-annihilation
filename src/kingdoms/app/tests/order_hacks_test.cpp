// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The standard hacks of the orders, each off and on. Off, the order runs as in 4.0BB.

#include "order_yard.hpp"

#include "oa/test/check.hpp"

#include <initializer_list>

namespace {
using namespace oa::kingdoms;
using oa::kingdoms::app::tests::Yard;
using Busy = oa::data::match_rules::OrdersWeaponsFreeWhileBusyStates;

constexpr uint8_t choosing = OA_KINGDOMS_SLOT_ATTACHED;

/// Arms the yard's builder with three weapons that all choose their own targets.
void arm(Yard& yard) {
    for (auto& slot : yard.match->slots[1].weapons) {
        slot.weapon = 1;
        slot.flags |= choosing;
    }
    yard.match->walk.world.ground.clear_weapon_busy =
        [](void* owner, KingdomsUnit* unit, int32_t slot) {
            sim::combat::TargetHooks hooks{owner, [](void*, KingdomsUnit&, uint32_t) {}};
            sim::combat::sim_clear_weapon_busy(*unit, static_cast<uint8_t>(slot), hooks);
        };
}

/// Which of the builder's weapons choose their own targets, the first in the lowest bit.
uint32_t free_weapons(const Yard& yard) {
    uint32_t free = 0;
    for (uint32_t slot = 0; slot < 3; ++slot)
        if (yard.match->slots[1].weapons[slot].flags & choosing)
            free |= 1u << slot;
    return free;
}

/// Fire While Building: a builder that starts to repair holds its weapons, unless the rule names
/// repairs. A rule that names other work leaves repairs as they were.
void test_weapons_while_busy() {
    constexpr uint8_t starting = 2;
    constexpr uint32_t none = 0, all = 7;
    const auto started = [](std::initializer_list<Busy> states) {
        Yard yard;
        arm(yard);
        auto& rule = yard.match->mod_rules.orders.weapons_free_while_busy;
        for (const auto state : states) {
            rule.enabled = true;
            rule.states.insert(state);
        }
        OA_CHECK(yard.run(starting) == 1);
        return free_weapons(yard);
    };
    OA_CHECK(started({}) == none);
    OA_CHECK(started({Busy::nanolathe}) == none);
    OA_CHECK(started({Busy::repair}) == all);
}

/// Ground Units Guard Aircraft: a guard order of a unit on foot ends at once when it names a
/// flyer, and runs with the hack on.
void test_guarding_a_flyer() {
    constexpr int32_t refused = 8, goes_on = 1;
    constexpr uint8_t first = 0;
    const auto started = [](bool on) {
        Yard yard;
        yard.match->mod_rules.orders.ground_guards_aircraft.enabled = on;
        yard.match->definitions[1].trait_flags = 0;
        yard.match->definitions[2].trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
        yard.match->slots[1].motion = 0;
        yard.order.kind = yard.match->labels.find("Follow_Ground");
        return yard.run(first);
    };
    OA_CHECK(started(false) == refused);
    OA_CHECK(started(true) == goes_on);
}

/// Factory Prequeue: a click on the player's own factory passes it over while it is being built, and
/// selects it with the hack on. Another unfinished building is passed over either way.
void test_selecting_an_unfinished_factory() {
    const auto clicked = [](bool on, bool factory) {
        Yard yard;
        auto& m = *yard.match;
        m.mod_rules.orders.factory_prequeue.enabled = on;
        constexpr uint16_t site = 2;
        auto& unit = m.slots[site];
        unit.flags |= OA_KINGDOMS_UNIT_STRUCTURE;
        unit.build_remaining = 0.5F;
        m.definitions[site].trait_flags = factory ? OA_KINGDOMS_TRAIT_BUILDER : 0;
        m.game.unit_array_begin = 1;
        m.game.unit_array_end = 1 + 3 * static_cast<uint32_t>(sizeof(KingdomsUnit));
        m.game.hover_unit = site;
        ui::hud::Desktop desktop{m.game, m.slots, m.hot, m.definitions};
        desktop.rules = m.rules_view();
        static KingdomsUnit* units;
        units = m.slots.data();
        desktop.hooks.record_at = [](oa_ref32 slot) -> void* {
            return units + (slot - 1) / sizeof(KingdomsUnit);
        };
        desktop.hooks.refresh_selection = [](void*) {};
        sim::orders::OrderSoundHooks silent{};
        silent.play_named_sound = [](void*, int32_t, const char*, int32_t, int32_t) {};
        ui::hud::select_hovered_unit(desktop, {}, 0, 0, silent);
        return (unit.flags & sim::core::walk::selected_mark) != 0;
    };
    OA_CHECK(!clicked(false, true));
    OA_CHECK(clicked(true, true));
    OA_CHECK(!clicked(true, false));
}

} // namespace

int main() {
    test_selecting_an_unfinished_factory();
    test_weapons_while_busy();
    test_guarding_a_flyer();
    return oa::test::check_exit_status();
}
