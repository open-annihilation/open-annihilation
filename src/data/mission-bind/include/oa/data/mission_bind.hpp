// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission fields and the schema's unit, start-position and feature tables.
// Both games call this. Each game supplies its own records and the scale,
// the pool granule and the immunity rule that differ.
#pragma once

#include "oa/formats/tdf.hpp"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace oa::data::mission_bind {

/// Returns the mission's name.
///
/// @param file mission record
/// @return the name field
template <typename File>
[[nodiscard]] const char* mission_name(const File* file) noexcept {
    return file->mission_name;
}

/// Returns the mission file's size.
///
/// @param file mission record
/// @return the size field
template <typename File>
[[nodiscard]] int32_t mission_file_size(const File* file) noexcept {
    return file->mission_file_size;
}

/// Returns the mission's index in the campaign.
///
/// @param file mission record
/// @return the index field
template <typename File>
[[nodiscard]] int32_t mission_index(const File* file) noexcept {
    return file->mission_index;
}

/// Places a horizontal map coordinate.
///
/// The value is multiplied by the caller's scale, then shifted left 16.
/// A scale of 1 is the shift alone.
///
/// @param value coordinate from the file
/// @param scale map-cell scale
/// @return the placed coordinate
[[nodiscard]] inline int32_t placed_horizontal(int32_t value, int32_t scale) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(value) * static_cast<uint32_t>(scale) << 16);
}

/// Places a vertical map coordinate. The scale is not applied.
///
/// @param value coordinate from the file
/// @return the placed coordinate
[[nodiscard]] inline int32_t placed_vertical(int32_t value) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(value) << 16);
}

/// Scales a special or feature coordinate. A scale of 1 leaves the value unchanged.
///
/// @param value coordinate from the file
/// @param scale map-cell scale
/// @return the scaled coordinate
[[nodiscard]] inline int32_t scaled_coord(int32_t value, int32_t scale) noexcept {
    return static_cast<int32_t>(static_cast<int64_t>(value) * static_cast<int64_t>(scale));
}

/// Scales a start position into the 16-bit field. A scale of 1 is the value's low 16 bits.
///
/// @param value coordinate from the file
/// @param scale map-cell scale
/// @return the scaled coordinate
[[nodiscard]] inline int16_t scaled_start(int32_t value, int32_t scale) noexcept {
    return static_cast<int16_t>(static_cast<int64_t>(value) * static_cast<int64_t>(scale));
}

/// Turns a facing in degrees into the placed angle.
///
/// The unsigned path shifts the value left 16, then divides by 360. The signed
/// path multiplies in a wide signed value first, which differs once that product
/// does not fit in 32 bits.
///
/// @param value angle from the file, in degrees
/// @param signed_product true to multiply in a wide signed value
/// @return the placed angle
[[nodiscard]] inline int16_t placed_angle(int32_t value, bool signed_product) noexcept {
    if (signed_product)
        return static_cast<int16_t>((static_cast<int64_t>(value) * 0x10000) / 360);
    const auto angle = static_cast<int32_t>(static_cast<uint32_t>(value) << 16);
    return static_cast<int16_t>(angle / 360);
}

/// Bytes of the unit table and its string pool.
///
/// @param pool bytes of the unit strings, each with its NUL
/// @param count unit records
/// @param granule pool rounding
/// @param unit_bytes bytes of one unit record
/// @return the block size
[[nodiscard]] inline std::size_t
unit_block_bytes(uint32_t pool, uint32_t count, uint32_t granule, std::size_t unit_bytes) noexcept {
    return static_cast<std::size_t>((pool / granule + 2) * granule) +
           static_cast<std::size_t>(count) * unit_bytes;
}

/// Tells whether text begins with a prefix, ignoring ASCII case.
///
/// @param text text to test
/// @param prefix prefix
/// @param length characters of the prefix
/// @return true when the prefix matches
[[nodiscard]] inline bool
prefix_nocase(const char* text, const char* prefix, std::size_t length) noexcept {
    for (std::size_t i = 0; i < length; ++i) {
        const int a = std::tolower(static_cast<unsigned char>(text[i]));
        const int b = std::tolower(static_cast<unsigned char>(prefix[i]));
        if (a != b)
            return false;
        if (a == 0)
            return true;
    }
    return true;
}

