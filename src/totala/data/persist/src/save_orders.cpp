// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/persist/save_orders.hpp"

#include "bank_util.hpp"

#include "oa/core/unit_def.h"
#include "oa/data/mission_types.hpp"
#include "oa/data/save_orders.hpp"
#include "oa/formats/tdf.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::data::persist {
namespace shared = oa::data::save_orders;

namespace {

using detail::load_le16;
using detail::load_le32;
using detail::store_le16;
using detail::store_le32;

void write_blob(Bank* bank, const char* blob_name, const uint8_t* bytes, uint32_t size) {
    bank_open_blob_name(bank, blob_name);
    bank_blob_seek(bank, 0);
    bank_blob_write(bank, bytes, size);
}

bool read_blob(Bank* bank, const char* blob_name, uint8_t* bytes, uint32_t size) {
    bank_open_blob_name(bank, blob_name);
    bank_blob_seek(bank, 0);
    return bank_blob_read(bank, bytes, size) == size;
}

void store_point(uint8_t* out, const int32_t (&point)[3]) {
    for (std::size_t axis = 0; axis < 3; ++axis)
        store_le32(out + axis * 4, static_cast<uint32_t>(point[axis]));
}

void load_point(const uint8_t* in, int32_t (&point)[3]) {
    for (std::size_t axis = 0; axis < 3; ++axis)
        point[axis] = static_cast<int32_t>(load_le32(in + axis * 4));
}

// UnitDef.flags bit the saved-type lookup skips when counting types by position.
constexpr uint32_t unnumbered_type_flag = OA_UNIT_DEF_FLAG_DOWNLOADABLE;

// The order kind at a saved position among the orders without the unnumbered
// flag, or 0 for a position past them.
uint8_t mission_at_numbered_position(uint8_t position) {
    const auto count = data::mission_types::registered_names().size();
    uint32_t numbered = 0;
    for (std::size_t index = 0; index < count; ++index) {
        if ((data::mission_types::mission_flags(static_cast<uint8_t>(index)) &
             data::mission_types::unnumbered_order) != 0)
            continue;
        if (numbered == position)
            return static_cast<uint8_t>(index);
        ++numbered;
    }
    return data::mission_types::unknown_mission;
}

/// Encodes a circle goal as its saved blob; bytes 0..3 stay zero.
///
/// @param goal goal to encode
/// @param[out] blob circle_goal_blob_bytes bytes of blob
void encode_goal(const SavedCircleGoal& goal, uint8_t* blob) {
    std::memset(blob, 0, circle_goal_blob_bytes);
    store_le16(blob + 0x4, static_cast<uint16_t>(goal.cell[0]));
    store_le16(blob + 0x6, static_cast<uint16_t>(goal.cell[1]));
    store_le32(blob + 0x8, static_cast<uint32_t>(goal.tolerance));
    store_le32(blob + 0xc, static_cast<uint32_t>(goal.radius_squared));
}

/// Encodes a ring goal as its saved blob; bytes 0..3 stay zero.
///
/// @param goal goal to encode
/// @param[out] blob ring_goal_blob_bytes bytes of blob
void encode_goal(const SavedRingGoal& goal, uint8_t* blob) {
    std::memset(blob, 0, ring_goal_blob_bytes);
    store_le16(blob + 0x4, static_cast<uint16_t>(goal.cell[0]));
    store_le16(blob + 0x6, static_cast<uint16_t>(goal.cell[1]));
    store_le32(blob + 0x8, static_cast<uint32_t>(goal.inner_range));
    store_le32(blob + 0xc, static_cast<uint32_t>(goal.outer_range));
    store_le32(blob + 0x10, static_cast<uint32_t>(goal.inner_radius_squared));
    store_le32(blob + 0x14, static_cast<uint32_t>(goal.outer_radius_squared));
}

/// Encodes an outline goal as its saved blob; bytes 0..3 stay zero.
///
/// @param goal goal to encode
/// @param[out] blob outline_goal_blob_bytes bytes of blob
void encode_goal(const SavedOutlineGoal& goal, uint8_t* blob) {
    std::memset(blob, 0, outline_goal_blob_bytes);
    store_le32(blob + 0x4, static_cast<uint32_t>(goal.left));
    store_le32(blob + 0x8, static_cast<uint32_t>(goal.right));
    store_le32(blob + 0xc, static_cast<uint32_t>(goal.top));
    store_le32(blob + 0x10, static_cast<uint32_t>(goal.bottom));
}

/// Encodes an air target goal as its saved blob; bytes 0..7 and 10..25 stay zero.
///
/// @param goal goal to encode
/// @param[out] blob air_target_goal_blob_bytes bytes of blob
void encode_goal(const SavedAirTargetGoal& goal, uint8_t* blob) {
    std::memset(blob, 0, air_target_goal_blob_bytes);
    store_le16(blob + 0x08, goal.unit_id);
    store_le16(blob + 0x1a, goal.target_id);
    store_le16(blob + 0x1c, goal.flags);
    store_le16(blob + 0x1e, static_cast<uint16_t>(goal.arrival_radius));
    store_le16(blob + 0x20, static_cast<uint16_t>(goal.altitude));
    store_le16(blob + 0x22, goal.bearing);
    store_le16(blob + 0x24, static_cast<uint16_t>(goal.query_point));
    store_point(blob + 0x26, goal.point);
    store_le32(blob + 0x32, static_cast<uint32_t>(goal.stand_off));
}

/// Encodes an air seek goal as its saved blob; bytes 0..7 stay zero.
///
/// @param goal goal to encode
/// @param[out] blob air_seek_goal_blob_bytes bytes of blob
void encode_goal(const SavedAirSeekGoal& goal, uint8_t* blob) {
    std::memset(blob, 0, air_seek_goal_blob_bytes);
    store_le16(blob + 0x08, goal.unit_id);
    store_le16(blob + 0x0a, goal.flags);
    store_point(blob + 0x0c, goal.point);
    store_point(blob + 0x18, goal.step);
    store_le16(blob + 0x24, goal.reserved_after_step);
    store_le16(blob + 0x26, goal.heading);
    store_le16(blob + 0x28, goal.reserved_after_heading);
}

constexpr uint32_t build_script_count = 3;

// Follow_Ground sits past the count. It is not a build script. A count that
// reaches it stores a type name for that mission.
const char* const build_script_names[] = {
    "MobileBuild",
    "VTOL_MobileBuild",
    "BuildingBuild",
    "Follow_Ground",
};

const char* mission_name_of(uint8_t kind, void*) {
    const auto names = data::mission_types::registered_names();
    if (kind >= names.size())
        return nullptr;
    return names[kind].data();
}

uint8_t mission_index_of(const char* name, void*) {
    return data::mission_types::index_for_name(name != nullptr ? name : "");
}

uint8_t mission_position_of(uint8_t position, void*) {
    return mission_at_numbered_position(position);
}

bool owner_is_unit(uint16_t owner_id, const void* unit, void*) {
    return owner_id == static_cast<const Unit*>(unit)->id;
}

bool owner_is_live_unit(uint16_t owner_id, const void* unit, void*) {
    return owner_id != 0 && owner_id == static_cast<const Unit*>(unit)->id;
}

void encode_saved_order(const uint8_t* order, uint8_t* blob, void*) {
    save_encode_order(reinterpret_cast<const SavedOrder*>(order), blob);
}

void decode_saved_order(const uint8_t* blob, uint8_t* order, void*) {
    save_decode_order(blob, reinterpret_cast<SavedOrder*>(order));
}

int compare_unit_names(const char* left, const char* right) {
    return oa::formats::tdf::compare_nocase(left, right);
}

void write_goal_circle(const uint8_t* goal, Bank* bank, const char* name, void*) {
    save_write_circle_goal(&reinterpret_cast<const SavedGoal*>(goal)->circle, bank, name);
}

bool read_goal_circle(Bank* bank, const char* name, uint8_t* goal, void*) {
    return save_read_circle_goal(bank, name, &reinterpret_cast<SavedGoal*>(goal)->circle);
}

void write_goal_ring(const uint8_t* goal, Bank* bank, const char* name, void*) {
    save_write_ring_goal(&reinterpret_cast<const SavedGoal*>(goal)->ring, bank, name);
}

bool read_goal_ring(Bank* bank, const char* name, uint8_t* goal, void*) {
    return save_read_ring_goal(bank, name, &reinterpret_cast<SavedGoal*>(goal)->ring);
}

void write_goal_outline(const uint8_t* goal, Bank* bank, const char* name, void*) {
    save_write_outline_goal(&reinterpret_cast<const SavedGoal*>(goal)->outline, bank, name);
}

bool read_goal_outline(Bank* bank, const char* name, uint8_t* goal, void*) {
    return save_read_outline_goal(bank, name, &reinterpret_cast<SavedGoal*>(goal)->outline);
}

void write_goal_air_target(const uint8_t* goal, Bank* bank, const char* name, void*) {
    save_write_air_target_goal(&reinterpret_cast<const SavedGoal*>(goal)->air_target, bank, name);
}

bool read_goal_air_target(Bank* bank, const char* name, uint8_t* goal, void*) {
    return save_read_air_target_goal(bank, name, &reinterpret_cast<SavedGoal*>(goal)->air_target);
}

void write_goal_air_seek(const uint8_t* goal, Bank* bank, const char* name, void*) {
    save_write_air_seek_goal(&reinterpret_cast<const SavedGoal*>(goal)->air_seek, bank, name);
}

bool read_goal_air_seek(Bank* bank, const char* name, uint8_t* goal, void*) {
    return save_read_air_seek_goal(bank, name, &reinterpret_cast<SavedGoal*>(goal)->air_seek);
}

void clear_saved_goal(uint8_t* goal, void*) {
    *reinterpret_cast<SavedGoal*>(goal) = {};
}

void set_saved_goal_kind(uint8_t* goal, int32_t kind, void*) {
    reinterpret_cast<SavedGoal*>(goal)->kind = kind;
}

// The last row sits past goal_kind_count. No saved goal has this kind. A count
// that reaches it stores a goal for it.
constexpr int32_t unused_goal_kind = 9;
constexpr uint32_t goal_kind_count = 5;

const shared::GoalKind goal_kinds[] = {
    {static_cast<int32_t>(SavedGoalKind::circle), write_goal_circle, read_goal_circle},
    {static_cast<int32_t>(SavedGoalKind::ring), write_goal_ring, read_goal_ring},
    {static_cast<int32_t>(SavedGoalKind::outline), write_goal_outline, read_goal_outline},
    {static_cast<int32_t>(SavedGoalKind::air_target), write_goal_air_target, read_goal_air_target},
    {static_cast<int32_t>(SavedGoalKind::air_seek), write_goal_air_seek, read_goal_air_seek},
    {unused_goal_kind, write_goal_circle, read_goal_circle},
};

static_assert(sizeof(SavedOrder) <= shared::order_record_limit);
static_assert(order_blob_bytes <= shared::order_blob_limit);
static_assert(sizeof(UnitDef::unit_name) <= shared::type_name_limit);

shared::SavedOrderCall totala_order_call(const World* world) {
    shared::SavedOrderCall call{};
    call.types.records = reinterpret_cast<const uint8_t*>(world->unit_defs);
    call.types.count = world->unit_def_count;
    call.type_layout.stride = static_cast<uint32_t>(sizeof(UnitDef));
    call.type_layout.name_at = static_cast<uint32_t>(offsetof(UnitDef, unit_name));
    call.type_layout.name_bytes = static_cast<uint32_t>(sizeof(UnitDef::unit_name));
    call.type_layout.skip_at = static_cast<uint32_t>(offsetof(UnitDef, flags));
    call.type_layout.skip_bytes = static_cast<uint32_t>(sizeof(UnitDef::flags));
    call.type_layout.skip_mask = unnumbered_type_flag;
    call.type_layout.id_at = static_cast<uint32_t>(offsetof(UnitDef, type_id));
    call.record.record_bytes = static_cast<uint32_t>(sizeof(SavedOrder));
    call.record.owner_at = static_cast<uint32_t>(offsetof(SavedOrder, owner_id));
    call.record.kind_at = static_cast<uint32_t>(offsetof(SavedOrder, kind));
    call.record.goal_kind_at = static_cast<uint32_t>(offsetof(SavedOrder, goal_kind));
    call.record.type_parameter_at = static_cast<uint32_t>(offsetof(SavedOrder, parameter_1));
    call.keys.name_suffix = order_key::name_suffix;
    call.keys.goal_suffix = order_key::goal_suffix;
    call.keys.type_key_format = order_key::type_name_format;
    call.keys.name_key_bytes = shared::key_buffer_limit;
    call.keys.goal_key_bytes = shared::key_buffer_limit;
    call.keys.blob_bytes = order_blob_bytes;
    call.keys.name_limit = static_cast<uint32_t>(order_blob_name_limit);
    call.hooks.encode = encode_saved_order;
    call.hooks.decode = decode_saved_order;
    call.hooks.mission_name = mission_name_of;
    call.hooks.mission_index = mission_index_of;
    call.hooks.mission_at_position = mission_position_of;
    call.hooks.owner_matches = owner_is_unit;
    call.hooks.owner_accepted = owner_is_live_unit;
    call.hooks.build_names = build_script_names;
    call.hooks.build_name_count = build_script_count;
    call.hooks.compare = compare_unit_names;
    call.hooks.clear_goal = clear_saved_goal;
    call.hooks.set_goal_kind = set_saved_goal_kind;
    call.hooks.goals = goal_kinds;
    call.hooks.goal_count = goal_kind_count;
    call.hooks.clear_kind_on_unknown_goal = false;
    return call;
}

} // namespace

