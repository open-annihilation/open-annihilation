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
    if (const auto* sides = parsed->find("sides")) {
        const auto* player = sides->find("player");
        const auto* computer = sides->find("computer");
        if (!player || !player->string() || player->string()->empty() || !computer ||
            !computer->string() || computer->string()->empty())
            return refused("Skirmish sides need player and computer names.");
        script.sides = SkirmishSides{*player->string(), *computer->string()};
    }
    if (const auto* value = parsed->find("random_start_locations")) {
        script.random_start_locations = value->boolean();
        if (!script.random_start_locations)
            return refused("The start location setting needs a boolean.");
    }
    if (const auto* dialog = parsed->find("dialog")) {
        const auto* message = parsed->find("message");
        if (!dialog->string() || dialog->string()->empty() || !message || !message->string())
            return refused("The input file needs a dialog name and message text.");
        script.dialog = *dialog->string();
        script.message = *message->string();
        if (const auto* language = parsed->find("language")) {
            if (!language->string())
                return refused("The dialog language must be a name.");
            script.language = *language->string();
        }
    }
    if (const auto* value = parsed->find("view_unit")) {
        const auto slot = value->integer();
        if (!slot || *slot <= 0 || *slot > UINT16_MAX)
            return refused("The battle view needs a positive unit slot.");
        script.view_unit = static_cast<std::size_t>(*slot);
    }
    if (const auto* value = parsed->find("show_damage")) {
        const auto enabled = value->boolean();
        if (!enabled)
            return refused("The damage bar setting needs a boolean.");
        script.show_damage = *enabled;
    }
    if (const auto* value = parsed->find("select_visible")) {
        const auto enabled = value->boolean();
        if (!enabled)
            return refused("The visible selection setting needs a boolean.");
        script.select_visible = *enabled;
    }
    if (const auto* moves = parsed->find("moves")) {
        if (moves->type() != JsonType::array ||
            moves->elements().size() > automation::max_input_events)
            return refused("Expected a list of match moves within the input event limit.");
        for (const auto& move : moves->elements()) {
            const auto field = [&](const char* name) {
                const auto* value = move.type() == JsonType::object ? move.find(name) : nullptr;
                return value ? value->integer().value_or(-1) : int64_t{-1};
            };
            const auto tick = field("tick");
            const auto slot = field("slot");
            const auto* destroy =
                move.type() == JsonType::object ? move.find("self_destruct") : nullptr;
            if (destroy && (!destroy->boolean().value_or(false) || move.find("build") ||
                            move.find("x") || move.find("z")))
                return refused("A self-destruct order takes a tick and a local slot.");
            const auto x = destroy ? 0 : field("x");
            const auto z = destroy ? 0 : field("z");
            if (tick < 0 || tick > UINT32_MAX ||
                (!script.moves.empty() && tick < script.moves.back().tick) || slot <= 0 ||
                slot > UINT16_MAX || x < 0 || x > INT32_MAX || z < 0 || z > INT32_MAX)
                return refused("Match moves need ticks in order, a unit slot and a map cell.");
            script.moves.push_back(
                {static_cast<uint32_t>(tick),
                 static_cast<uint32_t>(slot),
                 static_cast<int32_t>(x),
                 static_cast<int32_t>(z)}
            );
            script.moves.back().self_destruct = destroy != nullptr;
            if (const auto* product = move.find("build")) {
                const auto* name = product->string();
                if (!name || name->empty() || name->find('\0') != std::string::npos)
                    return refused("A build order needs a unit name.");
                script.moves.back().build = *name;
            }
        }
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
