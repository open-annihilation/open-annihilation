// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "demo_export.hpp"

#include "oa/core/player.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace oa::app {
namespace {

constexpr int32_t kFixedUnit = 1 << 16;
constexpr int32_t kFullParts = 65536;
constexpr std::size_t kFlushBytes = 64 * 1024;

/// Appends a JSON string.
///
/// Quotes and slashes are escaped. Every byte outside ASCII is written as
/// \u00XX, so a recorder's single high byte stays valid UTF-8 and two runs
/// write the same bytes.
///
/// @param out the line being built
/// @param value the text
void append_string(std::string& out, std::string_view value) {
    static constexpr char hex[] = "0123456789abcdef";
    out.push_back('"');
    for (unsigned char byte : value) {
        if (byte == '\\' || byte == '"') {
            out.push_back('\\');
            out.push_back(static_cast<char>(byte));
        } else if (byte >= 0x20 && byte < 0x80) {
            out.push_back(static_cast<char>(byte));
        } else {
            out.append("\\u00");
            out.push_back(hex[byte >> 4]);
            out.push_back(hex[byte & 0x0f]);
        }
    }
    out.push_back('"');
}

/// Appends a decimal integer.
///
/// @param out the line being built
/// @param value the number
void append_number(std::string& out, int64_t value) {
    char buffer[32];
    const auto written = std::to_chars(buffer, buffer + sizeof buffer, value);
    if (written.ec != std::errc{}) {
        out.append("0");
        return;
    }
    out.append(buffer, static_cast<std::size_t>(written.ptr - buffer));
}

/// Appends a float in the general format, which does not depend on the locale.
///
/// @param out the line being built
/// @param value the number
void append_amount(std::string& out, float value) {
    char buffer[64];
    const auto written =
        std::to_chars(buffer, buffer + sizeof buffer, value, std::chars_format::general);
    if (written.ec != std::errc{}) {
        out.append("0");
        return;
    }
    out.append(buffer, static_cast<std::size_t>(written.ptr - buffer));
}

/// The characters of a fixed field up to its first NUL.
///
/// @param bytes the field
/// @param size its size
/// @return the text
std::string_view field_text(const char* bytes, std::size_t size) {
    std::size_t length = 0;
    while (length < size && bytes[length] != '\0')
        ++length;
    return {bytes, length};
}

/// Whole world units of a 16.16 position, toward zero.
///
/// @param fixed the position
/// @return the whole units
int32_t whole_units(int32_t fixed) {
    return fixed / kFixedUnit;
}

/// Health as 65536ths of the type's full health, rounded, and clamped.
///
/// @param health the unit's health
/// @param full the type's full health; zero yields zero
/// @return the fraction, from 0 to 65536
int32_t health_parts(int16_t health, uint32_t full) {
    if (full == 0)
        return 0;
    const int64_t scaled =
        (static_cast<int64_t>(health) * kFullParts + static_cast<int64_t>(full) / 2) /
        static_cast<int64_t>(full);
    if (scaled < 0)
        return 0;
    if (scaled > kFullParts)
        return kFullParts;
    return static_cast<int32_t>(scaled);
}

/// Build progress as 65536ths of a finished unit.
///
/// A remaining fraction of 0 is finished. A remaining fraction of 1 has not started.
///
/// @param remaining Unit.build_remaining, 1 unfinished through 0 finished
/// @return the fraction, from 0 to 65536
int32_t build_parts(float remaining) {
    if (!(remaining > 0.f))
        return kFullParts;
    if (remaining >= 1.f)
        return 0;
    const auto scaled = std::llround((1.0 - static_cast<double>(remaining)) * kFullParts);
    if (scaled <= 0)
        return 0;
    if (scaled >= kFullParts)
        return kFullParts;
    return static_cast<int32_t>(scaled);
}

/// The type name a tracks or event line uses.
///
/// @param world the match
/// @param type_index the unit's type
/// @return UnitDef.unit_name, or the index when that name is empty
std::string type_name(const World& world, uint16_t type_index) {
    if (world.unit_defs == nullptr || type_index == 0 || type_index >= world.unit_def_count)
        return std::to_string(type_index);
    const auto name = field_text(world.unit_defs[type_index].unit_name, 32);
    if (name.empty())
        return std::to_string(type_index);
    return std::string(name);
}

} // namespace

