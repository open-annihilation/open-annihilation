// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the mutator picker's screen tests share: the made-up Ridge set
// (Fast Builders, Scout Post, Gatehouse, Gatehouse Keep, Ridge Walls and
// Grounded).
#pragma once

#include "oa/ui/library/library.hpp"
#include "oa/ui/mutator_picker/model.hpp"
#include "oa/ui/mutator_picker/screen.hpp"
#include "picker_checks.hpp"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace picker_fixture {

namespace picker = oa::ui::mutator_picker;
namespace lib = oa::ui::library;
using picker_checks::choice_option;

/// A made-up mutator that can be switched on.
///
/// @param id the id
/// @param name the name a player sees
/// @param installed true when it is installed
/// @return the mutator
inline picker::Mutator made(std::string id, std::string name, bool installed) {
    picker::Mutator mutator;
    mutator.id = std::move(id);
    mutator.name = std::move(name);
    mutator.installed = installed;
    mutator.version = "2.0";
    mutator.author = "Ridge";
    return mutator;
}

/// A toggle. The off value is first.
///
/// @param id the option id
/// @param label the label
/// @return the option
inline picker::OptionSpec toggle_option(std::string id, std::string label) {
    picker::OptionSpec spec;
    spec.id = std::move(id);
    spec.type = picker::OptionSpec::Type::toggle;
    spec.label = std::move(label);
    spec.values = {"No", "Yes"};
    spec.fallback = "No";
    return spec;
}

/// A number option.
///
/// @param id the option id
/// @param label the label
/// @return the option
inline picker::OptionSpec number_option(std::string id, std::string label) {
    picker::OptionSpec spec;
    spec.id = std::move(id);
    spec.type = picker::OptionSpec::Type::number;
    spec.label = std::move(label);
    spec.least = "0";
    spec.most = "10";
    spec.step = "2";
    spec.fallback = "4";
    return spec;
}

/// Marks a mutator checked and compatible, so the footer can show its chip.
///
/// @param[in,out] mutator the mutator
inline void compatible(picker::Mutator& mutator) {
    mutator.verdict.state = lib::Verdict::State::compatible;
    mutator.verdict.summary = "Changes the ridge.";
}

/// The fixture: Fast Builders, Scout Post, Gatehouse and Gatehouse Keep on,
/// in that order, and Ridge Walls and Grounded off. Scout Post has one
/// option of every type. Ridge Walls is locked. Gatehouse Keep needs
/// Gatehouse and is not installed.
///
/// @param text how texts are looked up; empty shows the English
/// @param read_only true when a guest is looking
/// @return the opened picker, with Scout Post selected
inline picker::Picker opened(lib::TextHooks text, bool read_only) {
    picker::Inputs inputs;
    inputs.setup = picker::Setup::skirmish;
    inputs.mod_name = "Ridge";
    inputs.remembered = true;
    inputs.read_only = read_only;
    inputs.text = text;

    picker::Mutator builders = made("fast-builders", "Fast Builders", true);
    for (int time = 0; time < 40; ++time)
        builders.summary += "ridge ";
    builders.tags = {"economy", "ridge-watch-outpost"};
    compatible(builders);

    picker::Mutator scout = made("scout-post", "Scout Post", true);
    scout.summary = "A post on the ridge.";
    for (int time = 0; time < 20; ++time)
        scout.description += "The scout watches the ridge. ";
    scout.tags = {"gameplay", "statistics", "commanders", "signal-post-marker"};
    scout.layers = {"units", "weapons"};
    scout.brings = true;
    scout.options.push_back(choice_option("speed", "Speed", {"1x", "2x", "4x"}, "2x"));
    scout.options.push_back(choice_option(
        "signal", "Signal", {"North", "South", "East", "West", "Near", "Far"}, "North"
    ));
    scout.options.push_back(toggle_option("alarm", "Alarm"));
    scout.options.push_back(number_option("range", "Range"));
    compatible(scout);

    picker::Mutator gatehouse = made("gatehouse", "Gatehouse", true);
    gatehouse.summary = "The gate on the ridge.";
    gatehouse.tags = {"ai", "new-units"};
    compatible(gatehouse);

    picker::Mutator keep = made("gatehouse-keep", "Gatehouse Keep", false);
    keep.summary = "The keep above the gate.";
    keep.tags = {"disable", "keep-stone-marker"};
    lib::Prerequisite need;
    need.id = "gatehouse";
    keep.needs.push_back(std::move(need));
    compatible(keep);

    picker::Mutator walls = made("ridge-walls", "Ridge Walls", true);
    walls.summary = "Walls along the ridge.";
    walls.tags = {"maps", "wall-line-marker"};
    walls.unavailable = "The ridge has no gate";

    picker::Mutator grounded = made("grounded", "Grounded", false);
    grounded.summary = "Nothing leaves the ground.";
    grounded.tags = {"ground-cover-marker"};

    const auto choose = [](std::string id) {
        picker::Chosen chosen;
        chosen.id = std::move(id);
        return chosen;
    };
    inputs.last_set.push_back(choose("fast-builders"));
    inputs.last_set.push_back(choose("scout-post"));
    inputs.last_set.push_back(choose("gatehouse"));
    inputs.last_set.push_back(choose("gatehouse-keep"));
    inputs.mutators.push_back(std::move(builders));
    inputs.mutators.push_back(std::move(scout));
    inputs.mutators.push_back(std::move(gatehouse));
    inputs.mutators.push_back(std::move(keep));
    inputs.mutators.push_back(std::move(walls));
    inputs.mutators.push_back(std::move(grounded));

    picker::Picker model;
    picker::open(model, std::move(inputs));
    model.selected = "scout-post";
    return model;
}

} // namespace picker_fixture
