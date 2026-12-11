// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/match_runtime.hpp"
#include "oa/sim/match_runtime/command.hpp"

#include "oa/core/world.h"
#include "oa/data/mission_types.hpp"

#include <cstdint>
#include <cstring>
#include <exception>
#include <span>
#include <string>
#include <string_view>

namespace oa::sim::match_runtime {
namespace {

void copy_text(char* out, std::size_t capacity, const char* text) noexcept {
    if (capacity == 0)
        return;
    std::size_t written = 0;
    if (text != nullptr) {
        while (written + 1 < capacity && text[written] != '\0') {
            out[written] = text[written];
            ++written;
        }
    }
    out[written] = '\0';
}

void copy_view(char* out, std::size_t capacity, std::string_view text) noexcept {
    if (capacity == 0)
        return;
    std::size_t written = 0;
    while (written + 1 < capacity && written < text.size()) {
        out[written] = text[written];
        ++written;
    }
    out[written] = '\0';
}

const char* short_order_name(std::string_view engine) noexcept {
    if (engine == "Move_Ground" || engine == "QMove" || engine == "VTOL_Move")
        return "move";
    if (engine == "Patrol" || engine == "QPatrol" || engine == "VTOL_Patrol" ||
        engine == "RepairPatrol" || engine == "VTOL_RepairPatrol")
        return "patrol";
    if (engine == "Attack_Chase" || engine == "Attack_NoMove" || engine == "Attack_Kamikaze" ||
        engine == "AirToAir" || engine == "AirToGround" || engine == "AirToGroundHover" ||
        engine == "AirStrike" || engine == "Suppress" || engine == "VTOL_SeekAttack")
        return "attack";
    if (engine == "Follow_Ground" || engine == "Guard_NoMove" || engine == "VTOL_Follow" ||
        engine == "VTOL_SeekGuard")
        return "guard";
    if (engine == "MobileBuild" || engine == "VTOL_MobileBuild" || engine == "BuildingBuild" ||
        engine == "BuildWeapon")
        return "build";
    if (engine == "Reclaim" || engine == "ReclaimUnit" || engine == "VTOL_Reclaim" ||
        engine == "VTOL_ReclaimUnit")
        return "reclaim";
    if (engine == "RepairUnit" || engine == "RepairUnitNoMove" || engine == "VTOL_RepairUnit")
        return "repair";
    if (engine == "Capture")
        return "capture";
    if (engine == "Resurrect")
        return "resurrect";
    if (engine == "AttackSpecial")
        return "dgun";
    if (engine == "Stop")
        return "stop";
    if (engine == "Wait" || engine == "WaitForAttack")
        return "wait";
    if (engine == "SelfDestruct" || engine == "SelfDestructFG")
        return "self_destruct";
    if (engine == "Activate")
        return "on";
    if (engine == "Deactivate")
        return "off";
    if (engine == "Standing_MoveOrder" || engine == "Standing_FireOrder")
        return "stance";
    return nullptr;
}

void write_order_name(char* out, uint8_t kind, const char* known_name) noexcept {
    if (known_name != nullptr && known_name[0] != '\0') {
        copy_text(out, 32, known_name);
        return;
    }
    const std::span<const std::string_view> names = data::mission_types::registered_names();
    std::string_view engine;
    if (kind < names.size())
        engine = names[kind];
    if (const char* short_name = short_order_name(engine)) {
        copy_text(out, 32, short_name);
        return;
    }
    if (engine.empty()) {
        copy_text(out, 32, "order");
        return;
    }
    copy_view(out, 32, engine);
}

bool construction_build(uint8_t kind) noexcept {
    return kind == mobile_build_kind || kind == vtol_mobile_build_kind ||
           kind == building_build_kind;
}

void append_json_string(std::string& out, std::string_view text) {
    static constexpr char hex[] = "0123456789abcdef";
    out.push_back('"');
    for (unsigned char byte : text) {
        if (byte == '\\' || byte == '"') {
            out.push_back('\\');
            out.push_back(static_cast<char>(byte));
        } else if (byte < 0x20) {
            out.append("\\u00");
            out.push_back(hex[byte >> 4]);
            out.push_back(hex[byte & 0x0f]);
        } else {
            out.push_back(static_cast<char>(byte));
        }
    }
    out.push_back('"');
}

} // namespace

std::string order_log_line(const IssuedOrder& order) {
    std::string line = "{\"kind\":\"order\",\"tick\":";
    line.append(std::to_string(order.tick));
    line.append(",\"seat\":");
    line.append(std::to_string(order.seat));
    line.append(",\"unit\":");
    line.append(std::to_string(order.unit));
    line.append(",\"type\":");
    append_json_string(line, order.type);
    line.append(",\"order\":");
    append_json_string(line, order.order);
    line.append(",\"x\":");
    line.append(std::to_string(order.x));
    line.append(",\"z\":");
    line.append(std::to_string(order.z));
    line.append(",\"target\":");
    if (order.has_target)
        line.append(std::to_string(order.target));
    else
        line.append("null");
    line.append(",\"build\":");
    if (order.has_build)
        append_json_string(line, order.build);
    else
        line.append("null");
    line.append(",\"queued\":");
    line.append(order.queued ? "true" : "false");
    line.append("}\n");
    return line;
}

bool Match::fill_issued_order(
    const sim::simulation_state::Order& order,
    bool queued,
    const char* known_name,
    IssuedOrder& notice
) const noexcept {
    const RuntimeOrder* held = runtime_order(&order);
    if (held == nullptr || held->unit == nullptr)
        return false;
    const oa::Unit& actor = held->unit->record;
    notice = IssuedOrder{};
    notice.tick = order.issue_tick;
    notice.seat = static_cast<int>(actor.owner_index) + 1;
    notice.unit = actor.id;
    notice.queued = queued;
    if (const oa::UnitDef* def = oa::world_unit_def_of(&state(), &actor))
        copy_text(notice.type, sizeof notice.type, def->unit_name);
    write_order_name(notice.order, order.kind, known_name);

    const sim::simulation_state::Unit* aimed = held->construction.target;
    if (aimed == nullptr)
        aimed = held->attack.target;
    if ((held->extra.command_flags & command_has_point) != 0) {
        notice.x = held->extra.destination[0];
        notice.z = held->extra.destination[2];
    } else if (aimed != nullptr) {
        notice.x = aimed->record.position.x;
        notice.z = aimed->record.position.z;
    }
    if (aimed != nullptr) {
        notice.has_target = true;
        notice.target = aimed->record.id;
    }

    if (std::strcmp(notice.order, "build") == 0 && construction_build(order.kind) &&
        held->construction.type_index > 0) {
        const auto built = static_cast<uint32_t>(held->construction.type_index);
        const oa::World& world = state();
        if (world.unit_defs != nullptr && built < world.unit_def_count &&
            world.unit_defs[built].unit_name[0] != '\0') {
            copy_text(notice.build, sizeof notice.build, world.unit_defs[built].unit_name);
            notice.has_build = true;
        }
    }
    return true;
}

void Match::report_given_order(
    sim::simulation_state::Order& order, bool queued, const char* known_name
) noexcept {
    if (order_hooks.order_given == nullptr || order_refused(order))
        return;
    IssuedOrder notice;
    if (!fill_issued_order(order, queued, known_name, notice))
        return;
    try {
        order_hooks.order_given(order_hooks.context, notice);
    } catch (const std::exception&) {
    } catch (...) {
    }
}

} // namespace oa::sim::match_runtime
