// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/save_orders.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace oa::data::save_orders {
namespace {

// The numbered walk and the name search both start at this index. Slot 0 is
// not a type in either game.
constexpr uint32_t first_counted_type = 1;
// An order whose goal kind is this value has no goal blob.
constexpr int32_t no_goal = 0;

uint32_t key_room(uint32_t asked) {
    if (asked == 0)
        return 0;
    return asked < key_buffer_limit ? asked : key_buffer_limit;
}

void format_suffix(char* out, uint32_t room, const char* blob_name, const char* suffix) {
    if (room == 0) {
        return;
    }
    std::snprintf(out, room, "%s%s", blob_name, suffix != nullptr ? suffix : "");
}

void format_type_key(char* out, uint32_t room, const char* format, uint16_t type) {
    // Fewer than two bytes cannot hold a formatted key. Leave the buffer alone.
    if (format == nullptr || room < 2)
        return;
    std::snprintf(out, room, format, static_cast<int>(type));
}

void write_blob(save_bank::Bank* bank, const char* name, const uint8_t* bytes, uint32_t size) {
    save_bank::bank_open_blob_name(bank, name);
    save_bank::bank_blob_seek(bank, 0);
    save_bank::bank_blob_write(bank, bytes, size);
}

bool read_blob(save_bank::Bank* bank, const char* name, uint8_t* bytes, uint32_t size) {
    save_bank::bank_open_blob_name(bank, name);
    save_bank::bank_blob_seek(bank, 0);
    return save_bank::bank_blob_read(bank, bytes, size) == size;
}

void copy_name(char* out, const uint8_t* field, uint32_t field_bytes) {
    const uint32_t count = field_bytes < type_name_limit ? field_bytes : type_name_limit;
    std::memset(out, 0, count + 1);
    if (count != 0 && field != nullptr)
        std::memcpy(out, field, count);
}

uint16_t load_u16(const uint8_t* record, uint32_t at) {
    uint16_t value;
    std::memcpy(&value, record + at, sizeof(value));
    return value;
}

uint8_t load_u8(const uint8_t* record, uint32_t at) {
    return record[at];
}

int32_t load_i32(const uint8_t* record, uint32_t at) {
    int32_t value;
    std::memcpy(&value, record + at, sizeof(value));
    return value;
}

void store_u8(uint8_t* record, uint32_t at, uint8_t value) {
    record[at] = value;
}

void store_i32(uint8_t* record, uint32_t at, int32_t value) {
    std::memcpy(record + at, &value, sizeof(value));
}

uint32_t load_flag(const uint8_t* record, uint32_t at, uint32_t width) {
    if (width == 1)
        return record[at];
    if (width == 2)
        return load_u16(record, at);
    if (width == 4) {
        uint32_t value;
        std::memcpy(&value, record + at, sizeof(value));
        return value;
    }
    return 0;
}

const uint8_t* record_at(const TypeTable& types, const TypeTableLayout& layout, uint32_t index) {
    return types.records + static_cast<std::size_t>(index) * layout.stride;
}

bool skipped(const uint8_t* record, const TypeTableLayout& layout) {
    return (load_flag(record, layout.skip_at, layout.skip_bytes) & layout.skip_mask) != 0;
}

uint16_t id_at(const uint8_t* record, const TypeTableLayout& layout) {
    return load_u16(record, layout.id_at);
}

// First record from index 1 whose name does not sort before the wanted name.
const uint8_t* lower_bound(
    const TypeTable& types, const TypeTableLayout& layout, const char* name, NameCompare compare
) {
    const uint8_t* first = record_at(types, layout, first_counted_type);
    const uint8_t* last = record_at(types, layout, types.count);
    uint32_t length = types.count - first_counted_type;
    while (length > 0) {
        const uint32_t half = length / 2;
        const uint8_t* middle = first + static_cast<std::size_t>(half) * layout.stride;
        if (compare(reinterpret_cast<const char*>(middle + layout.name_at), name) < 0) {
            first = middle + layout.stride;
            length -= half + 1;
        } else {
            length = half;
        }
    }
    return first;
}

uint16_t find_type(
    const TypeTable& types, const TypeTableLayout& layout, const char* name, NameCompare compare
) {
    if (types.records == nullptr || layout.stride == 0 || types.count <= first_counted_type ||
        compare == nullptr || name == nullptr)
        return 0;
    const uint8_t* last = record_at(types, layout, types.count);
    const uint8_t* found = lower_bound(types, layout, name, compare);
    if (found == last)
        return 0;
    const char* found_name = reinterpret_cast<const char*>(found + layout.name_at);
    if (compare(name, found_name) != 0)
        return 0;
    return id_at(found, layout);
}

uint16_t
type_at_position(const TypeTable& types, const TypeTableLayout& layout, uint16_t position) {
    if (types.records == nullptr || layout.stride == 0 || types.count <= first_counted_type)
        return 0;
    uint16_t numbered = 0;
    for (uint32_t type = first_counted_type; type < types.count; ++type) {
        if (skipped(record_at(types, layout, type), layout))
            continue;
        if (numbered == position)
            return static_cast<uint16_t>(type - 1);
        ++numbered;
    }
    return 0;
}

const GoalKind* find_goal(const OrderHooks& hooks, int32_t kind) {
    if (hooks.goals == nullptr)
        return nullptr;
    for (uint32_t index = 0; index < hooks.goal_count; ++index) {
        if (hooks.goals[index].kind == kind)
            return &hooks.goals[index];
    }
    return nullptr;
}

void copy_mission_name(char* out, uint32_t room, const char* mission) {
    if (room == 0)
        return;
    std::memset(out, 0, room);
    if (mission == nullptr)
        return;
    uint32_t at = 0;
    while (at + 1 < room && mission[at] != '\0') {
        out[at] = mission[at];
        ++at;
    }
}

bool arguments_fit(const OrderKeys& keys, const OrderRecordLayout& record) {
    return keys.blob_bytes <= order_blob_limit && record.record_bytes <= order_record_limit &&
           record.record_bytes != 0;
}

} // namespace