/// Reads the schema's units, start positions and features into the caller's tables.
///
/// A schema that is not under the global header leaves the tables alone and
/// reports success. The unit block is one allocation; a failure clears the unit
/// count and reports failure. Start positions and features are allocated on
/// their own, and a failed allocation leaves that table empty while the rest
/// is kept.
///
/// Player 0 in the file is stored as player 1. The caller hears each unit's
/// player and may read keys this function does not.
///
/// @param[in,out] file mission record whose tables are replaced
/// @param schema_name schema section under the global header
/// @param[in,out] ota parsed mission file
/// @param units_section name of the units block
/// @return false when the unit block cannot be allocated
template <typename File, typename Unit, typename Rule, typename Feature, typename Policy>
bool parse_schema(
    File* file, const char* schema_name, oa::formats::tdf::Document* ota, const char* units_section
) noexcept {
    oa::formats::tdf::reset_cursor(ota);
    if (!oa::formats::tdf::select_section(ota, "globalheader") ||
        !oa::formats::tdf::select_section(ota, schema_name))
        return true;
    const oa::formats::tdf::Block* schema = oa::formats::tdf::cursor(ota);
    static constexpr const char* kUnitStrings[] = {"Unitname", "Ident", "InitialMission"};
    static constexpr const char* kStartPos = "StartPos";
    static constexpr std::size_t kStartPosLength = 8;

    const oa::formats::tdf::Block* units = oa::formats::tdf::find_child(schema, units_section);
    const uint32_t unit_count = oa::formats::tdf::child_count(units);
    uint32_t pool = 0;
    char scratch[Policy::string_limit];
    for (uint32_t i = 0; i < unit_count; ++i)
        for (const char* key : kUnitStrings)
            if (oa::formats::tdf::get_string(
                    oa::formats::tdf::child_at(units, i), key, scratch, sizeof(scratch), ""
                ))
                pool += static_cast<uint32_t>(std::strlen(scratch)) + 1;
    file->unit_count = static_cast<int32_t>(unit_count);
    auto* block = static_cast<uint8_t*>(
        std::calloc(1, unit_block_bytes(pool, unit_count, Policy::pool_granule, sizeof(Unit)))
    );
    if (block == nullptr) {
        file->unit_count = 0;
        return false;
    }
    file->units = reinterpret_cast<Unit*>(block);
    char* strings = reinterpret_cast<char*>(block + unit_count * sizeof(Unit));
    for (uint32_t i = 0; i < unit_count; ++i) {
        Unit& unit = file->units[i];
        const oa::formats::tdf::Block* entry = oa::formats::tdf::child_at(units, i);
        const char** targets[] = {&unit.unit_name, &unit.ident, &unit.initial_mission};
        for (std::size_t k = 0; k < 3; ++k) {
            if (oa::formats::tdf::get_string(
                    entry, kUnitStrings[k], scratch, sizeof(scratch), ""
                )) {
                const std::size_t length = std::strlen(scratch);
                std::memcpy(strings, scratch, length + 1);
                *targets[k] = strings;
                strings += length + 1;
            } else {
                *targets[k] = nullptr;
            }
        }
        unit.x = placed_horizontal(
            oa::formats::tdf::get_int(entry, "XPos", 0), Policy::horizontal_scale
        );
        unit.y = placed_vertical(oa::formats::tdf::get_int(entry, "YPos", 0));
        unit.z = placed_horizontal(
            oa::formats::tdf::get_int(entry, "ZPos", 0), Policy::horizontal_scale
        );
        unit.angle =
            placed_angle(oa::formats::tdf::get_int(entry, "Angle", 0), Policy::signed_angle);
        unit.player = static_cast<uint8_t>(oa::formats::tdf::get_int(entry, "Player", 0));
        if (unit.player == 0)
            unit.player = 1;
        Policy::note_player(file, unit.player);
        unit.health_percent =
            static_cast<int16_t>(oa::formats::tdf::get_int(entry, "HealthPercentage", 100));
        unit.build_priority =
            static_cast<int16_t>(oa::formats::tdf::get_int(entry, "BuildPriority", 0));
        unit.creation_countdown = oa::formats::tdf::get_int(entry, "CreationCountdown", 0);
        uint8_t flags = 0;
        if (oa::formats::tdf::get_int(entry, "MissionCriticalUnit", 0) & 1)
            flags = static_cast<uint8_t>(flags | Policy::mission_critical);
        if (oa::formats::tdf::get_int(entry, "AiIgnore", 0) & 1)
            flags = static_cast<uint8_t>(flags | Policy::ai_ignore);
        if (oa::formats::tdf::get_int(entry, "AiPriorityTarget", 0) & 1)
            flags = static_cast<uint8_t>(flags | Policy::ai_priority);
        flags = static_cast<uint8_t>(
            flags | (static_cast<uint8_t>(oa::formats::tdf::get_int(entry, "InitialGroup", 0)) &
                     Policy::initial_group_mask)
        );
        const int32_t immunity = oa::formats::tdf::get_int(entry, "Immunity", 0);
        if (Policy::immunity_low_bit) {
            if ((immunity & 1) != 0)
                flags = static_cast<uint8_t>(flags | Policy::immunity_bit);
        } else {
            flags = static_cast<uint8_t>(
                flags | static_cast<uint8_t>(static_cast<uint32_t>(immunity) << 7)
            );
        }
        unit.flags = flags;
        Policy::extra_keys(file, unit, entry);
    }

    const oa::formats::tdf::Block* specials = oa::formats::tdf::find_child(schema, "specials");
    const uint32_t rule_count = oa::formats::tdf::child_count(specials);
    file->rule_count = static_cast<int32_t>(rule_count);
    file->rules = static_cast<Rule*>(std::calloc(rule_count != 0 ? rule_count : 1, sizeof(Rule)));
    int32_t unnumbered = 0;
    for (uint32_t i = 0; file->rules != nullptr && i < rule_count; ++i) {
        Rule& rule = file->rules[i];
        rule.type = Policy::rule_none;
        const oa::formats::tdf::Block* entry = oa::formats::tdf::child_at(specials, i);
        char what[0x100];
        if (!oa::formats::tdf::get_string(entry, "specialwhat", what, sizeof(what), ""))
            continue;
        if (!prefix_nocase(what, kStartPos, kStartPosLength))
            continue;
        rule.type = Policy::rule_start;
        rule.x =
            scaled_start(oa::formats::tdf::get_int(entry, "XPos", 0), Policy::horizontal_scale);
        rule.z =
            scaled_start(oa::formats::tdf::get_int(entry, "ZPos", 0), Policy::horizontal_scale);
        const char* suffix = what + kStartPosLength;
        const int32_t number =
            std::isdigit(static_cast<unsigned char>(*suffix)) ? std::atoi(suffix) : ++unnumbered;
        rule.index = number > 0 ? number - 1 : number;
    }

    const oa::formats::tdf::Block* features = oa::formats::tdf::find_child(schema, "features");
    const uint32_t feature_count = oa::formats::tdf::child_count(features);
    file->feature_count = static_cast<int32_t>(feature_count);
    std::free(file->features);
    file->features =
        static_cast<Feature*>(std::calloc(feature_count != 0 ? feature_count : 1, sizeof(Feature)));
    for (uint32_t i = 0; file->features != nullptr && i < feature_count; ++i) {
        Feature& feature = file->features[i];
        const oa::formats::tdf::Block* entry = oa::formats::tdf::child_at(features, i);
        if (!oa::formats::tdf::get_string(
                entry, "Featurename", feature.name, sizeof(feature.name), ""
            ))
            feature.name[0] = '\0';
        feature.x =
            scaled_coord(oa::formats::tdf::get_int(entry, "XPos", -1), Policy::horizontal_scale);
        feature.z =
            scaled_coord(oa::formats::tdf::get_int(entry, "ZPos", -1), Policy::horizontal_scale);
        if (feature.x < 0 || feature.z < 0)
            feature.name[0] = '\0';
    }
    return true;
}

} // namespace oa::data::mission_bind
