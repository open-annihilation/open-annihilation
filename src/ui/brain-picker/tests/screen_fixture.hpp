// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the brain picker's screen tests share: the made-up brains (Steady
// Commander, Lantern Scout, quiet garrison, Ridge Raider and Tide Keeper).
#pragma once

#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/brain_picker/screen.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/picker_screen/option.hpp"
#include "picker_checks.hpp"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace brain_fixture {

namespace picker = oa::ui::brain_picker;
namespace seats = oa::data::brain_library;
namespace lib = oa::ui::library;
namespace picker_screen = oa::ui::picker_screen;
using picker_checks::choice_option;

/// One level.
///
/// @param id the level id
/// @param name the name a player sees
/// @param difficulty the income
/// @return the level
inline picker::Level make_level(std::string id, std::string name, seats::Difficulty difficulty) {
    picker::Level made;
    made.id = std::move(id);
    made.name = std::move(name);
    made.difficulty = difficulty;
    return made;
}

/// A toggle, off then on.
///
/// @param id the option id
/// @param label the label
/// @param fallback the default
/// @return the option
inline picker_screen::OptionSpec
toggle_option(std::string id, std::string label, std::string fallback) {
    picker_screen::OptionSpec spec;
    spec.id = std::move(id);
    spec.type = picker_screen::OptionSpec::Type::toggle;
    spec.label = std::move(label);
    spec.values = {"off", "on"};
    spec.captions = spec.values;
    spec.fallback = std::move(fallback);
    return spec;
}

/// A number option.
///
/// @param id the option id
/// @param label the label
/// @return the option
inline picker_screen::OptionSpec number_option(std::string id, std::string label) {
    picker_screen::OptionSpec spec;
    spec.id = std::move(id);
    spec.type = picker_screen::OptionSpec::Type::number;
    spec.label = std::move(label);
    spec.least = "0";
    spec.most = "4";
    spec.step = "2";
    spec.fallback = "0";
    return spec;
}

/// Steady Commander: three levels and one option of each form, including a
/// choice long enough to be a drop-down.
///
/// @return the brain
inline picker::Brain steady() {
    picker::Brain brain;
    brain.id = "steady-commander";
    brain.name = "Steady Commander";
    brain.version = "1.2";
    brain.author = "Ada";
    brain.summary = "Holds the line.";
    brain.description = "A commander that holds the ridge and waits.";
    brain.works_with_text = "Any mod";
    brain.levels = {
        make_level("gentle", "Gentle", seats::Difficulty::easy),
        make_level("firm", "Firm", seats::Difficulty::medium),
        make_level("fierce", "Fierce", seats::Difficulty::hard),
    };
    brain.options.push_back(choice_option("aggression", "Aggression", {"low", "high"}, "low"));
    brain.options.push_back(choice_option(
        "signal", "Signal", {"North", "South", "East", "West", "Near", "Far"}, "North"
    ));
    brain.options.push_back(toggle_option("hold", "Hold", "off"));
    brain.options.push_back(number_option("focus", "Focus"));
    return brain;
}

/// Lantern Scout sees the whole map and carries a network.
///
/// @return the brain
inline picker::Brain lantern() {
    picker::Brain brain;
    brain.id = "lantern-scout";
    brain.name = "Lantern Scout";
    brain.version = "0.4";
    brain.author = "Bea";
    brain.summary = "Scouts ahead.";
    brain.description = "Sees the map.";
    brain.full_awareness = true;
    brain.network_bytes = 1048576;
    brain.levels = {
        make_level("dim", "Dim", seats::Difficulty::easy),
        make_level("bright", "Bright", seats::Difficulty::hard),
    };
    return brain;
}

/// A fitting brain whose name is written in lower case.
///
/// @return the brain
inline picker::Brain quiet() {
    picker::Brain brain;
    brain.id = "quiet-garrison";
    brain.name = "quiet garrison";
    brain.summary = "Stays home.";
    brain.description = "One level.";
    brain.levels = {make_level("only", "Only", seats::Difficulty::hard)};
    return brain;
}

/// Ridge Raider cannot play this seat.
///
/// @return the brain
inline picker::Brain ridge() {
    picker::Brain brain;
    brain.id = "ridge-raider";
    brain.name = "Ridge Raider";
    brain.version = "3.0";
    brain.author = "Cara";
    brain.summary = "Raids.";
    brain.description = "Made for one mod.";
    brain.works_with_text = "Ridge";
    brain.unfit = "Made for Ridge";
    brain.levels = {make_level("raid", "Raid", seats::Difficulty::hard)};
    return brain;
}

/// Tide Keeper cannot play this seat.
///
/// @return the brain
inline picker::Brain tide() {
    picker::Brain brain;
    brain.id = "tide-keeper";
    brain.name = "Tide Keeper";
    brain.summary = "Holds the shore.";
    brain.description = "Needs an expansion.";
    brain.unfit = "Needs Core Contingency";
    brain.levels = {make_level("ebb", "Ebb", seats::Difficulty::easy)};
    return brain;
}

/// The five brains, not in name order.
///
/// @return the brains
inline std::vector<picker::Brain> roster() {
    return {steady(), tide(), lantern(), ridge(), quiet()};
}

