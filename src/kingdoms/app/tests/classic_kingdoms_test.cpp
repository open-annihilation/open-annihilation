// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Classic Kingdoms beside the built-in computer player, one turn at a time.
// Each case puts a running battle into a state that play seldom reaches, has
// both players take the same turn from it with the same random stream, and
// compares everything they did. The battle is put back after each round.
#include "brain_library.hpp"
#include "brain_shadow.hpp"
#include "match_setup.hpp"
#include "menu_play.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/profile.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::app::MenuPlay;
using oa::kingdoms::app::match_calls::Setup;
namespace app = oa::kingdoms::app;
namespace ai = oa::kingdoms::sim::ai;
namespace orders = oa::kingdoms::sim::orders;

/// A map with land and water.
constexpr const char* coast = "Athri Cay";
constexpr uint16_t players = 3;
/// The computers' seats.
constexpr std::array<uint8_t, 2> computers{1, 2};
/// Ticks played before the first case, so that both seats have squads at work.
constexpr int warm_ticks = 3000;
/// Ticks played with the placed units, turn by turn.
constexpr int mixed_ticks = 300;
/// Rounds of a case that draws its state anew each time.
constexpr int many_rounds = 60;
constexpr int few_rounds = 12;

/// More than the ticks between two pictures of the map.
constexpr int32_t picture_ticks = 14;

constexpr int32_t world_unit = 1 << 16;
constexpr uint32_t ground_class = 1;
constexpr uint32_t air_class = 2;
constexpr int32_t crusade = 1;
/// The marks of a unit's flags that the cases change.
constexpr uint32_t held_mark = 0x1000;
constexpr uint32_t passed_mark = 0x2000;
constexpr uint32_t marked_mark = 0x100;
constexpr uint32_t selected_shift = 30;
constexpr uint32_t weapon_slots = 3;
constexpr uint32_t fire_at_will = 0x80000;
/// The marks of a unit's activity.
constexpr uint32_t active_mark = 1, hidden_mark = 4, busy_mark = 8, paralysed_mark = 0x10;

/// The capability of a building that stands on a sacred site's own yard.
constexpr uint32_t solid_yard = 0x80000000U;

/// The bands of squads.
constexpr int32_t builder_last = 20;
constexpr int32_t ground_first = 21, naval_first = 51, naval_last = 79;
constexpr int32_t air_first = 81, air_last = 95;
constexpr int32_t gathered_squad = 98;

/// The random numbers of the cases, apart from the match's own.
struct Dice {
    uint32_t state{};

    /// Draws from 0 up to but without `bound`.
    int32_t under(int32_t bound) {
        return static_cast<int32_t>(
            oa::base::game_math::random_bounded(state, static_cast<uint32_t>(bound))
        );
    }

    int32_t between(int32_t low, int32_t high) { return low + under(high - low + 1); }

    /// Draws a place in a list that is not empty.
    std::size_t place_in(const auto& list) {
        return static_cast<std::size_t>(under(static_cast<int32_t>(list.size())));
    }

    /// True once in `odds` times.
    bool once_in(int32_t odds) { return under(odds) == 0; }
};

/// A battle with Classic Kingdoms beside each computer player.
struct Twin : MenuPlay {
    app::BrainShadowChoice choice{};
    std::ostringstream told{};
    /// Where the logs of a round that differs go, or empty.
    std::filesystem::path logs{};
    int rounds{};
    int seated{};

    Setup& match() { return *run.battle->state; }

    orders::SquadState& squad(uint8_t seat, int32_t number) {
        return match().squads[seat][static_cast<std::size_t>(number)];
    }

    const KingdomsUnitDef& type_of(const KingdomsUnit& unit) {
        return match().env.defs[unit.type_index];
    }

    /// Visits the live units of a seat.
    template <class Each>
    void each_unit(uint8_t seat, Each&& each) {
        const auto& player = match().game.players[seat];
        for (uint32_t slot = player.units_begin; slot <= player.units_end; ++slot)
            if ((match().slots[slot].flags & OA_KINGDOMS_UNIT_ALIVE) != 0)
                each(match().slots[slot], slot);
    }

    void assign(KingdomsUnit& unit, int32_t number) {
        match().env.calls.assign_squad(&match(), unit, number);
    }

    /// Has every squad take its turn now.
    void wake_all(uint8_t seat) {
        for (auto& helper : match().order_stores[seat].helpers)
            helper.wake_tick = 0;
    }

    bool open(const std::filesystem::path& brain) {
        choice.brain = brain.string();
        choice.logs = logs;
        run.ground.brain_shadow = choice;
        const bool opened = open_room(players, coast) && begin();
        OA_CHECK(opened);
        return opened;
    }