DemoExport::DemoExport(const std::filesystem::path& path) {
    out_.open(path, std::ios::binary | std::ios::trunc);
    if (!out_)
        throw std::runtime_error("could not write the demo export");
}

DemoExport::~DemoExport() {
    if (closed_)
        return;
    try {
        flush();
    } catch (const std::exception&) {
    }
}

void DemoExport::write_header(const DemoExportHeader& described) {
    std::string line = "{\"kind\":\"header\",\"format\":1,\"map\":";
    append_string(line, described.map);
    line.append(",\"recorder\":");
    append_string(line, described.recorder);
    line.append(",\"unit_table_sha256\":");
    append_string(line, described.unit_table_sha256);
    line.append(",\"mod\":");
    if (!described.mod) {
        line.append("null");
    } else {
        line.append("{\"id\":");
        append_string(line, described.mod->id);
        line.append(",\"version\":");
        append_string(line, described.mod->version);
        line.push_back('}');
    }
    line.append(",\"players\":[");
    for (std::size_t index = 0; index < described.players.size(); ++index) {
        if (index != 0)
            line.push_back(',');
        const auto& player = described.players[index];
        line.append("{\"slot\":");
        append_number(line, player.slot);
        line.append(",\"side\":");
        append_string(line, player.side);
        line.append(",\"colour\":");
        append_number(line, player.colour);
        line.append(",\"name\":");
        append_string(line, player.name);
        line.push_back('}');
    }
    line.push_back(']');
    line.push_back('}');
    emit(std::move(line));
}

void DemoExport::write_tracks(
    uint32_t tick, const World& world, DemoExportVelocity velocity, void* velocity_context
) {
    struct Row {
        uint16_t id = 0;
        uint8_t slot = 0;
        std::string type;
        int32_t x = 0;
        int32_t z = 0;
        int32_t health = 0;
        int32_t build = 0;
        int32_t along_x = 0;
        int32_t along_z = 0;
    };

    std::vector<Row> rows;
    if (world.units != nullptr) {
        for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
            const auto& unit = world.units[slot];
            if (unit.type_index == 0)
                continue;
            Row row;
            row.id = unit.id;
            row.slot = unit.owner_index;
            row.type = type_name(world, unit.type_index);
            row.x = whole_units(unit.position.x);
            row.z = whole_units(unit.position.z);
            const uint32_t full =
                unit.type_index < world.unit_def_count && world.unit_defs != nullptr
                    ? world.unit_defs[unit.type_index].max_damage
                    : 0;
            row.health = health_parts(unit.health, full);
            row.build = build_parts(unit.build_remaining);
            if (unit.movement != 0 && velocity != nullptr)
                velocity(velocity_context, unit.id, row.along_x, row.along_z);
            rows.push_back(std::move(row));
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& first, const Row& second) {
        return first.id < second.id;
    });
    std::string line = "{\"kind\":\"tracks\",\"tick\":";
    append_number(line, tick);
    line.append(",\"units\":[");
    for (std::size_t index = 0; index < rows.size(); ++index) {
        if (index != 0)
            line.push_back(',');
        const auto& row = rows[index];
        line.push_back('[');
        append_number(line, row.id);
        line.push_back(',');
        append_number(line, row.slot);
        line.push_back(',');
        append_string(line, row.type);
        line.push_back(',');
        append_number(line, row.x);
        line.push_back(',');
        append_number(line, row.z);
        line.push_back(',');
        append_number(line, row.health);
        line.push_back(',');
        append_number(line, row.build);
        line.push_back(',');
        append_number(line, row.along_x);
        line.push_back(',');
        append_number(line, row.along_z);
        line.push_back(']');
    }
    line.append("]}");
    emit(std::move(line));
}

void DemoExport::write_created(
    uint32_t tick, uint32_t id, uint8_t slot, std::string_view type, int32_t x, int32_t z
) {
    std::string line = "{\"kind\":\"created\",\"tick\":";
    append_number(line, tick);
    line.append(",\"id\":");
    append_number(line, id);
    line.append(",\"slot\":");
    append_number(line, slot);
    line.append(",\"type\":");
    append_string(line, type);
    line.append(",\"x\":");
    append_number(line, x);
    line.append(",\"z\":");
    append_number(line, z);
    line.push_back('}');
    emit(std::move(line));
}