void save_encode_order(const SavedOrder* order, uint8_t* blob) {
    namespace b = order_blob;
    std::memset(blob, 0, order_blob_bytes);
    store_le16(blob + b::owner_id, order->owner_id);
    store_le16(blob + b::target_id, order->target_id);
    store_le32(blob + b::goal_kind, static_cast<uint32_t>(order->goal_kind));
    blob[b::kind] = order->kind;
    blob[b::phase] = order->phase;
    store_le32(blob + b::wait_events, order->wait_events);
    store_le32(blob + b::wake_tick, order->wake_tick);
    store_point(blob + b::point, order->point);
    store_le16(blob + b::anchor, static_cast<uint16_t>(order->anchor[0]));
    store_le16(blob + b::anchor + 2, static_cast<uint16_t>(order->anchor[1]));
    store_le32(blob + b::seen_cell, order->seen_cell);
    store_le32(blob + b::parameter_1, static_cast<uint32_t>(order->parameter_1));
    store_le32(blob + b::parameter_2, static_cast<uint32_t>(order->parameter_2));
    store_le32(blob + b::parameter_3, static_cast<uint32_t>(order->parameter_3));
    blob[b::preserve_flags] = order->preserve_flags;
    blob[b::command_flags] = order->command_flags;
    blob[b::flags] = order->flags;
    blob[b::mission_byte] = order->mission_byte;
    store_le32(blob + b::raised_events, order->raised_events);
}