    /// Seats the brains anew. `restored` has them take over the seats' tables.
    void seat_brains(bool restored) {
        const bool before = std::exchange(match().resume_loaded, restored);
        match().brain_shadow.reset();
        auto sources = app::match_calls::brain_sources(match());
        // A match with a tick budget announces no brain.
        sources.ticks = 1;
        app::open_brain_shadows(match(), sources, choice, told);
        match().resume_loaded = before;
        OA_CHECK(match().brain_shadow != nullptr);
        ++seated;
    }

    /// One turn of a computer's seat, as a tick plays it.
    void turn(uint8_t seat) {
        auto& status = match().status;
        auto step = status.hooks.squads(status.hooks.context, seat + 1U);
        ai::knowledge::sim_step_ai_seat(
            step.roster, match().game, step.units, step.random_state, step.hooks
        );
        orders::refresh_picture_counts(seat, status.pictures, status.nearby);
    }

    /// Whether both players did the same since the brains were seated.
    bool same(const std::string& name) {
        std::ostringstream report;
        app::report_brain_shadows(match(), report);
        const auto text = report.str();
        std::size_t lines = 0;
        for (auto at = text.find("start same, "); at != std::string::npos;
             at = text.find("start same, ", at + 1))
            ++lines;
        const bool equal = lines == computers.size() &&
                           text.find("first difference") == std::string::npos &&
                           text.find("stopped") == std::string::npos;
        if (!equal)
            std::fprintf(stderr, "%s:\n%s%s", name.c_str(), text.c_str(), told.str().c_str());
        return equal;
    }

    /// Plays one case for some rounds. Each round starts from the same battle
    /// with other dice, and is put back.
    ///
    /// @param name the case
    /// @param count rounds
    /// @param change puts the battle into the state of the case
    /// @param reached whether the turn did what the case is about. At least
    ///        one round must.
    void play(
        const char* name,
        int count,
        const std::function<void(Dice&)>& change,
        const std::function<bool()>& reached
    ) {
        const auto definitions = match().definitions;
        const auto weapons = match().weapons;
        int hits = 0;
        for (int round = 0; round < count; ++round) {
            app::try_in_match(match(), [&] {
                Dice dice{static_cast<uint32_t>(round * 7919 + 17)};
                match().clock.generator = static_cast<uint32_t>(dice.under(1 << 30));
                const auto hooks = match().ai_hooks;
                // Some rounds fall on a tick that draws the picture anew.
                match().game.sim_tick += static_cast<uint32_t>(dice.under(picture_ticks));
                change(dice);
                seat_brains(true);
                for (const auto seat : computers)
                    turn(seat);
                match().ai_hooks = hooks;
                const bool equal = same(std::string(name) + " round " + std::to_string(round));
                OA_CHECK(equal);
                if (reached())
                    ++hits;
            });
            std::ranges::copy(definitions, match().definitions.begin());
            std::ranges::copy(weapons, match().weapons.begin());
            ++rounds;
        }
        if (hits == 0)
            std::fprintf(stderr, "%s: no round reached it\n", name);
        OA_CHECK(hits > 0);
    }
};

/// Places units of every type for each computer, spread over the map.
int place_every_type(Twin& twin) {
    auto& match = twin.match();
    constexpr int32_t across = 16;
    constexpr int32_t copies = 1;
    int placed = 0;
    for (const auto seat : computers) {
        int32_t at = seat;
        for (int32_t turn = 1; turn < match.game.unit_def_count * copies; ++turn) {
            const int32_t type = turn % match.game.unit_def_count;
            const auto& def = match.env.defs[type];
            if ((def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) == 0)
                continue;
            const bool flies = (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
            const int32_t x = (at % across + 1) * match.game.map_pixels_x / (across + 2);
            const int32_t z = (at / across % across + 1) * match.game.map_pixels_y / (across + 2);
            at += 1;
            if (oa::kingdoms::sim::core::units::sim_place_unit(
                    match.env,
                    seat,
                    static_cast<uint32_t>(type),
                    x * world_unit,
                    0,
                    z * world_unit,
                    1,
                    flies ? air_class : ground_class,
                    0,
                    0,
                    0
                ) != nullptr)
                ++placed;
        }
    }
    return placed;
}

/// Draws the state of every computer's units.
void shake_units(Twin& twin, Dice& dice) {
    for (const auto seat : computers)
        twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) {
            const auto& def = twin.type_of(unit);
            if (dice.once_in(2))
                unit.health = static_cast<int16_t>(
                    dice.between(1, std::max(1, static_cast<int32_t>(def.max_damage)))
                );
            unit.mana_current = unit.mana_max * static_cast<float>(dice.under(5)) / 4.0F;
            const auto chosen = static_cast<uint32_t>(dice.under(weapon_slots));
            if (unit.weapons[chosen].weapon != 0)
                unit.flags =
                    (unit.flags & ~OA_KINGDOMS_UNIT_WEAPON_SELECT) | (chosen << selected_shift);
            unit.flags =
                (unit.flags & ~OA_KINGDOMS_UNIT_FIRE_ORDER) | (dice.once_in(4) ? 0U : fire_at_will);
            if (dice.once_in(8))
                unit.flags ^= dice.once_in(2) ? marked_mark : passed_mark;
            if (dice.once_in(12))
                unit.flags |= held_mark;
            if (dice.once_in(6)) {
                constexpr std::array marks{active_mark, hidden_mark, busy_mark, paralysed_mark};
                unit.activity = static_cast<uint8_t>(unit.activity ^ marks[dice.place_in(marks)]);
            }
            if (dice.once_in(12))
                unit.build_remaining = 0.5F;
        });
}

