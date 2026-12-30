// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The steps of an input file (input_script.hpp).

#include "input_script.hpp"

#include "oa/formats/json.hpp"

#include <cstdint>
#include <utility>
#include <type_traits>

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
    std::string problem;
    const auto parsed = automation::open_input_file(text, problem);
    if (!parsed)
        return refused(std::move(problem));
    InputScript script;
    if (const auto* menu = parsed->find("menu")) {
        const auto* name = menu->string();
        if (name == nullptr)
            return refused("The input file's menu must be a name.");
        if (*name == "battlemenusingle" || *name == "choosemap" || *name == "viewmap" ||
            *name == "playerdialogue" || *name == "bod" || *name == "battlemenumulti")
            script.setup = *name;
        else if (*name != "mainmenu" && *name != "mainmenu1")
            return refused("The input file names an unavailable menu.");
        script.earlier_menu = *name == "mainmenu";
    }
    if (const auto* preview = parsed->find("battle_menu_preview")) {
        const auto wanted = preview->boolean();
        if (!wanted)
            return refused("The input file's battle_menu_preview must be true or false.");
        script.battle_menu_preview = *wanted;
    }
    if (const auto* match = parsed->find("skirmish")) {
        const auto* side = match->find("side");
        const auto units = [match](const char* key) {
            const auto* n = match->find(key);
            return n ? n->integer().value_or(-1) : -1;
        };
        const auto local = units("localUnits");
        const auto other = units("enemyUnits");
        if (!side || !side->string() || side->string()->empty() || local < 0 || other < 0 ||
            local > UINT16_MAX || other > UINT16_MAX || (local == 0) == (other == 0))
            return refused("A finished skirmish needs a side and exactly one surviving army.");
        auto& finish = script.skirmish.emplace();
        finish.side = *side->string();
        finish.local_units = static_cast<uint16_t>(local);
        finish.enemy_units = static_cast<uint16_t>(other);
        if (const auto* map = match->find("map")) {
            if (!map->string() || map->string()->empty() ||
                map->string()->find_first_of("/\\:") != std::string::npos)
                return refused("A skirmish map needs a name without a path.");
            finish.map = *map->string();
        }
        if (match->find("tick")) {
            const auto tick = units("tick");
            if (tick < 0 || tick > UINT32_MAX)
                return refused("Invalid skirmish tick.");
            finish.tick = static_cast<uint32_t>(tick);
        }
        if (const auto* seats = match->find("players")) {
            auto& players = finish.players.emplace();
            if (seats->type() != JsonType::array || seats->elements().size() != players.size())
                return refused("The skirmish needs two player results.");
            size_t index = 0;
            for (const auto& seat : seats->elements()) {
                auto& row = players[index++];
                const auto* name = seat.find("name");
                const auto* prefix = seat.find("side");
                auto number = [&](const char* field, auto& value) {
                    const auto* item = seat.find(field);
                    const auto n = item ? item->integer() : std::nullopt;
                    using Value = std::remove_reference_t<decltype(value)>;
                    if (!n || !std::in_range<Value>(*n))
                        return false;
                    value = static_cast<Value>(*n);
                    return true;
                };
                if (!name || !name->string() || !prefix || !prefix->string() ||
                    !number("colour", row.colour) || !number("built", row.built) ||
                    !number("kills", row.kills) || !number("losses", row.losses) ||
                    !number("ticks", row.ticks) || !number("score", row.score))
                    return refused("Incomplete or invalid skirmish result.");
                row.name = *name->string();
                row.side = *prefix->string();
            }
        }
    }
    if (const auto* sides = parsed->find("sides")) {
        const auto* player = sides->find("player");
        const auto* computer = sides->find("computer");
        if (!player || !player->string() || player->string()->empty() || !computer ||
            !computer->string() || computer->string()->empty())
            return refused("Skirmish sides need player and computer names.");
        script.sides = SkirmishSides{*player->string(), *computer->string()};
        if (const auto* both = sides->find("both_computers")) {
            const auto enabled = both->boolean();
            if (!enabled)
                return refused("The setting for two computers needs a boolean.");
            script.sides->both_computers = *enabled;
        }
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
    if (const auto* value = parsed->find("tile_edges")) {
        const auto enabled = value->boolean();
        if (!enabled)
            return refused("The tile edge report needs a boolean.");
        script.tile_edges = *enabled;
    }
    if (const auto* value = parsed->find("view_places")) {
        const auto enabled = value->boolean();
        if (!enabled)
            return refused("The view's places need a boolean.");
        script.view_places = *enabled;
    }
    if (const auto* value = parsed->find("list_texts")) {
        const auto enabled = value->boolean();
        if (!enabled)
            return refused("The list of texts needs a boolean.");
        script.list_texts = *enabled;
    }
    if (const auto* value = parsed->find("from_above")) {
        const auto enabled = value->boolean();
        if (!enabled)
            return refused("The view from above needs a boolean.");
        script.from_above = *enabled;
    }
    if (const auto* value = parsed->find("full_turn")) {
        constexpr int64_t most_percent = 1000;
        const auto percent = value->integer();
        if (!percent || *percent <= 0 || *percent > most_percent)
            return refused("A full turn needs its zoom in percent.");
        script.full_turn = static_cast<float>(*percent) / 100.0F;
    }
    if (const auto* value = parsed->find("camera_stops")) {
        constexpr int64_t most_stops = 100;
        const auto stops = value->integer();
        if (!script.full_turn || !stops || *stops <= 0 || *stops > most_stops)
            return refused("Camera stops need their number and a full turn's zoom.");
        script.camera_stops = static_cast<int>(*stops);
    }
    if (const auto* value = parsed->find("select_visible")) {
        const auto enabled = value->boolean();
        if (!enabled)
            return refused("The visible selection setting needs a boolean.");
        script.select_visible = *enabled;
    }
    if (const auto* value = parsed->find("play_past_end")) {
        const auto enabled = value->boolean();
        if (!enabled)
            return refused("Playing past the end needs a boolean.");
        script.play_past_end = *enabled;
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
            const auto* activate =
                move.type() == JsonType::object ? move.find("activate") : nullptr;
            const auto* cloak = move.type() == JsonType::object ? move.find("cloak") : nullptr;
            if (cloak && activate)
                return refused("A unit order is one of activate and cloak.");
            if (cloak)
                activate = cloak;
            if (activate && (!activate->boolean().value_or(false) || destroy ||
                             move.find("build") || move.find("x") || move.find("z")))
                return refused("An activate or cloak order takes a tick and a local slot.");
            const auto* attack = move.type() == JsonType::object ? move.find("target") : nullptr;
            const auto target = attack ? attack->integer().value_or(-1) : int64_t{0};
            if (attack && (target <= 0 || target > UINT16_MAX || destroy || activate ||
                           move.find("build") || move.find("x") || move.find("z")))
                return refused("An attack order takes a tick, a local slot and a target slot.");
            const auto* unload = move.type() == JsonType::object ? move.find("unload") : nullptr;
            if (unload && (!unload->boolean().value_or(false) || destroy || activate || attack ||
                           move.find("build") || !move.find("x") || !move.find("z")))
                return refused("An unload order takes a tick, a local slot and a map cell.");
            const auto* fire = move.type() == JsonType::object ? move.find("light") : nullptr;
            if (fire && (!fire->boolean().value_or(false) || destroy || activate || attack ||
                         unload || move.find("build") || move.find("slot")))
                return refused("A fire takes a tick and a map cell.");
            const auto flag = [&](const char* name) {
                const auto* value = move.type() == JsonType::object ? move.find(name) : nullptr;
                return value != nullptr;
            };
            const auto set = [&](const char* name) {
                return flag(name) && move.find(name)->boolean().value_or(false);
            };
            const bool other = destroy || activate || unload || fire || flag("build");
            const bool clear = flag("clear");
            const bool area = flag("to_x") || flag("to_z");
            const auto to_x = area ? field("to_x") : int64_t{0};
            const auto to_z = area ? field("to_z") : int64_t{0};
            if ((clear && (!set("clear") || other || attack)) || (area && !clear) || to_x < 0 ||
                to_z < 0 || to_x > INT32_MAX || to_z > INT32_MAX)
                return refused("A clearing order takes a tick, a local slot and one or two cells.");
            const bool strike = flag("strike");
            if (strike && (!set("strike") || other || attack || clear))
                return refused("An attack on the ground takes a tick, a local slot and a cell.");
            const bool guard = flag("guard");
            if (guard && (!set("guard") || other || clear || !attack))
                return refused("A guard order takes a tick, a local slot and a target slot.");
            const bool unit_only = destroy || activate || attack;
            const auto x = unit_only ? 0 : field("x");
            const auto z = unit_only ? 0 : field("z");
            if (tick < 0 || tick > UINT32_MAX ||
                (!script.moves.empty() && tick < script.moves.back().tick) ||
                (!fire && (slot <= 0 || slot > UINT16_MAX)) || x < 0 || x > INT32_MAX || z < 0 ||
                z > INT32_MAX)
                return refused("Match moves need ticks in order, a unit slot and a map cell.");
            script.moves.push_back(
                {static_cast<uint32_t>(tick),
                 fire ? 0 : static_cast<uint32_t>(slot),
                 static_cast<int32_t>(x),
                 static_cast<int32_t>(z)}
            );
            script.moves.back().self_destruct = destroy != nullptr;
            script.moves.back().activate = activate != nullptr && !cloak;
            script.moves.back().cloak = cloak != nullptr;
            script.moves.back().target = static_cast<uint32_t>(target);
            script.moves.back().unload = unload != nullptr;
            script.moves.back().light = fire != nullptr;
            script.moves.back().clear = clear;
            script.moves.back().area = area;
            script.moves.back().to_x = static_cast<int32_t>(to_x);
            script.moves.back().to_z = static_cast<int32_t>(to_z);
            script.moves.back().guard = guard;
            script.moves.back().strike = strike;
            if (const auto* product = move.find("build")) {
                const auto* name = product->string();
                if (!name || name->empty() || name->find('\0') != std::string::npos)
                    return refused("A build order needs a unit name.");
                script.moves.back().build = *name;
            }
        }
    }
    if (const auto* battle = parsed->find("battle")) {
        if (battle->type() != JsonType::array ||
            battle->elements().size() > automation::max_input_events)
            return refused("Expected a list of battle steps within the input event limit.");
        std::size_t tick = 0;
        for (const Json& each : battle->elements()) {
            const Json* at = each.type() == JsonType::object ? each.find("tick") : nullptr;
            const std::optional<int64_t> number = at != nullptr ? at->integer() : std::nullopt;
            if (!number || *number < 1 || static_cast<uint64_t>(*number) <= tick)
                return refused("Battle steps need ticks from 1, each after the step before it.");
            automation::InputError wrong;
            auto events = automation::decode_input_events(each.find("events"), wrong);
            if (!events)
                return refused("A battle step of the input file: " + wrong.message + ".");
            tick = static_cast<std::size_t>(*number);
            script.battle.push_back(InputStep{tick, std::move(*events)});
        }
    }
    auto read = automation::read_input_steps(*parsed);
    if (!read.problem.empty())
        return refused(std::move(read.problem));
    script.steps = std::move(read.steps);
    return script;
}

} // namespace oa::kingdoms::app