void DemoExport::write_builder(uint32_t tick, uint32_t id, uint32_t builder) {
    std::string line = "{\"kind\":\"builder\",\"tick\":";
    append_number(line, tick);
    line.append(",\"id\":");
    append_number(line, id);
    line.append(",\"builder\":");
    append_number(line, builder);
    line.push_back('}');
    emit(std::move(line));
}

void DemoExport::write_finished(uint32_t tick, uint32_t id) {
    std::string line = "{\"kind\":\"finished\",\"tick\":";
    append_number(line, tick);
    line.append(",\"id\":");
    append_number(line, id);
    line.push_back('}');
    emit(std::move(line));
}

void DemoExport::write_killed(uint32_t tick, uint32_t id, uint8_t slot, std::string_view type) {
    std::string line = "{\"kind\":\"killed\",\"tick\":";
    append_number(line, tick);
    line.append(",\"id\":");
    append_number(line, id);
    line.append(",\"slot\":");
    append_number(line, slot);
    line.append(",\"type\":");
    append_string(line, type);
    line.push_back('}');
    emit(std::move(line));
}

void DemoExport::write_shot(
    uint32_t tick,
    uint32_t id,
    std::string_view weapon,
    std::optional<uint32_t> target,
    int32_t x,
    int32_t z
) {
    std::string line = "{\"kind\":\"shot\",\"tick\":";
    append_number(line, tick);
    line.append(",\"id\":");
    append_number(line, id);
    line.append(",\"weapon\":");
    append_string(line, weapon);
    line.append(",\"target\":");
    if (target)
        append_number(line, *target);
    else
        line.append("null");
    line.append(",\"x\":");
    append_number(line, x);
    line.append(",\"z\":");
    append_number(line, z);
    line.push_back('}');
    emit(std::move(line));
}

void DemoExport::write_give(
    uint32_t tick, uint8_t from, uint8_t to, std::string_view what, float amount
) {
    std::string line = "{\"kind\":\"give\",\"tick\":";
    append_number(line, tick);
    line.append(",\"from\":");
    append_number(line, from);
    line.append(",\"to\":");
    append_number(line, to);
    line.append(",\"what\":");
    append_string(line, what);
    line.append(",\"amount\":");
    append_amount(line, amount);
    line.push_back('}');
    emit(std::move(line));
}

void DemoExport::write_end(
    uint32_t tick, std::span<const DemoExportSeat> seats, std::string_view summary
) {
    std::string line = "{\"kind\":\"end\",\"tick\":";
    append_number(line, tick);
    line.append(",\"players\":[");
    for (std::size_t index = 0; index < seats.size(); ++index) {
        if (index != 0)
            line.push_back(',');
        const auto& seat = seats[index];
        line.append("{\"slot\":");
        append_number(line, seat.slot);
        line.append(",\"units\":");
        append_number(line, seat.units);
        line.append(",\"commander\":");
        line.append(seat.commander ? "true" : "false");
        line.push_back('}');
    }
    line.append("],\"summary\":");
    append_string(line, summary);
    line.push_back('}');
    emit(std::move(line));
}

DemoExportSeat DemoExport::seat_of(const World& world, uint8_t slot) {
    DemoExportSeat seat;
    seat.slot = slot;
    if (world.units == nullptr)
        return seat;
    for (uint32_t index = 1; index < world.unit_slot_count; ++index) {
        const auto& unit = world.units[index];
        if (unit.type_index == 0 || unit.owner_index != slot)
            continue;
        ++seat.units;
        if (world.unit_defs != nullptr && unit.type_index < world.unit_def_count &&
            (world.unit_defs[unit.type_index].abilities & OA_UNIT_DEF_ABILITY_COMMANDER) != 0)
            seat.commander = true;
    }
    return seat;
}

void DemoExport::close() {
    if (closed_)
        return;
    flush();
    out_.close();
    closed_ = true;
    if (!out_)
        throw std::runtime_error("could not write the demo export");
}

void DemoExport::emit(std::string line) {
    line.push_back('\n');
    pending_.append(line);
    if (pending_.size() >= kFlushBytes)
        flush();
}

void DemoExport::flush() {
    if (pending_.empty())
        return;
    out_.write(pending_.data(), static_cast<std::streamsize>(pending_.size()));
    pending_.clear();
    if (!out_)
        throw std::runtime_error("could not write the demo export");
}

} // namespace oa::app