/// Draws marks for some types and numbers for some weapons, so that they are
/// kinds that the installed game may not have.
void change_types(Twin& twin, Dice& dice) {
    auto& match = twin.match();
    constexpr std::array traits{
        OA_KINGDOMS_TRAIT_TARGETING_UPGRADE,
        OA_KINGDOMS_TRAIT_IMMUNE_PARALYZER,
        OA_KINGDOMS_TRAIT_KAMIKAZE,
        OA_KINGDOMS_TRAIT_SHOOT_ME,
    };
    constexpr std::array capabilities{
        OA_KINGDOMS_CAP_FIRE_AT_WILL_RANDOM,
        OA_KINGDOMS_CAP_CANT_CAPTURE,
        OA_KINGDOMS_CAP_YARD_SOLID,
    };
    constexpr std::array specials{
        OA_KINGDOMS_SPECIAL_CANT_STONE,
        OA_KINGDOMS_SPECIAL_CANT_FREEZE,
    };
    const auto pick = [&dice](const auto& marks) { return marks[dice.place_in(marks)]; };
    for (auto& def : std::span(match.definitions).subspan(1)) {
        if (dice.once_in(3))
            def.trait_flags ^= pick(traits);
        if (dice.once_in(6) && def.weapon_1 != 0)
            def.trait_flags ^= OA_KINGDOMS_TRAIT_HAS_WEAPONS;
        if (dice.once_in(4))
            def.capability_flags ^= pick(capabilities);
        if (dice.once_in(3))
            def.special_flags ^= pick(specials);
        if (dice.once_in(6))
            def.turn_rate = static_cast<uint16_t>(dice.once_in(2) ? 0 : dice.under(1200));
        if (dice.once_in(6))
            def.build_cost = static_cast<float>(dice.under(6000));
    }
    constexpr uint32_t weapon_kind = 0x0F, paralyses = 4;
    constexpr std::array weapon_marks{0x4000U, 0x8000U, 0x20U, 0x20000U};
    const auto last = static_cast<int32_t>(match.weapons.size()) - 1;
    for (auto& weapon : std::span(match.weapons).subspan(1)) {
        if (dice.once_in(6))
            weapon.flags = (weapon.flags & ~weapon_kind) | paralyses;
        if (dice.once_in(6))
            weapon.flags ^= pick(weapon_marks);
        if (dice.once_in(4))
            weapon.behavior =
                match.weapons[static_cast<std::size_t>(dice.between(1, last))].behavior;
        if (dice.once_in(4))
            weapon.area_of_effect = static_cast<uint16_t>(dice.under(400));
        if (dice.once_in(4))
            weapon.range = static_cast<uint16_t>(dice.under(20000));
    }
}

/// Draws which squad every unit belongs to.
void shuffle_squads(Twin& twin, Dice& dice) {
    for (const auto seat : computers)
        twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) {
            const auto traits = twin.type_of(unit).trait_flags;
            int32_t number = dice.between(1, builder_last / 4);
            if (dice.once_in(2)) {
                if ((traits & OA_KINGDOMS_TRAIT_CAN_FLY) != 0)
                    number = dice.between(air_first, air_last);
                else if (dice.once_in(3))
                    number = dice.between(naval_first, naval_last);
                else
                    number = dice.between(ground_first, ground_first + 5);
            }
            twin.assign(unit, number);
        });
}