void save_decode_order(const uint8_t* blob, SavedOrder* order) {
    namespace b = order_blob;
    order->owner_id = load_le16(blob + b::owner_id);
    order->target_id = load_le16(blob + b::target_id);
    order->goal_kind = static_cast<int32_t>(load_le32(blob + b::goal_kind));
    order->kind = blob[b::kind];
    order->phase = blob[b::phase];
    order->wait_events = load_le32(blob + b::wait_events);
    order->wake_tick = load_le32(blob + b::wake_tick);
    load_point(blob + b::point, order->point);
    order->anchor[0] = static_cast<int16_t>(load_le16(blob + b::anchor));
    order->anchor[1] = static_cast<int16_t>(load_le16(blob + b::anchor + 2));
    order->seen_cell = load_le32(blob + b::seen_cell);
    order->parameter_1 = static_cast<int32_t>(load_le32(blob + b::parameter_1));
    order->parameter_2 = static_cast<int32_t>(load_le32(blob + b::parameter_2));
    order->parameter_3 = static_cast<int32_t>(load_le32(blob + b::parameter_3));
    order->preserve_flags = blob[b::preserve_flags];
    order->command_flags = blob[b::command_flags];
    order->flags = blob[b::flags];
    order->mission_byte = blob[b::mission_byte];
    order->raised_events = load_le32(blob + b::raised_events);
}