/// Extra brains, enough that the list scrolls at every class.
///
/// @param count how many
/// @return the brains
inline std::vector<picker::Brain> crowd_brains(int count) {
    std::vector<picker::Brain> brains;
    for (int index = 1; index <= count; ++index) {
        picker::Brain brain;
        const std::string number = index < 10 ? "0" + std::to_string(index) : std::to_string(index);
        brain.id = "amber-" + number;
        brain.name = "Amber " + number;
        brain.summary = "Watches.";
        brain.description = "One of the crowd.";
        brain.levels = {make_level("only", "Only", seats::Difficulty::medium)};
        brains.push_back(std::move(brain));
    }
    return brains;
}

/// A brain with enough options that the details scroll at every class.
///
/// @return the brain
inline picker::Brain packed() {
    picker::Brain brain;
    brain.id = "packed-sentry";
    brain.name = "Packed Sentry";
    brain.summary = "Many switches.";
    brain.description = "A sentry with a switch for every watch.";
    brain.levels = {
        make_level("gentle", "Gentle", seats::Difficulty::easy),
        make_level("firm", "Firm", seats::Difficulty::medium),
        make_level("fierce", "Fierce", seats::Difficulty::hard),
    };
    for (int index = 1; index <= 20; ++index) {
        const std::string number = index < 10 ? "0" + std::to_string(index) : std::to_string(index);
        brain.options.push_back(toggle_option("watch-" + number, "Watch " + number, "off"));
    }
    return brain;
}

/// Fills the host fields the screen tests share.
///
/// @param brains the brains
/// @param text how texts are looked up
/// @param fixed true when the Difficulty button owns the built-in level
/// @param offer true when every computer seat is offered
/// @return the inputs, before the current choice
inline picker::Inputs
base_inputs(std::vector<picker::Brain> brains, lib::TextHooks text, bool fixed, bool offer) {
    picker::Inputs inputs;
    inputs.setup = seats::Setup::skirmish;
    inputs.seat_name = "North";
    inputs.mod_name = "No Mod";
    inputs.brains = std::move(brains);
    inputs.setup_difficulty = seats::Difficulty::medium;
    inputs.built_in_level_fixed = fixed;
    inputs.built_in_level_names = {"Easy", "Medium", "Hard"};
    inputs.offer_every_seat = offer;
    inputs.text = text;
    return inputs;
}

/// Opens a picker on a choice.
///
/// @param brains the brains
/// @param current the seat's choice
/// @param text how texts are looked up
/// @param fixed true when the Difficulty button owns the built-in level
/// @param offer true when every computer seat is offered
/// @return the picker
inline picker::Picker open_on(
    std::vector<picker::Brain> brains,
    picker::Choice current,
    lib::TextHooks text,
    bool fixed,
    bool offer
) {
    picker::Inputs inputs = base_inputs(std::move(brains), text, fixed, offer);
    inputs.current = std::move(current);
    picker::Picker model;
    picker::open(model, std::move(inputs));
    return model;
}

/// Steady Commander's choice at Firm, with each option away from its default
/// where the screen tests want a visible change.
///
/// @return the choice
inline picker::Choice steady_choice() {
    picker::Choice choice;
    choice.brain = "steady-commander";
    choice.level = "firm";
    choice.options = {
        {"aggression", "low"},
        {"signal", "North"},
        {"hold", "off"},
        {"focus", "0"},
    };
    return choice;
}

/// The roster, opened on Steady Commander. Ridge Raider and Tide Keeper
/// cannot play. The picker offers every computer seat.
///
/// @param text how texts are looked up; empty shows the English
/// @return the picker
inline picker::Picker opened(lib::TextHooks text) {
    return open_on(roster(), steady_choice(), text, false, true);
}

/// The roster, opened on the built-in player, whose level the Difficulty
/// button owns.
///
/// @param text how texts are looked up
/// @return the picker
inline picker::Picker opened_note(lib::TextHooks text) {
    return open_on(roster(), {}, text, true, true);
}

/// The roster, opened on Ridge Raider, which cannot play, so the hint names
/// it and the choice is the built-in player.
///
/// @param text how texts are looked up
/// @return the picker
inline picker::Picker opened_left_out(lib::TextHooks text) {
    picker::Choice current;
    current.brain = "ridge-raider";
    current.level = "raid";
    return open_on(roster(), std::move(current), text, false, true);
}

/// No brain but the built-in player.
///
/// @param text how texts are looked up
/// @return the picker
inline picker::Picker opened_empty(lib::TextHooks text) {
    return open_on({}, {}, text, false, false);
}

/// The roster plus enough extra brains that the list scrolls.
///
/// @param text how texts are looked up
/// @return the picker
inline picker::Picker opened_crowd(lib::TextHooks text) {
    std::vector<picker::Brain> brains = roster();
    std::vector<picker::Brain> extra = crowd_brains(18);
    brains.insert(brains.end(), extra.begin(), extra.end());
    return open_on(std::move(brains), steady_choice(), text, false, true);
}

/// Packed Sentry, so the details scroll, opened on that brain.
///
/// @param text how texts are looked up
/// @return the picker
inline picker::Picker opened_packed(lib::TextHooks text) {
    picker::Choice current;
    current.brain = "packed-sentry";
    current.level = "firm";
    return open_on({packed()}, std::move(current), text, false, true);
}

} // namespace brain_fixture