/// Draws what the squads want: quotas and budgets of the builders, and how
/// far apart, how small and how far along the armies are.
void draw_squad_values(Twin& twin, Dice& dice) {
    const auto last = static_cast<int32_t>(twin.match().env.unit_count - 1);
    for (const auto seat : computers) {
        for (int32_t number = 1; number <= builder_last; ++number) {
            auto& values = twin.squad(seat, number).values;
            for (int32_t at = orders::builder_value_quota_first;
                 at < orders::builder_value_budget_first;
                 ++at)
                values[at] = dice.under(8);
            for (int32_t at = orders::builder_value_budget_first; at < orders::squad_value_count;
                 ++at)
                values[at] = dice.once_in(2) ? -dice.between(1, 6) : dice.between(1, 6);
            if (dice.once_in(3))
                values[orders::builder_value_site] = dice.between(-6, 4);
        }
        for (int32_t number = ground_first; number <= naval_last; ++number) {
            if (number % 2 == 0 || number == naval_first - 2)
                continue;
            auto& values = twin.squad(seat, number).values;
            values[orders::squad_value_threshold] = dice.once_in(2) ? 200000 : 2000;
            values[2] = dice.once_in(3) ? 50 : 0;
            values[orders::squad_value_saved_slot] = dice.once_in(3) ? 0 : dice.under(last);
            values[orders::squad_value_cleared] = dice.under(3);
        }
    }
}

/// How many of a computer's units are in a band of squads.
int count_in(Twin& twin, uint8_t seat, int32_t first, int32_t last) {
    int count = 0;
    twin.each_unit(seat, [&](const KingdomsUnit& unit, uint32_t) {
        const auto number = static_cast<int32_t>(unit.squad_index);
        if (number >= first && number <= last)
            ++count;
    });
    return count;
}

/// The first assignment, and the countdown before each later one.
void check_schedule(Twin& twin) {
    auto& match = twin.match();
    const auto opening = [&](uint32_t countdown) {
        for (const auto seat : computers) {
            match.order_tables[seat].order_countdown = countdown;
            match.order_tables[seat].opening_done = 0;
        }
    };
    /// Takes every unit out of its squad, and those of some traits out of play.
    const auto disband = [&](Dice& dice, int32_t kept_in) {
        for (const auto seat : computers)
            twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) {
                twin.assign(unit, 0);
                if (!dice.once_in(kept_in))
                    unit.flags |= held_mark;
            });
    };
    twin.play(
        "opening",
        few_rounds,
        [&](Dice& dice) {
            opening(1);
            match.game.sim_tick = 1;
            disband(dice, 1);
        },
        [&] { return count_in(twin, computers[0], 1, 1) > 0; }
    );
    twin.play(
        "opening in a crusade",
        many_rounds,
        [&](Dice& dice) {
            opening(1);
            match.game.sim_tick = 1;
            for (const auto seat : computers)
                match.ai_hooks[seat].mission_kind = crusade;
            disband(dice, dice.between(1, 12));
        },
        [&] { return count_in(twin, computers[0], 2, builder_last) > 1; }
    );
    // With nothing that builds, everyone waits in the idle squad.
    twin.play(
        "opening without builders",
        few_rounds,
        [&](Dice&) {
            opening(1);
            match.game.sim_tick = 1;
            for (const auto seat : computers) {
                match.ai_hooks[seat].mission_kind = crusade;
                twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) {
                    const auto& def = twin.type_of(unit);
                    twin.assign(unit, 0);
                    if ((def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0 ||
                        (def.capability_flags & (OA_KINGDOMS_CAP_COMMANDER | solid_yard)) != 0)
                        unit.flags |= held_mark;
                });
            }
        },
        [&] { return count_in(twin, computers[0], air_last + 1, air_last + 1) > 0; }
    );
    twin.play(
        "army gathers",
        few_rounds,
        [&](Dice&) {
            opening(1);
            for (const auto seat : computers)
                match.ai_hooks[seat].formation_ready_tick = 1;
        },
        [&] { return count_in(twin, computers[0], gathered_squad, gathered_squad) > 0; }
    );
    twin.play(
        "countdown wraps",
        1,
        [&](Dice&) { opening(0x80000000U); },
        [&] { return match.order_tables[computers[0]].order_countdown == 0x7FFFFFFFU; }
    );
    twin.play(
        "newcomers",
        few_rounds,
        [&](Dice& dice) {
            for (const auto seat : computers)
                match.order_tables[seat].order_countdown = 1;
            disband(dice, 2);
        },
        [&] { return count_in(twin, computers[0], 1, builder_last) > 0; }
    );
}