uint32_t save_encode_goal(const SavedGoal* goal, uint8_t* blob) {
    switch (static_cast<SavedGoalKind>(goal->kind)) {
    case SavedGoalKind::circle:
        encode_goal(goal->circle, blob);
        return circle_goal_blob_bytes;
    case SavedGoalKind::ring:
        encode_goal(goal->ring, blob);
        return ring_goal_blob_bytes;
    case SavedGoalKind::outline:
        encode_goal(goal->outline, blob);
        return outline_goal_blob_bytes;
    case SavedGoalKind::air_target:
        encode_goal(goal->air_target, blob);
        return air_target_goal_blob_bytes;
    case SavedGoalKind::air_seek:
        encode_goal(goal->air_seek, blob);
        return air_seek_goal_blob_bytes;
    case SavedGoalKind::none:
        break;
    }
    return 0;
}

void save_write_circle_goal(const SavedCircleGoal* goal, Bank* bank, const char* blob_name) {
    uint8_t blob[circle_goal_blob_bytes];
    encode_goal(*goal, blob);
    write_blob(bank, blob_name, blob, sizeof(blob));
}

bool save_read_circle_goal(Bank* bank, const char* blob_name, SavedCircleGoal* goal) {
    uint8_t blob[circle_goal_blob_bytes];
    if (bank == nullptr || blob_name == nullptr || !read_blob(bank, blob_name, blob, sizeof(blob)))
        return false;
    goal->cell[0] = static_cast<int16_t>(load_le16(blob + 0x4));
    goal->cell[1] = static_cast<int16_t>(load_le16(blob + 0x6));
    goal->tolerance = static_cast<int32_t>(load_le32(blob + 0x8));
    goal->radius_squared = static_cast<int32_t>(load_le32(blob + 0xc));
    return true;
}