void write_type_name(
    const TypeTable& types,
    const TypeTableLayout& layout,
    const OrderKeys& keys,
    save_bank::Bank* bank,
    uint16_t type
) {
    char key[key_buffer_limit]{};
    // A zero room leaves this byte in place. A room of one replaces it.
    key[0] = 'x';
    format_type_key(key, key_room(keys.name_key_bytes), keys.type_key_format, type);
    if (save_bank::bank_has_field(bank, key) || type == 0 || type >= types.count)
        return;
    char name[type_name_limit + 1];
    copy_name(name, record_at(types, layout, type) + layout.name_at, layout.name_bytes);
    save_bank::bank_set_text(bank, key, name);
}

uint16_t resolve_type(
    const TypeTable& types,
    const TypeTableLayout& layout,
    const OrderKeys& keys,
    save_bank::Bank* bank,
    uint16_t saved,
    NameCompare compare
) {
    char key[key_buffer_limit];
    format_type_key(key, key_room(keys.name_key_bytes), keys.type_key_format, saved);
    if (save_bank::bank_has_field(bank, key)) {
        const char* name = save_bank::bank_get_text(bank, key, nullptr);
        return name != nullptr ? find_type(types, layout, name, compare) : 0;
    }
    return type_at_position(types, layout, saved);
}

bool names_type(
    const char* script_name, const char* const* build_names, uint32_t build_name_count
) {
    if (script_name == nullptr || build_names == nullptr)
        return false;
    for (uint32_t index = 0; index < build_name_count; ++index) {
        if (build_names[index] != nullptr && std::strcmp(script_name, build_names[index]) == 0)
            return true;
    }
    return false;
}

bool write_order(
    const SavedOrderCall& call,
    const uint8_t* order,
    const uint8_t* goal,
    const void* unit,
    save_bank::Bank* bank,
    const char* blob_name
) {
    const OrderHooks& hooks = call.hooks;
    const uint16_t owner = load_u16(order, call.record.owner_at);
    const uint8_t kind = load_u8(order, call.record.kind_at);
    if (hooks.owner_matches == nullptr || !hooks.owner_matches(owner, unit, hooks.context) ||
        bank == nullptr || blob_name == nullptr || std::strlen(blob_name) > call.keys.name_limit ||
        !arguments_fit(call.keys, call.record))
        return false;
    const char* mission =
        hooks.mission_name != nullptr ? hooks.mission_name(kind, hooks.context) : nullptr;
    if (mission == nullptr || hooks.encode == nullptr)
        return false;
    uint8_t blob[order_blob_limit];
    hooks.encode(order, blob, hooks.context);
    write_blob(bank, blob_name, blob, call.keys.blob_bytes);
    char key[key_buffer_limit]{};
    // A zero room leaves this byte in place. A room of one replaces it.
    key[0] = 'x';
    const uint32_t name_room = key_room(call.keys.name_key_bytes);
    format_suffix(key, name_room, blob_name, call.keys.name_suffix);
    char mission_name[key_buffer_limit]{};
    copy_mission_name(mission_name, name_room, mission);
    save_bank::bank_set_text(bank, key, mission_name);
    if (names_type(mission, hooks.build_names, hooks.build_name_count)) {
        const uint16_t built =
            static_cast<uint16_t>(load_i32(order, call.record.type_parameter_at));
        write_type_name(call.types, call.type_layout, call.keys, bank, built);
    }
    const int32_t goal_kind = load_i32(order, call.record.goal_kind_at);
    if (goal_kind == no_goal)
        return true;
    format_suffix(key, key_room(call.keys.goal_key_bytes), blob_name, call.keys.goal_suffix);
    if (hooks.write_goal != nullptr) {
        hooks.write_goal(order, goal, bank, key, goal_kind, hooks.context);
        return true;
    }
    const GoalKind* found = find_goal(hooks, goal_kind);
    if (found != nullptr && found->write != nullptr)
        found->write(goal, bank, key, hooks.context);
    return true;
}