/// Squads with drawn members, quotas, budgets and targets, all in one turn.
void check_squads(Twin& twin) {
    auto& match = twin.match();
    const auto draw = [&](Dice& dice) {
        shuffle_squads(twin, dice);
        shake_units(twin, dice);
        draw_squad_values(twin, dice);
        for (const auto seat : computers)
            twin.wake_all(seat);
    };
    twin.play("squads", many_rounds * 2, draw, [&] {
        return count_in(twin, computers[0], ground_first, naval_last) > 0;
    });
    // A mission's passive seat, which neither player plays.
    twin.play(
        "a passive seat",
        few_rounds,
        [&](Dice& dice) {
            draw(dice);
            twin.match().game.players[computers[0]].units_live = 0;
        },
        [&] { return twin.match().game.players[computers[0]].units_live == 0; }
    );
    // No builder of the game drops its weapon on an enemy, but one that a
    // player added may. It is left to that attack.
    const uint8_t air_strike = twin.match().labels.find("AirStrike");
    const auto bombing = [&] {
        int count = 0;
        twin.each_unit(computers[0], [&](const KingdomsUnit& unit, uint32_t) {
            const auto* order = twin.match().formations.order(unit.node_list);
            const auto& def = twin.type_of(unit);
            if (order != nullptr && order->kind == air_strike && unit.squad_index == 1 &&
                (def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0 &&
                (def.capability_flags & OA_KINGDOMS_CAP_COMMANDER) == 0)
                ++count;
        });
        return count;
    };
    twin.play(
        "builders at an air strike",
        few_rounds,
        [&](Dice&) {
            for (const auto seat : computers) {
                twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) {
                    twin.assign(unit, 1);
                    if (auto* order = twin.match().formations.order(unit.node_list))
                        order->kind = air_strike;
                });
                twin.wake_all(seat);
            }
        },
        [&] { return bombing() > 0; }
    );
    // A builder that helps another names no type to make. The local player's
    // builders get such orders by themselves, so a brain in that seat meets them.
    const uint8_t help = twin.match().labels.find("HelpBuild");
    twin.play(
        "builders that help",
        many_rounds,
        [&](Dice& dice) {
            for (const auto seat : computers) {
                twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) {
                    twin.assign(unit, 1);
                    auto* order = twin.match().formations.order(unit.node_list);
                    if (order != nullptr && dice.once_in(3)) {
                        order->kind = help;
                        order->marks = twin.match().labels.script_at(help)->marks;
                        order->count = 0;
                    }
                });
                twin.wake_all(seat);
            }
        },
        [&] {
            int helpers = 0;
            twin.each_unit(computers[0], [&](const KingdomsUnit& unit, uint32_t) {
                const auto* order = twin.match().formations.order(unit.node_list);
                helpers += order != nullptr && order->kind == help ? 1 : 0;
            });
            return helpers > 0;
        }
    );
    // One builder squad has everything: it lends, sends armies and founds others.
    twin.play(
        "one full builder squad",
        many_rounds * 2,
        [&](Dice& dice) {
            for (const auto seat : computers) {
                twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) {
                    unit.health = static_cast<int16_t>(twin.type_of(unit).max_damage);
                    twin.assign(unit, dice.once_in(10) ? 2 : 1);
                });
                twin.wake_all(seat);
                for (const int32_t number : {1, 2}) {
                    auto& values = twin.squad(seat, number).values;
                    for (int32_t at = orders::builder_value_quota_first;
                         at < orders::builder_value_budget_first;
                         ++at)
                        values[at] = number == 1 ? dice.under(3) : dice.between(4, 40);
                    for (int32_t at = orders::builder_value_budget_first;
                         at < orders::squad_value_count;
                         ++at)
                        values[at] = dice.once_in(2) ? -dice.between(1, 6) : dice.between(1, 60);
                    values[orders::builder_value_site] = dice.once_in(6) ? 0 : number;
                }
            }
        },
        [&] { return count_in(twin, computers[0], ground_first, naval_last) > 0; }
    );
    // One band of squads is all taken, so nothing new can be founded or sent.
    bool full = false;
    twin.play(
        "every squad of a band taken",
        many_rounds * 2,
        [&](Dice& dice) {
            draw(dice);
            for (const auto seat : computers) {
                struct Band {
                    int32_t first{}, last{}, step{};
                };
                constexpr std::array<Band, 4> bands{{
                    {2, builder_last, 1},
                    {ground_first, naval_first - 2, 2},
                    {naval_first, naval_last, 2},
                    {air_first, air_last, 1},
                }};
                const auto& band = bands[dice.place_in(bands)];
                int32_t number = band.first;
                twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) {
                    unit.health = static_cast<int16_t>(twin.type_of(unit).max_damage);
                    unit.build_remaining = 0.0F;
                    unit.flags &= ~held_mark;
                    // The rest gathers in the first builder squad.
                    twin.assign(unit, number <= band.last && dice.once_in(2) ? number : 1);
                    if (unit.squad_index != 1)
                        number += band.step;
                });
                full = full || number > band.last;
                auto& values = twin.squad(seat, 1).values;
                std::ranges::fill(values, 0);
                for (int32_t at = orders::builder_value_budget_first;
                     at < orders::squad_value_count;
                     ++at)
                    values[at] = 1;
            }
        },
        [&] { return full; }
    );
    twin.play(
        "types and weapons of other kinds",
        many_rounds * 2,
        [&](Dice& dice) {
            change_types(twin, dice);
            draw(dice);
            if (dice.once_in(2))
                for (const auto seat : computers)
                    twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) {
                        twin.assign(unit, dice.between(1, 3));
                    });
        },
        [] { return true; }
    );
    // A squad spread wide goes to the one behind it, and comes forward again.
    twin.play(
        "scattered armies",
        few_rounds,
        [&](Dice& dice) {
            draw(dice);
            for (const auto seat : computers)
                for (int32_t number = ground_first; number < naval_first - 2; number += 2)
                    twin.squad(seat, number).values[orders::squad_value_threshold] = 1;
        },
        [&] { return count_in(twin, computers[0], ground_first + 1, ground_first + 1) > 0; }
    );
    // Without mana nothing is begun; with plenty the dearest things are.
    twin.play(
        "mana",
        many_rounds,
        [&](Dice& dice) {
            for (const auto seat : computers) {
                auto& pool = match.pools[seat];
                pool.ratio = static_cast<float>(dice.under(11)) / 10.0F;
                pool.level = pool.cap * pool.ratio;
                match.order_tables[seat].ready_tick =
                    dice.once_in(2) ? 0 : match.game.sim_tick + 100;
                twin.wake_all(seat);
            }
            shake_units(twin, dice);
        },
        [] { return true; }
    );
}

