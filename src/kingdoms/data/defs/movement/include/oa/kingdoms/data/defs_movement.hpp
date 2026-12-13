// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Movement classes from the movement-class definition file.
#pragma once

#include "oa/base/layout.h"
#include "oa/formats/tdf.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::data::defs_movement {

/// How many classes the table holds, CLASS0 through CLASS31.
inline constexpr uint32_t move_class_count = 32;
/// Bytes of a class name, its terminating NUL included.
inline constexpr std::size_t move_class_name_capacity = 100;

/// One movement class. Thirty-two sit in a table.
///
/// A class the file does not name keeps the limits a fresh table starts from:
/// water depths of 10000 and -10000, the same two bad depths, and slope limits
/// of 255. Its name slot stays 0. A class the file names has its name slot set
/// to the slot plus one, and the text lives in MovementTable::names.
///
/// A missing depth or slope stays at the value already in the record. A missing
/// bad depth copies the depth just read. A missing bad slope is half of the
/// slope just read, rounded down. Afterwards the maximum slope is limited by
/// the maximum water slope, and each bad slope is limited by its maximum.
///
/// The bytes after the slope limits are carried with the class. This loader
/// does not read them. A load does store zero in the unit a match last noted
/// for the class and in the two tick bounds beside it.
///
/// The table is reset on each load where the program sets it once at start-up.
struct MovementClass {
    uint32_t name{}; ///< 0 when the class is absent; otherwise its slot plus one
    int16_t footprint_x{};
    int16_t footprint_z{};
    int16_t max_water_depth{};
    int16_t min_water_depth{};
    int16_t bad_max_water_depth{};
    int16_t bad_min_water_depth{};
    uint8_t max_slope{};
    uint8_t bad_slope{};
    uint8_t max_water_slope{};
    uint8_t bad_water_slope{};
    /// Carried with the class. A load does not read these bytes.
    uint8_t carried[0x328]{};
    /// The unit a match last noted for this class, or none. A load stores none.
    uint32_t noted_unit{};
    /// Carried with the class, between the noted unit and the tick bounds.
    /// A load does not change these bytes.
    uint8_t kept[12]{};
    /// The match tick minus ten, or zero while the tick is below ten.
    uint32_t near_tick{};
    /// The match tick minus one hundred fifty, or zero while the tick is below that.
    uint32_t far_tick{};
};

OA_ASSERT_SIZE(MovementClass, 0x354);
OA_ASSERT_OFFSET(MovementClass, name, 0x0);
OA_ASSERT_OFFSET(MovementClass, footprint_x, 0x4);
OA_ASSERT_OFFSET(MovementClass, footprint_z, 0x6);
OA_ASSERT_OFFSET(MovementClass, max_water_depth, 0x8);
OA_ASSERT_OFFSET(MovementClass, min_water_depth, 0xa);
OA_ASSERT_OFFSET(MovementClass, bad_max_water_depth, 0xc);
OA_ASSERT_OFFSET(MovementClass, bad_min_water_depth, 0xe);
OA_ASSERT_OFFSET(MovementClass, max_slope, 0x10);
OA_ASSERT_OFFSET(MovementClass, bad_slope, 0x11);
OA_ASSERT_OFFSET(MovementClass, max_water_slope, 0x12);
OA_ASSERT_OFFSET(MovementClass, bad_water_slope, 0x13);
OA_ASSERT_OFFSET(MovementClass, carried, 0x14);
OA_ASSERT_OFFSET(MovementClass, noted_unit, 0x33c);
OA_ASSERT_OFFSET(MovementClass, kept, 0x340);
OA_ASSERT_OFFSET(MovementClass, near_tick, 0x34c);
OA_ASSERT_OFFSET(MovementClass, far_tick, 0x350);

/// The CLASS0..CLASS31 table and the name text each populated slot points at.
struct MovementTable {
    MovementClass classes[move_class_count]{};
    char names[move_class_count][move_class_name_capacity]{};
};

/// Gives every class the limits a section is read over, and clears every name.
///
/// @param[out] table table to reset
void reset(MovementTable* table) noexcept;

/// Reads one class section's limits over the values already in the record.
///
/// Footprints default to 0. Depths and slopes default to the current values,
/// a missing bad depth copies the depth just stored, and a missing bad slope
/// is half the slope just stored. The clamps described on MovementClass then
/// run. The name slot is left alone. The noted unit and both tick bounds are
/// set to zero; the carried bytes around them stay as they were.
///
/// @param[in,out] move_class class to update
/// @param section one CLASSn block
void load_limits(MovementClass* move_class, const formats::tdf::Block* section) noexcept;

/// Replaces the table with the CLASS0..CLASS31 sections of a parsed file.
///
/// A section that is present stores its name, up to 99 characters, and marks
/// the slot populated even when the name is empty. A section that is absent
/// leaves that slot at the limits reset gives it. Sections past CLASS31 are
/// not read.
///
/// @param[out] table table to replace
/// @param[in,out] document parsed file; null leaves the table reset. Its cursor moves.
void load_table(MovementTable* table, formats::tdf::Document* document) noexcept;

/// Clears the table and loads movement classes from definition text.
///
/// The text is parsed here. This does not open a file.
///
/// @param text definition text; need not be NUL-terminated
/// @param length bytes of text; 0 fails and leaves the table reset
/// @param[out] table table to fill; reset even when loading fails
/// @param[out] error parse failure; may be null
/// @return false when the text is missing or does not parse
[[nodiscard]] bool load_text(
    const char* text, uint32_t length, MovementTable* table, formats::tdf::ParseError* error
) noexcept;

/// Finds a populated class by name.
///
/// @param table loaded table
/// @param name class name, matched ignoring ASCII case; empty matches an empty name
/// @return the slot of the first match, or -1
[[nodiscard]] int find(const MovementTable* table, const char* name) noexcept;

} // namespace oa::kingdoms::data::defs_movement
