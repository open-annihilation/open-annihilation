// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saved orders both games write into a saved-game bank. The caller supplies
// the definition-table layout, the order record's field positions, the key
// names, the script names that keep a unit type, the blob size and the goal
// kinds. This module stores none of either game's records or key text.
#pragma once

#include "oa/data/save_bank/bank.hpp"

#include <cstdint>

namespace oa::data::save_orders {

// Largest key this module formats. Both games' name keys fit; a larger
// request is formatted in this many bytes.
inline constexpr uint32_t key_buffer_limit = 128;
// Largest order blob and saved-order record this module holds on the stack.
// A larger size is refused and nothing is written.
inline constexpr uint32_t order_blob_limit = 256;
inline constexpr uint32_t order_record_limit = 256;
// Largest unit-type name copied out of a definition record.
inline constexpr uint32_t type_name_limit = 128;

// Where a type's name, skip flag and id sit in one definition record.
struct TypeTableLayout {
    uint32_t stride{};     // bytes from one definition to the next
    uint32_t name_at{};    // unit name, a C string within name_bytes
    uint32_t name_bytes{}; // bytes copied, then a NUL if the field has none
    uint32_t skip_at{};    // flag that drops a type from the numbered walk
    uint32_t skip_bytes{}; // 1, 2 or 4; any other width never skips
    uint32_t skip_mask{};  // bits that, when set, drop the type
    uint32_t id_at{};      // uint16 id returned when a saved name matches
};

// The definition array. Index 0 is the unused slot; names from index 1 are
// sorted by the compare the caller supplies.
struct TypeTable {
    const uint8_t* records{};
    uint32_t count{};
};

// Orders two unit names as the caller's table is sorted. Negative when left
// sorts first, zero when they match, positive otherwise.
using NameCompare = int (*)(const char* left, const char* right);

// Key text and the sizes of the blobs and names. The strings are the caller's.
struct OrderKeys {
    const char* name_suffix{};     // appended to the blob name for the mission
    const char* goal_suffix{};     // appended to the blob name for the goal
    const char* type_key_format{}; // printf format of one int, the type id
    uint32_t name_key_bytes{};     // buffer for the mission key and the type key
    uint32_t goal_key_bytes{};     // buffer for the goal key
    uint32_t blob_bytes{};         // order blob size
    uint32_t name_limit{};         // longest blob name accepted
};

// Positions of the fields the writer and reader touch, inside the caller's
// saved-order record. Widths are fixed: owner is 16 bits, kind is 8, the goal
// kind and the type parameter are 32. The type parameter's low 16 bits are
// the type id.
struct OrderRecordLayout {
    uint32_t record_bytes{};
    uint32_t owner_at{};
    uint32_t kind_at{};
    uint32_t goal_kind_at{};
    uint32_t type_parameter_at{};
};

// One goal kind the caller knows how to store. A kind of zero is never looked
// up: an order with no goal does not open a goal blob.
struct GoalKind {
    int32_t kind{};
    void (*write)(const uint8_t* goal, save_bank::Bank* bank, const char* name, void* context){};
    bool (*read)(save_bank::Bank* bank, const char* name, uint8_t* goal, void* context){};
};

// What the caller does with missions, owners and goals. A null mission name
// means the kind is not in the caller's table. A null mission_at_position
// means a missing mission name fails the read; otherwise the saved kind byte
// is a position among the numbered missions. clear_kind_on_unknown_goal, when
// set, stores a zero kind when the goal kind is not in the table.
struct OrderHooks {
    void* context{};
    void (*encode)(const uint8_t* order, uint8_t* blob, void* context){};
    void (*decode)(const uint8_t* blob, uint8_t* order, void* context){};
    const char* (*mission_name)(uint8_t kind, void* context){};
    uint8_t (*mission_index)(const char* name, void* context){};
    uint8_t (*mission_at_position)(uint8_t position, void* context){};
    uint8_t unknown_mission{};
    bool (*owner_matches)(uint16_t owner_id, const void* unit, void* context){};
    bool (*owner_accepted)(uint16_t owner_id, const void* unit, void* context){};
    const char* const* build_names{};
    uint32_t build_name_count{};
    NameCompare compare{};
    void (*clear_goal)(uint8_t* goal, void* context){};
    void (*set_goal_kind)(uint8_t* goal, int32_t kind, void* context){};
    const GoalKind* goals{};
    uint32_t goal_count{};
    bool clear_kind_on_unknown_goal{};
    // When set, used for every goal instead of the table. The table path is
    // the per-kind writers above.
    void (*write_goal)(
        const uint8_t* order,
        const uint8_t* goal,
        save_bank::Bank* bank,
        const char* name,
        int32_t goal_kind,
        void* context
    ){};
    bool (*read_goal)(
        uint8_t* order,
        uint8_t* goal,
        save_bank::Bank* bank,
        const char* name,
        int32_t goal_kind,
        void* context
    ){};
};

// One call's layouts and hooks.
struct SavedOrderCall {
    TypeTable types{};
    TypeTableLayout type_layout{};
    OrderRecordLayout record{};
    OrderKeys keys{};
    OrderHooks hooks{};
};

/// Writes a unit type's name under the caller's type-name key.
///
/// Nothing is written when the key already exists, the type is 0, or the type
/// is past the table. The name is the field the layout names, up to its size.
///
/// @param types definition array; records may be null when count is 0
/// @param layout where the name sits in each record
/// @param keys type-name format and key buffer size
/// @param[in,out] bank bank with an open account
/// @param type type id, also the index in the array
void write_type_name(
    const TypeTable& types,
    const TypeTableLayout& layout,
    const OrderKeys& keys,
    save_bank::Bank* bank,
    uint16_t type
);

/// Maps a saved type id to the id stored in the current table.
///
/// A type-name key that exists is resolved through compare, and the id at
/// id_at of the matching record is returned. Without the key, types are
/// counted from index 1, skipping those whose skip flag is set, and the
/// match returns the index one below the type found there. Nothing matches
/// as 0.
///
/// @param types definition array, sorted by name from index 1
/// @param layout stride and the name, skip flag and id positions
/// @param keys type-name format and key buffer size
/// @param[in,out] bank bank with an open account
/// @param saved type id as the save stored it
/// @param compare order of two names; null resolves an existing key to 0
/// @return the current type id, or 0 when nothing matches
uint16_t resolve_type(
    const TypeTable& types,
    const TypeTableLayout& layout,
    const OrderKeys& keys,
    save_bank::Bank* bank,
    uint16_t saved,
    NameCompare compare
);

/// Tests whether a mission name is one of the names the caller supplies.
///
/// The compare is exact, including letter case. A null name matches nothing.
///
/// @param script_name mission name, or null
/// @param build_names names that keep a unit type; null matches nothing
/// @param build_name_count how many names build_names holds
/// @return true when script_name equals one of the names
bool names_type(const char* script_name, const char* const* build_names, uint32_t build_name_count);

/// Writes one order into the open account.
///
/// The order blob goes under blob_name, the mission name under that name plus
/// the name suffix, the unit type of a named build mission under its type
/// key, and a goal, when the goal kind is not zero, under the goal suffix.
/// Nothing is written when the order fails the caller's owner test, an
/// argument is null, the name is longer than the limit, or the mission is
/// outside the caller's table.
///
/// @param call layouts and hooks; the caller owns every string and table
/// @param order saved-order record of call.record.record_bytes
/// @param goal goal record the goal callbacks read; unused when the kind is zero
/// @param unit unit the caller's owner test receives
/// @param[in,out] bank bank with an open account
/// @param blob_name blob name, at most the key's name limit
/// @return false when the order is refused
bool write_order(
    const SavedOrderCall& call,
    const uint8_t* order,
    const uint8_t* goal,
    const void* unit,
    save_bank::Bank* bank,
    const char* blob_name
);

/// Reads one order from the open account into the caller's records.
///
/// The mission comes from the name suffix, or from the numbered-position hook
/// when that name is absent and the hook is set. The unit type of a named
/// build mission is remapped. A goal whose kind is zero is left clear. A goal
/// the table does not know leaves the goal clear, and also clears the order's
/// kind when the caller asked for that. The outputs are cleared first and
/// stay clear when the read is refused.
///
/// @param call layouts and hooks
/// @param[out] order saved-order record; cleared, then filled on success
/// @param[out] goal goal record; cleared, then filled when its blob is read
/// @param unit unit the caller's owner test receives
/// @param[in,out] bank bank with an open account
/// @param blob_name blob name, at most the key's name limit
/// @return false when the order is refused
bool read_order(
    const SavedOrderCall& call,
    uint8_t* order,
    uint8_t* goal,
    const void* unit,
    save_bank::Bank* bank,
    const char* blob_name
);

} // namespace oa::data::save_orders