/// The walk over finished units: weapons, targets and gates.
void check_retargeting(Twin& twin) {
    auto& match = twin.match();
    /// Has the walk visit every unit in one turn.
    const auto walk_all = [&] {
        for (const auto seat : computers)
            match.ai_hooks[seat].units_per_player = OA_KINGDOMS_PLAYER_COUNT * 1000;
    };
    const auto plots = match.plots;
    twin.play(
        "weapons and targets",
        many_rounds * 4,
        [&](Dice& dice) {
            walk_all();
            if (dice.once_in(2))
                change_types(twin, dice);
            shake_units(twin, dice);
            // Enemies and hunters stand together, in reach of one another.
            const int32_t x = match.game.map_pixels_x / 2, z = match.game.map_pixels_y / 2;
            for (const auto seat : computers)
                twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) {
                    if (dice.once_in(3))
                        return;
                    unit.pos_x = (x + dice.under(300)) * world_unit;
                    unit.pos_z = (z + dice.under(300)) * world_unit;
                    for (auto& weapon : unit.weapons)
                        if (dice.once_in(2))
                            std::ranges::fill(weapon.block_after_weapon, uint8_t{0});
                });
            for (const auto seat : computers)
                ai::knowledge::sim_bucket_live_units(*match.knowledge[seat]);
        },
        [] { return true; }
    );
    twin.play(
        "gates",
        many_rounds,
        [&](Dice& dice) {
            walk_all();
            std::ranges::copy(plots, match.plots.begin());
            for (const auto seat : computers) {
                uint32_t gate = 0;
                twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t slot) {
                    if ((twin.type_of(unit).capability_flags & OA_KINGDOMS_CAP_GATE) == 0)
                        return;
                    gate = slot;
                    if (dice.once_in(2))
                        unit.activity = static_cast<uint8_t>(unit.activity ^ active_mark);
                    if (dice.once_in(4))
                        return;
                    // Someone of the same side, or of the other, at the gate's edge.
                    const auto visitor = dice.once_in(4) ? computers[seat == computers[0]] : seat;
                    int32_t wanted = dice.under(20);
                    twin.each_unit(visitor, [&](KingdomsUnit&, uint32_t other_slot) {
                        if (wanted-- != 0 || other_slot == slot)
                            return;
                        const int32_t column = unit.cell[0] - 1 + dice.under(unit.footprint_x + 2);
                        const int32_t line = unit.cell[1] - 1 + dice.under(unit.footprint_z + 2);
                        const auto at =
                            static_cast<std::size_t>(line * match.game.map_tiles_x + column);
                        if (column >= 0 && line >= 0 && at < match.plots.size())
                            match.plots[at].ground_unit = static_cast<uint16_t>(other_slot);
                    });
                });
                OA_CHECK(gate != 0);
            }
        },
        [] { return true; }
    );
    std::ranges::copy(plots, match.plots.begin());
}