void save_write_ring_goal(const SavedRingGoal* goal, Bank* bank, const char* blob_name) {
    uint8_t blob[ring_goal_blob_bytes];
    encode_goal(*goal, blob);
    write_blob(bank, blob_name, blob, sizeof(blob));
}

bool save_read_ring_goal(Bank* bank, const char* blob_name, SavedRingGoal* goal) {
    uint8_t blob[ring_goal_blob_bytes];
    if (bank == nullptr || blob_name == nullptr || !read_blob(bank, blob_name, blob, sizeof(blob)))
        return false;
    goal->cell[0] = static_cast<int16_t>(load_le16(blob + 0x4));
    goal->cell[1] = static_cast<int16_t>(load_le16(blob + 0x6));
    goal->inner_range = static_cast<int32_t>(load_le32(blob + 0x8));
    goal->outer_range = static_cast<int32_t>(load_le32(blob + 0xc));
    goal->inner_radius_squared = static_cast<int32_t>(load_le32(blob + 0x10));
    goal->outer_radius_squared = static_cast<int32_t>(load_le32(blob + 0x14));
    return true;
}

void save_write_outline_goal(const SavedOutlineGoal* goal, Bank* bank, const char* blob_name) {
    uint8_t blob[outline_goal_blob_bytes];
    encode_goal(*goal, blob);
    write_blob(bank, blob_name, blob, sizeof(blob));
}

bool save_read_outline_goal(Bank* bank, const char* blob_name, SavedOutlineGoal* goal) {
    uint8_t blob[outline_goal_blob_bytes];
    if (bank == nullptr || blob_name == nullptr || !read_blob(bank, blob_name, blob, sizeof(blob)))
        return false;
    goal->left = static_cast<int32_t>(load_le32(blob + 0x4));
    goal->right = static_cast<int32_t>(load_le32(blob + 0x8));
    goal->top = static_cast<int32_t>(load_le32(blob + 0xc));
    goal->bottom = static_cast<int32_t>(load_le32(blob + 0x10));
    return true;
}

