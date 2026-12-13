// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Movement-class limits, read once for both games.
//
// A class starts from water depths of 10000 and -10000 and slope limits of
// 255. A section then writes footprints, the two water depths and the four
// slopes. A missing bad slope is half of the slope just read. The maximum
// slope is then limited by the maximum water slope, and each bad slope by
// its maximum. Every other field of the record is left alone, so each game
// sets the fields only its record carries.
#pragma once

#include "oa/formats/tdf.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace oa::data::move_classes {

/// Classes in one table, CLASS0 through CLASS31.
inline constexpr uint32_t slot_count = 32;
/// Bytes of a class name, its terminating NUL included.
inline constexpr std::size_t name_capacity = 100;
/// Water depth a fresh class allows, and the depth a missing key keeps.
inline constexpr int16_t default_max_water_depth = 10000;
/// Shallowest water a fresh class allows.
inline constexpr int16_t default_min_water_depth = -10000;
/// Slope limit a fresh class allows.
inline constexpr uint8_t default_slope = 0xff;

/// Resets one class to the limits a section is read over.
///
/// The record is cleared, then the four slope limits are set to 255 and the
/// water depths to 10000 and -10000.
///
/// @param[out] record class to reset
template <typename Record>
void init_defaults(Record* record) noexcept {
    std::memset(static_cast<void*>(record), 0, sizeof *record);
    record->max_slope = default_slope;
    record->max_water_slope = default_slope;
    record->bad_slope = default_slope;
    record->bad_water_slope = default_slope;
    record->max_water_depth = default_max_water_depth;
    record->min_water_depth = default_min_water_depth;
}

/// Reads one section's footprints, water depths and slopes.
///
/// Footprints default to 0. Depths and slopes default to the current values,
/// and a missing bad slope is half the slope just stored, rounded down. The
/// maximum slope is then limited by the maximum water slope, and each bad
/// slope by its maximum. The name and any field this list does not name are
/// left alone.
///
/// @param[in,out] record class to update
/// @param section one CLASSn block
template <typename Record>
void load_limits(Record* record, const formats::tdf::Block* section) noexcept {
    record->footprint_x = static_cast<int16_t>(formats::tdf::get_int(section, "FootPrintX", 0));
    record->footprint_z = static_cast<int16_t>(formats::tdf::get_int(section, "FootPrintZ", 0));
    record->max_water_depth = static_cast<int16_t>(
        formats::tdf::get_int(section, "maxwaterdepth", record->max_water_depth)
    );
    record->min_water_depth = static_cast<int16_t>(
        formats::tdf::get_int(section, "minwaterdepth", record->min_water_depth)
    );
    const auto max_slope =
        static_cast<uint32_t>(formats::tdf::get_int(section, "maxslope", record->max_slope));
    record->max_slope = static_cast<uint8_t>(max_slope);
    record->bad_slope = static_cast<uint8_t>(
        formats::tdf::get_int(section, "badslope", static_cast<int32_t>((max_slope & 0xffu) >> 1))
    );
    const auto max_water_slope = static_cast<uint32_t>(
        formats::tdf::get_int(section, "maxwaterslope", record->max_water_slope)
    );
    record->max_water_slope = static_cast<uint8_t>(max_water_slope);
    const auto bad_water_slope = static_cast<uint8_t>(formats::tdf::get_int(
        section, "badwaterslope", static_cast<int32_t>((max_water_slope & 0xffu) >> 1)
    ));
    record->bad_water_slope = bad_water_slope;
    const uint8_t water_limit = record->max_water_slope;
    if (water_limit < record->max_slope)
        record->max_slope = water_limit;
    if (record->max_slope < record->bad_slope)
        record->bad_slope = record->max_slope;
    if (water_limit < bad_water_slope)
        record->bad_water_slope = water_limit;
}

/// Resets all 32 slots to the open limits and marks them empty.
///
/// @param[out] table table whose classes and names are reset
template <typename Table>
void table_init(Table* table) noexcept {
    for (uint32_t slot = 0; slot < slot_count; ++slot) {
        init_defaults(&table->classes[slot]);
        table->names[slot][0] = '\0';
    }
}

/// Fills present CLASS0..CLASS31 sections and leaves missing slots as they are.
///
/// Each section found stores its name, up to 99 characters, marks the slot
/// populated even when the name is empty, and passes the block to read_limits.
/// The document's cursor moves while the sections are found.
///
/// @param[in,out] table table to fill
/// @param[in,out] document parsed movement-class file
/// @param read_limits reads one section into one class
template <typename Table, typename ReadLimits>
void table_load(Table* table, formats::tdf::Document* document, ReadLimits read_limits) noexcept {
    for (uint32_t slot = 0; slot < slot_count; ++slot) {
        char section[name_capacity];
        std::snprintf(section, sizeof section, "CLASS%u", slot);
        formats::tdf::reset_cursor(document);
        if (!formats::tdf::select_section(document, section))
            continue;
        const formats::tdf::Block* block = formats::tdf::cursor(document);
        formats::tdf::get_string(block, "name", table->names[slot], name_capacity, "");
        table->classes[slot].name = slot + 1u;
        read_limits(&table->classes[slot], block);
    }
}

/// Fills present CLASS0..CLASS31 sections with footprints, depths and slopes.
///
/// @param[in,out] table table to fill
/// @param[in,out] document parsed movement-class file; its cursor moves
template <typename Table>
void table_load(Table* table, formats::tdf::Document* document) noexcept {
    table_load(table, document, [](auto* record, const formats::tdf::Block* section) {
        load_limits(record, section);
    });
}

/// Finds a populated class by name.
///
/// @param table loaded table
/// @param name class name, matched ignoring ASCII case
/// @return the slot of the first match, or -1
template <typename Table>
int find_name(const Table* table, const char* name) noexcept {
    for (uint32_t slot = 0; slot < slot_count; ++slot)
        if (table->classes[slot].name != 0 &&
            formats::tdf::compare_nocase(table->names[slot], name) == 0)
            return static_cast<int>(slot);
    return -1;
}

} // namespace oa::data::move_classes
