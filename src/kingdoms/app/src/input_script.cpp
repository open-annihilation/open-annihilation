// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The steps of an input file (input_script.hpp).

#include "input_script.hpp"

#include "oa/formats/json.hpp"

#include <cstdint>
#include <utility>

namespace oa::kingdoms::app {

namespace automation = oa::app::automation;
using oa::formats::json::Json;
using oa::formats::json::JsonType;

namespace {

InputScript refused(std::string problem) {
    InputScript script;
    script.problem = std::move(problem);
    return script;
}

} // namespace

InputScript read_input_script(std::string_view text) {
    oa::formats::json::JsonError error;
    const auto parsed = oa::formats::json::parse_json(text, error);
    if (!parsed)
        return refused("The input file is not JSON: " + error.message + ".");
    const Json* steps = parsed->type() == JsonType::object ? parsed->find("steps") : nullptr;
    if (steps == nullptr || steps->type() != JsonType::array)
        return refused("The input file has no list of steps.");
    InputScript script;
    if (const auto* menu = parsed->find("menu")) {
        const auto* name = menu->string();
        if (name == nullptr)
            return refused("The input file's menu must be a name.");
        if (*name != "mainmenu" && *name != "mainmenu1")
            return refused("The input file's menu must be mainmenu or mainmenu1.");
        script.earlier_menu = *name == "mainmenu";
    }
    if (const auto* value = parsed->find("view_unit")) {
        const auto slot = value->integer();
        if (!slot || *slot <= 0 || *slot > UINT16_MAX)
            return refused("The battle view needs a positive unit slot.");
        script.view_unit = static_cast<std::size_t>(*slot);
    }
    std::size_t last = 0;
    for (const Json& each : steps->elements()) {
        const Json* frame = each.type() == JsonType::object ? each.find("frame") : nullptr;
        const std::optional<int64_t> number = frame != nullptr ? frame->integer() : std::nullopt;
        if (!number || *number < 1 || static_cast<uint64_t>(*number) <= last)
            return refused(
                "Step " + std::to_string(script.steps.size() + 1) +
                " of the input file needs a frame from 1, after the step before it."
            );
        automation::InputError wrong;
        auto events = automation::decode_input_events(each.find("events"), wrong);
        if (!events)
            return refused(
                "Step " + std::to_string(script.steps.size() + 1) +
                " of the input file: " + wrong.message + "."
            );
        last = static_cast<std::size_t>(*number);
        script.steps.push_back(InputStep{last, std::move(*events)});
    }
    return script;
}

} // namespace oa::kingdoms::app