void save_write_air_target_goal(const SavedAirTargetGoal* goal, Bank* bank, const char* blob_name) {
    uint8_t blob[air_target_goal_blob_bytes];
    encode_goal(*goal, blob);
    write_blob(bank, blob_name, blob, sizeof(blob));
}

bool save_read_air_target_goal(Bank* bank, const char* blob_name, SavedAirTargetGoal* goal) {
    uint8_t blob[air_target_goal_blob_bytes];
    if (bank == nullptr || blob_name == nullptr || !read_blob(bank, blob_name, blob, sizeof(blob)))
        return false;
    goal->unit_id = load_le16(blob + 0x08);
    goal->target_id = load_le16(blob + 0x1a);
    goal->flags = load_le16(blob + 0x1c);
    goal->arrival_radius = static_cast<int16_t>(load_le16(blob + 0x1e));
    goal->altitude = static_cast<int16_t>(load_le16(blob + 0x20));
    goal->bearing = load_le16(blob + 0x22);
    goal->query_point = static_cast<int16_t>(load_le16(blob + 0x24));
    load_point(blob + 0x26, goal->point);
    goal->stand_off = static_cast<int32_t>(load_le32(blob + 0x32));
    return true;
}

void save_write_air_seek_goal(const SavedAirSeekGoal* goal, Bank* bank, const char* blob_name) {
    uint8_t blob[air_seek_goal_blob_bytes];
    encode_goal(*goal, blob);
    write_blob(bank, blob_name, blob, sizeof(blob));
}

bool save_read_air_seek_goal(Bank* bank, const char* blob_name, SavedAirSeekGoal* goal) {
    uint8_t blob[air_seek_goal_blob_bytes];
    if (bank == nullptr || blob_name == nullptr || !read_blob(bank, blob_name, blob, sizeof(blob)))
        return false;
    goal->unit_id = load_le16(blob + 0x08);
    goal->flags = load_le16(blob + 0x0a);
    load_point(blob + 0x0c, goal->point);
    load_point(blob + 0x18, goal->step);
    goal->reserved_after_step = load_le16(blob + 0x24);
    goal->heading = load_le16(blob + 0x26);
    goal->reserved_after_heading = load_le16(blob + 0x28);
    return true;
}

bool save_order_names_type(uint8_t kind) {
    return shared::names_type(
        mission_name_of(kind, nullptr), build_script_names, build_script_count
    );
}

void save_write_order_type_name(const World* world, Bank* bank, uint16_t type) {
    const shared::SavedOrderCall call = totala_order_call(world);
    shared::write_type_name(call.types, call.type_layout, call.keys, bank, type);
}

uint16_t save_resolve_order_type(const World* world, Bank* bank, uint16_t saved) {
    const shared::SavedOrderCall call = totala_order_call(world);
    return shared::resolve_type(
        call.types, call.type_layout, call.keys, bank, saved, call.hooks.compare
    );
}

bool save_write_order(
    const World* world,
    const Unit* unit,
    const SavedOrder* order,
    const SavedGoal* goal,
    Bank* bank,
    const char* blob_name
) {
    const shared::SavedOrderCall call = totala_order_call(world);
    return shared::write_order(
        call,
        reinterpret_cast<const uint8_t*>(order),
        reinterpret_cast<const uint8_t*>(goal),
        unit,
        bank,
        blob_name
    );
}

bool save_read_order(
    const World* world,
    const Unit* unit,
    Bank* bank,
    const char* blob_name,
    SavedOrder* order,
    SavedGoal* goal
) {
    const shared::SavedOrderCall call = totala_order_call(world);
    return shared::read_order(
        call,
        reinterpret_cast<uint8_t*>(order),
        reinterpret_cast<uint8_t*>(goal),
        unit,
        bank,
        blob_name
    );
}

} // namespace oa::data::persist