/// The profile that the seats of a round read.
std::string profile_text;

/// Sets up every computer's seat as a new match does, with the profile text.
void set_up_seats(Twin& twin) {
    auto& match = twin.match();
    // A match sets its seats up before it places a unit. The units of this
    // battle stand again by the time the brains open, as a mission's do.
    std::array<uint16_t, OA_KINGDOMS_PLAYER_COUNT> units{};
    for (std::size_t seat = 0; seat < units.size(); ++seat)
        units[seat] = std::exchange(match.game.players[seat].unit_limit, uint16_t{0});
    for (const auto seat : computers) {
        app::match_calls::start_orders(&match, match.game.players[seat]);
        static_cast<void>(app::open_match_seat_picture(
            match.game,
            seat,
            match.build_pictures,
            match.picture_storage[seat],
            match.pools[seat],
            match.definitions,
            match.weapons,
            match.clock.generator
        ));
    }
    ai::profile::sim_load_default_ai(match.game, match.load.profile);
    for (std::size_t seat = 0; seat < units.size(); ++seat)
        match.game.players[seat].unit_limit = units[seat];
}

/// The names that the game's own profile speaks of, and some that it does not.
std::vector<std::string> profile_names(Twin& twin) {
    auto& match = twin.match();
    std::vector<std::string> names{"nobody", "araking", "ARAKING", ""};
    for (int32_t type = 1; type < match.game.unit_def_count; type += 7)
        names.emplace_back(match.env.defs[type].unitname);
    int32_t size = 0;
    const auto& hooks = match.load.profile;
    const char* text = hooks.load_file(hooks.context, "ai\\default.txt", size);
    OA_CHECK(text != nullptr);
    std::istringstream lines(
        text == nullptr ? std::string() : std::string(text, static_cast<std::size_t>(size))
    );
    for (std::string line; std::getline(lines, line);) {
        std::istringstream words(line);
        std::string command, name;
        if (words >> command >> name)
            names.push_back(name);
    }
    match.profile_file.reset();
    return names;
}

/// A seat set up with a profile has the same squads, grids, weights, limits,
/// locks and priorities, whatever the text looks like.
void check_set_up(Twin& twin) {
    auto& match = twin.match();
    const auto names = profile_names(twin);
    const std::string long_word(200, 'x');
    const std::array<std::string, 14> odd_lines{
        "",
        "   # weight araking 0",
        "// weight araking 0",
        "weight",
        "weight araking",
        "limit araking",
        "limit",
        "plan 1 naval",
        "\tWeIgHt\taraking\t0.5 # half",
        "weight " + long_word + " 0.5",
        "limit araking 99999999999",
        "limit araking -3",
        "weight araking 1e1 weight araking 0",
        "weight araking#0.1",
    };
    const std::array<const char*, 12> numbers{
        "0", "1", "0.5", ".25", "2.", "-1", "+3", "1e-1", "x", "007", "12abc", "."
    };
    const auto load_file = match.load.profile.load_file;
    const auto round = [&](const char* name, int count, const std::function<void(Dice&)>& write) {
        bool changed = false;
        for (int at = 0; at < count; ++at) {
            app::try_in_match(match, [&] {
                Dice dice{static_cast<uint32_t>(at * 104729 + 3)};
                match.clock.generator = static_cast<uint32_t>(dice.under(1 << 30));
                write(dice);
                set_up_seats(twin);
                for (const auto value : match.picture_storage[computers[0]].weight_percent)
                    changed = changed || value != 100;
                twin.seat_brains(false);
                OA_CHECK(twin.same(std::string(name) + " round " + std::to_string(at)));
            });
            ++twin.rounds;
        }
        OA_CHECK(changed);
    };
    round("the game's own profile", few_rounds, [](Dice&) {});
    match.load.profile.load_file = [](void*, const char*, int32_t& size) -> const char* {
        size = static_cast<int32_t>(profile_text.size());
        return profile_text.c_str();
    };
    round("drawn profiles", many_rounds, [&](Dice& dice) {
        profile_text.clear();
        for (int line = dice.between(1, 60); line > 0; --line) {
            if (dice.once_in(4)) {
                profile_text += odd_lines[dice.place_in(odd_lines)];
            } else {
                profile_text += dice.once_in(3) ? "limit " : "weight ";
                profile_text += names[dice.place_in(names)];
                profile_text += ' ';
                profile_text += numbers[dice.place_in(numbers)];
            }
            profile_text += dice.once_in(5) ? "\r\n" : "\n";
        }
    });
    match.load.profile.load_file = load_file;
    // Types that a player added bring lines of their own.
    const auto definitions = match.definitions;
    round("lines of added types", many_rounds, [&](Dice& dice) {
        std::ranges::copy(definitions, match.definitions.begin());
        for (auto& def : std::span(match.definitions).subspan(1)) {
            if (!dice.once_in(20))
                continue;
            def.trait_flags |= OA_KINGDOMS_TRAIT_DOWNLOADABLE;
            const auto& name = names[dice.place_in(names)];
            for (auto* text : {&def.ai_weight, &def.ai_limit})
                std::snprintf(
                    *text,
                    sizeof *text,
                    "%s %.32s %s",
                    dice.once_in(2) ? "weight" : "limit",
                    dice.once_in(2) ? def.unitname : name.c_str(),
                    numbers[dice.place_in(numbers)]
                );
        }
    });
    std::ranges::copy(definitions, match.definitions.begin());
}