bool read_order(
    const SavedOrderCall& call,
    uint8_t* order,
    uint8_t* goal,
    const void* unit,
    save_bank::Bank* bank,
    const char* blob_name
) {
    const OrderHooks& hooks = call.hooks;
    if (order == nullptr || !arguments_fit(call.keys, call.record))
        return false;
    std::memset(order, 0, call.record.record_bytes);
    if (hooks.clear_goal != nullptr)
        hooks.clear_goal(goal, hooks.context);
    if (bank == nullptr || blob_name == nullptr || std::strlen(blob_name) > call.keys.name_limit)
        return false;
    uint8_t blob[order_blob_limit];
    if (!read_blob(bank, blob_name, blob, call.keys.blob_bytes) || hooks.decode == nullptr)
        return false;
    uint8_t saved[order_record_limit];
    std::memset(saved, 0, call.record.record_bytes);
    hooks.decode(blob, saved, hooks.context);
    char key[key_buffer_limit]{};
    // A zero room leaves this byte in place. A room of one replaces it.
    key[0] = 'x';
    const uint32_t name_room = key_room(call.keys.name_key_bytes);
    format_suffix(key, name_room, blob_name, call.keys.name_suffix);
    const char* mission = save_bank::bank_get_text(bank, key, nullptr);
    const uint8_t saved_kind = load_u8(saved, call.record.kind_at);
    uint8_t kind = hooks.unknown_mission;
    if (mission != nullptr) {
        if (hooks.mission_index == nullptr)
            return false;
        kind = hooks.mission_index(mission, hooks.context);
    } else if (hooks.mission_at_position != nullptr) {
        kind = hooks.mission_at_position(saved_kind, hooks.context);
    } else {
        return false;
    }
    store_u8(saved, call.record.kind_at, kind);
    const uint16_t owner = load_u16(saved, call.record.owner_at);
    if (hooks.owner_accepted == nullptr || !hooks.owner_accepted(owner, unit, hooks.context) ||
        kind == hooks.unknown_mission)
        return false;
    const char* resolved =
        hooks.mission_name != nullptr ? hooks.mission_name(kind, hooks.context) : nullptr;
    if (names_type(resolved, hooks.build_names, hooks.build_name_count)) {
        const uint16_t saved_type =
            static_cast<uint16_t>(load_i32(saved, call.record.type_parameter_at));
        const uint16_t current =
            resolve_type(call.types, call.type_layout, call.keys, bank, saved_type, hooks.compare);
        store_i32(saved, call.record.type_parameter_at, static_cast<int32_t>(current));
    }
    std::memcpy(order, saved, call.record.record_bytes);
    const int32_t goal_kind = load_i32(saved, call.record.goal_kind_at);
    if (goal_kind == no_goal)
        return true;
    format_suffix(key, key_room(call.keys.goal_key_bytes), blob_name, call.keys.goal_suffix);
    bool read = false;
    bool known = false;
    if (hooks.read_goal != nullptr) {
        known = true;
        read = hooks.read_goal(order, goal, bank, key, goal_kind, hooks.context);
    } else {
        const GoalKind* found = find_goal(hooks, goal_kind);
        known = found != nullptr;
        if (found != nullptr && found->read != nullptr)
            read = found->read(bank, key, goal, hooks.context);
    }
    if (!known && hooks.clear_kind_on_unknown_goal)
        store_u8(order, call.record.kind_at, 0);
    if (read && hooks.set_goal_kind != nullptr)
        hooks.set_goal_kind(goal, goal_kind, hooks.context);
    else if (hooks.clear_goal != nullptr)
        hooks.clear_goal(goal, hooks.context);
    return true;
}

} // namespace oa::data::save_orders
