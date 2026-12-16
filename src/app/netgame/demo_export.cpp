// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "demo_export.hpp"

#include "oa/base/text/float_text.hpp"
#include "oa/core/player.h"
#include "oa/core/projectile.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/weapon_def.h"
#include "oa/core/world.h"
#include "oa/formats/oademo/oademo.hpp"
#include "oa/formats/tad.hpp"
#include "oa/netgame/player_slots.hpp"
#include "oa/netgame/records.hpp"
#include "oa/netgame/wire_rules.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <initializer_list>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

constexpr int32_t kFixedUnit = 1 << 16;
constexpr int32_t kFullParts = 65536;
constexpr std::size_t kFlushBytes = 64 * 1024;
/// The file's own buffer. A flush that fits reaches the system as one write.
constexpr std::size_t kFileBufferBytes = 1024 * 1024;
constexpr const char* kWriteFailure = "could not write the demo export";

/// Appends a JSON string.
///
/// Quotes and slashes are escaped. A byte below 0x20 is written as \u00XX.
/// Every other byte is written as itself, so UTF-8 from the game's code page
/// stays UTF-8 and two runs write the same bytes.
///
/// @param out the line being built
/// @param value the text, as UTF-8
void append_string(std::string& out, std::string_view value) {
    static constexpr char hex[] = "0123456789abcdef";
    out.push_back('"');
    for (unsigned char byte : value) {
        if (byte == '\\' || byte == '"') {
            out.push_back('\\');
            out.push_back(static_cast<char>(byte));
        } else if (byte >= 0x20) {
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

/// Appends a float in the general format, which does not depend on the locale:
/// the shortest text that reads back as the float, as std::to_chars writes it.
/// float_text writes it here, since the macOS and iOS releases the engine
/// supports lack std::to_chars for a float.
///
/// A NaN or an infinity is JSON null: the amount is not a quantity.
///
/// @param out the line being built
/// @param value the number
void append_amount(std::string& out, float value) {
    if (!std::isfinite(value)) {
        out.append("null");
        return;
    }
    char buffer[oa::base::text::float_text_length];
    const char* end = oa::base::text::float_text(buffer, value);
    out.append(buffer, static_cast<std::size_t>(end - buffer));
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

/// arm, core, watcher, or the side number for any other recorded side.
///
/// @param side the lobby block's side
/// @param watcher whether that block marks a watcher
/// @return the name the header writes
std::string side_word(uint8_t side, bool watcher) {
    if (watcher)
        return "watcher";
    if (side == static_cast<uint8_t>(oa::formats::tad::RecordedSide::arm))
        return "arm";
    if (side == static_cast<uint8_t>(oa::formats::tad::RecordedSide::core))
        return "core";
    return std::to_string(side);
}

/// The recorded player a record came from.
///
/// @param world the replay's world
/// @param sender_id the record's sender
/// @return that mirrored player, or null
const Player* mirrored_sender(const World& world, uint32_t sender_id) {
    for (const auto& player : world.game.players) {
        if (player.in_use != 0 && player.status == OA_PLAYER_STATUS_MIRRORED &&
            player.player_id == sender_id && player.index < OA_PLAYER_COUNT)
            return &player;
    }
    return nullptr;
}

/// The weapon's section name, else its display name, else the id in decimal.
///
/// @param world the replay's world
/// @param weapon the weapon id
/// @return the name the export writes
std::string weapon_name(const World& world, uint16_t weapon) {
    const WeaponDef* found = nullptr;
    const auto consider = [&](const WeaponDef& defined) {
        if (found != nullptr || oa_weapon_def_id(&defined) != weapon)
            return;
        if (defined.key[0] == '\0' && defined.name[0] == '\0')
            return;
        found = &defined;
    };
    for (uint32_t index = 0; index < OA_WEAPON_DEF_COUNT; ++index)
        consider(world.game.weapon_defs[index]);
    if (world.extra_weapon_defs != nullptr) {
        for (uint32_t index = 0; index < world.extra_weapon_def_count; ++index)
            consider(world.extra_weapon_defs[index]);
    }
    if (found == nullptr)
        return std::to_string(weapon);
    const char* bytes = found->key[0] != '\0' ? found->key : found->name;
    const std::size_t room = found->key[0] != '\0' ? sizeof found->key : sizeof found->name;
    std::string label;
    for (std::size_t index = 0; index < room && bytes[index] != '\0'; ++index)
        label.push_back(bytes[index]);
    return label;
}

/// Whether `ids` already names `id`.
///
/// @param ids the units a line was written for
/// @param id the unit
/// @return true when `id` is in `ids`
bool listed(const std::vector<uint32_t>& ids, uint32_t id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

/// The other slots this player counts as allies, in slot order.
///
/// The player is not included. A slot past the table, or a row of zeros,
/// is allied with nobody.
///
/// @param world the match
/// @param slot the player
/// @return those slots
std::vector<uint8_t> allies_of(const World& world, uint8_t slot) {
    std::vector<uint8_t> allies;
    if (slot >= OA_PLAYER_COUNT)
        return allies;
    const auto& player = world.game.players[slot];
    for (uint8_t other = 0; other < OA_PLAYER_COUNT; ++other) {
        if (other != slot && player.alliance[other] != 0)
            allies.push_back(other);
    }
    return allies;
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

DemoExportPlayer
header_player(uint8_t slot, uint8_t side, uint8_t colour, bool watcher, std::string_view name) {
    DemoExportPlayer player;
    player.slot = slot;
    player.side = side_word(side, watcher);
    player.colour = colour;
    player.name = std::string(name);
    return player;
}

std::string match_unit_table_sha256(const World& world) {
    std::vector<uint8_t> checks;
    if (world.unit_defs != nullptr) {
        for (uint32_t index = 1; index < world.unit_def_count; ++index) {
            const auto& def = world.unit_defs[index];
            oa::netgame::UnitDefHandshakeRecord check{};
            check.subtype = static_cast<uint8_t>(oa::netgame::HandshakeSubtype::def_checksum);
            check.key = def.fbi_hash;
            check.value = def.content_checksum;
            std::array<uint8_t, oa::formats::tad::layout::unit_check_record_bytes> bytes{};
            std::size_t written = 0;
            if (oa::netgame::encode_record(check, bytes.data(), bytes.size(), &written) ==
                oa::netgame::WireError::ok)
                checks.insert(checks.end(), bytes.begin(), bytes.end());
        }
    }
    return oa::formats::oademo::unit_table_digest(checks).sha256;
}

DemoExport::DemoExport(const std::filesystem::path& path, DemoExportFlush flush) : flush_(flush) {
    out_ = oa::platform::open_file(path, "wb");
    if (out_ == nullptr)
        throw std::runtime_error(kWriteFailure);
    // The library allocates the buffer. Without it the stream keeps its own
    // smaller one, and only a flush that fits that one is a single write.
    (void)std::setvbuf(out_, nullptr, _IOFBF, kFileBufferBytes);
}

DemoExport::~DemoExport() {
    if (closed_ || out_ == nullptr)
        return;
    try {
        flush();
    } catch (const std::exception&) {
    }
    (void)std::fclose(out_);
    out_ = nullptr;
}

void DemoExport::write_header(const DemoExportHeader& described) {
    std::string line = "{\"kind\":\"header\",\"format\":1,\"map\":";
    append_string(line, oa::formats::oademo::utf8_of(described.map));
    line.append(",\"recorder\":");
    append_string(line, oa::formats::oademo::utf8_of(described.recorder));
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
        append_string(line, oa::formats::oademo::utf8_of(player.name));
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

void DemoExport::write_economy(uint32_t tick, std::span<const DemoExportEconomy> players) {
    std::string line = "{\"kind\":\"economy\",\"tick\":";
    append_number(line, tick);
    line.append(",\"players\":[");
    for (std::size_t index = 0; index < players.size(); ++index) {
        if (index != 0)
            line.push_back(',');
        const auto& figures = players[index];
        line.push_back('[');
        append_number(line, figures.slot);
        for (const float amount :
             {figures.metal,
              figures.metal_storage,
              figures.metal_income,
              figures.metal_spending,
              figures.energy,
              figures.energy_storage,
              figures.energy_income,
              figures.energy_spending}) {
            line.push_back(',');
            append_amount(line, amount);
        }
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
    remember_line(true, id);
    clear_dead(id);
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
    if (listed(dead_ids_, id))
        return;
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
    remember_line(false, id);
    dead_ids_.push_back(id);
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

void DemoExport::write_alliance(uint32_t tick, uint8_t slot, std::span<const uint8_t> allies) {
    std::string line = "{\"kind\":\"alliance\",\"tick\":";
    append_number(line, tick);
    line.append(",\"slot\":");
    append_number(line, slot);
    line.append(",\"allies\":[");
    for (std::size_t index = 0; index < allies.size(); ++index) {
        if (index != 0)
            line.push_back(',');
        append_number(line, allies[index]);
    }
    line.append("]}");
    emit(std::move(line));
}

void DemoExport::note_alliances(uint32_t tick, const World& world, uint8_t players) {
    const uint8_t count =
        players < OA_PLAYER_COUNT ? players : static_cast<uint8_t>(OA_PLAYER_COUNT);
    for (uint8_t slot = 0; slot < count; ++slot) {
        std::vector<uint8_t> allies = allies_of(world, slot);
        if (slot < alliance_rows_.size() && alliance_rows_[slot].has_value() &&
            *alliance_rows_[slot] == allies)
            continue;
        write_alliance(tick, slot, allies);
        if (alliance_rows_.size() <= slot)
            alliance_rows_.resize(static_cast<std::size_t>(slot) + 1);
        alliance_rows_[slot] = std::move(allies);
    }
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
        line.append(",\"allies\":[");
        for (std::size_t ally = 0; ally < seat.allies.size(); ++ally) {
            if (ally != 0)
                line.push_back(',');
            append_number(line, seat.allies[ally]);
        }
        line.append("]}");
    }
    line.append("],\"summary\":");
    append_string(line, summary);
    line.push_back('}');
    emit(std::move(line));
}

DemoExportEconomy DemoExport::economy_of(const World& world, uint8_t slot) {
    DemoExportEconomy figures;
    figures.slot = slot;
    if (slot >= OA_PLAYER_COUNT)
        return figures;
    const auto& player = world.game.players[slot];
    figures.metal = player.metal;
    figures.metal_storage = player.metal_storage;
    figures.metal_income = player.metal_produced;
    figures.metal_spending = player.metal_requested;
    figures.energy = player.energy;
    figures.energy_storage = player.energy_storage;
    figures.energy_income = player.energy_produced;
    figures.energy_spending = player.energy_requested;
    return figures;
}

void DemoExport::introduce_units(const World& world, std::vector<DemoExportWatch>& seen) {
    if (world.units != nullptr) {
        for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
            const auto& unit = world.units[slot];
            if (unit.type_index == 0)
                continue;
            write_created(
                world.game.tick,
                unit.id,
                unit.owner_index,
                type_name(world, unit.type_index),
                whole_units(unit.position.x),
                whole_units(unit.position.z)
            );
        }
    }
    remember_units(world, seen);
    clear_frame();
}

void DemoExport::note_created(const World& world, uint16_t unit) {
    if (world.units == nullptr || unit == 0 || unit >= world.unit_slot_count)
        return;
    const auto& made = world.units[unit];
    if (made.type_index == 0)
        return;
    write_created(
        world.game.tick,
        made.id,
        made.owner_index,
        type_name(world, made.type_index),
        whole_units(made.position.x),
        whole_units(made.position.z)
    );
}

void DemoExport::note_finished(const World& world, uint16_t unit, uint16_t builder) {
    if (world.units == nullptr || unit == 0 || unit >= world.unit_slot_count ||
        builder >= world.unit_slot_count)
        return;
    // A recording names both units by their ids, and the builder as 0 when
    // that slot holds none.
    const uint32_t builder_id = builder != 0 ? world.units[builder].id : 0u;
    write_builder(world.game.tick, world.units[unit].id, builder_id);
}

void DemoExport::note_died(const World& world, uint16_t unit) {
    if (world.units == nullptr || unit == 0 || unit >= world.unit_slot_count)
        return;
    const auto& dying = world.units[unit];
    if (dying.type_index == 0)
        return;
    write_killed(world.game.tick, dying.id, dying.owner_index, type_name(world, dying.type_index));
}

void DemoExport::note_shot(
    const World& world, const Projectile& shot, const FixedVec3* aim, uint16_t target_unit
) {
    const WeaponDef* weapon = world_weapon_def(&world, shot.def);
    // A recorded shot names both units by their slots, as these do.
    const uint32_t shooter = oa_unit_slot_from_ref(shot.source);
    std::optional<uint32_t> target;
    if (target_unit != 0)
        target = target_unit;
    const FixedVec3& point = aim != nullptr ? *aim : shot.target;
    write_shot(
        world.game.tick,
        shooter,
        weapon_name(world, weapon != nullptr ? oa_weapon_def_id(weapon) : uint16_t{}),
        target,
        whole_units(point.x),
        whole_units(point.z)
    );
}

void DemoExport::note_given(const World& world, uint8_t from, uint8_t to) {
    write_give(world.game.tick, from, to, "unit", 1.f);
}

DemoExportSeat DemoExport::seat_of(const World& world, uint8_t slot) {
    DemoExportSeat seat;
    seat.slot = slot;
    if (world.units != nullptr) {
        for (uint32_t index = 1; index < world.unit_slot_count; ++index) {
            const auto& unit = world.units[index];
            if (unit.type_index == 0 || unit.owner_index != slot)
                continue;
            ++seat.units;
            if (world.unit_defs != nullptr && unit.type_index < world.unit_def_count &&
                (world.unit_defs[unit.type_index].abilities & OA_UNIT_DEF_ABILITY_COMMANDER) != 0)
                seat.commander = true;
        }
    }
    seat.allies = allies_of(world, slot);
    return seat;
}

void DemoExport::admit_record(
    const World& world,
    uint32_t sender_id,
    uint8_t recorder_protocol,
    const uint8_t* record,
    std::size_t size
) {
    if (record == nullptr || size == 0)
        return;
    const Player* sender = mirrored_sender(world, sender_id);
    if (sender == nullptr)
        return;
    namespace records = oa::netgame;
    const auto type = record[0];
    if (type == static_cast<uint8_t>(records::RecordType::unit_created)) {
        records::UnitCreatedRecord created{};
        if (records::decode_record(record, size, &created) != records::WireError::ok)
            return;
        if (created.unit_index == 0 || created.unit_index >= world.unit_slot_count)
            return;
        if (sender->first_unit == 0)
            return;
        if (created.unit_def_index == 0 || created.unit_def_index >= world.unit_def_count)
            return;
        const auto& present = world.units[created.unit_index];
        // A second copy of the unit already in the slot is the same instance,
        // whichever recorder protocol wrote it.
        (void)recorder_protocol;
        const bool repeats =
            present.type_index != 0 && present.type_index == created.unit_def_index &&
            present.owner_index == sender->index && present.position.x == created.position[0] &&
            present.position.z == created.position[2];
        if (repeats)
            return;
        if (present.type_index != 0)
            write_killed(
                world.game.tick,
                present.id,
                present.owner_index,
                type_name(world, present.type_index)
            );
        write_created(
            world.game.tick,
            created.unit_index,
            sender->index,
            type_name(world, created.unit_def_index),
            whole_units(created.position[0]),
            whole_units(created.position[2])
        );
        return;
    }
    if (type == static_cast<uint8_t>(records::RecordType::builder_link)) {
        records::BuilderLinkRecord link{};
        if (records::decode_record(record, size, &link) != records::WireError::ok)
            return;
        if (link.subject_unit_index == 0)
            return;
        write_builder(world.game.tick, link.subject_unit_index, link.source_unit_index);
        return;
    }
    if (type == static_cast<uint8_t>(records::RecordType::unit_killed)) {
        records::UnitKilledRecord killed{};
        if (records::decode_record(record, size, &killed) != records::WireError::ok)
            return;
        if (killed.unit_index == 0 || killed.unit_index >= world.unit_slot_count)
            return;
        const auto& present = world.units[killed.unit_index];
        if (present.type_index == 0)
            return;
        write_killed(
            world.game.tick,
            killed.unit_index,
            present.owner_index,
            type_name(world, present.type_index)
        );
        return;
    }
    if (type == static_cast<uint8_t>(records::RecordType::weapon_fire) ||
        type == static_cast<uint8_t>(records::WideRecordType::weapon_fire)) {
        records::WideWeaponFireRecord fire{};
        if (type == static_cast<uint8_t>(records::WideRecordType::weapon_fire)) {
            if (records::decode_record(record, size, &fire) != records::WireError::ok)
                return;
        } else {
            records::WeaponFireRecord narrow{};
            if (records::decode_record(record, size, &narrow) != records::WireError::ok)
                return;
            fire = records::widen(narrow);
        }
        std::optional<uint32_t> target;
        if (fire.target_unit_index != 0)
            target = fire.target_unit_index;
        write_shot(
            world.game.tick,
            fire.source_unit_index,
            weapon_name(world, fire.weapon_id),
            target,
            whole_units(fire.target[0]),
            whole_units(fire.target[2])
        );
        return;
    }
    if (type == static_cast<uint8_t>(records::RecordType::resource_give)) {
        records::ResourceGiveRecord give{};
        if (records::decode_record(record, size, &give) != records::WireError::ok)
            return;
        const auto word = resource_gift(give.subtype);
        if (word.empty())
            return;
        const auto from = records::player_slot_of(world.game, give.from_id);
        const auto to = records::player_slot_of(world.game, give.to_id);
        if (from == records::no_player_slot || to == records::no_player_slot)
            return;
        write_give(world.game.tick, from, to, word, give.amount);
        return;
    }
    if (type == static_cast<uint8_t>(records::RecordType::unit_transfer)) {
        records::UnitTransferRecord transfer{};
        if (records::decode_record(record, size, &transfer) != records::WireError::ok)
            return;
        const auto to = records::player_slot_of(world.game, transfer.new_owner_id);
        if (to == records::no_player_slot)
            return;
        write_give(world.game.tick, sender->index, to, "unit", 1.f);
    }
}

void DemoExport::remember_units(const World& world, std::vector<DemoExportWatch>& seen) const {
    seen.assign(world.unit_slot_count, {});
    if (world.units == nullptr)
        return;
    for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
        const auto& unit = world.units[slot];
        if (unit.type_index == 0)
            continue;
        auto& prior = seen[slot];
        prior.occupied = true;
        prior.id = unit.id;
        prior.type = unit.type_index;
        prior.owner = unit.owner_index;
        prior.killed = false;
        prior.unfinished = unit.build_remaining > 0.f;
        prior.finished = !(unit.build_remaining > 0.f);
    }
}

void DemoExport::note_frame(const World& world, std::vector<DemoExportWatch>& seen) {
    if (seen.size() < world.unit_slot_count)
        seen.resize(world.unit_slot_count);
    if (world.units == nullptr) {
        clear_frame();
        return;
    }
    for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
        const auto& unit = world.units[slot];
        auto& prior = seen[slot];
        const bool live = unit.type_index != 0;
        // A create record this frame is a new instance, even when it keeps
        // the slot's type and owner. Its killed line was written first.
        const bool arrived = live && wrote_created(unit.id);
        const bool same = prior.occupied && live && !arrived && prior.type == unit.type_index &&
                          prior.owner == unit.owner_index && prior.id == unit.id;
        const bool replaced = prior.occupied && !same;
        if (replaced && !prior.killed && !wrote_killed(prior.id))
            write_killed(world.game.tick, prior.id, prior.owner, type_name(world, prior.type));
        if (live && !same && !arrived) {
            write_created(
                world.game.tick,
                unit.id,
                unit.owner_index,
                type_name(world, unit.type_index),
                whole_units(unit.position.x),
                whole_units(unit.position.z)
            );
        }
        const bool full = live && !(unit.build_remaining > 0.f);
        if (same && prior.unfinished && full && !prior.finished)
            write_finished(world.game.tick, unit.id);
        if (!live) {
            clear_dead(prior.id);
            prior = {};
            continue;
        }
        const bool fresh = !same;
        prior.occupied = true;
        prior.id = unit.id;
        prior.type = unit.type_index;
        prior.owner = unit.owner_index;
        if (fresh) {
            prior.killed = listed(dead_ids_, unit.id);
            prior.finished = full;
            prior.unfinished = !full;
        } else {
            if (listed(dead_ids_, unit.id))
                prior.killed = true;
            if (full)
                prior.finished = true;
            prior.unfinished = !full;
        }
    }
    clear_frame();
}

void DemoExport::clear_dead(uint32_t id) {
    const auto found = std::find(dead_ids_.begin(), dead_ids_.end(), id);
    if (found != dead_ids_.end())
        dead_ids_.erase(found);
}

bool DemoExport::wrote_created(uint32_t id) const {
    return listed(created_ids_, id);
}

bool DemoExport::wrote_killed(uint32_t id) const {
    return listed(killed_ids_, id);
}

void DemoExport::remember_line(bool created, uint32_t id) {
    auto& ids = created ? created_ids_ : killed_ids_;
    if (!listed(ids, id))
        ids.push_back(id);
}

void DemoExport::clear_frame() {
    created_ids_.clear();
    killed_ids_.clear();
}

void DemoExport::flush_lines() {
    if (closed_)
        return;
    flush();
}

void DemoExport::close() {
    if (closed_)
        return;
    closed_ = true;
    bool written = true;
    try {
        flush();
    } catch (const std::exception&) {
        written = false;
    }
    if (out_ != nullptr && std::fclose(out_) != 0)
        written = false;
    out_ = nullptr;
    if (!written)
        throw std::runtime_error(kWriteFailure);
}

void DemoExport::emit(std::string line) {
    line.push_back('\n');
    pending_.append(line);
    if (flush_ == DemoExportFlush::by_size && pending_.size() >= kFlushBytes)
        flush();
}

void DemoExport::flush() {
    if (pending_.empty() || out_ == nullptr)
        return;
    const std::size_t written = std::fwrite(pending_.data(), 1, pending_.size(), out_);
    const bool whole = written == pending_.size();
    pending_.clear();
    if (!whole || std::fflush(out_) != 0)
        throw std::runtime_error(kWriteFailure);
}

} // namespace oa::app