/// What the brain keeps of its own goes wrong when the match's table does:
/// one limit that only the built-in player knows of is found in that turn.
void check_a_difference_is_found(Twin& twin) {
    auto& match = twin.match();
    int found = 0;
    for (int round = 0; round < many_rounds; ++round)
        app::try_in_match(match, [&] {
            match.clock.generator = static_cast<uint32_t>(round * 7919 + 17);
            twin.seat_brains(true);
            const auto seat = computers[0];
            match.pools[seat].level = match.pools[seat].cap;
            auto& rows = match.picture_storage[seat].priorities;
            std::ranges::fill(rows, uint8_t{0});
            twin.wake_all(seat);
            twin.each_unit(seat, [&](KingdomsUnit& unit, uint32_t) { twin.assign(unit, 1); });
            twin.turn(seat);
            std::ostringstream report;
            app::report_brain_shadows(match, report);
            const auto tick = std::to_string(match.game.sim_tick);
            if (report.str().find("first difference at tick " + tick + " in builder") !=
                std::string::npos)
                ++found;
        });
    OA_CHECK(found > 0);
}

/// Trying a save's brains leaves the battle that is still on as it was.
void check_a_trial_changes_nothing(Twin& twin) {
    auto& match = twin.match();
    const auto seat = computers[0];
    const auto squads = match.squads;
    const auto stream = match.clock.generator;
    const auto countdown = match.order_tables[seat].order_countdown;
    const auto weights = match.picture_storage[seat].weight_percent;
    app::try_in_match(match, [&] {
        set_up_seats(twin);
        match.order_tables[seat].order_countdown = countdown + 1;
        OA_CHECK(match.clock.generator != stream);
    });
    OA_CHECK(match.clock.generator == stream);
    OA_CHECK(match.order_tables[seat].order_countdown == countdown);
    OA_CHECK(match.picture_storage[seat].weight_percent == weights);
    OA_CHECK(std::memcmp(&match.squads, &squads, sizeof squads) == 0);
}

} // namespace

int main(int argc, char** argv) {
    OA_CHECK(argc > 1);
    if (argc < 2)
        return oa::test::check_exit_status();
    Twin twin;
    if (argc > 2)
        twin.logs = argv[2];
    if (!twin.open(argv[1]))
        return oa::test::check_exit_status();
    twin.steps(warm_ticks);
    OA_CHECK(twin.same("the opening of the battle"));
    OA_CHECK(place_every_type(twin) > 0);
    twin.steps(mixed_ticks);
    OA_CHECK(twin.same("units of every type"));
    check_schedule(twin);
    check_squads(twin);
    check_retargeting(twin);
    check_set_up(twin);
    check_a_difference_is_found(twin);
    check_a_trial_changes_nothing(twin);
    // The battle goes on as if nothing had happened.
    twin.seat_brains(true);
    twin.steps(mixed_ticks);
    OA_CHECK(twin.same("the battle afterwards"));
    std::printf("Classic Kingdoms: %d rounds of two seats played alike\n", twin.rounds);
    return oa::test::check_exit_status();
}
