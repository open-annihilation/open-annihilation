// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Issuing a building and seeking a site, and the squad records.
//
// Each case is a set of buffers laid out as the game lays them out. The engine's records are
// pinned to that layout, so the routines run on the same bytes. A reference to a byte of a buffer
// is stored as ((buffer + 1) << 20) | offset, and a reference to an order as its index in the
// order buffer, which is also the piece store. The calls the game made to other routines are
// replayed by the fakes below: each checks what the engine passes and answers as the game was
// answered. The routines this unit calls directly run for real: the order-script choice answers
// through its script-name call, the gather walks a seat picture that lists the gathered units,
// the footprint test walks a map painted with the answers the game was given, the piece drop
// destroys through its call, and the build-by-name issue asks for the type by name.

#include "oa/kingdoms/sim/orders.hpp"
#include "oa/platform/system.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <type_traits>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::orders;
using oa::kingdoms::sim::map::CellPoint;
using oa::kingdoms::sim::map::MapPlot;

/// Bytes of every buffer of a case, each started on a 16-byte boundary.
inline constexpr uint32_t k_world_bytes = 0x30000;

struct World {
    alignas(16) uint8_t bytes[k_world_bytes]{};
    uint32_t base[32]{};
};

template <typename T>
void put_field(World& w, int8_t buffer, uint32_t offset, const T& value);

// Buffers of every block, in order, and their fields: written by the cases' loader.
enum CaseBuffer : int8_t {
    buffer_squad,
    buffer_ops,
    buffer_table,
    buffer_seat,
    buffer_pool,
    buffer_state,
    buffer_list,
    buffer_units,
    buffer_udef,
    buffer_defs,
    buffer_orders,
    buffer_kinds,
    buffer_weapon,
    buffer_wobj,
    buffer_wvt,
    buffer_weapon3,
    buffer_motion,
    buffer_game,
    buffer_out,
    buffer_point,
    buffer_gathered,
    buffer_selbuf,
    buffer_bsquads,
    buffer_bstates,
    buffer_bops,
    buffer_answers,
    buffer_count
};

inline constexpr uint32_t buffer_sizes[] = {0x14,  0x10,  0x1a7,  0x110,   0x20, 0xc4, 0x100,
                                            0x9c0, 0x2a4, 0x1520, 0x2ac,   0x40, 0xd8, 0x8,
                                            0x20,  0xd8,  0x8,    0x19f98, 0x10, 0xc,  0x40,
                                            0x400, 0x7bc, 0x4bcc, 0x630,   0x80};

template <typename Case>
void load_fields(const Case& c, World& w) {
    if constexpr (requires { c.squad_ops; })
        put_field(w, buffer_squad, 0x0, c.squad_ops);
    if constexpr (requires { c.squad_table; })
        put_field(w, buffer_squad, 0x4, c.squad_table);
    if constexpr (requires { c.squad_state; })
        put_field(w, buffer_squad, 0x8, c.squad_state);
    if constexpr (requires { c.squad_seat_index; })
        put_field(w, buffer_squad, 0x10, c.squad_seat_index);
    if constexpr (requires { c.ops_pos; })
        put_field(w, buffer_ops, 0x8, c.ops_pos);
    if constexpr (requires { c.table_seat; })
        put_field(w, buffer_table, 0x0, c.table_seat);
    if constexpr (requires { c.table_seat_index; })
        put_field(w, buffer_table, 0x4, c.table_seat_index);
    if constexpr (requires { c.table_ready; })
        put_field(w, buffer_table, 0xd, c.table_ready);
    if constexpr (requires { c.table_squads; })
        put_field(w, buffer_table, 0x11, c.table_squads);
    if constexpr (requires { c.seat_unit_limit; })
        put_field(w, buffer_seat, 0xe8, c.seat_unit_limit);
    if constexpr (requires { c.seat_pool; })
        put_field(w, buffer_seat, 0x10c, c.seat_pool);
    if constexpr (requires { c.pool_ratio; })
        put_field(w, buffer_pool, 0x8, c.pool_ratio);
    if constexpr (requires { c.state_values; })
        put_field(w, buffer_state, 0xc, c.state_values);
    if constexpr (requires { c.state_begin; })
        put_field(w, buffer_state, 0xb8, c.state_begin);
    if constexpr (requires { c.state_end; })
        put_field(w, buffer_state, 0xbc, c.state_end);
    if constexpr (requires { c.list_entries; })
        put_field(w, buffer_list, 0x0, c.list_entries);
    if constexpr (requires { c.units_u0_type; })
        put_field(w, buffer_units, 0x0, c.units_u0_type);
    if constexpr (requires { c.units_u0_slot; })
        put_field(w, buffer_units, 0x2, c.units_u0_slot);
    if constexpr (requires { c.units_u0_motion; })
        put_field(w, buffer_units, 0x8, c.units_u0_motion);
    if constexpr (requires { c.units_u0_w0; })
        put_field(w, buffer_units, 0xc, c.units_u0_w0);
    if constexpr (requires { c.units_u0_w2; })
        put_field(w, buffer_units, 0x44, c.units_u0_w2);
    if constexpr (requires { c.units_u0_node; })
        put_field(w, buffer_units, 0x60, c.units_u0_node);
    if constexpr (requires { c.units_u0_x; })
        put_field(w, buffer_units, 0x68, c.units_u0_x);
    if constexpr (requires { c.units_u0_y; })
        put_field(w, buffer_units, 0x6c, c.units_u0_y);
    if constexpr (requires { c.units_u0_z; })
        put_field(w, buffer_units, 0x70, c.units_u0_z);
    if constexpr (requires { c.units_u0_cell; })
        put_field(w, buffer_units, 0x74, c.units_u0_cell);
    if constexpr (requires { c.units_u0_foot; })
        put_field(w, buffer_units, 0x78, c.units_u0_foot);
    if constexpr (requires { c.units_u0_def; })
        put_field(w, buffer_units, 0xb4, c.units_u0_def);
    if constexpr (requires { c.units_u0_mana; })
        put_field(w, buffer_units, 0xd8, c.units_u0_mana);
    if constexpr (requires { c.units_u0_mana_max; })
        put_field(w, buffer_units, 0xdc, c.units_u0_mana_max);
    if constexpr (requires { c.units_u0_level; })
        put_field(w, buffer_units, 0xf4, c.units_u0_level);
    if constexpr (requires { c.units_u0_health; })
        put_field(w, buffer_units, 0x10c, c.units_u0_health);
    if constexpr (requires { c.units_u0_activity; })
        put_field(w, buffer_units, 0x114, c.units_u0_activity);
    if constexpr (requires { c.units_u0_flags; })
        put_field(w, buffer_units, 0x130, c.units_u0_flags);
    if constexpr (requires { c.units_u1_type; })
        put_field(w, buffer_units, 0x138, c.units_u1_type);
    if constexpr (requires { c.units_u1_slot; })
        put_field(w, buffer_units, 0x13a, c.units_u1_slot);
    if constexpr (requires { c.units_u1_motion; })
        put_field(w, buffer_units, 0x140, c.units_u1_motion);
    if constexpr (requires { c.units_u1_w0; })
        put_field(w, buffer_units, 0x144, c.units_u1_w0);
    if constexpr (requires { c.units_u1_w2; })
        put_field(w, buffer_units, 0x17c, c.units_u1_w2);
    if constexpr (requires { c.units_u1_node; })
        put_field(w, buffer_units, 0x198, c.units_u1_node);
    if constexpr (requires { c.units_u1_x; })
        put_field(w, buffer_units, 0x1a0, c.units_u1_x);
    if constexpr (requires { c.units_u1_y; })
        put_field(w, buffer_units, 0x1a4, c.units_u1_y);
    if constexpr (requires { c.units_u1_z; })
        put_field(w, buffer_units, 0x1a8, c.units_u1_z);
    if constexpr (requires { c.units_u1_cell; })
        put_field(w, buffer_units, 0x1ac, c.units_u1_cell);
    if constexpr (requires { c.units_u1_foot; })
        put_field(w, buffer_units, 0x1b0, c.units_u1_foot);
    if constexpr (requires { c.units_u1_def; })
        put_field(w, buffer_units, 0x1ec, c.units_u1_def);
    if constexpr (requires { c.units_u1_mana; })
        put_field(w, buffer_units, 0x210, c.units_u1_mana);
    if constexpr (requires { c.units_u1_mana_max; })
        put_field(w, buffer_units, 0x214, c.units_u1_mana_max);
    if constexpr (requires { c.units_u1_level; })
        put_field(w, buffer_units, 0x22c, c.units_u1_level);
    if constexpr (requires { c.units_u1_health; })
        put_field(w, buffer_units, 0x244, c.units_u1_health);
    if constexpr (requires { c.units_u1_activity; })
        put_field(w, buffer_units, 0x24c, c.units_u1_activity);
    if constexpr (requires { c.units_u1_flags; })
        put_field(w, buffer_units, 0x268, c.units_u1_flags);
    if constexpr (requires { c.units_u2_type; })
        put_field(w, buffer_units, 0x270, c.units_u2_type);
    if constexpr (requires { c.units_u2_slot; })
        put_field(w, buffer_units, 0x272, c.units_u2_slot);
    if constexpr (requires { c.units_u2_motion; })
        put_field(w, buffer_units, 0x278, c.units_u2_motion);
    if constexpr (requires { c.units_u2_w0; })
        put_field(w, buffer_units, 0x27c, c.units_u2_w0);
    if constexpr (requires { c.units_u2_w2; })
        put_field(w, buffer_units, 0x2b4, c.units_u2_w2);
    if constexpr (requires { c.units_u2_node; })
        put_field(w, buffer_units, 0x2d0, c.units_u2_node);
    if constexpr (requires { c.units_u2_x; })
        put_field(w, buffer_units, 0x2d8, c.units_u2_x);
    if constexpr (requires { c.units_u2_y; })
        put_field(w, buffer_units, 0x2dc, c.units_u2_y);
    if constexpr (requires { c.units_u2_z; })
        put_field(w, buffer_units, 0x2e0, c.units_u2_z);
    if constexpr (requires { c.units_u2_cell; })
        put_field(w, buffer_units, 0x2e4, c.units_u2_cell);
    if constexpr (requires { c.units_u2_foot; })
        put_field(w, buffer_units, 0x2e8, c.units_u2_foot);
    if constexpr (requires { c.units_u2_def; })
        put_field(w, buffer_units, 0x324, c.units_u2_def);
    if constexpr (requires { c.units_u2_mana; })
        put_field(w, buffer_units, 0x348, c.units_u2_mana);
    if constexpr (requires { c.units_u2_mana_max; })
        put_field(w, buffer_units, 0x34c, c.units_u2_mana_max);
    if constexpr (requires { c.units_u2_level; })
        put_field(w, buffer_units, 0x364, c.units_u2_level);
    if constexpr (requires { c.units_u2_health; })
        put_field(w, buffer_units, 0x37c, c.units_u2_health);
    if constexpr (requires { c.units_u2_activity; })
        put_field(w, buffer_units, 0x384, c.units_u2_activity);
    if constexpr (requires { c.units_u2_flags; })
        put_field(w, buffer_units, 0x3a0, c.units_u2_flags);
    if constexpr (requires { c.units_u3_type; })
        put_field(w, buffer_units, 0x3a8, c.units_u3_type);
    if constexpr (requires { c.units_u3_slot; })
        put_field(w, buffer_units, 0x3aa, c.units_u3_slot);
    if constexpr (requires { c.units_u3_motion; })
        put_field(w, buffer_units, 0x3b0, c.units_u3_motion);
    if constexpr (requires { c.units_u3_w0; })
        put_field(w, buffer_units, 0x3b4, c.units_u3_w0);
    if constexpr (requires { c.units_u3_w2; })
        put_field(w, buffer_units, 0x3ec, c.units_u3_w2);
    if constexpr (requires { c.units_u3_node; })
        put_field(w, buffer_units, 0x408, c.units_u3_node);
    if constexpr (requires { c.units_u3_x; })
        put_field(w, buffer_units, 0x410, c.units_u3_x);
    if constexpr (requires { c.units_u3_y; })
        put_field(w, buffer_units, 0x414, c.units_u3_y);
    if constexpr (requires { c.units_u3_z; })
        put_field(w, buffer_units, 0x418, c.units_u3_z);
    if constexpr (requires { c.units_u3_cell; })
        put_field(w, buffer_units, 0x41c, c.units_u3_cell);
    if constexpr (requires { c.units_u3_foot; })
        put_field(w, buffer_units, 0x420, c.units_u3_foot);
    if constexpr (requires { c.units_u3_def; })
        put_field(w, buffer_units, 0x45c, c.units_u3_def);
    if constexpr (requires { c.units_u3_mana; })
        put_field(w, buffer_units, 0x480, c.units_u3_mana);
    if constexpr (requires { c.units_u3_mana_max; })
        put_field(w, buffer_units, 0x484, c.units_u3_mana_max);
    if constexpr (requires { c.units_u3_level; })
        put_field(w, buffer_units, 0x49c, c.units_u3_level);
    if constexpr (requires { c.units_u3_health; })
        put_field(w, buffer_units, 0x4b4, c.units_u3_health);
    if constexpr (requires { c.units_u3_activity; })
        put_field(w, buffer_units, 0x4bc, c.units_u3_activity);
    if constexpr (requires { c.units_u3_flags; })
        put_field(w, buffer_units, 0x4d8, c.units_u3_flags);
    if constexpr (requires { c.units_u4_type; })
        put_field(w, buffer_units, 0x4e0, c.units_u4_type);
    if constexpr (requires { c.units_u4_slot; })
        put_field(w, buffer_units, 0x4e2, c.units_u4_slot);
    if constexpr (requires { c.units_u4_motion; })
        put_field(w, buffer_units, 0x4e8, c.units_u4_motion);
    if constexpr (requires { c.units_u4_w0; })
        put_field(w, buffer_units, 0x4ec, c.units_u4_w0);
    if constexpr (requires { c.units_u4_w2; })
        put_field(w, buffer_units, 0x524, c.units_u4_w2);
    if constexpr (requires { c.units_u4_node; })
        put_field(w, buffer_units, 0x540, c.units_u4_node);
    if constexpr (requires { c.units_u4_x; })
        put_field(w, buffer_units, 0x548, c.units_u4_x);
    if constexpr (requires { c.units_u4_y; })
        put_field(w, buffer_units, 0x54c, c.units_u4_y);
    if constexpr (requires { c.units_u4_z; })
        put_field(w, buffer_units, 0x550, c.units_u4_z);
    if constexpr (requires { c.units_u4_cell; })
        put_field(w, buffer_units, 0x554, c.units_u4_cell);
    if constexpr (requires { c.units_u4_foot; })
        put_field(w, buffer_units, 0x558, c.units_u4_foot);
    if constexpr (requires { c.units_u4_def; })
        put_field(w, buffer_units, 0x594, c.units_u4_def);
    if constexpr (requires { c.units_u4_mana; })
        put_field(w, buffer_units, 0x5b8, c.units_u4_mana);
    if constexpr (requires { c.units_u4_mana_max; })
        put_field(w, buffer_units, 0x5bc, c.units_u4_mana_max);
    if constexpr (requires { c.units_u4_level; })
        put_field(w, buffer_units, 0x5d4, c.units_u4_level);
    if constexpr (requires { c.units_u4_health; })
        put_field(w, buffer_units, 0x5ec, c.units_u4_health);
    if constexpr (requires { c.units_u4_activity; })
        put_field(w, buffer_units, 0x5f4, c.units_u4_activity);
    if constexpr (requires { c.units_u4_flags; })
        put_field(w, buffer_units, 0x610, c.units_u4_flags);
    if constexpr (requires { c.units_u5_type; })
        put_field(w, buffer_units, 0x618, c.units_u5_type);
    if constexpr (requires { c.units_u5_slot; })
        put_field(w, buffer_units, 0x61a, c.units_u5_slot);
    if constexpr (requires { c.units_u5_motion; })
        put_field(w, buffer_units, 0x620, c.units_u5_motion);
    if constexpr (requires { c.units_u5_w0; })
        put_field(w, buffer_units, 0x624, c.units_u5_w0);
    if constexpr (requires { c.units_u5_w2; })
        put_field(w, buffer_units, 0x65c, c.units_u5_w2);
    if constexpr (requires { c.units_u5_node; })
        put_field(w, buffer_units, 0x678, c.units_u5_node);
    if constexpr (requires { c.units_u5_x; })
        put_field(w, buffer_units, 0x680, c.units_u5_x);
    if constexpr (requires { c.units_u5_y; })
        put_field(w, buffer_units, 0x684, c.units_u5_y);
    if constexpr (requires { c.units_u5_z; })
        put_field(w, buffer_units, 0x688, c.units_u5_z);
    if constexpr (requires { c.units_u5_cell; })
        put_field(w, buffer_units, 0x68c, c.units_u5_cell);
    if constexpr (requires { c.units_u5_foot; })
        put_field(w, buffer_units, 0x690, c.units_u5_foot);
    if constexpr (requires { c.units_u5_def; })
        put_field(w, buffer_units, 0x6cc, c.units_u5_def);
    if constexpr (requires { c.units_u5_mana; })
        put_field(w, buffer_units, 0x6f0, c.units_u5_mana);
    if constexpr (requires { c.units_u5_mana_max; })
        put_field(w, buffer_units, 0x6f4, c.units_u5_mana_max);
    if constexpr (requires { c.units_u5_level; })
        put_field(w, buffer_units, 0x70c, c.units_u5_level);
    if constexpr (requires { c.units_u5_health; })
        put_field(w, buffer_units, 0x724, c.units_u5_health);
    if constexpr (requires { c.units_u5_activity; })
        put_field(w, buffer_units, 0x72c, c.units_u5_activity);
    if constexpr (requires { c.units_u5_flags; })
        put_field(w, buffer_units, 0x748, c.units_u5_flags);
    if constexpr (requires { c.units_u6_type; })
        put_field(w, buffer_units, 0x750, c.units_u6_type);
    if constexpr (requires { c.units_u6_slot; })
        put_field(w, buffer_units, 0x752, c.units_u6_slot);
    if constexpr (requires { c.units_u6_motion; })
        put_field(w, buffer_units, 0x758, c.units_u6_motion);
    if constexpr (requires { c.units_u6_w0; })
        put_field(w, buffer_units, 0x75c, c.units_u6_w0);
    if constexpr (requires { c.units_u6_w2; })
        put_field(w, buffer_units, 0x794, c.units_u6_w2);
    if constexpr (requires { c.units_u6_node; })
        put_field(w, buffer_units, 0x7b0, c.units_u6_node);
    if constexpr (requires { c.units_u6_x; })
        put_field(w, buffer_units, 0x7b8, c.units_u6_x);
    if constexpr (requires { c.units_u6_y; })
        put_field(w, buffer_units, 0x7bc, c.units_u6_y);
    if constexpr (requires { c.units_u6_z; })
        put_field(w, buffer_units, 0x7c0, c.units_u6_z);
    if constexpr (requires { c.units_u6_cell; })
        put_field(w, buffer_units, 0x7c4, c.units_u6_cell);
    if constexpr (requires { c.units_u6_foot; })
        put_field(w, buffer_units, 0x7c8, c.units_u6_foot);
    if constexpr (requires { c.units_u6_def; })
        put_field(w, buffer_units, 0x804, c.units_u6_def);
    if constexpr (requires { c.units_u6_mana; })
        put_field(w, buffer_units, 0x828, c.units_u6_mana);
    if constexpr (requires { c.units_u6_mana_max; })
        put_field(w, buffer_units, 0x82c, c.units_u6_mana_max);
    if constexpr (requires { c.units_u6_level; })
        put_field(w, buffer_units, 0x844, c.units_u6_level);
    if constexpr (requires { c.units_u6_health; })
        put_field(w, buffer_units, 0x85c, c.units_u6_health);
    if constexpr (requires { c.units_u6_activity; })
        put_field(w, buffer_units, 0x864, c.units_u6_activity);
    if constexpr (requires { c.units_u6_flags; })
        put_field(w, buffer_units, 0x880, c.units_u6_flags);
    if constexpr (requires { c.units_u7_type; })
        put_field(w, buffer_units, 0x888, c.units_u7_type);
    if constexpr (requires { c.units_u7_slot; })
        put_field(w, buffer_units, 0x88a, c.units_u7_slot);
    if constexpr (requires { c.units_u7_motion; })
        put_field(w, buffer_units, 0x890, c.units_u7_motion);
    if constexpr (requires { c.units_u7_w0; })
        put_field(w, buffer_units, 0x894, c.units_u7_w0);
    if constexpr (requires { c.units_u7_w2; })
        put_field(w, buffer_units, 0x8cc, c.units_u7_w2);
    if constexpr (requires { c.units_u7_node; })
        put_field(w, buffer_units, 0x8e8, c.units_u7_node);
    if constexpr (requires { c.units_u7_x; })
        put_field(w, buffer_units, 0x8f0, c.units_u7_x);
    if constexpr (requires { c.units_u7_y; })
        put_field(w, buffer_units, 0x8f4, c.units_u7_y);
    if constexpr (requires { c.units_u7_z; })
        put_field(w, buffer_units, 0x8f8, c.units_u7_z);
    if constexpr (requires { c.units_u7_cell; })
        put_field(w, buffer_units, 0x8fc, c.units_u7_cell);
    if constexpr (requires { c.units_u7_foot; })
        put_field(w, buffer_units, 0x900, c.units_u7_foot);
    if constexpr (requires { c.units_u7_def; })
        put_field(w, buffer_units, 0x93c, c.units_u7_def);
    if constexpr (requires { c.units_u7_mana; })
        put_field(w, buffer_units, 0x960, c.units_u7_mana);
    if constexpr (requires { c.units_u7_mana_max; })
        put_field(w, buffer_units, 0x964, c.units_u7_mana_max);
    if constexpr (requires { c.units_u7_level; })
        put_field(w, buffer_units, 0x97c, c.units_u7_level);
    if constexpr (requires { c.units_u7_health; })
        put_field(w, buffer_units, 0x994, c.units_u7_health);
    if constexpr (requires { c.units_u7_activity; })
        put_field(w, buffer_units, 0x99c, c.units_u7_activity);
    if constexpr (requires { c.units_u7_flags; })
        put_field(w, buffer_units, 0x9b8, c.units_u7_flags);
    if constexpr (requires { c.udef_max_damage; })
        put_field(w, buffer_udef, 0x1be, c.udef_max_damage);
    if constexpr (requires { c.udef_sight; })
        put_field(w, buffer_udef, 0x226, c.udef_sight);
    if constexpr (requires { c.udef_build_distance; })
        put_field(w, buffer_udef, 0x230, c.udef_build_distance);
    if constexpr (requires { c.udef_list_b; })
        put_field(w, buffer_udef, 0x132, c.udef_list_b);
    if constexpr (requires { c.udef_trait; })
        put_field(w, buffer_udef, 0x260, c.udef_trait);
    if constexpr (requires { c.udef_cap; })
        put_field(w, buffer_udef, 0x264, c.udef_cap);
    if constexpr (requires { c.defs_d0_name; })
        put_field(w, buffer_defs, 0x20, c.defs_d0_name);
    if constexpr (requires { c.defs_d0_fx; })
        put_field(w, buffer_defs, 0x126, c.defs_d0_fx);
    if constexpr (requires { c.defs_d0_fz; })
        put_field(w, buffer_defs, 0x128, c.defs_d0_fz);
    if constexpr (requires { c.defs_d0_list_a; })
        put_field(w, buffer_defs, 0x12e, c.defs_d0_list_a);
    if constexpr (requires { c.defs_d0_cost; })
        put_field(w, buffer_defs, 0x20e, c.defs_d0_cost);
    if constexpr (requires { c.defs_d0_bmcode; })
        put_field(w, buffer_defs, 0x24a, c.defs_d0_bmcode);
    if constexpr (requires { c.defs_d0_trait; })
        put_field(w, buffer_defs, 0x260, c.defs_d0_trait);
    if constexpr (requires { c.defs_d0_cap; })
        put_field(w, buffer_defs, 0x264, c.defs_d0_cap);
    if constexpr (requires { c.defs_d1_name; })
        put_field(w, buffer_defs, 0x2c4, c.defs_d1_name);
    if constexpr (requires { c.defs_d1_fx; })
        put_field(w, buffer_defs, 0x3ca, c.defs_d1_fx);
    if constexpr (requires { c.defs_d1_fz; })
        put_field(w, buffer_defs, 0x3cc, c.defs_d1_fz);
    if constexpr (requires { c.defs_d1_list_a; })
        put_field(w, buffer_defs, 0x3d2, c.defs_d1_list_a);
    if constexpr (requires { c.defs_d1_cost; })
        put_field(w, buffer_defs, 0x4b2, c.defs_d1_cost);
    if constexpr (requires { c.defs_d1_bmcode; })
        put_field(w, buffer_defs, 0x4ee, c.defs_d1_bmcode);
    if constexpr (requires { c.defs_d1_trait; })
        put_field(w, buffer_defs, 0x504, c.defs_d1_trait);
    if constexpr (requires { c.defs_d1_cap; })
        put_field(w, buffer_defs, 0x508, c.defs_d1_cap);
    if constexpr (requires { c.defs_d2_name; })
        put_field(w, buffer_defs, 0x568, c.defs_d2_name);
    if constexpr (requires { c.defs_d2_fx; })
        put_field(w, buffer_defs, 0x66e, c.defs_d2_fx);
    if constexpr (requires { c.defs_d2_fz; })
        put_field(w, buffer_defs, 0x670, c.defs_d2_fz);
    if constexpr (requires { c.defs_d2_list_a; })
        put_field(w, buffer_defs, 0x676, c.defs_d2_list_a);
    if constexpr (requires { c.defs_d2_cost; })
        put_field(w, buffer_defs, 0x756, c.defs_d2_cost);
    if constexpr (requires { c.defs_d2_bmcode; })
        put_field(w, buffer_defs, 0x792, c.defs_d2_bmcode);
    if constexpr (requires { c.defs_d2_trait; })
        put_field(w, buffer_defs, 0x7a8, c.defs_d2_trait);
    if constexpr (requires { c.defs_d2_cap; })
        put_field(w, buffer_defs, 0x7ac, c.defs_d2_cap);
    if constexpr (requires { c.defs_d3_name; })
        put_field(w, buffer_defs, 0x80c, c.defs_d3_name);
    if constexpr (requires { c.defs_d3_fx; })
        put_field(w, buffer_defs, 0x912, c.defs_d3_fx);
    if constexpr (requires { c.defs_d3_fz; })
        put_field(w, buffer_defs, 0x914, c.defs_d3_fz);
    if constexpr (requires { c.defs_d3_list_a; })
        put_field(w, buffer_defs, 0x91a, c.defs_d3_list_a);
    if constexpr (requires { c.defs_d3_cost; })
        put_field(w, buffer_defs, 0x9fa, c.defs_d3_cost);
    if constexpr (requires { c.defs_d3_bmcode; })
        put_field(w, buffer_defs, 0xa36, c.defs_d3_bmcode);
    if constexpr (requires { c.defs_d3_trait; })
        put_field(w, buffer_defs, 0xa4c, c.defs_d3_trait);
    if constexpr (requires { c.defs_d3_cap; })
        put_field(w, buffer_defs, 0xa50, c.defs_d3_cap);
    if constexpr (requires { c.defs_d4_name; })
        put_field(w, buffer_defs, 0xab0, c.defs_d4_name);
    if constexpr (requires { c.defs_d4_fx; })
        put_field(w, buffer_defs, 0xbb6, c.defs_d4_fx);
    if constexpr (requires { c.defs_d4_fz; })
        put_field(w, buffer_defs, 0xbb8, c.defs_d4_fz);
    if constexpr (requires { c.defs_d4_list_a; })
        put_field(w, buffer_defs, 0xbbe, c.defs_d4_list_a);
    if constexpr (requires { c.defs_d4_cost; })
        put_field(w, buffer_defs, 0xc9e, c.defs_d4_cost);
    if constexpr (requires { c.defs_d4_bmcode; })
        put_field(w, buffer_defs, 0xcda, c.defs_d4_bmcode);
    if constexpr (requires { c.defs_d4_trait; })
        put_field(w, buffer_defs, 0xcf0, c.defs_d4_trait);
    if constexpr (requires { c.defs_d4_cap; })
        put_field(w, buffer_defs, 0xcf4, c.defs_d4_cap);
    if constexpr (requires { c.defs_d5_name; })
        put_field(w, buffer_defs, 0xd54, c.defs_d5_name);
    if constexpr (requires { c.defs_d5_fx; })
        put_field(w, buffer_defs, 0xe5a, c.defs_d5_fx);
    if constexpr (requires { c.defs_d5_fz; })
        put_field(w, buffer_defs, 0xe5c, c.defs_d5_fz);
    if constexpr (requires { c.defs_d5_list_a; })
        put_field(w, buffer_defs, 0xe62, c.defs_d5_list_a);
    if constexpr (requires { c.defs_d5_cost; })
        put_field(w, buffer_defs, 0xf42, c.defs_d5_cost);
    if constexpr (requires { c.defs_d5_bmcode; })
        put_field(w, buffer_defs, 0xf7e, c.defs_d5_bmcode);
    if constexpr (requires { c.defs_d5_trait; })
        put_field(w, buffer_defs, 0xf94, c.defs_d5_trait);
    if constexpr (requires { c.defs_d5_cap; })
        put_field(w, buffer_defs, 0xf98, c.defs_d5_cap);
    if constexpr (requires { c.defs_d6_name; })
        put_field(w, buffer_defs, 0xff8, c.defs_d6_name);
    if constexpr (requires { c.defs_d6_fx; })
        put_field(w, buffer_defs, 0x10fe, c.defs_d6_fx);
    if constexpr (requires { c.defs_d6_fz; })
        put_field(w, buffer_defs, 0x1100, c.defs_d6_fz);
    if constexpr (requires { c.defs_d6_list_a; })
        put_field(w, buffer_defs, 0x1106, c.defs_d6_list_a);
    if constexpr (requires { c.defs_d6_cost; })
        put_field(w, buffer_defs, 0x11e6, c.defs_d6_cost);
    if constexpr (requires { c.defs_d6_bmcode; })
        put_field(w, buffer_defs, 0x1222, c.defs_d6_bmcode);
    if constexpr (requires { c.defs_d6_trait; })
        put_field(w, buffer_defs, 0x1238, c.defs_d6_trait);
    if constexpr (requires { c.defs_d6_cap; })
        put_field(w, buffer_defs, 0x123c, c.defs_d6_cap);
    if constexpr (requires { c.defs_d7_name; })
        put_field(w, buffer_defs, 0x129c, c.defs_d7_name);
    if constexpr (requires { c.defs_d7_fx; })
        put_field(w, buffer_defs, 0x13a2, c.defs_d7_fx);
    if constexpr (requires { c.defs_d7_fz; })
        put_field(w, buffer_defs, 0x13a4, c.defs_d7_fz);
    if constexpr (requires { c.defs_d7_list_a; })
        put_field(w, buffer_defs, 0x13aa, c.defs_d7_list_a);
    if constexpr (requires { c.defs_d7_cost; })
        put_field(w, buffer_defs, 0x148a, c.defs_d7_cost);
    if constexpr (requires { c.defs_d7_bmcode; })
        put_field(w, buffer_defs, 0x14c6, c.defs_d7_bmcode);
    if constexpr (requires { c.defs_d7_trait; })
        put_field(w, buffer_defs, 0x14dc, c.defs_d7_trait);
    if constexpr (requires { c.defs_d7_cap; })
        put_field(w, buffer_defs, 0x14e0, c.defs_d7_cap);
    if constexpr (requires { c.orders_o1_kind; })
        put_field(w, buffer_orders, 0x76, c.orders_o1_kind);
    if constexpr (requires { c.orders_o1_target; })
        put_field(w, buffer_orders, 0x88, c.orders_o1_target);
    if constexpr (requires { c.orders_o1_x; })
        put_field(w, buffer_orders, 0x94, c.orders_o1_x);
    if constexpr (requires { c.orders_o1_z; })
        put_field(w, buffer_orders, 0x9c, c.orders_o1_z);
    if constexpr (requires { c.orders_o1_count; })
        put_field(w, buffer_orders, 0xc0, c.orders_o1_count);
    if constexpr (requires { c.orders_o1_marks; })
        put_field(w, buffer_orders, 0xcc, c.orders_o1_marks);
    if constexpr (requires { c.orders_o1_next; })
        put_field(w, buffer_orders, 0xd8, c.orders_o1_next);
    if constexpr (requires { c.orders_o2_kind; })
        put_field(w, buffer_orders, 0xe8, c.orders_o2_kind);
    if constexpr (requires { c.orders_o2_target; })
        put_field(w, buffer_orders, 0xfa, c.orders_o2_target);
    if constexpr (requires { c.orders_o2_x; })
        put_field(w, buffer_orders, 0x106, c.orders_o2_x);
    if constexpr (requires { c.orders_o2_z; })
        put_field(w, buffer_orders, 0x10e, c.orders_o2_z);
    if constexpr (requires { c.orders_o2_count; })
        put_field(w, buffer_orders, 0x132, c.orders_o2_count);
    if constexpr (requires { c.orders_o2_marks; })
        put_field(w, buffer_orders, 0x13e, c.orders_o2_marks);
    if constexpr (requires { c.orders_o2_next; })
        put_field(w, buffer_orders, 0x14a, c.orders_o2_next);
    if constexpr (requires { c.orders_o3_kind; })
        put_field(w, buffer_orders, 0x15a, c.orders_o3_kind);
    if constexpr (requires { c.orders_o3_target; })
        put_field(w, buffer_orders, 0x16c, c.orders_o3_target);
    if constexpr (requires { c.orders_o3_x; })
        put_field(w, buffer_orders, 0x178, c.orders_o3_x);
    if constexpr (requires { c.orders_o3_z; })
        put_field(w, buffer_orders, 0x180, c.orders_o3_z);
    if constexpr (requires { c.orders_o3_count; })
        put_field(w, buffer_orders, 0x1a4, c.orders_o3_count);
    if constexpr (requires { c.orders_o3_marks; })
        put_field(w, buffer_orders, 0x1b0, c.orders_o3_marks);
    if constexpr (requires { c.orders_o3_next; })
        put_field(w, buffer_orders, 0x1bc, c.orders_o3_next);
    if constexpr (requires { c.orders_o4_kind; })
        put_field(w, buffer_orders, 0x1cc, c.orders_o4_kind);
    if constexpr (requires { c.orders_o4_target; })
        put_field(w, buffer_orders, 0x1de, c.orders_o4_target);
    if constexpr (requires { c.orders_o4_x; })
        put_field(w, buffer_orders, 0x1ea, c.orders_o4_x);
    if constexpr (requires { c.orders_o4_z; })
        put_field(w, buffer_orders, 0x1f2, c.orders_o4_z);
    if constexpr (requires { c.orders_o4_count; })
        put_field(w, buffer_orders, 0x216, c.orders_o4_count);
    if constexpr (requires { c.orders_o4_marks; })
        put_field(w, buffer_orders, 0x222, c.orders_o4_marks);
    if constexpr (requires { c.orders_o4_next; })
        put_field(w, buffer_orders, 0x22e, c.orders_o4_next);
    if constexpr (requires { c.orders_o5_kind; })
        put_field(w, buffer_orders, 0x23e, c.orders_o5_kind);
    if constexpr (requires { c.orders_o5_target; })
        put_field(w, buffer_orders, 0x250, c.orders_o5_target);
    if constexpr (requires { c.orders_o5_x; })
        put_field(w, buffer_orders, 0x25c, c.orders_o5_x);
    if constexpr (requires { c.orders_o5_z; })
        put_field(w, buffer_orders, 0x264, c.orders_o5_z);
    if constexpr (requires { c.orders_o5_count; })
        put_field(w, buffer_orders, 0x288, c.orders_o5_count);
    if constexpr (requires { c.orders_o5_marks; })
        put_field(w, buffer_orders, 0x294, c.orders_o5_marks);
    if constexpr (requires { c.orders_o5_next; })
        put_field(w, buffer_orders, 0x2a0, c.orders_o5_next);
    if constexpr (requires { c.kinds_code; })
        put_field(w, buffer_kinds, 0x10, c.kinds_code);
    if constexpr (requires { c.kinds_code2; })
        put_field(w, buffer_kinds, 0x30, c.kinds_code2);
    if constexpr (requires { c.weapon_range; })
        put_field(w, buffer_weapon, 0x90, c.weapon_range);
    if constexpr (requires { c.weapon_behavior; })
        put_field(w, buffer_weapon, 0x40, c.weapon_behavior);
    if constexpr (requires { c.wobj_table; })
        put_field(w, buffer_wobj, 0x0, c.wobj_table);
    if constexpr (requires { c.wvt_query; })
        put_field(w, buffer_wvt, 0x14, c.wvt_query);
    if constexpr (requires { c.weapon3_cost; })
        put_field(w, buffer_weapon3, 0xd4, c.weapon3_cost);
    if constexpr (requires { c.motion_probe; })
        put_field(w, buffer_motion, 0x4, c.motion_probe);
    if constexpr (requires { c.game_tick; })
        put_field(w, buffer_game, 0x19f44, c.game_tick);
    if constexpr (requires { c.game_map_x; })
        put_field(w, buffer_game, 0x19e88, c.game_map_x);
    if constexpr (requires { c.game_map_y; })
        put_field(w, buffer_game, 0x19e8c, c.game_map_y);
    if constexpr (requires { c.game_defs; })
        put_field(w, buffer_game, 0x175c4, c.game_defs);
    if constexpr (requires { c.game_phase_marks; })
        put_field(w, buffer_game, 0x19c70, c.game_phase_marks);
    if constexpr (requires { c.game_units_begin; })
        put_field(w, buffer_game, 0x14e84, c.game_units_begin);
    if constexpr (requires { c.game_units_end; })
        put_field(w, buffer_game, 0x14e88, c.game_units_end);
    if constexpr (requires { c.out_word; })
        put_field(w, buffer_out, 0x0, c.out_word);
    if constexpr (requires { c.point_x; })
        put_field(w, buffer_point, 0x0, c.point_x);
    if constexpr (requires { c.point_y; })
        put_field(w, buffer_point, 0x4, c.point_y);
    if constexpr (requires { c.point_z; })
        put_field(w, buffer_point, 0x8, c.point_z);
    if constexpr (requires { c.gathered_entries; })
        put_field(w, buffer_gathered, 0x0, c.gathered_entries);
    if constexpr (requires { c.bsquads_bs0_ops; })
        put_field(w, buffer_bsquads, 0x0, c.bsquads_bs0_ops);
    if constexpr (requires { c.bsquads_bs0_table; })
        put_field(w, buffer_bsquads, 0x4, c.bsquads_bs0_table);
    if constexpr (requires { c.bsquads_bs0_state; })
        put_field(w, buffer_bsquads, 0x8, c.bsquads_bs0_state);
    if constexpr (requires { c.bsquads_bs1_ops; })
        put_field(w, buffer_bsquads, 0x14, c.bsquads_bs1_ops);
    if constexpr (requires { c.bsquads_bs1_table; })
        put_field(w, buffer_bsquads, 0x18, c.bsquads_bs1_table);
    if constexpr (requires { c.bsquads_bs1_state; })
        put_field(w, buffer_bsquads, 0x1c, c.bsquads_bs1_state);
    if constexpr (requires { c.bsquads_bs2_ops; })
        put_field(w, buffer_bsquads, 0x28, c.bsquads_bs2_ops);
    if constexpr (requires { c.bsquads_bs2_table; })
        put_field(w, buffer_bsquads, 0x2c, c.bsquads_bs2_table);
    if constexpr (requires { c.bsquads_bs2_state; })
        put_field(w, buffer_bsquads, 0x30, c.bsquads_bs2_state);
    if constexpr (requires { c.bsquads_bs3_ops; })
        put_field(w, buffer_bsquads, 0x3c, c.bsquads_bs3_ops);
    if constexpr (requires { c.bsquads_bs3_table; })
        put_field(w, buffer_bsquads, 0x40, c.bsquads_bs3_table);
    if constexpr (requires { c.bsquads_bs3_state; })
        put_field(w, buffer_bsquads, 0x44, c.bsquads_bs3_state);
    if constexpr (requires { c.bsquads_bs4_ops; })
        put_field(w, buffer_bsquads, 0x50, c.bsquads_bs4_ops);
    if constexpr (requires { c.bsquads_bs4_table; })
        put_field(w, buffer_bsquads, 0x54, c.bsquads_bs4_table);
    if constexpr (requires { c.bsquads_bs4_state; })
        put_field(w, buffer_bsquads, 0x58, c.bsquads_bs4_state);
    if constexpr (requires { c.bsquads_bs5_ops; })
        put_field(w, buffer_bsquads, 0x64, c.bsquads_bs5_ops);
    if constexpr (requires { c.bsquads_bs5_table; })
        put_field(w, buffer_bsquads, 0x68, c.bsquads_bs5_table);
    if constexpr (requires { c.bsquads_bs5_state; })
        put_field(w, buffer_bsquads, 0x6c, c.bsquads_bs5_state);
    if constexpr (requires { c.bsquads_bs6_ops; })
        put_field(w, buffer_bsquads, 0x78, c.bsquads_bs6_ops);
    if constexpr (requires { c.bsquads_bs6_table; })
        put_field(w, buffer_bsquads, 0x7c, c.bsquads_bs6_table);
    if constexpr (requires { c.bsquads_bs6_state; })
        put_field(w, buffer_bsquads, 0x80, c.bsquads_bs6_state);
    if constexpr (requires { c.bsquads_bs7_ops; })
        put_field(w, buffer_bsquads, 0x8c, c.bsquads_bs7_ops);
    if constexpr (requires { c.bsquads_bs7_table; })
        put_field(w, buffer_bsquads, 0x90, c.bsquads_bs7_table);
    if constexpr (requires { c.bsquads_bs7_state; })
        put_field(w, buffer_bsquads, 0x94, c.bsquads_bs7_state);
    if constexpr (requires { c.bsquads_bs8_ops; })
        put_field(w, buffer_bsquads, 0xa0, c.bsquads_bs8_ops);
    if constexpr (requires { c.bsquads_bs8_table; })
        put_field(w, buffer_bsquads, 0xa4, c.bsquads_bs8_table);
    if constexpr (requires { c.bsquads_bs8_state; })
        put_field(w, buffer_bsquads, 0xa8, c.bsquads_bs8_state);
    if constexpr (requires { c.bsquads_bs9_ops; })
        put_field(w, buffer_bsquads, 0xb4, c.bsquads_bs9_ops);
    if constexpr (requires { c.bsquads_bs9_table; })
        put_field(w, buffer_bsquads, 0xb8, c.bsquads_bs9_table);
    if constexpr (requires { c.bsquads_bs9_state; })
        put_field(w, buffer_bsquads, 0xbc, c.bsquads_bs9_state);
    if constexpr (requires { c.bsquads_bs10_ops; })
        put_field(w, buffer_bsquads, 0xc8, c.bsquads_bs10_ops);
    if constexpr (requires { c.bsquads_bs10_table; })
        put_field(w, buffer_bsquads, 0xcc, c.bsquads_bs10_table);
    if constexpr (requires { c.bsquads_bs10_state; })
        put_field(w, buffer_bsquads, 0xd0, c.bsquads_bs10_state);
    if constexpr (requires { c.bsquads_bs11_ops; })
        put_field(w, buffer_bsquads, 0xdc, c.bsquads_bs11_ops);
    if constexpr (requires { c.bsquads_bs11_table; })
        put_field(w, buffer_bsquads, 0xe0, c.bsquads_bs11_table);
    if constexpr (requires { c.bsquads_bs11_state; })
        put_field(w, buffer_bsquads, 0xe4, c.bsquads_bs11_state);
    if constexpr (requires { c.bsquads_bs12_ops; })
        put_field(w, buffer_bsquads, 0xf0, c.bsquads_bs12_ops);
    if constexpr (requires { c.bsquads_bs12_table; })
        put_field(w, buffer_bsquads, 0xf4, c.bsquads_bs12_table);
    if constexpr (requires { c.bsquads_bs12_state; })
        put_field(w, buffer_bsquads, 0xf8, c.bsquads_bs12_state);
    if constexpr (requires { c.bsquads_bs13_ops; })
        put_field(w, buffer_bsquads, 0x104, c.bsquads_bs13_ops);
    if constexpr (requires { c.bsquads_bs13_table; })
        put_field(w, buffer_bsquads, 0x108, c.bsquads_bs13_table);
    if constexpr (requires { c.bsquads_bs13_state; })
        put_field(w, buffer_bsquads, 0x10c, c.bsquads_bs13_state);
    if constexpr (requires { c.bsquads_bs14_ops; })
        put_field(w, buffer_bsquads, 0x118, c.bsquads_bs14_ops);
    if constexpr (requires { c.bsquads_bs14_table; })
        put_field(w, buffer_bsquads, 0x11c, c.bsquads_bs14_table);
    if constexpr (requires { c.bsquads_bs14_state; })
        put_field(w, buffer_bsquads, 0x120, c.bsquads_bs14_state);
    if constexpr (requires { c.bsquads_bs15_ops; })
        put_field(w, buffer_bsquads, 0x12c, c.bsquads_bs15_ops);
    if constexpr (requires { c.bsquads_bs15_table; })
        put_field(w, buffer_bsquads, 0x130, c.bsquads_bs15_table);
    if constexpr (requires { c.bsquads_bs15_state; })
        put_field(w, buffer_bsquads, 0x134, c.bsquads_bs15_state);
    if constexpr (requires { c.bsquads_bs16_ops; })
        put_field(w, buffer_bsquads, 0x140, c.bsquads_bs16_ops);
    if constexpr (requires { c.bsquads_bs16_table; })
        put_field(w, buffer_bsquads, 0x144, c.bsquads_bs16_table);
    if constexpr (requires { c.bsquads_bs16_state; })
        put_field(w, buffer_bsquads, 0x148, c.bsquads_bs16_state);
    if constexpr (requires { c.bsquads_bs17_ops; })
        put_field(w, buffer_bsquads, 0x154, c.bsquads_bs17_ops);
    if constexpr (requires { c.bsquads_bs17_table; })
        put_field(w, buffer_bsquads, 0x158, c.bsquads_bs17_table);
    if constexpr (requires { c.bsquads_bs17_state; })
        put_field(w, buffer_bsquads, 0x15c, c.bsquads_bs17_state);
    if constexpr (requires { c.bsquads_bs18_ops; })
        put_field(w, buffer_bsquads, 0x168, c.bsquads_bs18_ops);
    if constexpr (requires { c.bsquads_bs18_table; })
        put_field(w, buffer_bsquads, 0x16c, c.bsquads_bs18_table);
    if constexpr (requires { c.bsquads_bs18_state; })
        put_field(w, buffer_bsquads, 0x170, c.bsquads_bs18_state);
    if constexpr (requires { c.bsquads_bs19_ops; })
        put_field(w, buffer_bsquads, 0x17c, c.bsquads_bs19_ops);
    if constexpr (requires { c.bsquads_bs19_table; })
        put_field(w, buffer_bsquads, 0x180, c.bsquads_bs19_table);
    if constexpr (requires { c.bsquads_bs19_state; })
        put_field(w, buffer_bsquads, 0x184, c.bsquads_bs19_state);
    if constexpr (requires { c.bsquads_bs20_ops; })
        put_field(w, buffer_bsquads, 0x190, c.bsquads_bs20_ops);
    if constexpr (requires { c.bsquads_bs20_table; })
        put_field(w, buffer_bsquads, 0x194, c.bsquads_bs20_table);
    if constexpr (requires { c.bsquads_bs20_state; })
        put_field(w, buffer_bsquads, 0x198, c.bsquads_bs20_state);
    if constexpr (requires { c.bsquads_bs21_ops; })
        put_field(w, buffer_bsquads, 0x1a4, c.bsquads_bs21_ops);
    if constexpr (requires { c.bsquads_bs21_table; })
        put_field(w, buffer_bsquads, 0x1a8, c.bsquads_bs21_table);
    if constexpr (requires { c.bsquads_bs21_state; })
        put_field(w, buffer_bsquads, 0x1ac, c.bsquads_bs21_state);
    if constexpr (requires { c.bsquads_bs22_ops; })
        put_field(w, buffer_bsquads, 0x1b8, c.bsquads_bs22_ops);
    if constexpr (requires { c.bsquads_bs22_table; })
        put_field(w, buffer_bsquads, 0x1bc, c.bsquads_bs22_table);
    if constexpr (requires { c.bsquads_bs22_state; })
        put_field(w, buffer_bsquads, 0x1c0, c.bsquads_bs22_state);
    if constexpr (requires { c.bsquads_bs23_ops; })
        put_field(w, buffer_bsquads, 0x1cc, c.bsquads_bs23_ops);
    if constexpr (requires { c.bsquads_bs23_table; })
        put_field(w, buffer_bsquads, 0x1d0, c.bsquads_bs23_table);
    if constexpr (requires { c.bsquads_bs23_state; })
        put_field(w, buffer_bsquads, 0x1d4, c.bsquads_bs23_state);
    if constexpr (requires { c.bsquads_bs24_ops; })
        put_field(w, buffer_bsquads, 0x1e0, c.bsquads_bs24_ops);
    if constexpr (requires { c.bsquads_bs24_table; })
        put_field(w, buffer_bsquads, 0x1e4, c.bsquads_bs24_table);
    if constexpr (requires { c.bsquads_bs24_state; })
        put_field(w, buffer_bsquads, 0x1e8, c.bsquads_bs24_state);
    if constexpr (requires { c.bsquads_bs25_ops; })
        put_field(w, buffer_bsquads, 0x1f4, c.bsquads_bs25_ops);
    if constexpr (requires { c.bsquads_bs25_table; })
        put_field(w, buffer_bsquads, 0x1f8, c.bsquads_bs25_table);
    if constexpr (requires { c.bsquads_bs25_state; })
        put_field(w, buffer_bsquads, 0x1fc, c.bsquads_bs25_state);
    if constexpr (requires { c.bsquads_bs26_ops; })
        put_field(w, buffer_bsquads, 0x208, c.bsquads_bs26_ops);
    if constexpr (requires { c.bsquads_bs26_table; })
        put_field(w, buffer_bsquads, 0x20c, c.bsquads_bs26_table);
    if constexpr (requires { c.bsquads_bs26_state; })
        put_field(w, buffer_bsquads, 0x210, c.bsquads_bs26_state);
    if constexpr (requires { c.bsquads_bs27_ops; })
        put_field(w, buffer_bsquads, 0x21c, c.bsquads_bs27_ops);
    if constexpr (requires { c.bsquads_bs27_table; })
        put_field(w, buffer_bsquads, 0x220, c.bsquads_bs27_table);
    if constexpr (requires { c.bsquads_bs27_state; })
        put_field(w, buffer_bsquads, 0x224, c.bsquads_bs27_state);
    if constexpr (requires { c.bsquads_bs28_ops; })
        put_field(w, buffer_bsquads, 0x230, c.bsquads_bs28_ops);
    if constexpr (requires { c.bsquads_bs28_table; })
        put_field(w, buffer_bsquads, 0x234, c.bsquads_bs28_table);
    if constexpr (requires { c.bsquads_bs28_state; })
        put_field(w, buffer_bsquads, 0x238, c.bsquads_bs28_state);
    if constexpr (requires { c.bsquads_bs29_ops; })
        put_field(w, buffer_bsquads, 0x244, c.bsquads_bs29_ops);
    if constexpr (requires { c.bsquads_bs29_table; })
        put_field(w, buffer_bsquads, 0x248, c.bsquads_bs29_table);
    if constexpr (requires { c.bsquads_bs29_state; })
        put_field(w, buffer_bsquads, 0x24c, c.bsquads_bs29_state);
    if constexpr (requires { c.bsquads_bs30_ops; })
        put_field(w, buffer_bsquads, 0x258, c.bsquads_bs30_ops);
    if constexpr (requires { c.bsquads_bs30_table; })
        put_field(w, buffer_bsquads, 0x25c, c.bsquads_bs30_table);
    if constexpr (requires { c.bsquads_bs30_state; })
        put_field(w, buffer_bsquads, 0x260, c.bsquads_bs30_state);
    if constexpr (requires { c.bsquads_bs31_ops; })
        put_field(w, buffer_bsquads, 0x26c, c.bsquads_bs31_ops);
    if constexpr (requires { c.bsquads_bs31_table; })
        put_field(w, buffer_bsquads, 0x270, c.bsquads_bs31_table);
    if constexpr (requires { c.bsquads_bs31_state; })
        put_field(w, buffer_bsquads, 0x274, c.bsquads_bs31_state);
    if constexpr (requires { c.bsquads_bs32_ops; })
        put_field(w, buffer_bsquads, 0x280, c.bsquads_bs32_ops);
    if constexpr (requires { c.bsquads_bs32_table; })
        put_field(w, buffer_bsquads, 0x284, c.bsquads_bs32_table);
    if constexpr (requires { c.bsquads_bs32_state; })
        put_field(w, buffer_bsquads, 0x288, c.bsquads_bs32_state);
    if constexpr (requires { c.bsquads_bs33_ops; })
        put_field(w, buffer_bsquads, 0x294, c.bsquads_bs33_ops);
    if constexpr (requires { c.bsquads_bs33_table; })
        put_field(w, buffer_bsquads, 0x298, c.bsquads_bs33_table);
    if constexpr (requires { c.bsquads_bs33_state; })
        put_field(w, buffer_bsquads, 0x29c, c.bsquads_bs33_state);
    if constexpr (requires { c.bsquads_bs34_ops; })
        put_field(w, buffer_bsquads, 0x2a8, c.bsquads_bs34_ops);
    if constexpr (requires { c.bsquads_bs34_table; })
        put_field(w, buffer_bsquads, 0x2ac, c.bsquads_bs34_table);
    if constexpr (requires { c.bsquads_bs34_state; })
        put_field(w, buffer_bsquads, 0x2b0, c.bsquads_bs34_state);
    if constexpr (requires { c.bsquads_bs35_ops; })
        put_field(w, buffer_bsquads, 0x2bc, c.bsquads_bs35_ops);
    if constexpr (requires { c.bsquads_bs35_table; })
        put_field(w, buffer_bsquads, 0x2c0, c.bsquads_bs35_table);
    if constexpr (requires { c.bsquads_bs35_state; })
        put_field(w, buffer_bsquads, 0x2c4, c.bsquads_bs35_state);
    if constexpr (requires { c.bsquads_bs36_ops; })
        put_field(w, buffer_bsquads, 0x2d0, c.bsquads_bs36_ops);
    if constexpr (requires { c.bsquads_bs36_table; })
        put_field(w, buffer_bsquads, 0x2d4, c.bsquads_bs36_table);
    if constexpr (requires { c.bsquads_bs36_state; })
        put_field(w, buffer_bsquads, 0x2d8, c.bsquads_bs36_state);
    if constexpr (requires { c.bsquads_bs37_ops; })
        put_field(w, buffer_bsquads, 0x2e4, c.bsquads_bs37_ops);
    if constexpr (requires { c.bsquads_bs37_table; })
        put_field(w, buffer_bsquads, 0x2e8, c.bsquads_bs37_table);
    if constexpr (requires { c.bsquads_bs37_state; })
        put_field(w, buffer_bsquads, 0x2ec, c.bsquads_bs37_state);
    if constexpr (requires { c.bsquads_bs38_ops; })
        put_field(w, buffer_bsquads, 0x2f8, c.bsquads_bs38_ops);
    if constexpr (requires { c.bsquads_bs38_table; })
        put_field(w, buffer_bsquads, 0x2fc, c.bsquads_bs38_table);
    if constexpr (requires { c.bsquads_bs38_state; })
        put_field(w, buffer_bsquads, 0x300, c.bsquads_bs38_state);
    if constexpr (requires { c.bsquads_bs39_ops; })
        put_field(w, buffer_bsquads, 0x30c, c.bsquads_bs39_ops);
    if constexpr (requires { c.bsquads_bs39_table; })
        put_field(w, buffer_bsquads, 0x310, c.bsquads_bs39_table);
    if constexpr (requires { c.bsquads_bs39_state; })
        put_field(w, buffer_bsquads, 0x314, c.bsquads_bs39_state);
    if constexpr (requires { c.bsquads_bs40_ops; })
        put_field(w, buffer_bsquads, 0x320, c.bsquads_bs40_ops);
    if constexpr (requires { c.bsquads_bs40_table; })
        put_field(w, buffer_bsquads, 0x324, c.bsquads_bs40_table);
    if constexpr (requires { c.bsquads_bs40_state; })
        put_field(w, buffer_bsquads, 0x328, c.bsquads_bs40_state);
    if constexpr (requires { c.bsquads_bs41_ops; })
        put_field(w, buffer_bsquads, 0x334, c.bsquads_bs41_ops);
    if constexpr (requires { c.bsquads_bs41_table; })
        put_field(w, buffer_bsquads, 0x338, c.bsquads_bs41_table);
    if constexpr (requires { c.bsquads_bs41_state; })
        put_field(w, buffer_bsquads, 0x33c, c.bsquads_bs41_state);
    if constexpr (requires { c.bsquads_bs42_ops; })
        put_field(w, buffer_bsquads, 0x348, c.bsquads_bs42_ops);
    if constexpr (requires { c.bsquads_bs42_table; })
        put_field(w, buffer_bsquads, 0x34c, c.bsquads_bs42_table);
    if constexpr (requires { c.bsquads_bs42_state; })
        put_field(w, buffer_bsquads, 0x350, c.bsquads_bs42_state);
    if constexpr (requires { c.bsquads_bs43_ops; })
        put_field(w, buffer_bsquads, 0x35c, c.bsquads_bs43_ops);
    if constexpr (requires { c.bsquads_bs43_table; })
        put_field(w, buffer_bsquads, 0x360, c.bsquads_bs43_table);
    if constexpr (requires { c.bsquads_bs43_state; })
        put_field(w, buffer_bsquads, 0x364, c.bsquads_bs43_state);
    if constexpr (requires { c.bsquads_bs44_ops; })
        put_field(w, buffer_bsquads, 0x370, c.bsquads_bs44_ops);
    if constexpr (requires { c.bsquads_bs44_table; })
        put_field(w, buffer_bsquads, 0x374, c.bsquads_bs44_table);
    if constexpr (requires { c.bsquads_bs44_state; })
        put_field(w, buffer_bsquads, 0x378, c.bsquads_bs44_state);
    if constexpr (requires { c.bsquads_bs45_ops; })
        put_field(w, buffer_bsquads, 0x384, c.bsquads_bs45_ops);
    if constexpr (requires { c.bsquads_bs45_table; })
        put_field(w, buffer_bsquads, 0x388, c.bsquads_bs45_table);
    if constexpr (requires { c.bsquads_bs45_state; })
        put_field(w, buffer_bsquads, 0x38c, c.bsquads_bs45_state);
    if constexpr (requires { c.bsquads_bs46_ops; })
        put_field(w, buffer_bsquads, 0x398, c.bsquads_bs46_ops);
    if constexpr (requires { c.bsquads_bs46_table; })
        put_field(w, buffer_bsquads, 0x39c, c.bsquads_bs46_table);
    if constexpr (requires { c.bsquads_bs46_state; })
        put_field(w, buffer_bsquads, 0x3a0, c.bsquads_bs46_state);
    if constexpr (requires { c.bsquads_bs47_ops; })
        put_field(w, buffer_bsquads, 0x3ac, c.bsquads_bs47_ops);
    if constexpr (requires { c.bsquads_bs47_table; })
        put_field(w, buffer_bsquads, 0x3b0, c.bsquads_bs47_table);
    if constexpr (requires { c.bsquads_bs47_state; })
        put_field(w, buffer_bsquads, 0x3b4, c.bsquads_bs47_state);
    if constexpr (requires { c.bsquads_bs48_ops; })
        put_field(w, buffer_bsquads, 0x3c0, c.bsquads_bs48_ops);
    if constexpr (requires { c.bsquads_bs48_table; })
        put_field(w, buffer_bsquads, 0x3c4, c.bsquads_bs48_table);
    if constexpr (requires { c.bsquads_bs48_state; })
        put_field(w, buffer_bsquads, 0x3c8, c.bsquads_bs48_state);
    if constexpr (requires { c.bsquads_bs49_ops; })
        put_field(w, buffer_bsquads, 0x3d4, c.bsquads_bs49_ops);
    if constexpr (requires { c.bsquads_bs49_table; })
        put_field(w, buffer_bsquads, 0x3d8, c.bsquads_bs49_table);
    if constexpr (requires { c.bsquads_bs49_state; })
        put_field(w, buffer_bsquads, 0x3dc, c.bsquads_bs49_state);
    if constexpr (requires { c.bsquads_bs50_ops; })
        put_field(w, buffer_bsquads, 0x3e8, c.bsquads_bs50_ops);
    if constexpr (requires { c.bsquads_bs50_table; })
        put_field(w, buffer_bsquads, 0x3ec, c.bsquads_bs50_table);
    if constexpr (requires { c.bsquads_bs50_state; })
        put_field(w, buffer_bsquads, 0x3f0, c.bsquads_bs50_state);
    if constexpr (requires { c.bsquads_bs51_ops; })
        put_field(w, buffer_bsquads, 0x3fc, c.bsquads_bs51_ops);
    if constexpr (requires { c.bsquads_bs51_table; })
        put_field(w, buffer_bsquads, 0x400, c.bsquads_bs51_table);
    if constexpr (requires { c.bsquads_bs51_state; })
        put_field(w, buffer_bsquads, 0x404, c.bsquads_bs51_state);
    if constexpr (requires { c.bsquads_bs52_ops; })
        put_field(w, buffer_bsquads, 0x410, c.bsquads_bs52_ops);
    if constexpr (requires { c.bsquads_bs52_table; })
        put_field(w, buffer_bsquads, 0x414, c.bsquads_bs52_table);
    if constexpr (requires { c.bsquads_bs52_state; })
        put_field(w, buffer_bsquads, 0x418, c.bsquads_bs52_state);
    if constexpr (requires { c.bsquads_bs53_ops; })
        put_field(w, buffer_bsquads, 0x424, c.bsquads_bs53_ops);
    if constexpr (requires { c.bsquads_bs53_table; })
        put_field(w, buffer_bsquads, 0x428, c.bsquads_bs53_table);
    if constexpr (requires { c.bsquads_bs53_state; })
        put_field(w, buffer_bsquads, 0x42c, c.bsquads_bs53_state);
    if constexpr (requires { c.bsquads_bs54_ops; })
        put_field(w, buffer_bsquads, 0x438, c.bsquads_bs54_ops);
    if constexpr (requires { c.bsquads_bs54_table; })
        put_field(w, buffer_bsquads, 0x43c, c.bsquads_bs54_table);
    if constexpr (requires { c.bsquads_bs54_state; })
        put_field(w, buffer_bsquads, 0x440, c.bsquads_bs54_state);
    if constexpr (requires { c.bsquads_bs55_ops; })
        put_field(w, buffer_bsquads, 0x44c, c.bsquads_bs55_ops);
    if constexpr (requires { c.bsquads_bs55_table; })
        put_field(w, buffer_bsquads, 0x450, c.bsquads_bs55_table);
    if constexpr (requires { c.bsquads_bs55_state; })
        put_field(w, buffer_bsquads, 0x454, c.bsquads_bs55_state);
    if constexpr (requires { c.bsquads_bs56_ops; })
        put_field(w, buffer_bsquads, 0x460, c.bsquads_bs56_ops);
    if constexpr (requires { c.bsquads_bs56_table; })
        put_field(w, buffer_bsquads, 0x464, c.bsquads_bs56_table);
    if constexpr (requires { c.bsquads_bs56_state; })
        put_field(w, buffer_bsquads, 0x468, c.bsquads_bs56_state);
    if constexpr (requires { c.bsquads_bs57_ops; })
        put_field(w, buffer_bsquads, 0x474, c.bsquads_bs57_ops);
    if constexpr (requires { c.bsquads_bs57_table; })
        put_field(w, buffer_bsquads, 0x478, c.bsquads_bs57_table);
    if constexpr (requires { c.bsquads_bs57_state; })
        put_field(w, buffer_bsquads, 0x47c, c.bsquads_bs57_state);
    if constexpr (requires { c.bsquads_bs58_ops; })
        put_field(w, buffer_bsquads, 0x488, c.bsquads_bs58_ops);
    if constexpr (requires { c.bsquads_bs58_table; })
        put_field(w, buffer_bsquads, 0x48c, c.bsquads_bs58_table);
    if constexpr (requires { c.bsquads_bs58_state; })
        put_field(w, buffer_bsquads, 0x490, c.bsquads_bs58_state);
    if constexpr (requires { c.bsquads_bs59_ops; })
        put_field(w, buffer_bsquads, 0x49c, c.bsquads_bs59_ops);
    if constexpr (requires { c.bsquads_bs59_table; })
        put_field(w, buffer_bsquads, 0x4a0, c.bsquads_bs59_table);
    if constexpr (requires { c.bsquads_bs59_state; })
        put_field(w, buffer_bsquads, 0x4a4, c.bsquads_bs59_state);
    if constexpr (requires { c.bsquads_bs60_ops; })
        put_field(w, buffer_bsquads, 0x4b0, c.bsquads_bs60_ops);
    if constexpr (requires { c.bsquads_bs60_table; })
        put_field(w, buffer_bsquads, 0x4b4, c.bsquads_bs60_table);
    if constexpr (requires { c.bsquads_bs60_state; })
        put_field(w, buffer_bsquads, 0x4b8, c.bsquads_bs60_state);
    if constexpr (requires { c.bsquads_bs61_ops; })
        put_field(w, buffer_bsquads, 0x4c4, c.bsquads_bs61_ops);
    if constexpr (requires { c.bsquads_bs61_table; })
        put_field(w, buffer_bsquads, 0x4c8, c.bsquads_bs61_table);
    if constexpr (requires { c.bsquads_bs61_state; })
        put_field(w, buffer_bsquads, 0x4cc, c.bsquads_bs61_state);
    if constexpr (requires { c.bsquads_bs62_ops; })
        put_field(w, buffer_bsquads, 0x4d8, c.bsquads_bs62_ops);
    if constexpr (requires { c.bsquads_bs62_table; })
        put_field(w, buffer_bsquads, 0x4dc, c.bsquads_bs62_table);
    if constexpr (requires { c.bsquads_bs62_state; })
        put_field(w, buffer_bsquads, 0x4e0, c.bsquads_bs62_state);
    if constexpr (requires { c.bsquads_bs63_ops; })
        put_field(w, buffer_bsquads, 0x4ec, c.bsquads_bs63_ops);
    if constexpr (requires { c.bsquads_bs63_table; })
        put_field(w, buffer_bsquads, 0x4f0, c.bsquads_bs63_table);
    if constexpr (requires { c.bsquads_bs63_state; })
        put_field(w, buffer_bsquads, 0x4f4, c.bsquads_bs63_state);
    if constexpr (requires { c.bsquads_bs64_ops; })
        put_field(w, buffer_bsquads, 0x500, c.bsquads_bs64_ops);
    if constexpr (requires { c.bsquads_bs64_table; })
        put_field(w, buffer_bsquads, 0x504, c.bsquads_bs64_table);
    if constexpr (requires { c.bsquads_bs64_state; })
        put_field(w, buffer_bsquads, 0x508, c.bsquads_bs64_state);
    if constexpr (requires { c.bsquads_bs65_ops; })
        put_field(w, buffer_bsquads, 0x514, c.bsquads_bs65_ops);
    if constexpr (requires { c.bsquads_bs65_table; })
        put_field(w, buffer_bsquads, 0x518, c.bsquads_bs65_table);
    if constexpr (requires { c.bsquads_bs65_state; })
        put_field(w, buffer_bsquads, 0x51c, c.bsquads_bs65_state);
    if constexpr (requires { c.bsquads_bs66_ops; })
        put_field(w, buffer_bsquads, 0x528, c.bsquads_bs66_ops);
    if constexpr (requires { c.bsquads_bs66_table; })
        put_field(w, buffer_bsquads, 0x52c, c.bsquads_bs66_table);
    if constexpr (requires { c.bsquads_bs66_state; })
        put_field(w, buffer_bsquads, 0x530, c.bsquads_bs66_state);
    if constexpr (requires { c.bsquads_bs67_ops; })
        put_field(w, buffer_bsquads, 0x53c, c.bsquads_bs67_ops);
    if constexpr (requires { c.bsquads_bs67_table; })
        put_field(w, buffer_bsquads, 0x540, c.bsquads_bs67_table);
    if constexpr (requires { c.bsquads_bs67_state; })
        put_field(w, buffer_bsquads, 0x544, c.bsquads_bs67_state);
    if constexpr (requires { c.bsquads_bs68_ops; })
        put_field(w, buffer_bsquads, 0x550, c.bsquads_bs68_ops);
    if constexpr (requires { c.bsquads_bs68_table; })
        put_field(w, buffer_bsquads, 0x554, c.bsquads_bs68_table);
    if constexpr (requires { c.bsquads_bs68_state; })
        put_field(w, buffer_bsquads, 0x558, c.bsquads_bs68_state);
    if constexpr (requires { c.bsquads_bs69_ops; })
        put_field(w, buffer_bsquads, 0x564, c.bsquads_bs69_ops);
    if constexpr (requires { c.bsquads_bs69_table; })
        put_field(w, buffer_bsquads, 0x568, c.bsquads_bs69_table);
    if constexpr (requires { c.bsquads_bs69_state; })
        put_field(w, buffer_bsquads, 0x56c, c.bsquads_bs69_state);
    if constexpr (requires { c.bsquads_bs70_ops; })
        put_field(w, buffer_bsquads, 0x578, c.bsquads_bs70_ops);
    if constexpr (requires { c.bsquads_bs70_table; })
        put_field(w, buffer_bsquads, 0x57c, c.bsquads_bs70_table);
    if constexpr (requires { c.bsquads_bs70_state; })
        put_field(w, buffer_bsquads, 0x580, c.bsquads_bs70_state);
    if constexpr (requires { c.bsquads_bs71_ops; })
        put_field(w, buffer_bsquads, 0x58c, c.bsquads_bs71_ops);
    if constexpr (requires { c.bsquads_bs71_table; })
        put_field(w, buffer_bsquads, 0x590, c.bsquads_bs71_table);
    if constexpr (requires { c.bsquads_bs71_state; })
        put_field(w, buffer_bsquads, 0x594, c.bsquads_bs71_state);
    if constexpr (requires { c.bsquads_bs72_ops; })
        put_field(w, buffer_bsquads, 0x5a0, c.bsquads_bs72_ops);
    if constexpr (requires { c.bsquads_bs72_table; })
        put_field(w, buffer_bsquads, 0x5a4, c.bsquads_bs72_table);
    if constexpr (requires { c.bsquads_bs72_state; })
        put_field(w, buffer_bsquads, 0x5a8, c.bsquads_bs72_state);
    if constexpr (requires { c.bsquads_bs73_ops; })
        put_field(w, buffer_bsquads, 0x5b4, c.bsquads_bs73_ops);
    if constexpr (requires { c.bsquads_bs73_table; })
        put_field(w, buffer_bsquads, 0x5b8, c.bsquads_bs73_table);
    if constexpr (requires { c.bsquads_bs73_state; })
        put_field(w, buffer_bsquads, 0x5bc, c.bsquads_bs73_state);
    if constexpr (requires { c.bsquads_bs74_ops; })
        put_field(w, buffer_bsquads, 0x5c8, c.bsquads_bs74_ops);
    if constexpr (requires { c.bsquads_bs74_table; })
        put_field(w, buffer_bsquads, 0x5cc, c.bsquads_bs74_table);
    if constexpr (requires { c.bsquads_bs74_state; })
        put_field(w, buffer_bsquads, 0x5d0, c.bsquads_bs74_state);
    if constexpr (requires { c.bsquads_bs75_ops; })
        put_field(w, buffer_bsquads, 0x5dc, c.bsquads_bs75_ops);
    if constexpr (requires { c.bsquads_bs75_table; })
        put_field(w, buffer_bsquads, 0x5e0, c.bsquads_bs75_table);
    if constexpr (requires { c.bsquads_bs75_state; })
        put_field(w, buffer_bsquads, 0x5e4, c.bsquads_bs75_state);
    if constexpr (requires { c.bsquads_bs76_ops; })
        put_field(w, buffer_bsquads, 0x5f0, c.bsquads_bs76_ops);
    if constexpr (requires { c.bsquads_bs76_table; })
        put_field(w, buffer_bsquads, 0x5f4, c.bsquads_bs76_table);
    if constexpr (requires { c.bsquads_bs76_state; })
        put_field(w, buffer_bsquads, 0x5f8, c.bsquads_bs76_state);
    if constexpr (requires { c.bsquads_bs77_ops; })
        put_field(w, buffer_bsquads, 0x604, c.bsquads_bs77_ops);
    if constexpr (requires { c.bsquads_bs77_table; })
        put_field(w, buffer_bsquads, 0x608, c.bsquads_bs77_table);
    if constexpr (requires { c.bsquads_bs77_state; })
        put_field(w, buffer_bsquads, 0x60c, c.bsquads_bs77_state);
    if constexpr (requires { c.bsquads_bs78_ops; })
        put_field(w, buffer_bsquads, 0x618, c.bsquads_bs78_ops);
    if constexpr (requires { c.bsquads_bs78_table; })
        put_field(w, buffer_bsquads, 0x61c, c.bsquads_bs78_table);
    if constexpr (requires { c.bsquads_bs78_state; })
        put_field(w, buffer_bsquads, 0x620, c.bsquads_bs78_state);
    if constexpr (requires { c.bsquads_bs79_ops; })
        put_field(w, buffer_bsquads, 0x62c, c.bsquads_bs79_ops);
    if constexpr (requires { c.bsquads_bs79_table; })
        put_field(w, buffer_bsquads, 0x630, c.bsquads_bs79_table);
    if constexpr (requires { c.bsquads_bs79_state; })
        put_field(w, buffer_bsquads, 0x634, c.bsquads_bs79_state);
    if constexpr (requires { c.bsquads_bs80_ops; })
        put_field(w, buffer_bsquads, 0x640, c.bsquads_bs80_ops);
    if constexpr (requires { c.bsquads_bs80_table; })
        put_field(w, buffer_bsquads, 0x644, c.bsquads_bs80_table);
    if constexpr (requires { c.bsquads_bs80_state; })
        put_field(w, buffer_bsquads, 0x648, c.bsquads_bs80_state);
    if constexpr (requires { c.bsquads_bs81_ops; })
        put_field(w, buffer_bsquads, 0x654, c.bsquads_bs81_ops);
    if constexpr (requires { c.bsquads_bs81_table; })
        put_field(w, buffer_bsquads, 0x658, c.bsquads_bs81_table);
    if constexpr (requires { c.bsquads_bs81_state; })
        put_field(w, buffer_bsquads, 0x65c, c.bsquads_bs81_state);
    if constexpr (requires { c.bsquads_bs82_ops; })
        put_field(w, buffer_bsquads, 0x668, c.bsquads_bs82_ops);
    if constexpr (requires { c.bsquads_bs82_table; })
        put_field(w, buffer_bsquads, 0x66c, c.bsquads_bs82_table);
    if constexpr (requires { c.bsquads_bs82_state; })
        put_field(w, buffer_bsquads, 0x670, c.bsquads_bs82_state);
    if constexpr (requires { c.bsquads_bs83_ops; })
        put_field(w, buffer_bsquads, 0x67c, c.bsquads_bs83_ops);
    if constexpr (requires { c.bsquads_bs83_table; })
        put_field(w, buffer_bsquads, 0x680, c.bsquads_bs83_table);
    if constexpr (requires { c.bsquads_bs83_state; })
        put_field(w, buffer_bsquads, 0x684, c.bsquads_bs83_state);
    if constexpr (requires { c.bsquads_bs84_ops; })
        put_field(w, buffer_bsquads, 0x690, c.bsquads_bs84_ops);
    if constexpr (requires { c.bsquads_bs84_table; })
        put_field(w, buffer_bsquads, 0x694, c.bsquads_bs84_table);
    if constexpr (requires { c.bsquads_bs84_state; })
        put_field(w, buffer_bsquads, 0x698, c.bsquads_bs84_state);
    if constexpr (requires { c.bsquads_bs85_ops; })
        put_field(w, buffer_bsquads, 0x6a4, c.bsquads_bs85_ops);
    if constexpr (requires { c.bsquads_bs85_table; })
        put_field(w, buffer_bsquads, 0x6a8, c.bsquads_bs85_table);
    if constexpr (requires { c.bsquads_bs85_state; })
        put_field(w, buffer_bsquads, 0x6ac, c.bsquads_bs85_state);
    if constexpr (requires { c.bsquads_bs86_ops; })
        put_field(w, buffer_bsquads, 0x6b8, c.bsquads_bs86_ops);
    if constexpr (requires { c.bsquads_bs86_table; })
        put_field(w, buffer_bsquads, 0x6bc, c.bsquads_bs86_table);
    if constexpr (requires { c.bsquads_bs86_state; })
        put_field(w, buffer_bsquads, 0x6c0, c.bsquads_bs86_state);
    if constexpr (requires { c.bsquads_bs87_ops; })
        put_field(w, buffer_bsquads, 0x6cc, c.bsquads_bs87_ops);
    if constexpr (requires { c.bsquads_bs87_table; })
        put_field(w, buffer_bsquads, 0x6d0, c.bsquads_bs87_table);
    if constexpr (requires { c.bsquads_bs87_state; })
        put_field(w, buffer_bsquads, 0x6d4, c.bsquads_bs87_state);
    if constexpr (requires { c.bsquads_bs88_ops; })
        put_field(w, buffer_bsquads, 0x6e0, c.bsquads_bs88_ops);
    if constexpr (requires { c.bsquads_bs88_table; })
        put_field(w, buffer_bsquads, 0x6e4, c.bsquads_bs88_table);
    if constexpr (requires { c.bsquads_bs88_state; })
        put_field(w, buffer_bsquads, 0x6e8, c.bsquads_bs88_state);
    if constexpr (requires { c.bsquads_bs89_ops; })
        put_field(w, buffer_bsquads, 0x6f4, c.bsquads_bs89_ops);
    if constexpr (requires { c.bsquads_bs89_table; })
        put_field(w, buffer_bsquads, 0x6f8, c.bsquads_bs89_table);
    if constexpr (requires { c.bsquads_bs89_state; })
        put_field(w, buffer_bsquads, 0x6fc, c.bsquads_bs89_state);
    if constexpr (requires { c.bsquads_bs90_ops; })
        put_field(w, buffer_bsquads, 0x708, c.bsquads_bs90_ops);
    if constexpr (requires { c.bsquads_bs90_table; })
        put_field(w, buffer_bsquads, 0x70c, c.bsquads_bs90_table);
    if constexpr (requires { c.bsquads_bs90_state; })
        put_field(w, buffer_bsquads, 0x710, c.bsquads_bs90_state);
    if constexpr (requires { c.bsquads_bs91_ops; })
        put_field(w, buffer_bsquads, 0x71c, c.bsquads_bs91_ops);
    if constexpr (requires { c.bsquads_bs91_table; })
        put_field(w, buffer_bsquads, 0x720, c.bsquads_bs91_table);
    if constexpr (requires { c.bsquads_bs91_state; })
        put_field(w, buffer_bsquads, 0x724, c.bsquads_bs91_state);
    if constexpr (requires { c.bsquads_bs92_ops; })
        put_field(w, buffer_bsquads, 0x730, c.bsquads_bs92_ops);
    if constexpr (requires { c.bsquads_bs92_table; })
        put_field(w, buffer_bsquads, 0x734, c.bsquads_bs92_table);
    if constexpr (requires { c.bsquads_bs92_state; })
        put_field(w, buffer_bsquads, 0x738, c.bsquads_bs92_state);
    if constexpr (requires { c.bsquads_bs93_ops; })
        put_field(w, buffer_bsquads, 0x744, c.bsquads_bs93_ops);
    if constexpr (requires { c.bsquads_bs93_table; })
        put_field(w, buffer_bsquads, 0x748, c.bsquads_bs93_table);
    if constexpr (requires { c.bsquads_bs93_state; })
        put_field(w, buffer_bsquads, 0x74c, c.bsquads_bs93_state);
    if constexpr (requires { c.bsquads_bs94_ops; })
        put_field(w, buffer_bsquads, 0x758, c.bsquads_bs94_ops);
    if constexpr (requires { c.bsquads_bs94_table; })
        put_field(w, buffer_bsquads, 0x75c, c.bsquads_bs94_table);
    if constexpr (requires { c.bsquads_bs94_state; })
        put_field(w, buffer_bsquads, 0x760, c.bsquads_bs94_state);
    if constexpr (requires { c.bsquads_bs95_ops; })
        put_field(w, buffer_bsquads, 0x76c, c.bsquads_bs95_ops);
    if constexpr (requires { c.bsquads_bs95_table; })
        put_field(w, buffer_bsquads, 0x770, c.bsquads_bs95_table);
    if constexpr (requires { c.bsquads_bs95_state; })
        put_field(w, buffer_bsquads, 0x774, c.bsquads_bs95_state);
    if constexpr (requires { c.bsquads_bs96_ops; })
        put_field(w, buffer_bsquads, 0x780, c.bsquads_bs96_ops);
    if constexpr (requires { c.bsquads_bs96_table; })
        put_field(w, buffer_bsquads, 0x784, c.bsquads_bs96_table);
    if constexpr (requires { c.bsquads_bs96_state; })
        put_field(w, buffer_bsquads, 0x788, c.bsquads_bs96_state);
    if constexpr (requires { c.bsquads_bs97_ops; })
        put_field(w, buffer_bsquads, 0x794, c.bsquads_bs97_ops);
    if constexpr (requires { c.bsquads_bs97_table; })
        put_field(w, buffer_bsquads, 0x798, c.bsquads_bs97_table);
    if constexpr (requires { c.bsquads_bs97_state; })
        put_field(w, buffer_bsquads, 0x79c, c.bsquads_bs97_state);
    if constexpr (requires { c.bsquads_bs98_ops; })
        put_field(w, buffer_bsquads, 0x7a8, c.bsquads_bs98_ops);
    if constexpr (requires { c.bsquads_bs98_table; })
        put_field(w, buffer_bsquads, 0x7ac, c.bsquads_bs98_table);
    if constexpr (requires { c.bsquads_bs98_state; })
        put_field(w, buffer_bsquads, 0x7b0, c.bsquads_bs98_state);
    if constexpr (requires { c.bstates_st0_pair; })
        put_field(w, buffer_bstates, 0xc, c.bstates_st0_pair);
    if constexpr (requires { c.bstates_st0_quota; })
        put_field(w, buffer_bstates, 0x18, c.bstates_st0_quota);
    if constexpr (requires { c.bstates_st0_cleared; })
        put_field(w, buffer_bstates, 0x20, c.bstates_st0_cleared);
    if constexpr (requires { c.bstates_st0_begin; })
        put_field(w, buffer_bstates, 0xb8, c.bstates_st0_begin);
    if constexpr (requires { c.bstates_st0_end; })
        put_field(w, buffer_bstates, 0xbc, c.bstates_st0_end);
    if constexpr (requires { c.bstates_st1_pair; })
        put_field(w, buffer_bstates, 0xd0, c.bstates_st1_pair);
    if constexpr (requires { c.bstates_st1_quota; })
        put_field(w, buffer_bstates, 0xdc, c.bstates_st1_quota);
    if constexpr (requires { c.bstates_st1_cleared; })
        put_field(w, buffer_bstates, 0xe4, c.bstates_st1_cleared);
    if constexpr (requires { c.bstates_st1_begin; })
        put_field(w, buffer_bstates, 0x17c, c.bstates_st1_begin);
    if constexpr (requires { c.bstates_st1_end; })
        put_field(w, buffer_bstates, 0x180, c.bstates_st1_end);
    if constexpr (requires { c.bstates_st2_pair; })
        put_field(w, buffer_bstates, 0x194, c.bstates_st2_pair);
    if constexpr (requires { c.bstates_st2_quota; })
        put_field(w, buffer_bstates, 0x1a0, c.bstates_st2_quota);
    if constexpr (requires { c.bstates_st2_cleared; })
        put_field(w, buffer_bstates, 0x1a8, c.bstates_st2_cleared);
    if constexpr (requires { c.bstates_st2_begin; })
        put_field(w, buffer_bstates, 0x240, c.bstates_st2_begin);
    if constexpr (requires { c.bstates_st2_end; })
        put_field(w, buffer_bstates, 0x244, c.bstates_st2_end);
    if constexpr (requires { c.bstates_st3_pair; })
        put_field(w, buffer_bstates, 0x258, c.bstates_st3_pair);
    if constexpr (requires { c.bstates_st3_quota; })
        put_field(w, buffer_bstates, 0x264, c.bstates_st3_quota);
    if constexpr (requires { c.bstates_st3_cleared; })
        put_field(w, buffer_bstates, 0x26c, c.bstates_st3_cleared);
    if constexpr (requires { c.bstates_st3_begin; })
        put_field(w, buffer_bstates, 0x304, c.bstates_st3_begin);
    if constexpr (requires { c.bstates_st3_end; })
        put_field(w, buffer_bstates, 0x308, c.bstates_st3_end);
    if constexpr (requires { c.bstates_st4_pair; })
        put_field(w, buffer_bstates, 0x31c, c.bstates_st4_pair);
    if constexpr (requires { c.bstates_st4_quota; })
        put_field(w, buffer_bstates, 0x328, c.bstates_st4_quota);
    if constexpr (requires { c.bstates_st4_cleared; })
        put_field(w, buffer_bstates, 0x330, c.bstates_st4_cleared);
    if constexpr (requires { c.bstates_st4_begin; })
        put_field(w, buffer_bstates, 0x3c8, c.bstates_st4_begin);
    if constexpr (requires { c.bstates_st4_end; })
        put_field(w, buffer_bstates, 0x3cc, c.bstates_st4_end);
    if constexpr (requires { c.bstates_st5_pair; })
        put_field(w, buffer_bstates, 0x3e0, c.bstates_st5_pair);
    if constexpr (requires { c.bstates_st5_quota; })
        put_field(w, buffer_bstates, 0x3ec, c.bstates_st5_quota);
    if constexpr (requires { c.bstates_st5_cleared; })
        put_field(w, buffer_bstates, 0x3f4, c.bstates_st5_cleared);
    if constexpr (requires { c.bstates_st5_begin; })
        put_field(w, buffer_bstates, 0x48c, c.bstates_st5_begin);
    if constexpr (requires { c.bstates_st5_end; })
        put_field(w, buffer_bstates, 0x490, c.bstates_st5_end);
    if constexpr (requires { c.bstates_st6_pair; })
        put_field(w, buffer_bstates, 0x4a4, c.bstates_st6_pair);
    if constexpr (requires { c.bstates_st6_quota; })
        put_field(w, buffer_bstates, 0x4b0, c.bstates_st6_quota);
    if constexpr (requires { c.bstates_st6_cleared; })
        put_field(w, buffer_bstates, 0x4b8, c.bstates_st6_cleared);
    if constexpr (requires { c.bstates_st6_begin; })
        put_field(w, buffer_bstates, 0x550, c.bstates_st6_begin);
    if constexpr (requires { c.bstates_st6_end; })
        put_field(w, buffer_bstates, 0x554, c.bstates_st6_end);
    if constexpr (requires { c.bstates_st7_pair; })
        put_field(w, buffer_bstates, 0x568, c.bstates_st7_pair);
    if constexpr (requires { c.bstates_st7_quota; })
        put_field(w, buffer_bstates, 0x574, c.bstates_st7_quota);
    if constexpr (requires { c.bstates_st7_cleared; })
        put_field(w, buffer_bstates, 0x57c, c.bstates_st7_cleared);
    if constexpr (requires { c.bstates_st7_begin; })
        put_field(w, buffer_bstates, 0x614, c.bstates_st7_begin);
    if constexpr (requires { c.bstates_st7_end; })
        put_field(w, buffer_bstates, 0x618, c.bstates_st7_end);
    if constexpr (requires { c.bstates_st8_pair; })
        put_field(w, buffer_bstates, 0x62c, c.bstates_st8_pair);
    if constexpr (requires { c.bstates_st8_quota; })
        put_field(w, buffer_bstates, 0x638, c.bstates_st8_quota);
    if constexpr (requires { c.bstates_st8_cleared; })
        put_field(w, buffer_bstates, 0x640, c.bstates_st8_cleared);
    if constexpr (requires { c.bstates_st8_begin; })
        put_field(w, buffer_bstates, 0x6d8, c.bstates_st8_begin);
    if constexpr (requires { c.bstates_st8_end; })
        put_field(w, buffer_bstates, 0x6dc, c.bstates_st8_end);
    if constexpr (requires { c.bstates_st9_pair; })
        put_field(w, buffer_bstates, 0x6f0, c.bstates_st9_pair);
    if constexpr (requires { c.bstates_st9_quota; })
        put_field(w, buffer_bstates, 0x6fc, c.bstates_st9_quota);
    if constexpr (requires { c.bstates_st9_cleared; })
        put_field(w, buffer_bstates, 0x704, c.bstates_st9_cleared);
    if constexpr (requires { c.bstates_st9_begin; })
        put_field(w, buffer_bstates, 0x79c, c.bstates_st9_begin);
    if constexpr (requires { c.bstates_st9_end; })
        put_field(w, buffer_bstates, 0x7a0, c.bstates_st9_end);
    if constexpr (requires { c.bstates_st10_pair; })
        put_field(w, buffer_bstates, 0x7b4, c.bstates_st10_pair);
    if constexpr (requires { c.bstates_st10_quota; })
        put_field(w, buffer_bstates, 0x7c0, c.bstates_st10_quota);
    if constexpr (requires { c.bstates_st10_cleared; })
        put_field(w, buffer_bstates, 0x7c8, c.bstates_st10_cleared);
    if constexpr (requires { c.bstates_st10_begin; })
        put_field(w, buffer_bstates, 0x860, c.bstates_st10_begin);
    if constexpr (requires { c.bstates_st10_end; })
        put_field(w, buffer_bstates, 0x864, c.bstates_st10_end);
    if constexpr (requires { c.bstates_st11_pair; })
        put_field(w, buffer_bstates, 0x878, c.bstates_st11_pair);
    if constexpr (requires { c.bstates_st11_quota; })
        put_field(w, buffer_bstates, 0x884, c.bstates_st11_quota);
    if constexpr (requires { c.bstates_st11_cleared; })
        put_field(w, buffer_bstates, 0x88c, c.bstates_st11_cleared);
    if constexpr (requires { c.bstates_st11_begin; })
        put_field(w, buffer_bstates, 0x924, c.bstates_st11_begin);
    if constexpr (requires { c.bstates_st11_end; })
        put_field(w, buffer_bstates, 0x928, c.bstates_st11_end);
    if constexpr (requires { c.bstates_st12_pair; })
        put_field(w, buffer_bstates, 0x93c, c.bstates_st12_pair);
    if constexpr (requires { c.bstates_st12_quota; })
        put_field(w, buffer_bstates, 0x948, c.bstates_st12_quota);
    if constexpr (requires { c.bstates_st12_cleared; })
        put_field(w, buffer_bstates, 0x950, c.bstates_st12_cleared);
    if constexpr (requires { c.bstates_st12_begin; })
        put_field(w, buffer_bstates, 0x9e8, c.bstates_st12_begin);
    if constexpr (requires { c.bstates_st12_end; })
        put_field(w, buffer_bstates, 0x9ec, c.bstates_st12_end);
    if constexpr (requires { c.bstates_st13_pair; })
        put_field(w, buffer_bstates, 0xa00, c.bstates_st13_pair);
    if constexpr (requires { c.bstates_st13_quota; })
        put_field(w, buffer_bstates, 0xa0c, c.bstates_st13_quota);
    if constexpr (requires { c.bstates_st13_cleared; })
        put_field(w, buffer_bstates, 0xa14, c.bstates_st13_cleared);
    if constexpr (requires { c.bstates_st13_begin; })
        put_field(w, buffer_bstates, 0xaac, c.bstates_st13_begin);
    if constexpr (requires { c.bstates_st13_end; })
        put_field(w, buffer_bstates, 0xab0, c.bstates_st13_end);
    if constexpr (requires { c.bstates_st14_pair; })
        put_field(w, buffer_bstates, 0xac4, c.bstates_st14_pair);
    if constexpr (requires { c.bstates_st14_quota; })
        put_field(w, buffer_bstates, 0xad0, c.bstates_st14_quota);
    if constexpr (requires { c.bstates_st14_cleared; })
        put_field(w, buffer_bstates, 0xad8, c.bstates_st14_cleared);
    if constexpr (requires { c.bstates_st14_begin; })
        put_field(w, buffer_bstates, 0xb70, c.bstates_st14_begin);
    if constexpr (requires { c.bstates_st14_end; })
        put_field(w, buffer_bstates, 0xb74, c.bstates_st14_end);
    if constexpr (requires { c.bstates_st15_pair; })
        put_field(w, buffer_bstates, 0xb88, c.bstates_st15_pair);
    if constexpr (requires { c.bstates_st15_quota; })
        put_field(w, buffer_bstates, 0xb94, c.bstates_st15_quota);
    if constexpr (requires { c.bstates_st15_cleared; })
        put_field(w, buffer_bstates, 0xb9c, c.bstates_st15_cleared);
    if constexpr (requires { c.bstates_st15_begin; })
        put_field(w, buffer_bstates, 0xc34, c.bstates_st15_begin);
    if constexpr (requires { c.bstates_st15_end; })
        put_field(w, buffer_bstates, 0xc38, c.bstates_st15_end);
    if constexpr (requires { c.bstates_st16_pair; })
        put_field(w, buffer_bstates, 0xc4c, c.bstates_st16_pair);
    if constexpr (requires { c.bstates_st16_quota; })
        put_field(w, buffer_bstates, 0xc58, c.bstates_st16_quota);
    if constexpr (requires { c.bstates_st16_cleared; })
        put_field(w, buffer_bstates, 0xc60, c.bstates_st16_cleared);
    if constexpr (requires { c.bstates_st16_begin; })
        put_field(w, buffer_bstates, 0xcf8, c.bstates_st16_begin);
    if constexpr (requires { c.bstates_st16_end; })
        put_field(w, buffer_bstates, 0xcfc, c.bstates_st16_end);
    if constexpr (requires { c.bstates_st17_pair; })
        put_field(w, buffer_bstates, 0xd10, c.bstates_st17_pair);
    if constexpr (requires { c.bstates_st17_quota; })
        put_field(w, buffer_bstates, 0xd1c, c.bstates_st17_quota);
    if constexpr (requires { c.bstates_st17_cleared; })
        put_field(w, buffer_bstates, 0xd24, c.bstates_st17_cleared);
    if constexpr (requires { c.bstates_st17_begin; })
        put_field(w, buffer_bstates, 0xdbc, c.bstates_st17_begin);
    if constexpr (requires { c.bstates_st17_end; })
        put_field(w, buffer_bstates, 0xdc0, c.bstates_st17_end);
    if constexpr (requires { c.bstates_st18_pair; })
        put_field(w, buffer_bstates, 0xdd4, c.bstates_st18_pair);
    if constexpr (requires { c.bstates_st18_quota; })
        put_field(w, buffer_bstates, 0xde0, c.bstates_st18_quota);
    if constexpr (requires { c.bstates_st18_cleared; })
        put_field(w, buffer_bstates, 0xde8, c.bstates_st18_cleared);
    if constexpr (requires { c.bstates_st18_begin; })
        put_field(w, buffer_bstates, 0xe80, c.bstates_st18_begin);
    if constexpr (requires { c.bstates_st18_end; })
        put_field(w, buffer_bstates, 0xe84, c.bstates_st18_end);
    if constexpr (requires { c.bstates_st19_pair; })
        put_field(w, buffer_bstates, 0xe98, c.bstates_st19_pair);
    if constexpr (requires { c.bstates_st19_quota; })
        put_field(w, buffer_bstates, 0xea4, c.bstates_st19_quota);
    if constexpr (requires { c.bstates_st19_cleared; })
        put_field(w, buffer_bstates, 0xeac, c.bstates_st19_cleared);
    if constexpr (requires { c.bstates_st19_begin; })
        put_field(w, buffer_bstates, 0xf44, c.bstates_st19_begin);
    if constexpr (requires { c.bstates_st19_end; })
        put_field(w, buffer_bstates, 0xf48, c.bstates_st19_end);
    if constexpr (requires { c.bstates_st20_pair; })
        put_field(w, buffer_bstates, 0xf5c, c.bstates_st20_pair);
    if constexpr (requires { c.bstates_st20_quota; })
        put_field(w, buffer_bstates, 0xf68, c.bstates_st20_quota);
    if constexpr (requires { c.bstates_st20_cleared; })
        put_field(w, buffer_bstates, 0xf70, c.bstates_st20_cleared);
    if constexpr (requires { c.bstates_st20_begin; })
        put_field(w, buffer_bstates, 0x1008, c.bstates_st20_begin);
    if constexpr (requires { c.bstates_st20_end; })
        put_field(w, buffer_bstates, 0x100c, c.bstates_st20_end);
    if constexpr (requires { c.bstates_st21_pair; })
        put_field(w, buffer_bstates, 0x1020, c.bstates_st21_pair);
    if constexpr (requires { c.bstates_st21_quota; })
        put_field(w, buffer_bstates, 0x102c, c.bstates_st21_quota);
    if constexpr (requires { c.bstates_st21_cleared; })
        put_field(w, buffer_bstates, 0x1034, c.bstates_st21_cleared);
    if constexpr (requires { c.bstates_st21_begin; })
        put_field(w, buffer_bstates, 0x10cc, c.bstates_st21_begin);
    if constexpr (requires { c.bstates_st21_end; })
        put_field(w, buffer_bstates, 0x10d0, c.bstates_st21_end);
    if constexpr (requires { c.bstates_st22_pair; })
        put_field(w, buffer_bstates, 0x10e4, c.bstates_st22_pair);
    if constexpr (requires { c.bstates_st22_quota; })
        put_field(w, buffer_bstates, 0x10f0, c.bstates_st22_quota);
    if constexpr (requires { c.bstates_st22_cleared; })
        put_field(w, buffer_bstates, 0x10f8, c.bstates_st22_cleared);
    if constexpr (requires { c.bstates_st22_begin; })
        put_field(w, buffer_bstates, 0x1190, c.bstates_st22_begin);
    if constexpr (requires { c.bstates_st22_end; })
        put_field(w, buffer_bstates, 0x1194, c.bstates_st22_end);
    if constexpr (requires { c.bstates_st23_pair; })
        put_field(w, buffer_bstates, 0x11a8, c.bstates_st23_pair);
    if constexpr (requires { c.bstates_st23_quota; })
        put_field(w, buffer_bstates, 0x11b4, c.bstates_st23_quota);
    if constexpr (requires { c.bstates_st23_cleared; })
        put_field(w, buffer_bstates, 0x11bc, c.bstates_st23_cleared);
    if constexpr (requires { c.bstates_st23_begin; })
        put_field(w, buffer_bstates, 0x1254, c.bstates_st23_begin);
    if constexpr (requires { c.bstates_st23_end; })
        put_field(w, buffer_bstates, 0x1258, c.bstates_st23_end);
    if constexpr (requires { c.bstates_st24_pair; })
        put_field(w, buffer_bstates, 0x126c, c.bstates_st24_pair);
    if constexpr (requires { c.bstates_st24_quota; })
        put_field(w, buffer_bstates, 0x1278, c.bstates_st24_quota);
    if constexpr (requires { c.bstates_st24_cleared; })
        put_field(w, buffer_bstates, 0x1280, c.bstates_st24_cleared);
    if constexpr (requires { c.bstates_st24_begin; })
        put_field(w, buffer_bstates, 0x1318, c.bstates_st24_begin);
    if constexpr (requires { c.bstates_st24_end; })
        put_field(w, buffer_bstates, 0x131c, c.bstates_st24_end);
    if constexpr (requires { c.bstates_st25_pair; })
        put_field(w, buffer_bstates, 0x1330, c.bstates_st25_pair);
    if constexpr (requires { c.bstates_st25_quota; })
        put_field(w, buffer_bstates, 0x133c, c.bstates_st25_quota);
    if constexpr (requires { c.bstates_st25_cleared; })
        put_field(w, buffer_bstates, 0x1344, c.bstates_st25_cleared);
    if constexpr (requires { c.bstates_st25_begin; })
        put_field(w, buffer_bstates, 0x13dc, c.bstates_st25_begin);
    if constexpr (requires { c.bstates_st25_end; })
        put_field(w, buffer_bstates, 0x13e0, c.bstates_st25_end);
    if constexpr (requires { c.bstates_st26_pair; })
        put_field(w, buffer_bstates, 0x13f4, c.bstates_st26_pair);
    if constexpr (requires { c.bstates_st26_quota; })
        put_field(w, buffer_bstates, 0x1400, c.bstates_st26_quota);
    if constexpr (requires { c.bstates_st26_cleared; })
        put_field(w, buffer_bstates, 0x1408, c.bstates_st26_cleared);
    if constexpr (requires { c.bstates_st26_begin; })
        put_field(w, buffer_bstates, 0x14a0, c.bstates_st26_begin);
    if constexpr (requires { c.bstates_st26_end; })
        put_field(w, buffer_bstates, 0x14a4, c.bstates_st26_end);
    if constexpr (requires { c.bstates_st27_pair; })
        put_field(w, buffer_bstates, 0x14b8, c.bstates_st27_pair);
    if constexpr (requires { c.bstates_st27_quota; })
        put_field(w, buffer_bstates, 0x14c4, c.bstates_st27_quota);
    if constexpr (requires { c.bstates_st27_cleared; })
        put_field(w, buffer_bstates, 0x14cc, c.bstates_st27_cleared);
    if constexpr (requires { c.bstates_st27_begin; })
        put_field(w, buffer_bstates, 0x1564, c.bstates_st27_begin);
    if constexpr (requires { c.bstates_st27_end; })
        put_field(w, buffer_bstates, 0x1568, c.bstates_st27_end);
    if constexpr (requires { c.bstates_st28_pair; })
        put_field(w, buffer_bstates, 0x157c, c.bstates_st28_pair);
    if constexpr (requires { c.bstates_st28_quota; })
        put_field(w, buffer_bstates, 0x1588, c.bstates_st28_quota);
    if constexpr (requires { c.bstates_st28_cleared; })
        put_field(w, buffer_bstates, 0x1590, c.bstates_st28_cleared);
    if constexpr (requires { c.bstates_st28_begin; })
        put_field(w, buffer_bstates, 0x1628, c.bstates_st28_begin);
    if constexpr (requires { c.bstates_st28_end; })
        put_field(w, buffer_bstates, 0x162c, c.bstates_st28_end);
    if constexpr (requires { c.bstates_st29_pair; })
        put_field(w, buffer_bstates, 0x1640, c.bstates_st29_pair);
    if constexpr (requires { c.bstates_st29_quota; })
        put_field(w, buffer_bstates, 0x164c, c.bstates_st29_quota);
    if constexpr (requires { c.bstates_st29_cleared; })
        put_field(w, buffer_bstates, 0x1654, c.bstates_st29_cleared);
    if constexpr (requires { c.bstates_st29_begin; })
        put_field(w, buffer_bstates, 0x16ec, c.bstates_st29_begin);
    if constexpr (requires { c.bstates_st29_end; })
        put_field(w, buffer_bstates, 0x16f0, c.bstates_st29_end);
    if constexpr (requires { c.bstates_st30_pair; })
        put_field(w, buffer_bstates, 0x1704, c.bstates_st30_pair);
    if constexpr (requires { c.bstates_st30_quota; })
        put_field(w, buffer_bstates, 0x1710, c.bstates_st30_quota);
    if constexpr (requires { c.bstates_st30_cleared; })
        put_field(w, buffer_bstates, 0x1718, c.bstates_st30_cleared);
    if constexpr (requires { c.bstates_st30_begin; })
        put_field(w, buffer_bstates, 0x17b0, c.bstates_st30_begin);
    if constexpr (requires { c.bstates_st30_end; })
        put_field(w, buffer_bstates, 0x17b4, c.bstates_st30_end);
    if constexpr (requires { c.bstates_st31_pair; })
        put_field(w, buffer_bstates, 0x17c8, c.bstates_st31_pair);
    if constexpr (requires { c.bstates_st31_quota; })
        put_field(w, buffer_bstates, 0x17d4, c.bstates_st31_quota);
    if constexpr (requires { c.bstates_st31_cleared; })
        put_field(w, buffer_bstates, 0x17dc, c.bstates_st31_cleared);
    if constexpr (requires { c.bstates_st31_begin; })
        put_field(w, buffer_bstates, 0x1874, c.bstates_st31_begin);
    if constexpr (requires { c.bstates_st31_end; })
        put_field(w, buffer_bstates, 0x1878, c.bstates_st31_end);
    if constexpr (requires { c.bstates_st32_pair; })
        put_field(w, buffer_bstates, 0x188c, c.bstates_st32_pair);
    if constexpr (requires { c.bstates_st32_quota; })
        put_field(w, buffer_bstates, 0x1898, c.bstates_st32_quota);
    if constexpr (requires { c.bstates_st32_cleared; })
        put_field(w, buffer_bstates, 0x18a0, c.bstates_st32_cleared);
    if constexpr (requires { c.bstates_st32_begin; })
        put_field(w, buffer_bstates, 0x1938, c.bstates_st32_begin);
    if constexpr (requires { c.bstates_st32_end; })
        put_field(w, buffer_bstates, 0x193c, c.bstates_st32_end);
    if constexpr (requires { c.bstates_st33_pair; })
        put_field(w, buffer_bstates, 0x1950, c.bstates_st33_pair);
    if constexpr (requires { c.bstates_st33_quota; })
        put_field(w, buffer_bstates, 0x195c, c.bstates_st33_quota);
    if constexpr (requires { c.bstates_st33_cleared; })
        put_field(w, buffer_bstates, 0x1964, c.bstates_st33_cleared);
    if constexpr (requires { c.bstates_st33_begin; })
        put_field(w, buffer_bstates, 0x19fc, c.bstates_st33_begin);
    if constexpr (requires { c.bstates_st33_end; })
        put_field(w, buffer_bstates, 0x1a00, c.bstates_st33_end);
    if constexpr (requires { c.bstates_st34_pair; })
        put_field(w, buffer_bstates, 0x1a14, c.bstates_st34_pair);
    if constexpr (requires { c.bstates_st34_quota; })
        put_field(w, buffer_bstates, 0x1a20, c.bstates_st34_quota);
    if constexpr (requires { c.bstates_st34_cleared; })
        put_field(w, buffer_bstates, 0x1a28, c.bstates_st34_cleared);
    if constexpr (requires { c.bstates_st34_begin; })
        put_field(w, buffer_bstates, 0x1ac0, c.bstates_st34_begin);
    if constexpr (requires { c.bstates_st34_end; })
        put_field(w, buffer_bstates, 0x1ac4, c.bstates_st34_end);
    if constexpr (requires { c.bstates_st35_pair; })
        put_field(w, buffer_bstates, 0x1ad8, c.bstates_st35_pair);
    if constexpr (requires { c.bstates_st35_quota; })
        put_field(w, buffer_bstates, 0x1ae4, c.bstates_st35_quota);
    if constexpr (requires { c.bstates_st35_cleared; })
        put_field(w, buffer_bstates, 0x1aec, c.bstates_st35_cleared);
    if constexpr (requires { c.bstates_st35_begin; })
        put_field(w, buffer_bstates, 0x1b84, c.bstates_st35_begin);
    if constexpr (requires { c.bstates_st35_end; })
        put_field(w, buffer_bstates, 0x1b88, c.bstates_st35_end);
    if constexpr (requires { c.bstates_st36_pair; })
        put_field(w, buffer_bstates, 0x1b9c, c.bstates_st36_pair);
    if constexpr (requires { c.bstates_st36_quota; })
        put_field(w, buffer_bstates, 0x1ba8, c.bstates_st36_quota);
    if constexpr (requires { c.bstates_st36_cleared; })
        put_field(w, buffer_bstates, 0x1bb0, c.bstates_st36_cleared);
    if constexpr (requires { c.bstates_st36_begin; })
        put_field(w, buffer_bstates, 0x1c48, c.bstates_st36_begin);
    if constexpr (requires { c.bstates_st36_end; })
        put_field(w, buffer_bstates, 0x1c4c, c.bstates_st36_end);
    if constexpr (requires { c.bstates_st37_pair; })
        put_field(w, buffer_bstates, 0x1c60, c.bstates_st37_pair);
    if constexpr (requires { c.bstates_st37_quota; })
        put_field(w, buffer_bstates, 0x1c6c, c.bstates_st37_quota);
    if constexpr (requires { c.bstates_st37_cleared; })
        put_field(w, buffer_bstates, 0x1c74, c.bstates_st37_cleared);
    if constexpr (requires { c.bstates_st37_begin; })
        put_field(w, buffer_bstates, 0x1d0c, c.bstates_st37_begin);
    if constexpr (requires { c.bstates_st37_end; })
        put_field(w, buffer_bstates, 0x1d10, c.bstates_st37_end);
    if constexpr (requires { c.bstates_st38_pair; })
        put_field(w, buffer_bstates, 0x1d24, c.bstates_st38_pair);
    if constexpr (requires { c.bstates_st38_quota; })
        put_field(w, buffer_bstates, 0x1d30, c.bstates_st38_quota);
    if constexpr (requires { c.bstates_st38_cleared; })
        put_field(w, buffer_bstates, 0x1d38, c.bstates_st38_cleared);
    if constexpr (requires { c.bstates_st38_begin; })
        put_field(w, buffer_bstates, 0x1dd0, c.bstates_st38_begin);
    if constexpr (requires { c.bstates_st38_end; })
        put_field(w, buffer_bstates, 0x1dd4, c.bstates_st38_end);
    if constexpr (requires { c.bstates_st39_pair; })
        put_field(w, buffer_bstates, 0x1de8, c.bstates_st39_pair);
    if constexpr (requires { c.bstates_st39_quota; })
        put_field(w, buffer_bstates, 0x1df4, c.bstates_st39_quota);
    if constexpr (requires { c.bstates_st39_cleared; })
        put_field(w, buffer_bstates, 0x1dfc, c.bstates_st39_cleared);
    if constexpr (requires { c.bstates_st39_begin; })
        put_field(w, buffer_bstates, 0x1e94, c.bstates_st39_begin);
    if constexpr (requires { c.bstates_st39_end; })
        put_field(w, buffer_bstates, 0x1e98, c.bstates_st39_end);
    if constexpr (requires { c.bstates_st40_pair; })
        put_field(w, buffer_bstates, 0x1eac, c.bstates_st40_pair);
    if constexpr (requires { c.bstates_st40_quota; })
        put_field(w, buffer_bstates, 0x1eb8, c.bstates_st40_quota);
    if constexpr (requires { c.bstates_st40_cleared; })
        put_field(w, buffer_bstates, 0x1ec0, c.bstates_st40_cleared);
    if constexpr (requires { c.bstates_st40_begin; })
        put_field(w, buffer_bstates, 0x1f58, c.bstates_st40_begin);
    if constexpr (requires { c.bstates_st40_end; })
        put_field(w, buffer_bstates, 0x1f5c, c.bstates_st40_end);
    if constexpr (requires { c.bstates_st41_pair; })
        put_field(w, buffer_bstates, 0x1f70, c.bstates_st41_pair);
    if constexpr (requires { c.bstates_st41_quota; })
        put_field(w, buffer_bstates, 0x1f7c, c.bstates_st41_quota);
    if constexpr (requires { c.bstates_st41_cleared; })
        put_field(w, buffer_bstates, 0x1f84, c.bstates_st41_cleared);
    if constexpr (requires { c.bstates_st41_begin; })
        put_field(w, buffer_bstates, 0x201c, c.bstates_st41_begin);
    if constexpr (requires { c.bstates_st41_end; })
        put_field(w, buffer_bstates, 0x2020, c.bstates_st41_end);
    if constexpr (requires { c.bstates_st42_pair; })
        put_field(w, buffer_bstates, 0x2034, c.bstates_st42_pair);
    if constexpr (requires { c.bstates_st42_quota; })
        put_field(w, buffer_bstates, 0x2040, c.bstates_st42_quota);
    if constexpr (requires { c.bstates_st42_cleared; })
        put_field(w, buffer_bstates, 0x2048, c.bstates_st42_cleared);
    if constexpr (requires { c.bstates_st42_begin; })
        put_field(w, buffer_bstates, 0x20e0, c.bstates_st42_begin);
    if constexpr (requires { c.bstates_st42_end; })
        put_field(w, buffer_bstates, 0x20e4, c.bstates_st42_end);
    if constexpr (requires { c.bstates_st43_pair; })
        put_field(w, buffer_bstates, 0x20f8, c.bstates_st43_pair);
    if constexpr (requires { c.bstates_st43_quota; })
        put_field(w, buffer_bstates, 0x2104, c.bstates_st43_quota);
    if constexpr (requires { c.bstates_st43_cleared; })
        put_field(w, buffer_bstates, 0x210c, c.bstates_st43_cleared);
    if constexpr (requires { c.bstates_st43_begin; })
        put_field(w, buffer_bstates, 0x21a4, c.bstates_st43_begin);
    if constexpr (requires { c.bstates_st43_end; })
        put_field(w, buffer_bstates, 0x21a8, c.bstates_st43_end);
    if constexpr (requires { c.bstates_st44_pair; })
        put_field(w, buffer_bstates, 0x21bc, c.bstates_st44_pair);
    if constexpr (requires { c.bstates_st44_quota; })
        put_field(w, buffer_bstates, 0x21c8, c.bstates_st44_quota);
    if constexpr (requires { c.bstates_st44_cleared; })
        put_field(w, buffer_bstates, 0x21d0, c.bstates_st44_cleared);
    if constexpr (requires { c.bstates_st44_begin; })
        put_field(w, buffer_bstates, 0x2268, c.bstates_st44_begin);
    if constexpr (requires { c.bstates_st44_end; })
        put_field(w, buffer_bstates, 0x226c, c.bstates_st44_end);
    if constexpr (requires { c.bstates_st45_pair; })
        put_field(w, buffer_bstates, 0x2280, c.bstates_st45_pair);
    if constexpr (requires { c.bstates_st45_quota; })
        put_field(w, buffer_bstates, 0x228c, c.bstates_st45_quota);
    if constexpr (requires { c.bstates_st45_cleared; })
        put_field(w, buffer_bstates, 0x2294, c.bstates_st45_cleared);
    if constexpr (requires { c.bstates_st45_begin; })
        put_field(w, buffer_bstates, 0x232c, c.bstates_st45_begin);
    if constexpr (requires { c.bstates_st45_end; })
        put_field(w, buffer_bstates, 0x2330, c.bstates_st45_end);
    if constexpr (requires { c.bstates_st46_pair; })
        put_field(w, buffer_bstates, 0x2344, c.bstates_st46_pair);
    if constexpr (requires { c.bstates_st46_quota; })
        put_field(w, buffer_bstates, 0x2350, c.bstates_st46_quota);
    if constexpr (requires { c.bstates_st46_cleared; })
        put_field(w, buffer_bstates, 0x2358, c.bstates_st46_cleared);
    if constexpr (requires { c.bstates_st46_begin; })
        put_field(w, buffer_bstates, 0x23f0, c.bstates_st46_begin);
    if constexpr (requires { c.bstates_st46_end; })
        put_field(w, buffer_bstates, 0x23f4, c.bstates_st46_end);
    if constexpr (requires { c.bstates_st47_pair; })
        put_field(w, buffer_bstates, 0x2408, c.bstates_st47_pair);
    if constexpr (requires { c.bstates_st47_quota; })
        put_field(w, buffer_bstates, 0x2414, c.bstates_st47_quota);
    if constexpr (requires { c.bstates_st47_cleared; })
        put_field(w, buffer_bstates, 0x241c, c.bstates_st47_cleared);
    if constexpr (requires { c.bstates_st47_begin; })
        put_field(w, buffer_bstates, 0x24b4, c.bstates_st47_begin);
    if constexpr (requires { c.bstates_st47_end; })
        put_field(w, buffer_bstates, 0x24b8, c.bstates_st47_end);
    if constexpr (requires { c.bstates_st48_pair; })
        put_field(w, buffer_bstates, 0x24cc, c.bstates_st48_pair);
    if constexpr (requires { c.bstates_st48_quota; })
        put_field(w, buffer_bstates, 0x24d8, c.bstates_st48_quota);
    if constexpr (requires { c.bstates_st48_cleared; })
        put_field(w, buffer_bstates, 0x24e0, c.bstates_st48_cleared);
    if constexpr (requires { c.bstates_st48_begin; })
        put_field(w, buffer_bstates, 0x2578, c.bstates_st48_begin);
    if constexpr (requires { c.bstates_st48_end; })
        put_field(w, buffer_bstates, 0x257c, c.bstates_st48_end);
    if constexpr (requires { c.bstates_st49_pair; })
        put_field(w, buffer_bstates, 0x2590, c.bstates_st49_pair);
    if constexpr (requires { c.bstates_st49_quota; })
        put_field(w, buffer_bstates, 0x259c, c.bstates_st49_quota);
    if constexpr (requires { c.bstates_st49_cleared; })
        put_field(w, buffer_bstates, 0x25a4, c.bstates_st49_cleared);
    if constexpr (requires { c.bstates_st49_begin; })
        put_field(w, buffer_bstates, 0x263c, c.bstates_st49_begin);
    if constexpr (requires { c.bstates_st49_end; })
        put_field(w, buffer_bstates, 0x2640, c.bstates_st49_end);
    if constexpr (requires { c.bstates_st50_pair; })
        put_field(w, buffer_bstates, 0x2654, c.bstates_st50_pair);
    if constexpr (requires { c.bstates_st50_quota; })
        put_field(w, buffer_bstates, 0x2660, c.bstates_st50_quota);
    if constexpr (requires { c.bstates_st50_cleared; })
        put_field(w, buffer_bstates, 0x2668, c.bstates_st50_cleared);
    if constexpr (requires { c.bstates_st50_begin; })
        put_field(w, buffer_bstates, 0x2700, c.bstates_st50_begin);
    if constexpr (requires { c.bstates_st50_end; })
        put_field(w, buffer_bstates, 0x2704, c.bstates_st50_end);
    if constexpr (requires { c.bstates_st51_pair; })
        put_field(w, buffer_bstates, 0x2718, c.bstates_st51_pair);
    if constexpr (requires { c.bstates_st51_quota; })
        put_field(w, buffer_bstates, 0x2724, c.bstates_st51_quota);
    if constexpr (requires { c.bstates_st51_cleared; })
        put_field(w, buffer_bstates, 0x272c, c.bstates_st51_cleared);
    if constexpr (requires { c.bstates_st51_begin; })
        put_field(w, buffer_bstates, 0x27c4, c.bstates_st51_begin);
    if constexpr (requires { c.bstates_st51_end; })
        put_field(w, buffer_bstates, 0x27c8, c.bstates_st51_end);
    if constexpr (requires { c.bstates_st52_pair; })
        put_field(w, buffer_bstates, 0x27dc, c.bstates_st52_pair);
    if constexpr (requires { c.bstates_st52_quota; })
        put_field(w, buffer_bstates, 0x27e8, c.bstates_st52_quota);
    if constexpr (requires { c.bstates_st52_cleared; })
        put_field(w, buffer_bstates, 0x27f0, c.bstates_st52_cleared);
    if constexpr (requires { c.bstates_st52_begin; })
        put_field(w, buffer_bstates, 0x2888, c.bstates_st52_begin);
    if constexpr (requires { c.bstates_st52_end; })
        put_field(w, buffer_bstates, 0x288c, c.bstates_st52_end);
    if constexpr (requires { c.bstates_st53_pair; })
        put_field(w, buffer_bstates, 0x28a0, c.bstates_st53_pair);
    if constexpr (requires { c.bstates_st53_quota; })
        put_field(w, buffer_bstates, 0x28ac, c.bstates_st53_quota);
    if constexpr (requires { c.bstates_st53_cleared; })
        put_field(w, buffer_bstates, 0x28b4, c.bstates_st53_cleared);
    if constexpr (requires { c.bstates_st53_begin; })
        put_field(w, buffer_bstates, 0x294c, c.bstates_st53_begin);
    if constexpr (requires { c.bstates_st53_end; })
        put_field(w, buffer_bstates, 0x2950, c.bstates_st53_end);
    if constexpr (requires { c.bstates_st54_pair; })
        put_field(w, buffer_bstates, 0x2964, c.bstates_st54_pair);
    if constexpr (requires { c.bstates_st54_quota; })
        put_field(w, buffer_bstates, 0x2970, c.bstates_st54_quota);
    if constexpr (requires { c.bstates_st54_cleared; })
        put_field(w, buffer_bstates, 0x2978, c.bstates_st54_cleared);
    if constexpr (requires { c.bstates_st54_begin; })
        put_field(w, buffer_bstates, 0x2a10, c.bstates_st54_begin);
    if constexpr (requires { c.bstates_st54_end; })
        put_field(w, buffer_bstates, 0x2a14, c.bstates_st54_end);
    if constexpr (requires { c.bstates_st55_pair; })
        put_field(w, buffer_bstates, 0x2a28, c.bstates_st55_pair);
    if constexpr (requires { c.bstates_st55_quota; })
        put_field(w, buffer_bstates, 0x2a34, c.bstates_st55_quota);
    if constexpr (requires { c.bstates_st55_cleared; })
        put_field(w, buffer_bstates, 0x2a3c, c.bstates_st55_cleared);
    if constexpr (requires { c.bstates_st55_begin; })
        put_field(w, buffer_bstates, 0x2ad4, c.bstates_st55_begin);
    if constexpr (requires { c.bstates_st55_end; })
        put_field(w, buffer_bstates, 0x2ad8, c.bstates_st55_end);
    if constexpr (requires { c.bstates_st56_pair; })
        put_field(w, buffer_bstates, 0x2aec, c.bstates_st56_pair);
    if constexpr (requires { c.bstates_st56_quota; })
        put_field(w, buffer_bstates, 0x2af8, c.bstates_st56_quota);
    if constexpr (requires { c.bstates_st56_cleared; })
        put_field(w, buffer_bstates, 0x2b00, c.bstates_st56_cleared);
    if constexpr (requires { c.bstates_st56_begin; })
        put_field(w, buffer_bstates, 0x2b98, c.bstates_st56_begin);
    if constexpr (requires { c.bstates_st56_end; })
        put_field(w, buffer_bstates, 0x2b9c, c.bstates_st56_end);
    if constexpr (requires { c.bstates_st57_pair; })
        put_field(w, buffer_bstates, 0x2bb0, c.bstates_st57_pair);
    if constexpr (requires { c.bstates_st57_quota; })
        put_field(w, buffer_bstates, 0x2bbc, c.bstates_st57_quota);
    if constexpr (requires { c.bstates_st57_cleared; })
        put_field(w, buffer_bstates, 0x2bc4, c.bstates_st57_cleared);
    if constexpr (requires { c.bstates_st57_begin; })
        put_field(w, buffer_bstates, 0x2c5c, c.bstates_st57_begin);
    if constexpr (requires { c.bstates_st57_end; })
        put_field(w, buffer_bstates, 0x2c60, c.bstates_st57_end);
    if constexpr (requires { c.bstates_st58_pair; })
        put_field(w, buffer_bstates, 0x2c74, c.bstates_st58_pair);
    if constexpr (requires { c.bstates_st58_quota; })
        put_field(w, buffer_bstates, 0x2c80, c.bstates_st58_quota);
    if constexpr (requires { c.bstates_st58_cleared; })
        put_field(w, buffer_bstates, 0x2c88, c.bstates_st58_cleared);
    if constexpr (requires { c.bstates_st58_begin; })
        put_field(w, buffer_bstates, 0x2d20, c.bstates_st58_begin);
    if constexpr (requires { c.bstates_st58_end; })
        put_field(w, buffer_bstates, 0x2d24, c.bstates_st58_end);
    if constexpr (requires { c.bstates_st59_pair; })
        put_field(w, buffer_bstates, 0x2d38, c.bstates_st59_pair);
    if constexpr (requires { c.bstates_st59_quota; })
        put_field(w, buffer_bstates, 0x2d44, c.bstates_st59_quota);
    if constexpr (requires { c.bstates_st59_cleared; })
        put_field(w, buffer_bstates, 0x2d4c, c.bstates_st59_cleared);
    if constexpr (requires { c.bstates_st59_begin; })
        put_field(w, buffer_bstates, 0x2de4, c.bstates_st59_begin);
    if constexpr (requires { c.bstates_st59_end; })
        put_field(w, buffer_bstates, 0x2de8, c.bstates_st59_end);
    if constexpr (requires { c.bstates_st60_pair; })
        put_field(w, buffer_bstates, 0x2dfc, c.bstates_st60_pair);
    if constexpr (requires { c.bstates_st60_quota; })
        put_field(w, buffer_bstates, 0x2e08, c.bstates_st60_quota);
    if constexpr (requires { c.bstates_st60_cleared; })
        put_field(w, buffer_bstates, 0x2e10, c.bstates_st60_cleared);
    if constexpr (requires { c.bstates_st60_begin; })
        put_field(w, buffer_bstates, 0x2ea8, c.bstates_st60_begin);
    if constexpr (requires { c.bstates_st60_end; })
        put_field(w, buffer_bstates, 0x2eac, c.bstates_st60_end);
    if constexpr (requires { c.bstates_st61_pair; })
        put_field(w, buffer_bstates, 0x2ec0, c.bstates_st61_pair);
    if constexpr (requires { c.bstates_st61_quota; })
        put_field(w, buffer_bstates, 0x2ecc, c.bstates_st61_quota);
    if constexpr (requires { c.bstates_st61_cleared; })
        put_field(w, buffer_bstates, 0x2ed4, c.bstates_st61_cleared);
    if constexpr (requires { c.bstates_st61_begin; })
        put_field(w, buffer_bstates, 0x2f6c, c.bstates_st61_begin);
    if constexpr (requires { c.bstates_st61_end; })
        put_field(w, buffer_bstates, 0x2f70, c.bstates_st61_end);
    if constexpr (requires { c.bstates_st62_pair; })
        put_field(w, buffer_bstates, 0x2f84, c.bstates_st62_pair);
    if constexpr (requires { c.bstates_st62_quota; })
        put_field(w, buffer_bstates, 0x2f90, c.bstates_st62_quota);
    if constexpr (requires { c.bstates_st62_cleared; })
        put_field(w, buffer_bstates, 0x2f98, c.bstates_st62_cleared);
    if constexpr (requires { c.bstates_st62_begin; })
        put_field(w, buffer_bstates, 0x3030, c.bstates_st62_begin);
    if constexpr (requires { c.bstates_st62_end; })
        put_field(w, buffer_bstates, 0x3034, c.bstates_st62_end);
    if constexpr (requires { c.bstates_st63_pair; })
        put_field(w, buffer_bstates, 0x3048, c.bstates_st63_pair);
    if constexpr (requires { c.bstates_st63_quota; })
        put_field(w, buffer_bstates, 0x3054, c.bstates_st63_quota);
    if constexpr (requires { c.bstates_st63_cleared; })
        put_field(w, buffer_bstates, 0x305c, c.bstates_st63_cleared);
    if constexpr (requires { c.bstates_st63_begin; })
        put_field(w, buffer_bstates, 0x30f4, c.bstates_st63_begin);
    if constexpr (requires { c.bstates_st63_end; })
        put_field(w, buffer_bstates, 0x30f8, c.bstates_st63_end);
    if constexpr (requires { c.bstates_st64_pair; })
        put_field(w, buffer_bstates, 0x310c, c.bstates_st64_pair);
    if constexpr (requires { c.bstates_st64_quota; })
        put_field(w, buffer_bstates, 0x3118, c.bstates_st64_quota);
    if constexpr (requires { c.bstates_st64_cleared; })
        put_field(w, buffer_bstates, 0x3120, c.bstates_st64_cleared);
    if constexpr (requires { c.bstates_st64_begin; })
        put_field(w, buffer_bstates, 0x31b8, c.bstates_st64_begin);
    if constexpr (requires { c.bstates_st64_end; })
        put_field(w, buffer_bstates, 0x31bc, c.bstates_st64_end);
    if constexpr (requires { c.bstates_st65_pair; })
        put_field(w, buffer_bstates, 0x31d0, c.bstates_st65_pair);
    if constexpr (requires { c.bstates_st65_quota; })
        put_field(w, buffer_bstates, 0x31dc, c.bstates_st65_quota);
    if constexpr (requires { c.bstates_st65_cleared; })
        put_field(w, buffer_bstates, 0x31e4, c.bstates_st65_cleared);
    if constexpr (requires { c.bstates_st65_begin; })
        put_field(w, buffer_bstates, 0x327c, c.bstates_st65_begin);
    if constexpr (requires { c.bstates_st65_end; })
        put_field(w, buffer_bstates, 0x3280, c.bstates_st65_end);
    if constexpr (requires { c.bstates_st66_pair; })
        put_field(w, buffer_bstates, 0x3294, c.bstates_st66_pair);
    if constexpr (requires { c.bstates_st66_quota; })
        put_field(w, buffer_bstates, 0x32a0, c.bstates_st66_quota);
    if constexpr (requires { c.bstates_st66_cleared; })
        put_field(w, buffer_bstates, 0x32a8, c.bstates_st66_cleared);
    if constexpr (requires { c.bstates_st66_begin; })
        put_field(w, buffer_bstates, 0x3340, c.bstates_st66_begin);
    if constexpr (requires { c.bstates_st66_end; })
        put_field(w, buffer_bstates, 0x3344, c.bstates_st66_end);
    if constexpr (requires { c.bstates_st67_pair; })
        put_field(w, buffer_bstates, 0x3358, c.bstates_st67_pair);
    if constexpr (requires { c.bstates_st67_quota; })
        put_field(w, buffer_bstates, 0x3364, c.bstates_st67_quota);
    if constexpr (requires { c.bstates_st67_cleared; })
        put_field(w, buffer_bstates, 0x336c, c.bstates_st67_cleared);
    if constexpr (requires { c.bstates_st67_begin; })
        put_field(w, buffer_bstates, 0x3404, c.bstates_st67_begin);
    if constexpr (requires { c.bstates_st67_end; })
        put_field(w, buffer_bstates, 0x3408, c.bstates_st67_end);
    if constexpr (requires { c.bstates_st68_pair; })
        put_field(w, buffer_bstates, 0x341c, c.bstates_st68_pair);
    if constexpr (requires { c.bstates_st68_quota; })
        put_field(w, buffer_bstates, 0x3428, c.bstates_st68_quota);
    if constexpr (requires { c.bstates_st68_cleared; })
        put_field(w, buffer_bstates, 0x3430, c.bstates_st68_cleared);
    if constexpr (requires { c.bstates_st68_begin; })
        put_field(w, buffer_bstates, 0x34c8, c.bstates_st68_begin);
    if constexpr (requires { c.bstates_st68_end; })
        put_field(w, buffer_bstates, 0x34cc, c.bstates_st68_end);
    if constexpr (requires { c.bstates_st69_pair; })
        put_field(w, buffer_bstates, 0x34e0, c.bstates_st69_pair);
    if constexpr (requires { c.bstates_st69_quota; })
        put_field(w, buffer_bstates, 0x34ec, c.bstates_st69_quota);
    if constexpr (requires { c.bstates_st69_cleared; })
        put_field(w, buffer_bstates, 0x34f4, c.bstates_st69_cleared);
    if constexpr (requires { c.bstates_st69_begin; })
        put_field(w, buffer_bstates, 0x358c, c.bstates_st69_begin);
    if constexpr (requires { c.bstates_st69_end; })
        put_field(w, buffer_bstates, 0x3590, c.bstates_st69_end);
    if constexpr (requires { c.bstates_st70_pair; })
        put_field(w, buffer_bstates, 0x35a4, c.bstates_st70_pair);
    if constexpr (requires { c.bstates_st70_quota; })
        put_field(w, buffer_bstates, 0x35b0, c.bstates_st70_quota);
    if constexpr (requires { c.bstates_st70_cleared; })
        put_field(w, buffer_bstates, 0x35b8, c.bstates_st70_cleared);
    if constexpr (requires { c.bstates_st70_begin; })
        put_field(w, buffer_bstates, 0x3650, c.bstates_st70_begin);
    if constexpr (requires { c.bstates_st70_end; })
        put_field(w, buffer_bstates, 0x3654, c.bstates_st70_end);
    if constexpr (requires { c.bstates_st71_pair; })
        put_field(w, buffer_bstates, 0x3668, c.bstates_st71_pair);
    if constexpr (requires { c.bstates_st71_quota; })
        put_field(w, buffer_bstates, 0x3674, c.bstates_st71_quota);
    if constexpr (requires { c.bstates_st71_cleared; })
        put_field(w, buffer_bstates, 0x367c, c.bstates_st71_cleared);
    if constexpr (requires { c.bstates_st71_begin; })
        put_field(w, buffer_bstates, 0x3714, c.bstates_st71_begin);
    if constexpr (requires { c.bstates_st71_end; })
        put_field(w, buffer_bstates, 0x3718, c.bstates_st71_end);
    if constexpr (requires { c.bstates_st72_pair; })
        put_field(w, buffer_bstates, 0x372c, c.bstates_st72_pair);
    if constexpr (requires { c.bstates_st72_quota; })
        put_field(w, buffer_bstates, 0x3738, c.bstates_st72_quota);
    if constexpr (requires { c.bstates_st72_cleared; })
        put_field(w, buffer_bstates, 0x3740, c.bstates_st72_cleared);
    if constexpr (requires { c.bstates_st72_begin; })
        put_field(w, buffer_bstates, 0x37d8, c.bstates_st72_begin);
    if constexpr (requires { c.bstates_st72_end; })
        put_field(w, buffer_bstates, 0x37dc, c.bstates_st72_end);
    if constexpr (requires { c.bstates_st73_pair; })
        put_field(w, buffer_bstates, 0x37f0, c.bstates_st73_pair);
    if constexpr (requires { c.bstates_st73_quota; })
        put_field(w, buffer_bstates, 0x37fc, c.bstates_st73_quota);
    if constexpr (requires { c.bstates_st73_cleared; })
        put_field(w, buffer_bstates, 0x3804, c.bstates_st73_cleared);
    if constexpr (requires { c.bstates_st73_begin; })
        put_field(w, buffer_bstates, 0x389c, c.bstates_st73_begin);
    if constexpr (requires { c.bstates_st73_end; })
        put_field(w, buffer_bstates, 0x38a0, c.bstates_st73_end);
    if constexpr (requires { c.bstates_st74_pair; })
        put_field(w, buffer_bstates, 0x38b4, c.bstates_st74_pair);
    if constexpr (requires { c.bstates_st74_quota; })
        put_field(w, buffer_bstates, 0x38c0, c.bstates_st74_quota);
    if constexpr (requires { c.bstates_st74_cleared; })
        put_field(w, buffer_bstates, 0x38c8, c.bstates_st74_cleared);
    if constexpr (requires { c.bstates_st74_begin; })
        put_field(w, buffer_bstates, 0x3960, c.bstates_st74_begin);
    if constexpr (requires { c.bstates_st74_end; })
        put_field(w, buffer_bstates, 0x3964, c.bstates_st74_end);
    if constexpr (requires { c.bstates_st75_pair; })
        put_field(w, buffer_bstates, 0x3978, c.bstates_st75_pair);
    if constexpr (requires { c.bstates_st75_quota; })
        put_field(w, buffer_bstates, 0x3984, c.bstates_st75_quota);
    if constexpr (requires { c.bstates_st75_cleared; })
        put_field(w, buffer_bstates, 0x398c, c.bstates_st75_cleared);
    if constexpr (requires { c.bstates_st75_begin; })
        put_field(w, buffer_bstates, 0x3a24, c.bstates_st75_begin);
    if constexpr (requires { c.bstates_st75_end; })
        put_field(w, buffer_bstates, 0x3a28, c.bstates_st75_end);
    if constexpr (requires { c.bstates_st76_pair; })
        put_field(w, buffer_bstates, 0x3a3c, c.bstates_st76_pair);
    if constexpr (requires { c.bstates_st76_quota; })
        put_field(w, buffer_bstates, 0x3a48, c.bstates_st76_quota);
    if constexpr (requires { c.bstates_st76_cleared; })
        put_field(w, buffer_bstates, 0x3a50, c.bstates_st76_cleared);
    if constexpr (requires { c.bstates_st76_begin; })
        put_field(w, buffer_bstates, 0x3ae8, c.bstates_st76_begin);
    if constexpr (requires { c.bstates_st76_end; })
        put_field(w, buffer_bstates, 0x3aec, c.bstates_st76_end);
    if constexpr (requires { c.bstates_st77_pair; })
        put_field(w, buffer_bstates, 0x3b00, c.bstates_st77_pair);
    if constexpr (requires { c.bstates_st77_quota; })
        put_field(w, buffer_bstates, 0x3b0c, c.bstates_st77_quota);
    if constexpr (requires { c.bstates_st77_cleared; })
        put_field(w, buffer_bstates, 0x3b14, c.bstates_st77_cleared);
    if constexpr (requires { c.bstates_st77_begin; })
        put_field(w, buffer_bstates, 0x3bac, c.bstates_st77_begin);
    if constexpr (requires { c.bstates_st77_end; })
        put_field(w, buffer_bstates, 0x3bb0, c.bstates_st77_end);
    if constexpr (requires { c.bstates_st78_pair; })
        put_field(w, buffer_bstates, 0x3bc4, c.bstates_st78_pair);
    if constexpr (requires { c.bstates_st78_quota; })
        put_field(w, buffer_bstates, 0x3bd0, c.bstates_st78_quota);
    if constexpr (requires { c.bstates_st78_cleared; })
        put_field(w, buffer_bstates, 0x3bd8, c.bstates_st78_cleared);
    if constexpr (requires { c.bstates_st78_begin; })
        put_field(w, buffer_bstates, 0x3c70, c.bstates_st78_begin);
    if constexpr (requires { c.bstates_st78_end; })
        put_field(w, buffer_bstates, 0x3c74, c.bstates_st78_end);
    if constexpr (requires { c.bstates_st79_pair; })
        put_field(w, buffer_bstates, 0x3c88, c.bstates_st79_pair);
    if constexpr (requires { c.bstates_st79_quota; })
        put_field(w, buffer_bstates, 0x3c94, c.bstates_st79_quota);
    if constexpr (requires { c.bstates_st79_cleared; })
        put_field(w, buffer_bstates, 0x3c9c, c.bstates_st79_cleared);
    if constexpr (requires { c.bstates_st79_begin; })
        put_field(w, buffer_bstates, 0x3d34, c.bstates_st79_begin);
    if constexpr (requires { c.bstates_st79_end; })
        put_field(w, buffer_bstates, 0x3d38, c.bstates_st79_end);
    if constexpr (requires { c.bstates_st80_pair; })
        put_field(w, buffer_bstates, 0x3d4c, c.bstates_st80_pair);
    if constexpr (requires { c.bstates_st80_quota; })
        put_field(w, buffer_bstates, 0x3d58, c.bstates_st80_quota);
    if constexpr (requires { c.bstates_st80_cleared; })
        put_field(w, buffer_bstates, 0x3d60, c.bstates_st80_cleared);
    if constexpr (requires { c.bstates_st80_begin; })
        put_field(w, buffer_bstates, 0x3df8, c.bstates_st80_begin);
    if constexpr (requires { c.bstates_st80_end; })
        put_field(w, buffer_bstates, 0x3dfc, c.bstates_st80_end);
    if constexpr (requires { c.bstates_st81_pair; })
        put_field(w, buffer_bstates, 0x3e10, c.bstates_st81_pair);
    if constexpr (requires { c.bstates_st81_quota; })
        put_field(w, buffer_bstates, 0x3e1c, c.bstates_st81_quota);
    if constexpr (requires { c.bstates_st81_cleared; })
        put_field(w, buffer_bstates, 0x3e24, c.bstates_st81_cleared);
    if constexpr (requires { c.bstates_st81_begin; })
        put_field(w, buffer_bstates, 0x3ebc, c.bstates_st81_begin);
    if constexpr (requires { c.bstates_st81_end; })
        put_field(w, buffer_bstates, 0x3ec0, c.bstates_st81_end);
    if constexpr (requires { c.bstates_st82_pair; })
        put_field(w, buffer_bstates, 0x3ed4, c.bstates_st82_pair);
    if constexpr (requires { c.bstates_st82_quota; })
        put_field(w, buffer_bstates, 0x3ee0, c.bstates_st82_quota);
    if constexpr (requires { c.bstates_st82_cleared; })
        put_field(w, buffer_bstates, 0x3ee8, c.bstates_st82_cleared);
    if constexpr (requires { c.bstates_st82_begin; })
        put_field(w, buffer_bstates, 0x3f80, c.bstates_st82_begin);
    if constexpr (requires { c.bstates_st82_end; })
        put_field(w, buffer_bstates, 0x3f84, c.bstates_st82_end);
    if constexpr (requires { c.bstates_st83_pair; })
        put_field(w, buffer_bstates, 0x3f98, c.bstates_st83_pair);
    if constexpr (requires { c.bstates_st83_quota; })
        put_field(w, buffer_bstates, 0x3fa4, c.bstates_st83_quota);
    if constexpr (requires { c.bstates_st83_cleared; })
        put_field(w, buffer_bstates, 0x3fac, c.bstates_st83_cleared);
    if constexpr (requires { c.bstates_st83_begin; })
        put_field(w, buffer_bstates, 0x4044, c.bstates_st83_begin);
    if constexpr (requires { c.bstates_st83_end; })
        put_field(w, buffer_bstates, 0x4048, c.bstates_st83_end);
    if constexpr (requires { c.bstates_st84_pair; })
        put_field(w, buffer_bstates, 0x405c, c.bstates_st84_pair);
    if constexpr (requires { c.bstates_st84_quota; })
        put_field(w, buffer_bstates, 0x4068, c.bstates_st84_quota);
    if constexpr (requires { c.bstates_st84_cleared; })
        put_field(w, buffer_bstates, 0x4070, c.bstates_st84_cleared);
    if constexpr (requires { c.bstates_st84_begin; })
        put_field(w, buffer_bstates, 0x4108, c.bstates_st84_begin);
    if constexpr (requires { c.bstates_st84_end; })
        put_field(w, buffer_bstates, 0x410c, c.bstates_st84_end);
    if constexpr (requires { c.bstates_st85_pair; })
        put_field(w, buffer_bstates, 0x4120, c.bstates_st85_pair);
    if constexpr (requires { c.bstates_st85_quota; })
        put_field(w, buffer_bstates, 0x412c, c.bstates_st85_quota);
    if constexpr (requires { c.bstates_st85_cleared; })
        put_field(w, buffer_bstates, 0x4134, c.bstates_st85_cleared);
    if constexpr (requires { c.bstates_st85_begin; })
        put_field(w, buffer_bstates, 0x41cc, c.bstates_st85_begin);
    if constexpr (requires { c.bstates_st85_end; })
        put_field(w, buffer_bstates, 0x41d0, c.bstates_st85_end);
    if constexpr (requires { c.bstates_st86_pair; })
        put_field(w, buffer_bstates, 0x41e4, c.bstates_st86_pair);
    if constexpr (requires { c.bstates_st86_quota; })
        put_field(w, buffer_bstates, 0x41f0, c.bstates_st86_quota);
    if constexpr (requires { c.bstates_st86_cleared; })
        put_field(w, buffer_bstates, 0x41f8, c.bstates_st86_cleared);
    if constexpr (requires { c.bstates_st86_begin; })
        put_field(w, buffer_bstates, 0x4290, c.bstates_st86_begin);
    if constexpr (requires { c.bstates_st86_end; })
        put_field(w, buffer_bstates, 0x4294, c.bstates_st86_end);
    if constexpr (requires { c.bstates_st87_pair; })
        put_field(w, buffer_bstates, 0x42a8, c.bstates_st87_pair);
    if constexpr (requires { c.bstates_st87_quota; })
        put_field(w, buffer_bstates, 0x42b4, c.bstates_st87_quota);
    if constexpr (requires { c.bstates_st87_cleared; })
        put_field(w, buffer_bstates, 0x42bc, c.bstates_st87_cleared);
    if constexpr (requires { c.bstates_st87_begin; })
        put_field(w, buffer_bstates, 0x4354, c.bstates_st87_begin);
    if constexpr (requires { c.bstates_st87_end; })
        put_field(w, buffer_bstates, 0x4358, c.bstates_st87_end);
    if constexpr (requires { c.bstates_st88_pair; })
        put_field(w, buffer_bstates, 0x436c, c.bstates_st88_pair);
    if constexpr (requires { c.bstates_st88_quota; })
        put_field(w, buffer_bstates, 0x4378, c.bstates_st88_quota);
    if constexpr (requires { c.bstates_st88_cleared; })
        put_field(w, buffer_bstates, 0x4380, c.bstates_st88_cleared);
    if constexpr (requires { c.bstates_st88_begin; })
        put_field(w, buffer_bstates, 0x4418, c.bstates_st88_begin);
    if constexpr (requires { c.bstates_st88_end; })
        put_field(w, buffer_bstates, 0x441c, c.bstates_st88_end);
    if constexpr (requires { c.bstates_st89_pair; })
        put_field(w, buffer_bstates, 0x4430, c.bstates_st89_pair);
    if constexpr (requires { c.bstates_st89_quota; })
        put_field(w, buffer_bstates, 0x443c, c.bstates_st89_quota);
    if constexpr (requires { c.bstates_st89_cleared; })
        put_field(w, buffer_bstates, 0x4444, c.bstates_st89_cleared);
    if constexpr (requires { c.bstates_st89_begin; })
        put_field(w, buffer_bstates, 0x44dc, c.bstates_st89_begin);
    if constexpr (requires { c.bstates_st89_end; })
        put_field(w, buffer_bstates, 0x44e0, c.bstates_st89_end);
    if constexpr (requires { c.bstates_st90_pair; })
        put_field(w, buffer_bstates, 0x44f4, c.bstates_st90_pair);
    if constexpr (requires { c.bstates_st90_quota; })
        put_field(w, buffer_bstates, 0x4500, c.bstates_st90_quota);
    if constexpr (requires { c.bstates_st90_cleared; })
        put_field(w, buffer_bstates, 0x4508, c.bstates_st90_cleared);
    if constexpr (requires { c.bstates_st90_begin; })
        put_field(w, buffer_bstates, 0x45a0, c.bstates_st90_begin);
    if constexpr (requires { c.bstates_st90_end; })
        put_field(w, buffer_bstates, 0x45a4, c.bstates_st90_end);
    if constexpr (requires { c.bstates_st91_pair; })
        put_field(w, buffer_bstates, 0x45b8, c.bstates_st91_pair);
    if constexpr (requires { c.bstates_st91_quota; })
        put_field(w, buffer_bstates, 0x45c4, c.bstates_st91_quota);
    if constexpr (requires { c.bstates_st91_cleared; })
        put_field(w, buffer_bstates, 0x45cc, c.bstates_st91_cleared);
    if constexpr (requires { c.bstates_st91_begin; })
        put_field(w, buffer_bstates, 0x4664, c.bstates_st91_begin);
    if constexpr (requires { c.bstates_st91_end; })
        put_field(w, buffer_bstates, 0x4668, c.bstates_st91_end);
    if constexpr (requires { c.bstates_st92_pair; })
        put_field(w, buffer_bstates, 0x467c, c.bstates_st92_pair);
    if constexpr (requires { c.bstates_st92_quota; })
        put_field(w, buffer_bstates, 0x4688, c.bstates_st92_quota);
    if constexpr (requires { c.bstates_st92_cleared; })
        put_field(w, buffer_bstates, 0x4690, c.bstates_st92_cleared);
    if constexpr (requires { c.bstates_st92_begin; })
        put_field(w, buffer_bstates, 0x4728, c.bstates_st92_begin);
    if constexpr (requires { c.bstates_st92_end; })
        put_field(w, buffer_bstates, 0x472c, c.bstates_st92_end);
    if constexpr (requires { c.bstates_st93_pair; })
        put_field(w, buffer_bstates, 0x4740, c.bstates_st93_pair);
    if constexpr (requires { c.bstates_st93_quota; })
        put_field(w, buffer_bstates, 0x474c, c.bstates_st93_quota);
    if constexpr (requires { c.bstates_st93_cleared; })
        put_field(w, buffer_bstates, 0x4754, c.bstates_st93_cleared);
    if constexpr (requires { c.bstates_st93_begin; })
        put_field(w, buffer_bstates, 0x47ec, c.bstates_st93_begin);
    if constexpr (requires { c.bstates_st93_end; })
        put_field(w, buffer_bstates, 0x47f0, c.bstates_st93_end);
    if constexpr (requires { c.bstates_st94_pair; })
        put_field(w, buffer_bstates, 0x4804, c.bstates_st94_pair);
    if constexpr (requires { c.bstates_st94_quota; })
        put_field(w, buffer_bstates, 0x4810, c.bstates_st94_quota);
    if constexpr (requires { c.bstates_st94_cleared; })
        put_field(w, buffer_bstates, 0x4818, c.bstates_st94_cleared);
    if constexpr (requires { c.bstates_st94_begin; })
        put_field(w, buffer_bstates, 0x48b0, c.bstates_st94_begin);
    if constexpr (requires { c.bstates_st94_end; })
        put_field(w, buffer_bstates, 0x48b4, c.bstates_st94_end);
    if constexpr (requires { c.bstates_st95_pair; })
        put_field(w, buffer_bstates, 0x48c8, c.bstates_st95_pair);
    if constexpr (requires { c.bstates_st95_quota; })
        put_field(w, buffer_bstates, 0x48d4, c.bstates_st95_quota);
    if constexpr (requires { c.bstates_st95_cleared; })
        put_field(w, buffer_bstates, 0x48dc, c.bstates_st95_cleared);
    if constexpr (requires { c.bstates_st95_begin; })
        put_field(w, buffer_bstates, 0x4974, c.bstates_st95_begin);
    if constexpr (requires { c.bstates_st95_end; })
        put_field(w, buffer_bstates, 0x4978, c.bstates_st95_end);
    if constexpr (requires { c.bstates_st96_pair; })
        put_field(w, buffer_bstates, 0x498c, c.bstates_st96_pair);
    if constexpr (requires { c.bstates_st96_quota; })
        put_field(w, buffer_bstates, 0x4998, c.bstates_st96_quota);
    if constexpr (requires { c.bstates_st96_cleared; })
        put_field(w, buffer_bstates, 0x49a0, c.bstates_st96_cleared);
    if constexpr (requires { c.bstates_st96_begin; })
        put_field(w, buffer_bstates, 0x4a38, c.bstates_st96_begin);
    if constexpr (requires { c.bstates_st96_end; })
        put_field(w, buffer_bstates, 0x4a3c, c.bstates_st96_end);
    if constexpr (requires { c.bstates_st97_pair; })
        put_field(w, buffer_bstates, 0x4a50, c.bstates_st97_pair);
    if constexpr (requires { c.bstates_st97_quota; })
        put_field(w, buffer_bstates, 0x4a5c, c.bstates_st97_quota);
    if constexpr (requires { c.bstates_st97_cleared; })
        put_field(w, buffer_bstates, 0x4a64, c.bstates_st97_cleared);
    if constexpr (requires { c.bstates_st97_begin; })
        put_field(w, buffer_bstates, 0x4afc, c.bstates_st97_begin);
    if constexpr (requires { c.bstates_st97_end; })
        put_field(w, buffer_bstates, 0x4b00, c.bstates_st97_end);
    if constexpr (requires { c.bstates_st98_pair; })
        put_field(w, buffer_bstates, 0x4b14, c.bstates_st98_pair);
    if constexpr (requires { c.bstates_st98_quota; })
        put_field(w, buffer_bstates, 0x4b20, c.bstates_st98_quota);
    if constexpr (requires { c.bstates_st98_cleared; })
        put_field(w, buffer_bstates, 0x4b28, c.bstates_st98_cleared);
    if constexpr (requires { c.bstates_st98_begin; })
        put_field(w, buffer_bstates, 0x4bc0, c.bstates_st98_begin);
    if constexpr (requires { c.bstates_st98_end; })
        put_field(w, buffer_bstates, 0x4bc4, c.bstates_st98_end);
    if constexpr (requires { c.bops_bo0_pos; })
        put_field(w, buffer_bops, 0x8, c.bops_bo0_pos);
    if constexpr (requires { c.bops_bo1_pos; })
        put_field(w, buffer_bops, 0x18, c.bops_bo1_pos);
    if constexpr (requires { c.bops_bo2_pos; })
        put_field(w, buffer_bops, 0x28, c.bops_bo2_pos);
    if constexpr (requires { c.bops_bo3_pos; })
        put_field(w, buffer_bops, 0x38, c.bops_bo3_pos);
    if constexpr (requires { c.bops_bo4_pos; })
        put_field(w, buffer_bops, 0x48, c.bops_bo4_pos);
    if constexpr (requires { c.bops_bo5_pos; })
        put_field(w, buffer_bops, 0x58, c.bops_bo5_pos);
    if constexpr (requires { c.bops_bo6_pos; })
        put_field(w, buffer_bops, 0x68, c.bops_bo6_pos);
    if constexpr (requires { c.bops_bo7_pos; })
        put_field(w, buffer_bops, 0x78, c.bops_bo7_pos);
    if constexpr (requires { c.bops_bo8_pos; })
        put_field(w, buffer_bops, 0x88, c.bops_bo8_pos);
    if constexpr (requires { c.bops_bo9_pos; })
        put_field(w, buffer_bops, 0x98, c.bops_bo9_pos);
    if constexpr (requires { c.bops_bo10_pos; })
        put_field(w, buffer_bops, 0xa8, c.bops_bo10_pos);
    if constexpr (requires { c.bops_bo11_pos; })
        put_field(w, buffer_bops, 0xb8, c.bops_bo11_pos);
    if constexpr (requires { c.bops_bo12_pos; })
        put_field(w, buffer_bops, 0xc8, c.bops_bo12_pos);
    if constexpr (requires { c.bops_bo13_pos; })
        put_field(w, buffer_bops, 0xd8, c.bops_bo13_pos);
    if constexpr (requires { c.bops_bo14_pos; })
        put_field(w, buffer_bops, 0xe8, c.bops_bo14_pos);
    if constexpr (requires { c.bops_bo15_pos; })
        put_field(w, buffer_bops, 0xf8, c.bops_bo15_pos);
    if constexpr (requires { c.bops_bo16_pos; })
        put_field(w, buffer_bops, 0x108, c.bops_bo16_pos);
    if constexpr (requires { c.bops_bo17_pos; })
        put_field(w, buffer_bops, 0x118, c.bops_bo17_pos);
    if constexpr (requires { c.bops_bo18_pos; })
        put_field(w, buffer_bops, 0x128, c.bops_bo18_pos);
    if constexpr (requires { c.bops_bo19_pos; })
        put_field(w, buffer_bops, 0x138, c.bops_bo19_pos);
    if constexpr (requires { c.bops_bo20_pos; })
        put_field(w, buffer_bops, 0x148, c.bops_bo20_pos);
    if constexpr (requires { c.bops_bo21_pos; })
        put_field(w, buffer_bops, 0x158, c.bops_bo21_pos);
    if constexpr (requires { c.bops_bo22_pos; })
        put_field(w, buffer_bops, 0x168, c.bops_bo22_pos);
    if constexpr (requires { c.bops_bo23_pos; })
        put_field(w, buffer_bops, 0x178, c.bops_bo23_pos);
    if constexpr (requires { c.bops_bo24_pos; })
        put_field(w, buffer_bops, 0x188, c.bops_bo24_pos);
    if constexpr (requires { c.bops_bo25_pos; })
        put_field(w, buffer_bops, 0x198, c.bops_bo25_pos);
    if constexpr (requires { c.bops_bo26_pos; })
        put_field(w, buffer_bops, 0x1a8, c.bops_bo26_pos);
    if constexpr (requires { c.bops_bo27_pos; })
        put_field(w, buffer_bops, 0x1b8, c.bops_bo27_pos);
    if constexpr (requires { c.bops_bo28_pos; })
        put_field(w, buffer_bops, 0x1c8, c.bops_bo28_pos);
    if constexpr (requires { c.bops_bo29_pos; })
        put_field(w, buffer_bops, 0x1d8, c.bops_bo29_pos);
    if constexpr (requires { c.bops_bo30_pos; })
        put_field(w, buffer_bops, 0x1e8, c.bops_bo30_pos);
    if constexpr (requires { c.bops_bo31_pos; })
        put_field(w, buffer_bops, 0x1f8, c.bops_bo31_pos);
    if constexpr (requires { c.bops_bo32_pos; })
        put_field(w, buffer_bops, 0x208, c.bops_bo32_pos);
    if constexpr (requires { c.bops_bo33_pos; })
        put_field(w, buffer_bops, 0x218, c.bops_bo33_pos);
    if constexpr (requires { c.bops_bo34_pos; })
        put_field(w, buffer_bops, 0x228, c.bops_bo34_pos);
    if constexpr (requires { c.bops_bo35_pos; })
        put_field(w, buffer_bops, 0x238, c.bops_bo35_pos);
    if constexpr (requires { c.bops_bo36_pos; })
        put_field(w, buffer_bops, 0x248, c.bops_bo36_pos);
    if constexpr (requires { c.bops_bo37_pos; })
        put_field(w, buffer_bops, 0x258, c.bops_bo37_pos);
    if constexpr (requires { c.bops_bo38_pos; })
        put_field(w, buffer_bops, 0x268, c.bops_bo38_pos);
    if constexpr (requires { c.bops_bo39_pos; })
        put_field(w, buffer_bops, 0x278, c.bops_bo39_pos);
    if constexpr (requires { c.bops_bo40_pos; })
        put_field(w, buffer_bops, 0x288, c.bops_bo40_pos);
    if constexpr (requires { c.bops_bo41_pos; })
        put_field(w, buffer_bops, 0x298, c.bops_bo41_pos);
    if constexpr (requires { c.bops_bo42_pos; })
        put_field(w, buffer_bops, 0x2a8, c.bops_bo42_pos);
    if constexpr (requires { c.bops_bo43_pos; })
        put_field(w, buffer_bops, 0x2b8, c.bops_bo43_pos);
    if constexpr (requires { c.bops_bo44_pos; })
        put_field(w, buffer_bops, 0x2c8, c.bops_bo44_pos);
    if constexpr (requires { c.bops_bo45_pos; })
        put_field(w, buffer_bops, 0x2d8, c.bops_bo45_pos);
    if constexpr (requires { c.bops_bo46_pos; })
        put_field(w, buffer_bops, 0x2e8, c.bops_bo46_pos);
    if constexpr (requires { c.bops_bo47_pos; })
        put_field(w, buffer_bops, 0x2f8, c.bops_bo47_pos);
    if constexpr (requires { c.bops_bo48_pos; })
        put_field(w, buffer_bops, 0x308, c.bops_bo48_pos);
    if constexpr (requires { c.bops_bo49_pos; })
        put_field(w, buffer_bops, 0x318, c.bops_bo49_pos);
    if constexpr (requires { c.bops_bo50_pos; })
        put_field(w, buffer_bops, 0x328, c.bops_bo50_pos);
    if constexpr (requires { c.bops_bo51_pos; })
        put_field(w, buffer_bops, 0x338, c.bops_bo51_pos);
    if constexpr (requires { c.bops_bo52_pos; })
        put_field(w, buffer_bops, 0x348, c.bops_bo52_pos);
    if constexpr (requires { c.bops_bo53_pos; })
        put_field(w, buffer_bops, 0x358, c.bops_bo53_pos);
    if constexpr (requires { c.bops_bo54_pos; })
        put_field(w, buffer_bops, 0x368, c.bops_bo54_pos);
    if constexpr (requires { c.bops_bo55_pos; })
        put_field(w, buffer_bops, 0x378, c.bops_bo55_pos);
    if constexpr (requires { c.bops_bo56_pos; })
        put_field(w, buffer_bops, 0x388, c.bops_bo56_pos);
    if constexpr (requires { c.bops_bo57_pos; })
        put_field(w, buffer_bops, 0x398, c.bops_bo57_pos);
    if constexpr (requires { c.bops_bo58_pos; })
        put_field(w, buffer_bops, 0x3a8, c.bops_bo58_pos);
    if constexpr (requires { c.bops_bo59_pos; })
        put_field(w, buffer_bops, 0x3b8, c.bops_bo59_pos);
    if constexpr (requires { c.bops_bo60_pos; })
        put_field(w, buffer_bops, 0x3c8, c.bops_bo60_pos);
    if constexpr (requires { c.bops_bo61_pos; })
        put_field(w, buffer_bops, 0x3d8, c.bops_bo61_pos);
    if constexpr (requires { c.bops_bo62_pos; })
        put_field(w, buffer_bops, 0x3e8, c.bops_bo62_pos);
    if constexpr (requires { c.bops_bo63_pos; })
        put_field(w, buffer_bops, 0x3f8, c.bops_bo63_pos);
    if constexpr (requires { c.bops_bo64_pos; })
        put_field(w, buffer_bops, 0x408, c.bops_bo64_pos);
    if constexpr (requires { c.bops_bo65_pos; })
        put_field(w, buffer_bops, 0x418, c.bops_bo65_pos);
    if constexpr (requires { c.bops_bo66_pos; })
        put_field(w, buffer_bops, 0x428, c.bops_bo66_pos);
    if constexpr (requires { c.bops_bo67_pos; })
        put_field(w, buffer_bops, 0x438, c.bops_bo67_pos);
    if constexpr (requires { c.bops_bo68_pos; })
        put_field(w, buffer_bops, 0x448, c.bops_bo68_pos);
    if constexpr (requires { c.bops_bo69_pos; })
        put_field(w, buffer_bops, 0x458, c.bops_bo69_pos);
    if constexpr (requires { c.bops_bo70_pos; })
        put_field(w, buffer_bops, 0x468, c.bops_bo70_pos);
    if constexpr (requires { c.bops_bo71_pos; })
        put_field(w, buffer_bops, 0x478, c.bops_bo71_pos);
    if constexpr (requires { c.bops_bo72_pos; })
        put_field(w, buffer_bops, 0x488, c.bops_bo72_pos);
    if constexpr (requires { c.bops_bo73_pos; })
        put_field(w, buffer_bops, 0x498, c.bops_bo73_pos);
    if constexpr (requires { c.bops_bo74_pos; })
        put_field(w, buffer_bops, 0x4a8, c.bops_bo74_pos);
    if constexpr (requires { c.bops_bo75_pos; })
        put_field(w, buffer_bops, 0x4b8, c.bops_bo75_pos);
    if constexpr (requires { c.bops_bo76_pos; })
        put_field(w, buffer_bops, 0x4c8, c.bops_bo76_pos);
    if constexpr (requires { c.bops_bo77_pos; })
        put_field(w, buffer_bops, 0x4d8, c.bops_bo77_pos);
    if constexpr (requires { c.bops_bo78_pos; })
        put_field(w, buffer_bops, 0x4e8, c.bops_bo78_pos);
    if constexpr (requires { c.bops_bo79_pos; })
        put_field(w, buffer_bops, 0x4f8, c.bops_bo79_pos);
    if constexpr (requires { c.bops_bo80_pos; })
        put_field(w, buffer_bops, 0x508, c.bops_bo80_pos);
    if constexpr (requires { c.bops_bo81_pos; })
        put_field(w, buffer_bops, 0x518, c.bops_bo81_pos);
    if constexpr (requires { c.bops_bo82_pos; })
        put_field(w, buffer_bops, 0x528, c.bops_bo82_pos);
    if constexpr (requires { c.bops_bo83_pos; })
        put_field(w, buffer_bops, 0x538, c.bops_bo83_pos);
    if constexpr (requires { c.bops_bo84_pos; })
        put_field(w, buffer_bops, 0x548, c.bops_bo84_pos);
    if constexpr (requires { c.bops_bo85_pos; })
        put_field(w, buffer_bops, 0x558, c.bops_bo85_pos);
    if constexpr (requires { c.bops_bo86_pos; })
        put_field(w, buffer_bops, 0x568, c.bops_bo86_pos);
    if constexpr (requires { c.bops_bo87_pos; })
        put_field(w, buffer_bops, 0x578, c.bops_bo87_pos);
    if constexpr (requires { c.bops_bo88_pos; })
        put_field(w, buffer_bops, 0x588, c.bops_bo88_pos);
    if constexpr (requires { c.bops_bo89_pos; })
        put_field(w, buffer_bops, 0x598, c.bops_bo89_pos);
    if constexpr (requires { c.bops_bo90_pos; })
        put_field(w, buffer_bops, 0x5a8, c.bops_bo90_pos);
    if constexpr (requires { c.bops_bo91_pos; })
        put_field(w, buffer_bops, 0x5b8, c.bops_bo91_pos);
    if constexpr (requires { c.bops_bo92_pos; })
        put_field(w, buffer_bops, 0x5c8, c.bops_bo92_pos);
    if constexpr (requires { c.bops_bo93_pos; })
        put_field(w, buffer_bops, 0x5d8, c.bops_bo93_pos);
    if constexpr (requires { c.bops_bo94_pos; })
        put_field(w, buffer_bops, 0x5e8, c.bops_bo94_pos);
    if constexpr (requires { c.bops_bo95_pos; })
        put_field(w, buffer_bops, 0x5f8, c.bops_bo95_pos);
    if constexpr (requires { c.bops_bo96_pos; })
        put_field(w, buffer_bops, 0x608, c.bops_bo96_pos);
    if constexpr (requires { c.bops_bo97_pos; })
        put_field(w, buffer_bops, 0x618, c.bops_bo97_pos);
    if constexpr (requires { c.bops_bo98_pos; })
        put_field(w, buffer_bops, 0x628, c.bops_bo98_pos);
    if constexpr (requires { c.answers_pos_x; })
        put_field(w, buffer_answers, 0x0, c.answers_pos_x);
    if constexpr (requires { c.answers_pos_y; })
        put_field(w, buffer_answers, 0x4, c.answers_pos_y);
    if constexpr (requires { c.answers_pos_z; })
        put_field(w, buffer_answers, 0x8, c.answers_pos_z);
    if constexpr (requires { c.answers_q_x; })
        put_field(w, buffer_answers, 0xc, c.answers_q_x);
    if constexpr (requires { c.answers_q_y; })
        put_field(w, buffer_answers, 0x10, c.answers_q_y);
    if constexpr (requires { c.answers_q_z; })
        put_field(w, buffer_answers, 0x14, c.answers_q_z);
    if constexpr (requires { c.answers_place_x; })
        put_field(w, buffer_answers, 0x18, c.answers_place_x);
    if constexpr (requires { c.answers_place_z; })
        put_field(w, buffer_answers, 0x1c, c.answers_place_z);
    if constexpr (requires { c.answers_id; })
        put_field(w, buffer_answers, 0x20, c.answers_id);
    if constexpr (requires { c.answers_scripts; })
        put_field(w, buffer_answers, 0x24, c.answers_scripts);
    if constexpr (requires { c.answers_band_x; })
        put_field(w, buffer_answers, 0x2c, c.answers_band_x);
    if constexpr (requires { c.answers_band_z; })
        put_field(w, buffer_answers, 0x6c, c.answers_band_z);
    if constexpr (requires { c.answers_seed; })
        put_field(w, buffer_answers, 0x7c, c.answers_seed);
}

// Names of each block's called routines, in the order of its Called enum, and the 12 bytes
// a call received behind its point argument, both from the same recordings as the blocks.
struct LoggedPoint {
    uint32_t call{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

inline constexpr const char* build_search_radius_called_names[] = {"position", "measure"};
inline constexpr const char* open_builder_slot_called_names[] = {"note"};
inline constexpr const char* nearest_builder_squad_called_names[] = {
    "position_21",
    "position_23",
    "position_25",
    "position_27",
    "position_29",
    "position_31",
    "position_33",
    "position_35",
    "position_37",
    "position_39",
    "position_41",
    "position_43",
    "position_45",
    "position_47",
    "position_49"
};
inline constexpr const char* nearest_builder_squad_under_quota_called_names[] = {
    "position_21",
    "position_23",
    "position_25",
    "position_27",
    "position_29",
    "position_31",
    "position_33",
    "position_35",
    "position_37",
    "position_39",
    "position_41",
    "position_43",
    "position_45",
    "position_47",
    "position_49"
};
inline constexpr const char* sim_gate_building_build_called_names[] = {
    "order_id", "piece", "issue_by_name"
};
inline constexpr const char* issue_scattered_build_called_names[] = {
    "position",
    "query_position",
    "measure",
    "gather",
    "foot",
    "script",
    "queue",
    "free",
    "vec_free",
    "vec_noop",
    "alloc"
};
inline constexpr LoggedPoint issue_scattered_build_points[] = {
    {23, 49741824, 6750208, 20447232},
    {24, 56140832, 6750208, 32780544},
    {25, 56140832, 6750208, 32780544},
    {50, 86900736, 5505024, 6225920},
    {51, 133257976, 5505024, 62716280},
    {52, 133257976, 5505024, 62716280},
    {57, 222560256, 5242880, 7602176},
    {58, 237289056, 5242880, -5422624},
    {59, 237289056, 5242880, -5422624},
    {60, 234731872, 5242880, -12303008},
    {61, 234731872, 5242880, -12303008},
};
inline constexpr const char* sim_seek_build_site_called_names[] = {
    "position",
    "query_position",
    "measure",
    "gather",
    "foot",
    "script",
    "queue",
    "free",
    "vec_free",
    "vec_noop",
    "alloc",
    "behavior",
    "reach"
};
inline constexpr LoggedPoint sim_seek_build_site_points[] = {
    {7, 134217728, 12910592, 134217728},  {8, 137475584, 12910592, 135908032},
    {28, 157941760, 524288, 8388608},     {29, 148883200, 524288, 9845728},
    {30, 157941760, 524288, 8388608},     {31, 148883200, 524288, 9845728},
    {32, 158899536, 524288, 6596808},     {33, 158899536, 524288, 6596808},
    {38, 27852800, 2490368, 27525120},    {50, 27852800, 2490368, 27525120},
    {51, 21077552, 2490368, 33516528},    {52, 27852800, 2490368, 27525120},
    {53, 21077552, 2490368, 33516528},    {54, 37099472, 2490368, 32037928},
    {55, 37099472, 2490368, 32037928},    {60, 28508160, 8912896, 13238272},
    {68, 28508160, 8912896, 13238272},    {69, 943080, 8912896, 5972032},
    {70, 28508160, 8912896, 13238272},    {71, 943080, 8912896, 5972032},
    {72, 89093448, 8912896, 5012944},     {73, 89093448, 8912896, 5012944},
    {78, 39124992, 3014656, 6225920},     {89, 39124992, 3014656, 6225920},
    {90, 45266472, 2097152, 9482496},     {91, 39124992, 3014656, 6225920},
    {92, 45266472, 2097152, 9482496},     {93, 31065408, 3014656, 12515840},
    {94, 31065408, 3014656, 12515840},    {99, 92995584, 7798784, 12386304},
    {108, 92995584, 7798784, 12386304},   {109, 89194496, 1900544, 14614528},
    {110, 92995584, 7798784, 12386304},   {111, 89194496, 1900544, 14614528},
    {112, 72401104, 7798784, 17277816},   {113, 72401104, 7798784, 17277816},
    {118, 8650752, 5242880, 19202048},    {119, 15971536, 5242880, 8806752},
    {120, 15971536, 5242880, 8806752},    {121, 27722784, 5242880, 13670480},
    {126, 20840448, 12058624, 12189696},  {131, 20840448, 12058624, 12189696},
    {132, 21129600, 12058624, 7479744},   {133, 21129600, 12058624, 7479744},
    {134, 31944504, 12058624, 13697232},  {135, 31944504, 12058624, 13697232},
    {140, 82509824, 4849664, 24903680},   {159, 112984064, 4915200, 20250624},
    {167, 109903872, 10354688, 21299200}, {188, 63635456, 8126464, 23265280},
    {202, 137625600, 4325376, 17694720},  {216, 120586240, 10223616, 26148864},
    {233, 120586240, 10223616, 26148864}, {234, 122880000, 786432, 27656192},
    {239, 4915200, 2359296, 7077888},     {276, 73334784, 11468800, 11272192},
};
inline constexpr const char* sim_issue_building_build_called_names[] = {
    "position", "query_position", "measure", "gather",   "foot",  "script", "queue",    "free",
    "vec_free", "vec_noop",       "alloc",   "behavior", "reach", "count",  "progress", "kind",
    "order_id", "piece",          "class",   "place",    "probe", "phase",  "clear"
};
inline constexpr LoggedPoint sim_issue_building_build_points[] = {
    {10, 30081024, 7929856, 19202048},    {11, 26130168, 7929856, 23669784},
    {12, 30081024, 7929856, 19202048},    {13, 26130168, 7929856, 23669784},
    {14, 31677696, 7929856, 18297536},    {15, 31677696, 7929856, 18297536},
    {23, 15466496, 11403264, 16318464},   {30, 15466496, 11403264, 16318464},
    {31, 2178336, 11403264, 27499344},    {32, 15466496, 11403264, 16318464},
    {33, 2178336, 11403264, 27499344},    {34, 7072656, 11403264, 17775504},
    {35, 7072656, 11403264, 17775504},    {51, 93650944, 2293760, 6160384},
    {56, 93847552, 0, 5832704},           {57, 93847552, 0, 5832704},
    {61, 93650944, 5898240, 6160384},     {62, 98830408, 5898240, 7323544},
    {84, 185925632, 2949120, 14876672},   {85, 190918472, 2949120, 20522712},
    {86, 185925632, 2949120, 14876672},   {87, 190918472, 2949120, 20522712},
    {88, 171051648, 2949120, 18026304},   {89, 171051648, 2949120, 18026304},
    {95, 213516288, 917504, 9502720},     {102, 213516288, 4325376, 9502720},
    {121, 213516288, 4325376, 9502720},   {122, 210616624, 1638400, 6582768},
    {123, 213516288, 4325376, 9502720},   {124, 210616624, 1638400, 6582768},
    {125, 199684920, 4325376, 7624912},   {126, 199684920, 4325376, 7624912},
    {132, 59899904, 2031616, 23920640},   {134, 60096512, 0, 23592960},
    {138, 59899904, 6291456, 23920640},   {139, 82371824, 6291456, 21428360},
    {140, 59899904, 6291456, 23920640},   {141, 82371824, 6291456, 21428360},
    {142, 14930624, 6291456, 31154200},   {148, 76152832, 5111808, 21823488},
    {164, 43712512, 10354688, 24248320},  {165, 10181936, 10354688, 31348568},
    {171, 29949952, 3276800, 14352384},   {176, 29949952, 3276800, 14352384},
    {178, 30146560, 0, 14024704},         {185, 29949952, 4325376, 14352384},
    {186, 30707152, 4325376, 11164384},   {187, 29949952, 4325376, 14352384},
    {188, 30707152, 4325376, 11164384},   {189, 21188416, 4325376, 7686144},
    {190, 21188416, 4325376, 7686144},    {196, 157745152, 786432, 11141120},
    {198, 157941760, 0, 10813440},        {199, 157941760, 0, 10813440},
    {203, 157745152, 12845056, 11141120}, {218, 157745152, 12845056, 11141120},
    {219, 159195392, 917504, 11154560},   {220, 159195392, 917504, 11154560},
    {221, 150284968, 12845056, 3495768},  {222, 150284968, 12845056, 3495768},
    {233, 216465408, 5308416, 17629184},  {234, 211366976, 5308416, 822368},
    {235, 216465408, 5308416, 17629184},  {236, 211366976, 5308416, 822368},
    {237, 213416648, 5308416, 8767760},   {238, 213416648, 5308416, 8767760},
    {249, 96075776, 10354688, 23068672},  {250, 160882968, 10354688, 22269560},
    {251, 160882968, 10354688, 22269560}, {252, 158618904, 10354688, 28139384},
    {253, 158618904, 10354688, 28139384}, {259, 14548992, 3801088, 7471104},
    {262, 14745600, 0, 7143424},          {263, 14745600, 0, 7143424},
    {268, 6225920, 262144, 18153472},     {277, 108003328, 2818048, 25690112},
    {280, 108199936, 0, 25362432},        {281, 108199936, 0, 25362432},
    {289, 108003328, 6422528, 25690112},  {290, 111263856, 6422528, 23735744},
    {299, 128909312, 12255232, 8388608},  {306, 128909312, 12255232, 8388608},
    {307, 132426800, 0, 10482760},        {308, 132426800, 0, 10482760},
    {309, 111246992, 12255232, 7304288},  {310, 111246992, 12255232, 7304288},
    {338, 90439680, 0, 23855104},         {339, 145423512, 0, 18439672},
    {352, 70582272, 4063232, 16580608},   {353, 88669896, 4063232, 25684984},
    {354, 88669896, 4063232, 25684984},   {355, 89311816, 4063232, 20481784},
    {356, 89311816, 4063232, 20481784},   {366, 55115776, 9961472, 19529728},
    {384, 65404928, 1245184, 11927552},   {385, 65601536, 0, 11599872},
    {395, 99024896, 6160384, 11599872},   {399, 99024896, 6160384, 11599872},
    {400, 99221504, 0, 11272192},         {410, 14221312, 4653056, 10289152},
    {415, 14417920, 0, 9961472},          {416, 14417920, 0, 9961472},
    {431, 24510464, 4259840, 14680064},   {432, 27847016, 4259840, 13000616},
    {433, 27847016, 4259840, 13000616},   {434, 35181672, 4259840, 12730024},
    {435, 35181672, 4259840, 12730024},   {463, 69795840, 12910592, 4587520},
    {464, 70039952, 12910592, 2109008},   {465, 70039952, 12910592, 2109008},
    {471, 66387968, 6029312, 8126464},    {474, 16777215, 0, 16777215},
    {475, 16777215, 0, 16777215},
};

// clang-format off
// Reference cases, generated: set yskwsqgmpk, 5 cases. Do not edit by hand.
enum BuildSpacingBuffer : int8_t { build_spacing_squad, build_spacing_ops, build_spacing_table, build_spacing_seat, build_spacing_pool, build_spacing_state, build_spacing_list, build_spacing_units, build_spacing_udef, build_spacing_defs, build_spacing_orders, build_spacing_kinds, build_spacing_weapon, build_spacing_wobj, build_spacing_wvt, build_spacing_weapon3, build_spacing_motion, build_spacing_game, build_spacing_out, build_spacing_point, build_spacing_gathered, build_spacing_selbuf, build_spacing_bsquads, build_spacing_bstates, build_spacing_bops, build_spacing_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildSpacingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BuildSpacingCase {
    const char* name{};
    int32_t mode{};
    uint32_t seed{};
    BuildSpacingRef game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};
inline constexpr BuildSpacingCase build_spacing_cases[] = {
    {"mode 0", 0, 0u, {build_spacing_game, 0}, 14, false, 0},
    {"mode 1", 1, 0u, {build_spacing_game, 0}, 10, false, 0},
    {"mode 2", 2, 0u, {build_spacing_game, 0}, 7, false, 0},
    {"mode 3", 3, 0u, {build_spacing_game, 0}, 5, false, 0},
    {"mode 4", 4, 0u, {build_spacing_game, 0}, 1, false, 0},
};
// End of reference cases yskwsqgmpk.
// clang-format on

// clang-format off
// Reference cases, generated: set hnpsxkhqsj, 2 cases. Do not edit by hand.
enum BuildSpacingScaledBuffer : int8_t { build_spacing_scaled_squad, build_spacing_scaled_ops, build_spacing_scaled_table, build_spacing_scaled_seat, build_spacing_scaled_pool, build_spacing_scaled_state, build_spacing_scaled_list, build_spacing_scaled_units, build_spacing_scaled_udef, build_spacing_scaled_defs, build_spacing_scaled_orders, build_spacing_scaled_kinds, build_spacing_scaled_weapon, build_spacing_scaled_wobj, build_spacing_scaled_wvt, build_spacing_scaled_weapon3, build_spacing_scaled_motion, build_spacing_scaled_game, build_spacing_scaled_out, build_spacing_scaled_point, build_spacing_scaled_gathered, build_spacing_scaled_selbuf, build_spacing_scaled_bsquads, build_spacing_scaled_bstates, build_spacing_scaled_bops, build_spacing_scaled_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildSpacingScaledRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BuildSpacingScaledCase {
    const char* name{};
    int32_t mode{};
    uint32_t seed{};
    BuildSpacingScaledRef game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};
inline constexpr BuildSpacingScaledCase build_spacing_scaled_cases[] = {
    {"mode 0", 0, 0u, {build_spacing_scaled_game, 0}, 70, false, 0},
    {"mode -2147483648", (-2147483647 - 1), 0u, {build_spacing_scaled_game, 0}, 5, false, 0},
};
// End of reference cases hnpsxkhqsj.
// clang-format on

// clang-format off
// Reference cases, generated: set ysxshhprgs, 2 cases. Do not edit by hand.
enum BuildSearchRadiusBuffer : int8_t { build_search_radius_squad, build_search_radius_ops, build_search_radius_table, build_search_radius_seat, build_search_radius_pool, build_search_radius_state, build_search_radius_list, build_search_radius_units, build_search_radius_udef, build_search_radius_defs, build_search_radius_orders, build_search_radius_kinds, build_search_radius_weapon, build_search_radius_wobj, build_search_radius_wvt, build_search_radius_weapon3, build_search_radius_motion, build_search_radius_game, build_search_radius_out, build_search_radius_point, build_search_radius_gathered, build_search_radius_selbuf, build_search_radius_bsquads, build_search_radius_bstates, build_search_radius_bops, build_search_radius_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildSearchRadiusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BuildSearchRadiusCase {
    const char* name{};
    BuildSearchRadiusRef squad_arg{};
    int32_t mode{};
    BuildSearchRadiusRef out_arg{};
    BuildSearchRadiusRef squad_ops{};
    BuildSearchRadiusRef squad_table{};
    BuildSearchRadiusRef squad_state{};
    uint32_t squad_seat_index{};
    uint32_t ops_pos{};
    BuildSearchRadiusRef table_seat{};
    uint8_t table_seat_index{};
    uint32_t table_ready{};
    uint16_t seat_unit_limit{};
    BuildSearchRadiusRef seat_pool{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint32_t out_word{};
    int32_t answers_pos_x{};
    int32_t answers_pos_y{};
    int32_t answers_pos_z{};
    uint32_t seed{};
    BuildSearchRadiusRef game_ptr{};
    uint8_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into build_search_radius_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_search_radius_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BuildSearchRadiusCase build_search_radius_cases[] = {
    {"radius 0", {build_search_radius_squad, 0}, 0, {build_search_radius_out, 0}, {build_search_radius_ops, 0}, {build_search_radius_table, 0}, {build_search_radius_state, 0}, 3u, 8900624u, {build_search_radius_seat, 0}, 3u, 0u, 0u, {build_search_radius_pool, 0}, 0x00000000u, 287454020u, 1868632810, 5, -628127892, 0u, {build_search_radius_game, 0}, 1u, false, 0, 0, 4, 0, 2},
    {"radius 1", {build_search_radius_squad, 0}, 3, {build_search_radius_out, 0}, {build_search_radius_ops, 0}, {build_search_radius_table, 0}, {build_search_radius_state, 0}, 3u, 8900624u, {build_search_radius_seat, 0}, 3u, 0u, 0u, {build_search_radius_pool, 0}, 0x00000000u, 287454020u, -1810496912, 5, -1348195918, 0u, {build_search_radius_game, 0}, 0u, false, 0, 4, 0, 2, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildSearchRadiusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BuildSearchRadiusChange build_search_radius_changes[] = {
    {build_search_radius_out, 0, 0x60},
    {build_search_radius_out, 1, 0x04},
    {build_search_radius_out, 2, 0x00},
    {build_search_radius_out, 3, 0x00},
};
enum BuildSearchRadiusCalled : uint8_t { build_search_radius_calls_position, build_search_radius_calls_measure };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildSearchRadiusCall {
    BuildSearchRadiusCalled called{};
    uint8_t argument_count{};
    BuildSearchRadiusRef arguments[2]{};
    BuildSearchRadiusRef result{};
};
inline constexpr BuildSearchRadiusCall build_search_radius_calls[] = {
    {build_search_radius_calls_position, 2, {{build_search_radius_squad, 0}, {-2, 0}}, {-1, 52481}},
    {build_search_radius_calls_measure, 2, {{build_search_radius_squad, 0}, {-1, 1}}, {-1, 99}},
    {build_search_radius_calls_position, 2, {{build_search_radius_squad, 0}, {-2, 0}}, {-1, 43776}},
};
// End of reference cases ysxshhprgs.
// clang-format on

// clang-format off
// Reference cases, generated: set sthhkzvzwy, 2 cases. Do not edit by hand.
enum SquadHasYardSolidPieceBuffer : int8_t { squad_has_yard_solid_piece_squad, squad_has_yard_solid_piece_ops, squad_has_yard_solid_piece_table, squad_has_yard_solid_piece_seat, squad_has_yard_solid_piece_pool, squad_has_yard_solid_piece_state, squad_has_yard_solid_piece_list, squad_has_yard_solid_piece_units, squad_has_yard_solid_piece_udef, squad_has_yard_solid_piece_defs, squad_has_yard_solid_piece_orders, squad_has_yard_solid_piece_kinds, squad_has_yard_solid_piece_weapon, squad_has_yard_solid_piece_wobj, squad_has_yard_solid_piece_wvt, squad_has_yard_solid_piece_weapon3, squad_has_yard_solid_piece_motion, squad_has_yard_solid_piece_game, squad_has_yard_solid_piece_out, squad_has_yard_solid_piece_point, squad_has_yard_solid_piece_gathered, squad_has_yard_solid_piece_selbuf, squad_has_yard_solid_piece_bsquads, squad_has_yard_solid_piece_bstates, squad_has_yard_solid_piece_bops, squad_has_yard_solid_piece_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadHasYardSolidPieceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SquadHasYardSolidPieceCase {
    const char* name{};
    SquadHasYardSolidPieceRef squad_arg{};
    SquadHasYardSolidPieceRef squad_state{};
    SquadHasYardSolidPieceRef state_begin{};
    SquadHasYardSolidPieceRef state_end{};
    SquadHasYardSolidPieceRef list_entries[16]{};
    SquadHasYardSolidPieceRef units_u1_node{};
    SquadHasYardSolidPieceRef units_u2_node{};
    SquadHasYardSolidPieceRef units_u3_node{};
    SquadHasYardSolidPieceRef units_u4_node{};
    SquadHasYardSolidPieceRef units_u5_node{};
    uint32_t defs_d0_cap{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d3_cap{};
    uint32_t defs_d4_cap{};
    uint32_t defs_d5_cap{};
    uint32_t defs_d6_cap{};
    uint32_t defs_d7_cap{};
    int32_t orders_o1_count{};
    uint32_t orders_o1_marks{};
    int32_t orders_o2_count{};
    uint32_t orders_o2_marks{};
    int32_t orders_o3_count{};
    uint32_t orders_o3_marks{};
    int32_t orders_o4_count{};
    uint32_t orders_o4_marks{};
    int32_t orders_o5_count{};
    uint32_t orders_o5_marks{};
    SquadHasYardSolidPieceRef game_defs{};
    uint32_t seed{};
    SquadHasYardSolidPieceRef game_ptr{};
    uint8_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};
inline constexpr SquadHasYardSolidPieceCase squad_has_yard_solid_piece_cases[] = {
    {"yard 0", {squad_has_yard_solid_piece_squad, 0}, {squad_has_yard_solid_piece_state, 0}, {squad_has_yard_solid_piece_list, 0}, {squad_has_yard_solid_piece_list, 12}, {{squad_has_yard_solid_piece_units, 312}, {squad_has_yard_solid_piece_units, 624}, {squad_has_yard_solid_piece_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {squad_has_yard_solid_piece_orders, 114}, {squad_has_yard_solid_piece_orders, 228}, {-1, 0}, {-1, 0}, {-1, 0}, 2147483647u, 1073741824u, 2147483648u, 0u, 2933798809u, 2147483647u, 2147483648u, 2147483648u, 4, 4294967287u, 6, 1710995461u, 0, 0u, 0, 0u, 0, 0u, {squad_has_yard_solid_piece_defs, 0}, 0u, {squad_has_yard_solid_piece_game, 0}, 0u, false, 0},
    {"yard 8", {squad_has_yard_solid_piece_squad, 0}, {squad_has_yard_solid_piece_state, 0}, {squad_has_yard_solid_piece_list, 0}, {squad_has_yard_solid_piece_list, 20}, {{squad_has_yard_solid_piece_units, 312}, {squad_has_yard_solid_piece_units, 624}, {squad_has_yard_solid_piece_units, 936}, {squad_has_yard_solid_piece_units, 1248}, {squad_has_yard_solid_piece_units, 1560}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {squad_has_yard_solid_piece_orders, 114}, {squad_has_yard_solid_piece_orders, 228}, {squad_has_yard_solid_piece_orders, 342}, {squad_has_yard_solid_piece_orders, 456}, {-1, 0}, 1659936134u, 431378966u, 2147483647u, 2147483648u, 2147483648u, 1200491127u, 3801838855u, 2147483648u, 1, 4294967295u, 6, 8u, 7, 911575283u, 4, 4294967287u, 0, 0u, {squad_has_yard_solid_piece_defs, 0}, 0u, {squad_has_yard_solid_piece_game, 0}, 1u, false, 0},
};
// End of reference cases sthhkzvzwy.
// clang-format on

// clang-format off
// Reference cases, generated: set tvtmnjmgpr, 3 cases. Do not edit by hand.
enum SavedBuildUnitBuffer : int8_t { saved_build_unit_squad, saved_build_unit_ops, saved_build_unit_table, saved_build_unit_seat, saved_build_unit_pool, saved_build_unit_state, saved_build_unit_list, saved_build_unit_units, saved_build_unit_udef, saved_build_unit_defs, saved_build_unit_orders, saved_build_unit_kinds, saved_build_unit_weapon, saved_build_unit_wobj, saved_build_unit_wvt, saved_build_unit_weapon3, saved_build_unit_motion, saved_build_unit_game, saved_build_unit_out, saved_build_unit_point, saved_build_unit_gathered, saved_build_unit_selbuf, saved_build_unit_bsquads, saved_build_unit_bstates, saved_build_unit_bops, saved_build_unit_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SavedBuildUnitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SavedBuildUnitCase {
    const char* name{};
    SavedBuildUnitRef squad_arg{};
    SavedBuildUnitRef squad_state{};
    int32_t state_values[8]{};
    uint32_t units_u0_flags{};
    uint32_t units_u1_flags{};
    uint32_t units_u2_flags{};
    uint32_t units_u3_flags{};
    uint32_t units_u4_flags{};
    uint32_t units_u5_flags{};
    uint32_t units_u6_flags{};
    uint32_t units_u7_flags{};
    SavedBuildUnitRef game_units_begin{};
    SavedBuildUnitRef game_units_end{};
    uint32_t seed{};
    SavedBuildUnitRef game_ptr{};
    SavedBuildUnitRef result{};
    bool seed_written{};
    uint32_t seed_after{};
};
inline constexpr SavedBuildUnitCase saved_build_unit_cases[] = {
    {"saved 18", {saved_build_unit_squad, 0}, {saved_build_unit_state, 0}, {0, 0, 0, 0, 5, 0, 0, 0}, 16777216u, 16777216u, 2981845063u, 16777216u, 33554432u, 0u, 4278190079u, 16777216u, {saved_build_unit_units, 0}, {saved_build_unit_units, 2184}, 0u, {saved_build_unit_game, 0}, {-1, 0}, false, 0},
    {"saved 24", {saved_build_unit_squad, 0}, {saved_build_unit_state, 0}, {0, 0, 0, 0, 131075, 0, 0, 0}, 16777216u, 2877426042u, 0u, 16777216u, 16777216u, 4278190079u, 33554432u, 16777216u, {saved_build_unit_units, 0}, {saved_build_unit_units, 936}, 0u, {saved_build_unit_game, 0}, {saved_build_unit_units, 936}, false, 0},
    {"saved 26", {saved_build_unit_squad, 0}, {saved_build_unit_state, 0}, {0, 0, 0, 0, 65536, 0, 0, 0}, 16777216u, 33554432u, 0u, 1031063372u, 33554432u, 4085279258u, 16777216u, 0u, {saved_build_unit_units, 0}, {saved_build_unit_units, 2183}, 0u, {saved_build_unit_game, 0}, {-1, 0}, false, 0},
};
// End of reference cases tvtmnjmgpr.
// clang-format on

// clang-format off
// Reference cases, generated: set wgzxmhkyjq, 3 cases. Do not edit by hand.
enum RememberBuildUnitBuffer : int8_t { remember_build_unit_squad, remember_build_unit_ops, remember_build_unit_table, remember_build_unit_seat, remember_build_unit_pool, remember_build_unit_state, remember_build_unit_list, remember_build_unit_units, remember_build_unit_udef, remember_build_unit_defs, remember_build_unit_orders, remember_build_unit_kinds, remember_build_unit_weapon, remember_build_unit_wobj, remember_build_unit_wvt, remember_build_unit_weapon3, remember_build_unit_motion, remember_build_unit_game, remember_build_unit_out, remember_build_unit_point, remember_build_unit_gathered, remember_build_unit_selbuf, remember_build_unit_bsquads, remember_build_unit_bstates, remember_build_unit_bops, remember_build_unit_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RememberBuildUnitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RememberBuildUnitCase {
    const char* name{};
    RememberBuildUnitRef squad_arg{};
    RememberBuildUnitRef unit_arg{};
    RememberBuildUnitRef squad_state{};
    int32_t state_values[8]{};
    uint16_t units_u1_slot{};
    uint32_t units_u1_flags{};
    uint16_t units_u5_slot{};
    uint32_t units_u5_flags{};
    uint32_t seed{};
    RememberBuildUnitRef game_ptr{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into remember_build_unit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr RememberBuildUnitCase remember_build_unit_cases[] = {
    {"remember 1", {remember_build_unit_squad, 0}, {remember_build_unit_units, 312}, {remember_build_unit_state, 0}, {0, 0, 0, 0, 1097575771, 0, 0, 0}, 7u, 4278190079u, 1u, 4294967295u, 0u, {remember_build_unit_game, 0}, false, 0, 0, 4},
    {"remember 2", {remember_build_unit_squad, 0}, {-1, 0}, {remember_build_unit_state, 0}, {0, 0, 0, 0, -46058378, 0, 0, 0}, 65535u, 16777216u, 65535u, 4278190079u, 0u, {remember_build_unit_game, 0}, false, 0, 4, 4},
    {"remember 25", {remember_build_unit_squad, 0}, {remember_build_unit_units, 312}, {remember_build_unit_state, 0}, {0, 0, 0, 0, 827562953, 0, 0, 0}, 1u, 4294967295u, 1u, 4294967295u, 0u, {remember_build_unit_game, 0}, false, 0, 8, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RememberBuildUnitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RememberBuildUnitChange remember_build_unit_changes[] = {
    {remember_build_unit_state, 28, 0x00},
    {remember_build_unit_state, 29, 0x00},
    {remember_build_unit_state, 30, 0x00},
    {remember_build_unit_state, 31, 0x00},
    {remember_build_unit_state, 28, 0x00},
    {remember_build_unit_state, 29, 0x00},
    {remember_build_unit_state, 30, 0x00},
    {remember_build_unit_state, 31, 0x00},
    {remember_build_unit_state, 28, 0x01},
    {remember_build_unit_state, 29, 0x00},
    {remember_build_unit_state, 30, 0x00},
    {remember_build_unit_state, 31, 0x00},
};
// End of reference cases wgzxmhkyjq.
// clang-format on

// clang-format off
// Reference cases, generated: set hhpkjmvjkt, 11 cases. Do not edit by hand.
enum PairedSquadCountBuffer : int8_t { paired_squad_count_squad, paired_squad_count_ops, paired_squad_count_table, paired_squad_count_seat, paired_squad_count_pool, paired_squad_count_state, paired_squad_count_list, paired_squad_count_units, paired_squad_count_udef, paired_squad_count_defs, paired_squad_count_orders, paired_squad_count_kinds, paired_squad_count_weapon, paired_squad_count_wobj, paired_squad_count_wvt, paired_squad_count_weapon3, paired_squad_count_motion, paired_squad_count_game, paired_squad_count_out, paired_squad_count_point, paired_squad_count_gathered, paired_squad_count_selbuf, paired_squad_count_bsquads, paired_squad_count_bstates, paired_squad_count_bops, paired_squad_count_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PairedSquadCountRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PairedSquadCountCase {
    const char* name{};
    PairedSquadCountRef squad_arg{};
    PairedSquadCountRef squad_table{};
    PairedSquadCountRef squad_state{};
    PairedSquadCountRef table_squads[99]{};
    int32_t state_values[8]{};
    PairedSquadCountRef state_begin{};
    PairedSquadCountRef state_end{};
    PairedSquadCountRef bsquads_bs20_ops{};
    PairedSquadCountRef bsquads_bs20_table{};
    PairedSquadCountRef bsquads_bs20_state{};
    PairedSquadCountRef bsquads_bs21_ops{};
    PairedSquadCountRef bsquads_bs21_table{};
    PairedSquadCountRef bsquads_bs21_state{};
    PairedSquadCountRef bsquads_bs22_ops{};
    PairedSquadCountRef bsquads_bs22_table{};
    PairedSquadCountRef bsquads_bs22_state{};
    PairedSquadCountRef bsquads_bs49_ops{};
    PairedSquadCountRef bsquads_bs49_table{};
    PairedSquadCountRef bsquads_bs49_state{};
    PairedSquadCountRef bsquads_bs51_ops{};
    PairedSquadCountRef bsquads_bs51_table{};
    PairedSquadCountRef bsquads_bs51_state{};
    PairedSquadCountRef bsquads_bs80_ops{};
    PairedSquadCountRef bsquads_bs80_table{};
    PairedSquadCountRef bsquads_bs80_state{};
    PairedSquadCountRef bsquads_bs98_ops{};
    PairedSquadCountRef bsquads_bs98_table{};
    PairedSquadCountRef bsquads_bs98_state{};
    PairedSquadCountRef bstates_st20_begin{};
    PairedSquadCountRef bstates_st20_end{};
    PairedSquadCountRef bstates_st21_begin{};
    PairedSquadCountRef bstates_st21_end{};
    PairedSquadCountRef bstates_st22_begin{};
    PairedSquadCountRef bstates_st22_end{};
    PairedSquadCountRef bstates_st49_begin{};
    PairedSquadCountRef bstates_st49_end{};
    PairedSquadCountRef bstates_st51_begin{};
    PairedSquadCountRef bstates_st51_end{};
    PairedSquadCountRef bstates_st80_begin{};
    PairedSquadCountRef bstates_st80_end{};
    PairedSquadCountRef bstates_st98_begin{};
    PairedSquadCountRef bstates_st98_end{};
    uint32_t bops_bo20_pos{};
    uint32_t bops_bo21_pos{};
    uint32_t bops_bo22_pos{};
    uint32_t bops_bo49_pos{};
    uint32_t bops_bo51_pos{};
    uint32_t bops_bo80_pos{};
    uint32_t bops_bo98_pos{};
    uint32_t seed{};
    PairedSquadCountRef game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};
inline constexpr PairedSquadCountCase paired_squad_count_cases[] = {
    {"paired 0", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {49, 0, 0, 0, 0, 0, 0, 0}, {-1, 0}, {paired_squad_count_list, 16}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_list, 96}, {paired_squad_count_list, 64}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, -8, false, 0},
    {"paired 1", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {80, 0, 0, 0, 0, 0, 0, 0}, {-1, 0}, {paired_squad_count_list, 16}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_list, 64}, {paired_squad_count_list, 76}, {-1, 0}, {-1, 0}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, 3, false, 0},
    {"paired 2", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {21, 0, 0, 0, 0, 0, 0, 0}, {paired_squad_count_list, 128}, {paired_squad_count_list, 128}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {-1, 0}, {-1, 0}, {paired_squad_count_list, 64}, {paired_squad_count_list, 64}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, 0, false, 0},
    {"paired 3", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {22, 0, 0, 0, 0, 0, 0, 0}, {paired_squad_count_list, 160}, {paired_squad_count_list, 156}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_list, 64}, {paired_squad_count_list, 64}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, -1, false, 0},
    {"paired 4", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {98, 0, 0, 0, 0, 0, 0, 0}, {paired_squad_count_list, 128}, {paired_squad_count_list, 161}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_list, 64}, {paired_squad_count_list, 67}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, 8, false, 0},
    {"paired 6", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {20, 0, 0, 0, 0, 0, 0, 0}, {-1, 0}, {paired_squad_count_list, 16}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {paired_squad_count_list, 96}, {paired_squad_count_list, 68}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, -7, false, 0},
    {"paired 7", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {20, 0, 0, 0, 0, 0, 0, 0}, {paired_squad_count_list, 128}, {paired_squad_count_list, 155}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, 6, false, 0},
    {"paired 8", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {98, 0, 0, 0, 0, 0, 0, 0}, {paired_squad_count_list, 128}, {paired_squad_count_list, 128}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_list, 64}, {paired_squad_count_list, 68}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, 1, false, 0},
    {"paired 10", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {49, 0, 0, 0, 0, 0, 0, 0}, {paired_squad_count_list, 128}, {paired_squad_count_list, 165}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, 9, false, 0},
    {"paired 11", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {49, 0, 0, 0, 0, 0, 0, 0}, {paired_squad_count_list, 160}, {paired_squad_count_list, 128}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_list, 64}, {paired_squad_count_list, 72}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, -6, false, 0},
    {"paired 13", {paired_squad_count_squad, 0}, {paired_squad_count_table, 0}, {paired_squad_count_state, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 400}, {paired_squad_count_bsquads, 420}, {paired_squad_count_bsquads, 440}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 980}, {-1, 0}, {paired_squad_count_bsquads, 1020}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1600}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_bsquads, 1960}}, {49, 0, 0, 0, 0, 0, 0, 0}, {paired_squad_count_list, 128}, {paired_squad_count_list, 141}, {paired_squad_count_bops, 320}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 3920}, {paired_squad_count_bops, 336}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4116}, {paired_squad_count_bops, 352}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 4312}, {paired_squad_count_bops, 784}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9604}, {paired_squad_count_bops, 816}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 9996}, {paired_squad_count_bops, 1280}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 15680}, {paired_squad_count_bops, 1568}, {paired_squad_count_table, 0}, {paired_squad_count_bstates, 19208}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {paired_squad_count_list, 64}, {paired_squad_count_list, 68}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 9860624u, 9130768u, 10122256u, 11087888u, 14805264u, 14286096u, 14350352u, 0u, {paired_squad_count_game, 0}, 4, false, 0},
};
// End of reference cases hhpkjmvjkt.
// clang-format on

// clang-format off
// Reference cases, generated: set ssnhxzgxzz, 3 cases. Do not edit by hand.
enum OpenBuilderSlotBuffer : int8_t { open_builder_slot_squad, open_builder_slot_ops, open_builder_slot_table, open_builder_slot_seat, open_builder_slot_pool, open_builder_slot_state, open_builder_slot_list, open_builder_slot_units, open_builder_slot_udef, open_builder_slot_defs, open_builder_slot_orders, open_builder_slot_kinds, open_builder_slot_weapon, open_builder_slot_wobj, open_builder_slot_wvt, open_builder_slot_weapon3, open_builder_slot_motion, open_builder_slot_game, open_builder_slot_out, open_builder_slot_point, open_builder_slot_gathered, open_builder_slot_selbuf, open_builder_slot_bsquads, open_builder_slot_bstates, open_builder_slot_bops, open_builder_slot_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenBuilderSlotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OpenBuilderSlotCase {
    const char* name{};
    OpenBuilderSlotRef table_arg{};
    OpenBuilderSlotRef table_seat{};
    OpenBuilderSlotRef table_squads[99]{};
    OpenBuilderSlotRef bsquads_bs21_ops{};
    OpenBuilderSlotRef bsquads_bs21_table{};
    OpenBuilderSlotRef bsquads_bs21_state{};
    OpenBuilderSlotRef bsquads_bs23_ops{};
    OpenBuilderSlotRef bsquads_bs23_table{};
    OpenBuilderSlotRef bsquads_bs23_state{};
    OpenBuilderSlotRef bsquads_bs25_ops{};
    OpenBuilderSlotRef bsquads_bs25_table{};
    OpenBuilderSlotRef bsquads_bs25_state{};
    OpenBuilderSlotRef bsquads_bs27_ops{};
    OpenBuilderSlotRef bsquads_bs27_table{};
    OpenBuilderSlotRef bsquads_bs27_state{};
    OpenBuilderSlotRef bsquads_bs29_ops{};
    OpenBuilderSlotRef bsquads_bs29_table{};
    OpenBuilderSlotRef bsquads_bs29_state{};
    OpenBuilderSlotRef bsquads_bs31_ops{};
    OpenBuilderSlotRef bsquads_bs31_table{};
    OpenBuilderSlotRef bsquads_bs31_state{};
    OpenBuilderSlotRef bsquads_bs33_ops{};
    OpenBuilderSlotRef bsquads_bs33_table{};
    OpenBuilderSlotRef bsquads_bs33_state{};
    OpenBuilderSlotRef bsquads_bs35_ops{};
    OpenBuilderSlotRef bsquads_bs35_table{};
    OpenBuilderSlotRef bsquads_bs35_state{};
    OpenBuilderSlotRef bsquads_bs37_ops{};
    OpenBuilderSlotRef bsquads_bs37_table{};
    OpenBuilderSlotRef bsquads_bs37_state{};
    OpenBuilderSlotRef bsquads_bs39_ops{};
    OpenBuilderSlotRef bsquads_bs39_table{};
    OpenBuilderSlotRef bsquads_bs39_state{};
    OpenBuilderSlotRef bsquads_bs41_ops{};
    OpenBuilderSlotRef bsquads_bs41_table{};
    OpenBuilderSlotRef bsquads_bs41_state{};
    OpenBuilderSlotRef bsquads_bs43_ops{};
    OpenBuilderSlotRef bsquads_bs43_table{};
    OpenBuilderSlotRef bsquads_bs43_state{};
    OpenBuilderSlotRef bsquads_bs45_ops{};
    OpenBuilderSlotRef bsquads_bs45_table{};
    OpenBuilderSlotRef bsquads_bs45_state{};
    OpenBuilderSlotRef bsquads_bs47_ops{};
    OpenBuilderSlotRef bsquads_bs47_table{};
    OpenBuilderSlotRef bsquads_bs47_state{};
    OpenBuilderSlotRef bsquads_bs49_ops{};
    OpenBuilderSlotRef bsquads_bs49_table{};
    OpenBuilderSlotRef bsquads_bs49_state{};
    int32_t bstates_st21_cleared{};
    OpenBuilderSlotRef bstates_st21_begin{};
    OpenBuilderSlotRef bstates_st21_end{};
    int32_t bstates_st23_cleared{};
    OpenBuilderSlotRef bstates_st23_begin{};
    OpenBuilderSlotRef bstates_st23_end{};
    int32_t bstates_st25_cleared{};
    OpenBuilderSlotRef bstates_st25_begin{};
    OpenBuilderSlotRef bstates_st25_end{};
    int32_t bstates_st27_cleared{};
    OpenBuilderSlotRef bstates_st27_begin{};
    OpenBuilderSlotRef bstates_st27_end{};
    int32_t bstates_st29_cleared{};
    OpenBuilderSlotRef bstates_st29_begin{};
    OpenBuilderSlotRef bstates_st29_end{};
    int32_t bstates_st31_cleared{};
    OpenBuilderSlotRef bstates_st31_begin{};
    OpenBuilderSlotRef bstates_st31_end{};
    int32_t bstates_st33_cleared{};
    OpenBuilderSlotRef bstates_st33_begin{};
    OpenBuilderSlotRef bstates_st33_end{};
    int32_t bstates_st35_cleared{};
    OpenBuilderSlotRef bstates_st35_begin{};
    OpenBuilderSlotRef bstates_st35_end{};
    int32_t bstates_st37_cleared{};
    OpenBuilderSlotRef bstates_st37_begin{};
    OpenBuilderSlotRef bstates_st37_end{};
    int32_t bstates_st39_cleared{};
    OpenBuilderSlotRef bstates_st39_begin{};
    OpenBuilderSlotRef bstates_st39_end{};
    int32_t bstates_st41_cleared{};
    OpenBuilderSlotRef bstates_st41_begin{};
    OpenBuilderSlotRef bstates_st41_end{};
    int32_t bstates_st43_cleared{};
    OpenBuilderSlotRef bstates_st43_begin{};
    OpenBuilderSlotRef bstates_st43_end{};
    int32_t bstates_st45_cleared{};
    OpenBuilderSlotRef bstates_st45_begin{};
    OpenBuilderSlotRef bstates_st45_end{};
    int32_t bstates_st47_cleared{};
    OpenBuilderSlotRef bstates_st47_begin{};
    OpenBuilderSlotRef bstates_st47_end{};
    int32_t bstates_st49_cleared{};
    OpenBuilderSlotRef bstates_st49_begin{};
    OpenBuilderSlotRef bstates_st49_end{};
    uint32_t bops_bo21_pos{};
    uint32_t bops_bo23_pos{};
    uint32_t bops_bo25_pos{};
    uint32_t bops_bo27_pos{};
    uint32_t bops_bo29_pos{};
    uint32_t bops_bo31_pos{};
    uint32_t bops_bo33_pos{};
    uint32_t bops_bo35_pos{};
    uint32_t bops_bo37_pos{};
    uint32_t bops_bo39_pos{};
    uint32_t bops_bo41_pos{};
    uint32_t bops_bo43_pos{};
    uint32_t bops_bo45_pos{};
    uint32_t bops_bo47_pos{};
    uint32_t bops_bo49_pos{};
    uint32_t seed{};
    OpenBuilderSlotRef game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into open_builder_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_builder_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OpenBuilderSlotCase open_builder_slot_cases[] = {
    {"open_builder_slot 0", {open_builder_slot_table, 0}, {open_builder_slot_seat, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {open_builder_slot_bsquads, 420}, {-1, 0}, {open_builder_slot_bsquads, 460}, {-1, 0}, {open_builder_slot_bsquads, 500}, {-1, 0}, {open_builder_slot_bsquads, 540}, {-1, 0}, {open_builder_slot_bsquads, 580}, {-1, 0}, {open_builder_slot_bsquads, 620}, {-1, 0}, {open_builder_slot_bsquads, 660}, {-1, 0}, {open_builder_slot_bsquads, 700}, {-1, 0}, {open_builder_slot_bsquads, 740}, {-1, 0}, {open_builder_slot_bsquads, 780}, {-1, 0}, {open_builder_slot_bsquads, 820}, {-1, 0}, {open_builder_slot_bsquads, 860}, {-1, 0}, {open_builder_slot_bsquads, 900}, {-1, 0}, {open_builder_slot_bsquads, 940}, {-1, 0}, {open_builder_slot_bsquads, 980}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {open_builder_slot_bops, 336}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 4116}, {open_builder_slot_bops, 368}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 4508}, {open_builder_slot_bops, 400}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 4900}, {open_builder_slot_bops, 432}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 5292}, {open_builder_slot_bops, 464}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 5684}, {open_builder_slot_bops, 496}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 6076}, {open_builder_slot_bops, 528}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 6468}, {open_builder_slot_bops, 560}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 6860}, {open_builder_slot_bops, 592}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 7252}, {open_builder_slot_bops, 624}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 7644}, {open_builder_slot_bops, 656}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 8036}, {open_builder_slot_bops, 688}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 8428}, {open_builder_slot_bops, 720}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 8820}, {open_builder_slot_bops, 752}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 9212}, {open_builder_slot_bops, 784}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 9604}, 1437226410, {open_builder_slot_list, 0}, {open_builder_slot_list, 8}, 1437226410, {open_builder_slot_list, 8}, {open_builder_slot_list, 16}, 1437226410, {open_builder_slot_list, 16}, {open_builder_slot_list, 20}, 1437226410, {open_builder_slot_list, 24}, {open_builder_slot_list, 27}, 1437226410, {open_builder_slot_list, 32}, {open_builder_slot_list, 44}, 1437226410, {open_builder_slot_list, 40}, {open_builder_slot_list, 40}, 1437226410, {open_builder_slot_list, 48}, {open_builder_slot_list, 60}, 1437226410, {open_builder_slot_list, 56}, {open_builder_slot_list, 56}, 1437226410, {open_builder_slot_list, 64}, {open_builder_slot_list, 68}, 1437226410, {open_builder_slot_list, 72}, {open_builder_slot_list, 84}, 1437226410, {open_builder_slot_list, 80}, {open_builder_slot_list, 88}, 1437226410, {-1, 0}, {open_builder_slot_list, 96}, 1437226410, {open_builder_slot_list, 96}, {open_builder_slot_list, 100}, 1437226410, {open_builder_slot_list, 104}, {open_builder_slot_list, 112}, 1437226410, {-1, 0}, {open_builder_slot_list, 120}, 9130768u, 11683344u, 10937872u, 13511440u, 9373200u, 11779856u, 14424848u, 13573136u, 13381392u, 15773200u, 15626256u, 11652880u, 12435984u, 10525712u, 11087888u, 0u, {open_builder_slot_game, 0}, 27, false, 0, 0, 4, 0, 1},
    {"open_builder_slot 3", {open_builder_slot_table, 0}, {open_builder_slot_seat, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {open_builder_slot_bsquads, 420}, {-1, 0}, {open_builder_slot_bsquads, 460}, {-1, 0}, {open_builder_slot_bsquads, 500}, {-1, 0}, {open_builder_slot_bsquads, 540}, {-1, 0}, {open_builder_slot_bsquads, 580}, {-1, 0}, {open_builder_slot_bsquads, 620}, {-1, 0}, {open_builder_slot_bsquads, 660}, {-1, 0}, {open_builder_slot_bsquads, 700}, {-1, 0}, {open_builder_slot_bsquads, 740}, {-1, 0}, {open_builder_slot_bsquads, 780}, {-1, 0}, {open_builder_slot_bsquads, 820}, {-1, 0}, {open_builder_slot_bsquads, 860}, {-1, 0}, {open_builder_slot_bsquads, 900}, {-1, 0}, {open_builder_slot_bsquads, 940}, {-1, 0}, {open_builder_slot_bsquads, 980}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {open_builder_slot_bops, 336}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 4116}, {open_builder_slot_bops, 368}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 4508}, {open_builder_slot_bops, 400}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 4900}, {open_builder_slot_bops, 432}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 5292}, {open_builder_slot_bops, 464}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 5684}, {open_builder_slot_bops, 496}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 6076}, {open_builder_slot_bops, 528}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 6468}, {open_builder_slot_bops, 560}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 6860}, {open_builder_slot_bops, 592}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 7252}, {open_builder_slot_bops, 624}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 7644}, {open_builder_slot_bops, 656}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 8036}, {open_builder_slot_bops, 688}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 8428}, {open_builder_slot_bops, 720}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 8820}, {open_builder_slot_bops, 752}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 9212}, {open_builder_slot_bops, 784}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 9604}, 1437226410, {open_builder_slot_list, 0}, {open_builder_slot_list, 4}, 1437226410, {open_builder_slot_list, 8}, {open_builder_slot_list, 20}, 1437226410, {open_builder_slot_list, 16}, {open_builder_slot_list, 24}, 1437226410, {open_builder_slot_list, 24}, {open_builder_slot_list, 36}, 1437226410, {open_builder_slot_list, 32}, {open_builder_slot_list, 44}, 1437226410, {open_builder_slot_list, 40}, {open_builder_slot_list, 48}, 1437226410, {open_builder_slot_list, 48}, {open_builder_slot_list, 52}, 1437226410, {open_builder_slot_list, 56}, {open_builder_slot_list, 68}, 1437226410, {open_builder_slot_list, 64}, {open_builder_slot_list, 68}, 1437226410, {open_builder_slot_list, 72}, {open_builder_slot_list, 84}, 1437226410, {open_builder_slot_list, 80}, {open_builder_slot_list, 84}, 1437226410, {open_builder_slot_list, 88}, {open_builder_slot_list, 100}, 1437226410, {open_builder_slot_list, 96}, {open_builder_slot_list, 104}, 1437226410, {open_builder_slot_list, 104}, {open_builder_slot_list, 112}, 1437226410, {open_builder_slot_list, 112}, {open_builder_slot_list, 120}, 9130768u, 11683344u, 10937872u, 13511440u, 9373200u, 11779856u, 14424848u, 13573136u, 13381392u, 15773200u, 15626256u, 11652880u, 12435984u, 10525712u, 11087888u, 0u, {open_builder_slot_game, 0}, 0, false, 0, 4, 0, 1, 0},
    {"open_builder_slot, only the last empty", {open_builder_slot_table, 0}, {open_builder_slot_seat, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {open_builder_slot_bsquads, 420}, {-1, 0}, {open_builder_slot_bsquads, 460}, {-1, 0}, {open_builder_slot_bsquads, 500}, {-1, 0}, {open_builder_slot_bsquads, 540}, {-1, 0}, {open_builder_slot_bsquads, 580}, {-1, 0}, {open_builder_slot_bsquads, 620}, {-1, 0}, {open_builder_slot_bsquads, 660}, {-1, 0}, {open_builder_slot_bsquads, 700}, {-1, 0}, {open_builder_slot_bsquads, 740}, {-1, 0}, {open_builder_slot_bsquads, 780}, {-1, 0}, {open_builder_slot_bsquads, 820}, {-1, 0}, {open_builder_slot_bsquads, 860}, {-1, 0}, {open_builder_slot_bsquads, 900}, {-1, 0}, {open_builder_slot_bsquads, 940}, {-1, 0}, {open_builder_slot_bsquads, 980}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {open_builder_slot_bops, 336}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 4116}, {open_builder_slot_bops, 368}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 4508}, {open_builder_slot_bops, 400}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 4900}, {open_builder_slot_bops, 432}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 5292}, {open_builder_slot_bops, 464}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 5684}, {open_builder_slot_bops, 496}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 6076}, {open_builder_slot_bops, 528}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 6468}, {open_builder_slot_bops, 560}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 6860}, {open_builder_slot_bops, 592}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 7252}, {open_builder_slot_bops, 624}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 7644}, {open_builder_slot_bops, 656}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 8036}, {open_builder_slot_bops, 688}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 8428}, {open_builder_slot_bops, 720}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 8820}, {open_builder_slot_bops, 752}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 9212}, {open_builder_slot_bops, 784}, {open_builder_slot_table, 0}, {open_builder_slot_bstates, 9604}, 1437226410, {open_builder_slot_list, 0}, {open_builder_slot_list, 4}, 1437226410, {open_builder_slot_list, 8}, {open_builder_slot_list, 12}, 1437226410, {open_builder_slot_list, 16}, {open_builder_slot_list, 20}, 1437226410, {open_builder_slot_list, 24}, {open_builder_slot_list, 28}, 1437226410, {open_builder_slot_list, 32}, {open_builder_slot_list, 36}, 1437226410, {open_builder_slot_list, 40}, {open_builder_slot_list, 44}, 1437226410, {open_builder_slot_list, 48}, {open_builder_slot_list, 52}, 1437226410, {open_builder_slot_list, 56}, {open_builder_slot_list, 60}, 1437226410, {open_builder_slot_list, 64}, {open_builder_slot_list, 68}, 1437226410, {open_builder_slot_list, 72}, {open_builder_slot_list, 76}, 1437226410, {open_builder_slot_list, 80}, {open_builder_slot_list, 84}, 1437226410, {open_builder_slot_list, 88}, {open_builder_slot_list, 92}, 1437226410, {open_builder_slot_list, 96}, {open_builder_slot_list, 100}, 1437226410, {open_builder_slot_list, 104}, {open_builder_slot_list, 108}, 1437226410, {open_builder_slot_list, 112}, {open_builder_slot_list, 112}, 9130768u, 11683344u, 10937872u, 13511440u, 9373200u, 11779856u, 14424848u, 13573136u, 13381392u, 15773200u, 15626256u, 11652880u, 12435984u, 10525712u, 11087888u, 0u, {open_builder_slot_game, 0}, 49, false, 0, 4, 4, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenBuilderSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OpenBuilderSlotChange open_builder_slot_changes[] = {
    {open_builder_slot_bstates, 5324, 0x00},
    {open_builder_slot_bstates, 5325, 0x00},
    {open_builder_slot_bstates, 5326, 0x00},
    {open_builder_slot_bstates, 5327, 0x00},
    {open_builder_slot_bstates, 9636, 0x00},
    {open_builder_slot_bstates, 9637, 0x00},
    {open_builder_slot_bstates, 9638, 0x00},
    {open_builder_slot_bstates, 9639, 0x00},
};
enum OpenBuilderSlotCalled : uint8_t { open_builder_slot_calls_note };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenBuilderSlotCall {
    OpenBuilderSlotCalled called{};
    uint8_t argument_count{};
    OpenBuilderSlotRef arguments[3]{};
    OpenBuilderSlotRef result{};
};
inline constexpr OpenBuilderSlotCall open_builder_slot_calls[] = {
    {open_builder_slot_calls_note, 3, {{open_builder_slot_seat, 0}, {-1, 27}, {-1, 0}}, {-1, 1474898621}},
    {open_builder_slot_calls_note, 3, {{open_builder_slot_seat, 0}, {-1, 49}, {-1, 0}}, {-1, 0}},
};
// End of reference cases ssnhxzgxzz.
// clang-format on

// clang-format off
// Reference cases, generated: set rqvnstyhqj, 2 cases. Do not edit by hand.
enum FindEmptyHighSquadSlotBuffer : int8_t { find_empty_high_squad_slot_squad, find_empty_high_squad_slot_ops, find_empty_high_squad_slot_table, find_empty_high_squad_slot_seat, find_empty_high_squad_slot_pool, find_empty_high_squad_slot_state, find_empty_high_squad_slot_list, find_empty_high_squad_slot_units, find_empty_high_squad_slot_udef, find_empty_high_squad_slot_defs, find_empty_high_squad_slot_orders, find_empty_high_squad_slot_kinds, find_empty_high_squad_slot_weapon, find_empty_high_squad_slot_wobj, find_empty_high_squad_slot_wvt, find_empty_high_squad_slot_weapon3, find_empty_high_squad_slot_motion, find_empty_high_squad_slot_game, find_empty_high_squad_slot_out, find_empty_high_squad_slot_point, find_empty_high_squad_slot_gathered, find_empty_high_squad_slot_selbuf, find_empty_high_squad_slot_bsquads, find_empty_high_squad_slot_bstates, find_empty_high_squad_slot_bops, find_empty_high_squad_slot_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FindEmptyHighSquadSlotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FindEmptyHighSquadSlotCase {
    const char* name{};
    FindEmptyHighSquadSlotRef table_arg{};
    FindEmptyHighSquadSlotRef table_seat{};
    FindEmptyHighSquadSlotRef table_squads[99]{};
    FindEmptyHighSquadSlotRef bsquads_bs51_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs51_table{};
    FindEmptyHighSquadSlotRef bsquads_bs51_state{};
    FindEmptyHighSquadSlotRef bsquads_bs53_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs53_table{};
    FindEmptyHighSquadSlotRef bsquads_bs53_state{};
    FindEmptyHighSquadSlotRef bsquads_bs55_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs55_table{};
    FindEmptyHighSquadSlotRef bsquads_bs55_state{};
    FindEmptyHighSquadSlotRef bsquads_bs57_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs57_table{};
    FindEmptyHighSquadSlotRef bsquads_bs57_state{};
    FindEmptyHighSquadSlotRef bsquads_bs59_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs59_table{};
    FindEmptyHighSquadSlotRef bsquads_bs59_state{};
    FindEmptyHighSquadSlotRef bsquads_bs61_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs61_table{};
    FindEmptyHighSquadSlotRef bsquads_bs61_state{};
    FindEmptyHighSquadSlotRef bsquads_bs63_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs63_table{};
    FindEmptyHighSquadSlotRef bsquads_bs63_state{};
    FindEmptyHighSquadSlotRef bsquads_bs65_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs65_table{};
    FindEmptyHighSquadSlotRef bsquads_bs65_state{};
    FindEmptyHighSquadSlotRef bsquads_bs67_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs67_table{};
    FindEmptyHighSquadSlotRef bsquads_bs67_state{};
    FindEmptyHighSquadSlotRef bsquads_bs69_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs69_table{};
    FindEmptyHighSquadSlotRef bsquads_bs69_state{};
    FindEmptyHighSquadSlotRef bsquads_bs71_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs71_table{};
    FindEmptyHighSquadSlotRef bsquads_bs71_state{};
    FindEmptyHighSquadSlotRef bsquads_bs73_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs73_table{};
    FindEmptyHighSquadSlotRef bsquads_bs73_state{};
    FindEmptyHighSquadSlotRef bsquads_bs75_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs75_table{};
    FindEmptyHighSquadSlotRef bsquads_bs75_state{};
    FindEmptyHighSquadSlotRef bsquads_bs77_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs77_table{};
    FindEmptyHighSquadSlotRef bsquads_bs77_state{};
    FindEmptyHighSquadSlotRef bsquads_bs79_ops{};
    FindEmptyHighSquadSlotRef bsquads_bs79_table{};
    FindEmptyHighSquadSlotRef bsquads_bs79_state{};
    int32_t bstates_st51_cleared{};
    FindEmptyHighSquadSlotRef bstates_st51_begin{};
    FindEmptyHighSquadSlotRef bstates_st51_end{};
    int32_t bstates_st53_cleared{};
    FindEmptyHighSquadSlotRef bstates_st53_begin{};
    FindEmptyHighSquadSlotRef bstates_st53_end{};
    int32_t bstates_st55_cleared{};
    FindEmptyHighSquadSlotRef bstates_st55_begin{};
    FindEmptyHighSquadSlotRef bstates_st55_end{};
    int32_t bstates_st57_cleared{};
    FindEmptyHighSquadSlotRef bstates_st57_begin{};
    FindEmptyHighSquadSlotRef bstates_st57_end{};
    int32_t bstates_st59_cleared{};
    FindEmptyHighSquadSlotRef bstates_st59_begin{};
    FindEmptyHighSquadSlotRef bstates_st59_end{};
    int32_t bstates_st61_cleared{};
    FindEmptyHighSquadSlotRef bstates_st61_begin{};
    FindEmptyHighSquadSlotRef bstates_st61_end{};
    int32_t bstates_st63_cleared{};
    FindEmptyHighSquadSlotRef bstates_st63_begin{};
    FindEmptyHighSquadSlotRef bstates_st63_end{};
    int32_t bstates_st65_cleared{};
    FindEmptyHighSquadSlotRef bstates_st65_begin{};
    FindEmptyHighSquadSlotRef bstates_st65_end{};
    int32_t bstates_st67_cleared{};
    FindEmptyHighSquadSlotRef bstates_st67_begin{};
    FindEmptyHighSquadSlotRef bstates_st67_end{};
    int32_t bstates_st69_cleared{};
    FindEmptyHighSquadSlotRef bstates_st69_begin{};
    FindEmptyHighSquadSlotRef bstates_st69_end{};
    int32_t bstates_st71_cleared{};
    FindEmptyHighSquadSlotRef bstates_st71_begin{};
    FindEmptyHighSquadSlotRef bstates_st71_end{};
    int32_t bstates_st73_cleared{};
    FindEmptyHighSquadSlotRef bstates_st73_begin{};
    FindEmptyHighSquadSlotRef bstates_st73_end{};
    int32_t bstates_st75_cleared{};
    FindEmptyHighSquadSlotRef bstates_st75_begin{};
    FindEmptyHighSquadSlotRef bstates_st75_end{};
    int32_t bstates_st77_cleared{};
    FindEmptyHighSquadSlotRef bstates_st77_begin{};
    FindEmptyHighSquadSlotRef bstates_st77_end{};
    int32_t bstates_st79_cleared{};
    FindEmptyHighSquadSlotRef bstates_st79_begin{};
    FindEmptyHighSquadSlotRef bstates_st79_end{};
    uint32_t bops_bo51_pos{};
    uint32_t bops_bo53_pos{};
    uint32_t bops_bo55_pos{};
    uint32_t bops_bo57_pos{};
    uint32_t bops_bo59_pos{};
    uint32_t bops_bo61_pos{};
    uint32_t bops_bo63_pos{};
    uint32_t bops_bo65_pos{};
    uint32_t bops_bo67_pos{};
    uint32_t bops_bo69_pos{};
    uint32_t bops_bo71_pos{};
    uint32_t bops_bo73_pos{};
    uint32_t bops_bo75_pos{};
    uint32_t bops_bo77_pos{};
    uint32_t bops_bo79_pos{};
    uint32_t seed{};
    FindEmptyHighSquadSlotRef game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};
inline constexpr FindEmptyHighSquadSlotCase find_empty_high_squad_slot_cases[] = {
    {"find_empty_high_squad_slot 0", {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_seat, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1020}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1060}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1100}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1140}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1180}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1220}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1260}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1300}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1340}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1380}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1420}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1460}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1500}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1540}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1580}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {find_empty_high_squad_slot_bops, 816}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 9996}, {find_empty_high_squad_slot_bops, 848}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 10388}, {find_empty_high_squad_slot_bops, 880}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 10780}, {find_empty_high_squad_slot_bops, 912}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 11172}, {find_empty_high_squad_slot_bops, 944}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 11564}, {find_empty_high_squad_slot_bops, 976}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 11956}, {find_empty_high_squad_slot_bops, 1008}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 12348}, {find_empty_high_squad_slot_bops, 1040}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 12740}, {find_empty_high_squad_slot_bops, 1072}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 13132}, {find_empty_high_squad_slot_bops, 1104}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 13524}, {find_empty_high_squad_slot_bops, 1136}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 13916}, {find_empty_high_squad_slot_bops, 1168}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 14308}, {find_empty_high_squad_slot_bops, 1200}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 14700}, {find_empty_high_squad_slot_bops, 1232}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 15092}, {find_empty_high_squad_slot_bops, 1264}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 15484}, 1437226410, {find_empty_high_squad_slot_list, 0}, {find_empty_high_squad_slot_list, 4}, 1437226410, {find_empty_high_squad_slot_list, 8}, {find_empty_high_squad_slot_list, 16}, 1437226410, {find_empty_high_squad_slot_list, 16}, {find_empty_high_squad_slot_list, 28}, 1437226410, {find_empty_high_squad_slot_list, 24}, {find_empty_high_squad_slot_list, 32}, 1437226410, {find_empty_high_squad_slot_list, 32}, {find_empty_high_squad_slot_list, 40}, 1437226410, {find_empty_high_squad_slot_list, 40}, {find_empty_high_squad_slot_list, 52}, 1437226410, {find_empty_high_squad_slot_list, 48}, {find_empty_high_squad_slot_list, 52}, 1437226410, {find_empty_high_squad_slot_list, 56}, {find_empty_high_squad_slot_list, 64}, 1437226410, {find_empty_high_squad_slot_list, 64}, {find_empty_high_squad_slot_list, 68}, 1437226410, {find_empty_high_squad_slot_list, 72}, {find_empty_high_squad_slot_list, 80}, 1437226410, {find_empty_high_squad_slot_list, 80}, {find_empty_high_squad_slot_list, 92}, 1437226410, {find_empty_high_squad_slot_list, 88}, {find_empty_high_squad_slot_list, 92}, 1437226410, {find_empty_high_squad_slot_list, 96}, {find_empty_high_squad_slot_list, 100}, 1437226410, {find_empty_high_squad_slot_list, 104}, {find_empty_high_squad_slot_list, 116}, 1437226410, {find_empty_high_squad_slot_list, 112}, {find_empty_high_squad_slot_list, 112}, 14805264u, 16208656u, 14357520u, 8673808u, 14730768u, 14397200u, 8525840u, 12719888u, 13371152u, 16147216u, 10736400u, 14251280u, 12493328u, 9633040u, 10054672u, 0u, {find_empty_high_squad_slot_game, 0}, 79, false, 0},
    {"find_empty_high_squad_slot 8", {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_seat, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1020}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1060}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1100}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1140}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1180}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1220}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1260}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1300}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1340}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1380}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1420}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1460}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1500}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1540}, {-1, 0}, {find_empty_high_squad_slot_bsquads, 1580}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {find_empty_high_squad_slot_bops, 816}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 9996}, {find_empty_high_squad_slot_bops, 848}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 10388}, {find_empty_high_squad_slot_bops, 880}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 10780}, {find_empty_high_squad_slot_bops, 912}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 11172}, {find_empty_high_squad_slot_bops, 944}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 11564}, {find_empty_high_squad_slot_bops, 976}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 11956}, {find_empty_high_squad_slot_bops, 1008}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 12348}, {find_empty_high_squad_slot_bops, 1040}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 12740}, {find_empty_high_squad_slot_bops, 1072}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 13132}, {find_empty_high_squad_slot_bops, 1104}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 13524}, {find_empty_high_squad_slot_bops, 1136}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 13916}, {find_empty_high_squad_slot_bops, 1168}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 14308}, {find_empty_high_squad_slot_bops, 1200}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 14700}, {find_empty_high_squad_slot_bops, 1232}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 15092}, {find_empty_high_squad_slot_bops, 1264}, {find_empty_high_squad_slot_table, 0}, {find_empty_high_squad_slot_bstates, 15484}, 1437226410, {find_empty_high_squad_slot_list, 0}, {find_empty_high_squad_slot_list, 8}, 1437226410, {find_empty_high_squad_slot_list, 8}, {find_empty_high_squad_slot_list, 16}, 1437226410, {find_empty_high_squad_slot_list, 16}, {find_empty_high_squad_slot_list, 20}, 1437226410, {find_empty_high_squad_slot_list, 24}, {find_empty_high_squad_slot_list, 36}, 1437226410, {find_empty_high_squad_slot_list, 32}, {find_empty_high_squad_slot_list, 36}, 1437226410, {find_empty_high_squad_slot_list, 40}, {find_empty_high_squad_slot_list, 48}, 1437226410, {find_empty_high_squad_slot_list, 48}, {find_empty_high_squad_slot_list, 60}, 1437226410, {find_empty_high_squad_slot_list, 56}, {find_empty_high_squad_slot_list, 60}, 1437226410, {find_empty_high_squad_slot_list, 64}, {find_empty_high_squad_slot_list, 72}, 1437226410, {find_empty_high_squad_slot_list, 72}, {find_empty_high_squad_slot_list, 80}, 1437226410, {find_empty_high_squad_slot_list, 80}, {find_empty_high_squad_slot_list, 84}, 1437226410, {find_empty_high_squad_slot_list, 88}, {find_empty_high_squad_slot_list, 96}, 1437226410, {find_empty_high_squad_slot_list, 96}, {find_empty_high_squad_slot_list, 104}, 1437226410, {find_empty_high_squad_slot_list, 104}, {find_empty_high_squad_slot_list, 112}, 1437226410, {find_empty_high_squad_slot_list, 112}, {find_empty_high_squad_slot_list, 124}, 14805264u, 16208656u, 14357520u, 8673808u, 14730768u, 14397200u, 8525840u, 12719888u, 13371152u, 16147216u, 10736400u, 14251280u, 12493328u, 9633040u, 10054672u, 0u, {find_empty_high_squad_slot_game, 0}, 0, false, 0},
};
// End of reference cases rqvnstyhqj.
// clang-format on

// clang-format off
// Reference cases, generated: set rsjsqmytmg, 1 case. Do not edit by hand.
enum NearestBuilderSquadBuffer : int8_t { nearest_builder_squad_squad, nearest_builder_squad_ops, nearest_builder_squad_table, nearest_builder_squad_seat, nearest_builder_squad_pool, nearest_builder_squad_state, nearest_builder_squad_list, nearest_builder_squad_units, nearest_builder_squad_udef, nearest_builder_squad_defs, nearest_builder_squad_orders, nearest_builder_squad_kinds, nearest_builder_squad_weapon, nearest_builder_squad_wobj, nearest_builder_squad_wvt, nearest_builder_squad_weapon3, nearest_builder_squad_motion, nearest_builder_squad_game, nearest_builder_squad_out, nearest_builder_squad_point, nearest_builder_squad_gathered, nearest_builder_squad_selbuf, nearest_builder_squad_bsquads, nearest_builder_squad_bstates, nearest_builder_squad_bops, nearest_builder_squad_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NearestBuilderSquadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NearestBuilderSquadCase {
    const char* name{};
    NearestBuilderSquadRef table_arg{};
    NearestBuilderSquadRef point_arg{};
    NearestBuilderSquadRef table_squads[99]{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    NearestBuilderSquadRef bsquads_bs21_ops{};
    NearestBuilderSquadRef bsquads_bs21_table{};
    NearestBuilderSquadRef bsquads_bs21_state{};
    NearestBuilderSquadRef bsquads_bs23_ops{};
    NearestBuilderSquadRef bsquads_bs23_table{};
    NearestBuilderSquadRef bsquads_bs23_state{};
    NearestBuilderSquadRef bsquads_bs25_ops{};
    NearestBuilderSquadRef bsquads_bs25_table{};
    NearestBuilderSquadRef bsquads_bs25_state{};
    NearestBuilderSquadRef bsquads_bs27_ops{};
    NearestBuilderSquadRef bsquads_bs27_table{};
    NearestBuilderSquadRef bsquads_bs27_state{};
    NearestBuilderSquadRef bsquads_bs29_ops{};
    NearestBuilderSquadRef bsquads_bs29_table{};
    NearestBuilderSquadRef bsquads_bs29_state{};
    NearestBuilderSquadRef bsquads_bs31_ops{};
    NearestBuilderSquadRef bsquads_bs31_table{};
    NearestBuilderSquadRef bsquads_bs31_state{};
    NearestBuilderSquadRef bsquads_bs33_ops{};
    NearestBuilderSquadRef bsquads_bs33_table{};
    NearestBuilderSquadRef bsquads_bs33_state{};
    NearestBuilderSquadRef bsquads_bs35_ops{};
    NearestBuilderSquadRef bsquads_bs35_table{};
    NearestBuilderSquadRef bsquads_bs35_state{};
    NearestBuilderSquadRef bsquads_bs37_ops{};
    NearestBuilderSquadRef bsquads_bs37_table{};
    NearestBuilderSquadRef bsquads_bs37_state{};
    NearestBuilderSquadRef bsquads_bs39_ops{};
    NearestBuilderSquadRef bsquads_bs39_table{};
    NearestBuilderSquadRef bsquads_bs39_state{};
    NearestBuilderSquadRef bsquads_bs41_ops{};
    NearestBuilderSquadRef bsquads_bs41_table{};
    NearestBuilderSquadRef bsquads_bs41_state{};
    NearestBuilderSquadRef bsquads_bs43_ops{};
    NearestBuilderSquadRef bsquads_bs43_table{};
    NearestBuilderSquadRef bsquads_bs43_state{};
    NearestBuilderSquadRef bsquads_bs45_ops{};
    NearestBuilderSquadRef bsquads_bs45_table{};
    NearestBuilderSquadRef bsquads_bs45_state{};
    NearestBuilderSquadRef bsquads_bs47_ops{};
    NearestBuilderSquadRef bsquads_bs47_table{};
    NearestBuilderSquadRef bsquads_bs47_state{};
    NearestBuilderSquadRef bsquads_bs49_ops{};
    NearestBuilderSquadRef bsquads_bs49_table{};
    NearestBuilderSquadRef bsquads_bs49_state{};
    int32_t bstates_st21_pair{};
    int32_t bstates_st21_quota{};
    NearestBuilderSquadRef bstates_st21_begin{};
    NearestBuilderSquadRef bstates_st21_end{};
    int32_t bstates_st23_pair{};
    int32_t bstates_st23_quota{};
    NearestBuilderSquadRef bstates_st23_begin{};
    NearestBuilderSquadRef bstates_st23_end{};
    int32_t bstates_st25_pair{};
    int32_t bstates_st25_quota{};
    NearestBuilderSquadRef bstates_st25_begin{};
    NearestBuilderSquadRef bstates_st25_end{};
    int32_t bstates_st27_pair{};
    int32_t bstates_st27_quota{};
    NearestBuilderSquadRef bstates_st27_begin{};
    NearestBuilderSquadRef bstates_st27_end{};
    int32_t bstates_st29_pair{};
    int32_t bstates_st29_quota{};
    NearestBuilderSquadRef bstates_st29_begin{};
    NearestBuilderSquadRef bstates_st29_end{};
    int32_t bstates_st31_pair{};
    int32_t bstates_st31_quota{};
    NearestBuilderSquadRef bstates_st31_begin{};
    NearestBuilderSquadRef bstates_st31_end{};
    int32_t bstates_st33_pair{};
    int32_t bstates_st33_quota{};
    NearestBuilderSquadRef bstates_st33_begin{};
    NearestBuilderSquadRef bstates_st33_end{};
    int32_t bstates_st35_pair{};
    int32_t bstates_st35_quota{};
    NearestBuilderSquadRef bstates_st35_begin{};
    NearestBuilderSquadRef bstates_st35_end{};
    int32_t bstates_st37_pair{};
    int32_t bstates_st37_quota{};
    NearestBuilderSquadRef bstates_st37_begin{};
    NearestBuilderSquadRef bstates_st37_end{};
    int32_t bstates_st39_pair{};
    int32_t bstates_st39_quota{};
    NearestBuilderSquadRef bstates_st39_begin{};
    NearestBuilderSquadRef bstates_st39_end{};
    int32_t bstates_st41_pair{};
    int32_t bstates_st41_quota{};
    NearestBuilderSquadRef bstates_st41_begin{};
    NearestBuilderSquadRef bstates_st41_end{};
    int32_t bstates_st43_pair{};
    int32_t bstates_st43_quota{};
    NearestBuilderSquadRef bstates_st43_begin{};
    NearestBuilderSquadRef bstates_st43_end{};
    int32_t bstates_st45_pair{};
    int32_t bstates_st45_quota{};
    NearestBuilderSquadRef bstates_st45_begin{};
    NearestBuilderSquadRef bstates_st45_end{};
    int32_t bstates_st47_pair{};
    int32_t bstates_st47_quota{};
    NearestBuilderSquadRef bstates_st47_begin{};
    NearestBuilderSquadRef bstates_st47_end{};
    int32_t bstates_st49_pair{};
    int32_t bstates_st49_quota{};
    NearestBuilderSquadRef bstates_st49_begin{};
    NearestBuilderSquadRef bstates_st49_end{};
    uint32_t bops_bo21_pos{};
    uint32_t bops_bo23_pos{};
    uint32_t bops_bo25_pos{};
    uint32_t bops_bo27_pos{};
    uint32_t bops_bo29_pos{};
    uint32_t bops_bo31_pos{};
    uint32_t bops_bo33_pos{};
    uint32_t bops_bo35_pos{};
    uint32_t bops_bo37_pos{};
    uint32_t bops_bo39_pos{};
    uint32_t bops_bo41_pos{};
    uint32_t bops_bo43_pos{};
    uint32_t bops_bo45_pos{};
    uint32_t bops_bo47_pos{};
    uint32_t bops_bo49_pos{};
    int32_t answers_band_x[16]{};
    int32_t answers_band_z[4]{};
    uint32_t seed{};
    NearestBuilderSquadRef game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into nearest_builder_squad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NearestBuilderSquadCase nearest_builder_squad_cases[] = {
    {"nearest_builder_squad 0", {nearest_builder_squad_table, 0}, {nearest_builder_squad_point, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {nearest_builder_squad_bsquads, 420}, {-1, 0}, {nearest_builder_squad_bsquads, 460}, {-1, 0}, {nearest_builder_squad_bsquads, 500}, {-1, 0}, {nearest_builder_squad_bsquads, 540}, {-1, 0}, {nearest_builder_squad_bsquads, 580}, {-1, 0}, {nearest_builder_squad_bsquads, 620}, {-1, 0}, {nearest_builder_squad_bsquads, 660}, {-1, 0}, {nearest_builder_squad_bsquads, 700}, {-1, 0}, {nearest_builder_squad_bsquads, 740}, {-1, 0}, {nearest_builder_squad_bsquads, 780}, {-1, 0}, {nearest_builder_squad_bsquads, 820}, {-1, 0}, {nearest_builder_squad_bsquads, 860}, {-1, 0}, {nearest_builder_squad_bsquads, 900}, {-1, 0}, {nearest_builder_squad_bsquads, 940}, {-1, 0}, {nearest_builder_squad_bsquads, 980}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1173243320, 1298383414, -1813654485, {nearest_builder_squad_bops, 336}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 4116}, {nearest_builder_squad_bops, 368}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 4508}, {nearest_builder_squad_bops, 400}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 4900}, {nearest_builder_squad_bops, 432}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 5292}, {nearest_builder_squad_bops, 464}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 5684}, {nearest_builder_squad_bops, 496}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 6076}, {nearest_builder_squad_bops, 528}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 6468}, {nearest_builder_squad_bops, 560}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 6860}, {nearest_builder_squad_bops, 592}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 7252}, {nearest_builder_squad_bops, 624}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 7644}, {nearest_builder_squad_bops, 656}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 8036}, {nearest_builder_squad_bops, 688}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 8428}, {nearest_builder_squad_bops, 720}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 8820}, {nearest_builder_squad_bops, 752}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 9212}, {nearest_builder_squad_bops, 784}, {nearest_builder_squad_table, 0}, {nearest_builder_squad_bstates, 9604}, 31, 8, {nearest_builder_squad_list, 0}, {nearest_builder_squad_list, 8}, 25, -1, {nearest_builder_squad_list, 8}, {nearest_builder_squad_list, 8}, 37, -1, {nearest_builder_squad_list, 16}, {nearest_builder_squad_list, 24}, 41, 2, {-1, 0}, {nearest_builder_squad_list, 32}, 37, 2, {nearest_builder_squad_list, 32}, {nearest_builder_squad_list, 44}, 41, 4, {nearest_builder_squad_list, 40}, {nearest_builder_squad_list, 48}, 43, 0, {nearest_builder_squad_list, 48}, {nearest_builder_squad_list, 48}, 35, -1, {nearest_builder_squad_list, 56}, {nearest_builder_squad_list, 68}, 37, 8, {nearest_builder_squad_list, 64}, {nearest_builder_squad_list, 64}, 47, 4, {nearest_builder_squad_list, 72}, {nearest_builder_squad_list, 72}, 31, 2, {nearest_builder_squad_list, 80}, {nearest_builder_squad_list, 80}, 29, 0, {nearest_builder_squad_list, 88}, {nearest_builder_squad_list, 90}, 29, 8, {nearest_builder_squad_list, 96}, {nearest_builder_squad_list, 100}, 41, 5, {nearest_builder_squad_list, 104}, {nearest_builder_squad_list, 112}, 33, 2, {nearest_builder_squad_list, 112}, {nearest_builder_squad_list, 112}, 9130768u, 11683344u, 10937872u, 13511440u, 9373200u, 11779856u, 14424848u, 13573136u, 13381392u, 15773200u, 15626256u, 11652880u, 12435984u, 10525712u, 11087888u, {1172981176, 1174029752, 1173374392, 1173374392, 1173439928, 1173308856, 1172719032, 1173243320, 1173112248, 1173308856, 1173112248, 1172719032, 1173308856, 1173439928, 1173177784, 0}, {-1813785557, -1813523413, -1813457877, -1813523413}, 0u, {nearest_builder_squad_game, 0}, 31, false, 0, 0, 7},
};
enum NearestBuilderSquadCalled : uint8_t { nearest_builder_squad_calls_position_21, nearest_builder_squad_calls_position_23, nearest_builder_squad_calls_position_25, nearest_builder_squad_calls_position_27, nearest_builder_squad_calls_position_29, nearest_builder_squad_calls_position_31, nearest_builder_squad_calls_position_33, nearest_builder_squad_calls_position_35, nearest_builder_squad_calls_position_37, nearest_builder_squad_calls_position_39, nearest_builder_squad_calls_position_41, nearest_builder_squad_calls_position_43, nearest_builder_squad_calls_position_45, nearest_builder_squad_calls_position_47, nearest_builder_squad_calls_position_49 };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NearestBuilderSquadCall {
    NearestBuilderSquadCalled called{};
    uint8_t argument_count{};
    NearestBuilderSquadRef arguments[2]{};
    NearestBuilderSquadRef result{};
};
inline constexpr NearestBuilderSquadCall nearest_builder_squad_calls[] = {
    {nearest_builder_squad_calls_position_21, 2, {{nearest_builder_squad_bsquads, 420}, {-2, 0}}, {-1, 1}},
    {nearest_builder_squad_calls_position_25, 2, {{nearest_builder_squad_bsquads, 500}, {-2, 0}}, {-1, 256}},
    {nearest_builder_squad_calls_position_29, 2, {{nearest_builder_squad_bsquads, 580}, {-2, 0}}, {-1, 0}},
    {nearest_builder_squad_calls_position_31, 2, {{nearest_builder_squad_bsquads, 620}, {-2, 0}}, {-1, 1}},
    {nearest_builder_squad_calls_position_35, 2, {{nearest_builder_squad_bsquads, 700}, {-2, 0}}, {-1, 256}},
    {nearest_builder_squad_calls_position_45, 2, {{nearest_builder_squad_bsquads, 900}, {-2, 0}}, {-1, 1}},
    {nearest_builder_squad_calls_position_47, 2, {{nearest_builder_squad_bsquads, 940}, {-2, 0}}, {-1, 43777}},
};
// End of reference cases rsjsqmytmg.
// clang-format on

// clang-format off
// Reference cases, generated: set nzpsxgswxg, 2 cases. Do not edit by hand.
enum NearestBuilderSquadUnderQuotaBuffer : int8_t { nearest_builder_squad_under_quota_squad, nearest_builder_squad_under_quota_ops, nearest_builder_squad_under_quota_table, nearest_builder_squad_under_quota_seat, nearest_builder_squad_under_quota_pool, nearest_builder_squad_under_quota_state, nearest_builder_squad_under_quota_list, nearest_builder_squad_under_quota_units, nearest_builder_squad_under_quota_udef, nearest_builder_squad_under_quota_defs, nearest_builder_squad_under_quota_orders, nearest_builder_squad_under_quota_kinds, nearest_builder_squad_under_quota_weapon, nearest_builder_squad_under_quota_wobj, nearest_builder_squad_under_quota_wvt, nearest_builder_squad_under_quota_weapon3, nearest_builder_squad_under_quota_motion, nearest_builder_squad_under_quota_game, nearest_builder_squad_under_quota_out, nearest_builder_squad_under_quota_point, nearest_builder_squad_under_quota_gathered, nearest_builder_squad_under_quota_selbuf, nearest_builder_squad_under_quota_bsquads, nearest_builder_squad_under_quota_bstates, nearest_builder_squad_under_quota_bops, nearest_builder_squad_under_quota_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NearestBuilderSquadUnderQuotaRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NearestBuilderSquadUnderQuotaCase {
    const char* name{};
    NearestBuilderSquadUnderQuotaRef table_arg{};
    NearestBuilderSquadUnderQuotaRef point_arg{};
    NearestBuilderSquadUnderQuotaRef table_squads[99]{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs21_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs21_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs21_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs23_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs23_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs23_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs25_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs25_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs25_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs27_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs27_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs27_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs29_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs29_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs29_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs31_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs31_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs31_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs33_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs33_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs33_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs35_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs35_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs35_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs37_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs37_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs37_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs39_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs39_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs39_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs41_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs41_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs41_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs43_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs43_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs43_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs45_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs45_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs45_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs47_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs47_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs47_state{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs49_ops{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs49_table{};
    NearestBuilderSquadUnderQuotaRef bsquads_bs49_state{};
    int32_t bstates_st21_pair{};
    int32_t bstates_st21_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st21_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st21_end{};
    int32_t bstates_st23_pair{};
    int32_t bstates_st23_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st23_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st23_end{};
    int32_t bstates_st25_pair{};
    int32_t bstates_st25_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st25_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st25_end{};
    int32_t bstates_st27_pair{};
    int32_t bstates_st27_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st27_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st27_end{};
    int32_t bstates_st29_pair{};
    int32_t bstates_st29_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st29_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st29_end{};
    int32_t bstates_st31_pair{};
    int32_t bstates_st31_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st31_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st31_end{};
    int32_t bstates_st33_pair{};
    int32_t bstates_st33_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st33_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st33_end{};
    int32_t bstates_st35_pair{};
    int32_t bstates_st35_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st35_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st35_end{};
    int32_t bstates_st37_pair{};
    int32_t bstates_st37_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st37_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st37_end{};
    int32_t bstates_st39_pair{};
    int32_t bstates_st39_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st39_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st39_end{};
    int32_t bstates_st41_pair{};
    int32_t bstates_st41_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st41_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st41_end{};
    int32_t bstates_st43_pair{};
    int32_t bstates_st43_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st43_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st43_end{};
    int32_t bstates_st45_pair{};
    int32_t bstates_st45_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st45_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st45_end{};
    int32_t bstates_st47_pair{};
    int32_t bstates_st47_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st47_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st47_end{};
    int32_t bstates_st49_pair{};
    int32_t bstates_st49_quota{};
    NearestBuilderSquadUnderQuotaRef bstates_st49_begin{};
    NearestBuilderSquadUnderQuotaRef bstates_st49_end{};
    uint32_t bops_bo21_pos{};
    uint32_t bops_bo23_pos{};
    uint32_t bops_bo25_pos{};
    uint32_t bops_bo27_pos{};
    uint32_t bops_bo29_pos{};
    uint32_t bops_bo31_pos{};
    uint32_t bops_bo33_pos{};
    uint32_t bops_bo35_pos{};
    uint32_t bops_bo37_pos{};
    uint32_t bops_bo39_pos{};
    uint32_t bops_bo41_pos{};
    uint32_t bops_bo43_pos{};
    uint32_t bops_bo45_pos{};
    uint32_t bops_bo47_pos{};
    uint32_t bops_bo49_pos{};
    int32_t answers_band_x[16]{};
    int32_t answers_band_z[4]{};
    uint32_t seed{};
    NearestBuilderSquadUnderQuotaRef game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into nearest_builder_squad_under_quota_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NearestBuilderSquadUnderQuotaCase nearest_builder_squad_under_quota_cases[] = {
    {"nearest_builder_squad_under_quota 5", {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_point, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 420}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 460}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 500}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 540}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 580}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 620}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 660}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 700}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 740}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 780}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 820}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 860}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 900}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 940}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 980}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 2143520061, -1336590321, -598626006, {nearest_builder_squad_under_quota_bops, 336}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 4116}, {nearest_builder_squad_under_quota_bops, 368}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 4508}, {nearest_builder_squad_under_quota_bops, 400}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 4900}, {nearest_builder_squad_under_quota_bops, 432}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 5292}, {nearest_builder_squad_under_quota_bops, 464}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 5684}, {nearest_builder_squad_under_quota_bops, 496}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 6076}, {nearest_builder_squad_under_quota_bops, 528}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 6468}, {nearest_builder_squad_under_quota_bops, 560}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 6860}, {nearest_builder_squad_under_quota_bops, 592}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 7252}, {nearest_builder_squad_under_quota_bops, 624}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 7644}, {nearest_builder_squad_under_quota_bops, 656}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 8036}, {nearest_builder_squad_under_quota_bops, 688}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 8428}, {nearest_builder_squad_under_quota_bops, 720}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 8820}, {nearest_builder_squad_under_quota_bops, 752}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 9212}, {nearest_builder_squad_under_quota_bops, 784}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 9604}, 35, -1, {-1, 0}, {nearest_builder_squad_under_quota_list, 8}, 23, 6, {nearest_builder_squad_under_quota_list, 8}, {nearest_builder_squad_under_quota_list, 9}, 23, 5, {nearest_builder_squad_under_quota_list, 16}, {nearest_builder_squad_under_quota_list, 18}, 23, 2, {nearest_builder_squad_under_quota_list, 24}, {nearest_builder_squad_under_quota_list, 28}, 45, 1, {nearest_builder_squad_under_quota_list, 32}, {nearest_builder_squad_under_quota_list, 36}, 35, 5, {nearest_builder_squad_under_quota_list, 40}, {nearest_builder_squad_under_quota_list, 52}, 25, 4, {nearest_builder_squad_under_quota_list, 48}, {nearest_builder_squad_under_quota_list, 51}, 23, 4, {nearest_builder_squad_under_quota_list, 56}, {nearest_builder_squad_under_quota_list, 59}, 39, 5, {nearest_builder_squad_under_quota_list, 64}, {nearest_builder_squad_under_quota_list, 67}, 29, -1, {nearest_builder_squad_under_quota_list, 72}, {nearest_builder_squad_under_quota_list, 72}, 29, 4, {nearest_builder_squad_under_quota_list, 80}, {nearest_builder_squad_under_quota_list, 80}, 21, 0, {nearest_builder_squad_under_quota_list, 88}, {nearest_builder_squad_under_quota_list, 92}, 47, 4, {-1, 0}, {nearest_builder_squad_under_quota_list, 104}, 35, 8, {nearest_builder_squad_under_quota_list, 104}, {nearest_builder_squad_under_quota_list, 104}, 43, 8, {nearest_builder_squad_under_quota_list, 112}, {nearest_builder_squad_under_quota_list, 120}, 9130768u, 11683344u, 10937872u, 13511440u, 9373200u, 11779856u, 14424848u, 13573136u, 13381392u, 15773200u, 15626256u, 11652880u, 12435984u, 10525712u, 11087888u, {-1447178179, 183001989, -295192384, -2015629361, -1710615952, 1928151127, -920373415, 2134546290, -1121050134, 1033848242, 1559219774, 1748079229, -1453860738, -461768203, -1964239297, 0}, {-1446908123, 1244099992, 1908140184, -1038312024}, 0u, {nearest_builder_squad_under_quota_game, 0}, 27, false, 0, 0, 3},
    {"nearest_builder_squad_under_quota 15", {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_point, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 420}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 460}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 500}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 540}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 580}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 620}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 660}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 700}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 740}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 780}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 820}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 860}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 900}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 940}, {-1, 0}, {nearest_builder_squad_under_quota_bsquads, 980}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, -28889743, -2075128105, 151117604, {nearest_builder_squad_under_quota_bops, 336}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 4116}, {nearest_builder_squad_under_quota_bops, 368}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 4508}, {nearest_builder_squad_under_quota_bops, 400}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 4900}, {nearest_builder_squad_under_quota_bops, 432}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 5292}, {nearest_builder_squad_under_quota_bops, 464}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 5684}, {nearest_builder_squad_under_quota_bops, 496}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 6076}, {nearest_builder_squad_under_quota_bops, 528}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 6468}, {nearest_builder_squad_under_quota_bops, 560}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 6860}, {nearest_builder_squad_under_quota_bops, 592}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 7252}, {nearest_builder_squad_under_quota_bops, 624}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 7644}, {nearest_builder_squad_under_quota_bops, 656}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 8036}, {nearest_builder_squad_under_quota_bops, 688}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 8428}, {nearest_builder_squad_under_quota_bops, 720}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 8820}, {nearest_builder_squad_under_quota_bops, 752}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 9212}, {nearest_builder_squad_under_quota_bops, 784}, {nearest_builder_squad_under_quota_table, 0}, {nearest_builder_squad_under_quota_bstates, 9604}, 45, 0, {nearest_builder_squad_under_quota_list, 0}, {nearest_builder_squad_under_quota_list, 4}, 37, 2, {nearest_builder_squad_under_quota_list, 8}, {nearest_builder_squad_under_quota_list, 20}, 25, -1, {nearest_builder_squad_under_quota_list, 16}, {nearest_builder_squad_under_quota_list, 24}, 23, 2, {nearest_builder_squad_under_quota_list, 24}, {nearest_builder_squad_under_quota_list, 25}, 41, 8, {nearest_builder_squad_under_quota_list, 32}, {nearest_builder_squad_under_quota_list, 40}, 27, 0, {nearest_builder_squad_under_quota_list, 40}, {nearest_builder_squad_under_quota_list, 48}, 41, 3, {-1, 0}, {-1, 0}, 31, 6, {nearest_builder_squad_under_quota_list, 56}, {nearest_builder_squad_under_quota_list, 57}, 39, 3, {nearest_builder_squad_under_quota_list, 64}, {nearest_builder_squad_under_quota_list, 72}, 25, -1, {nearest_builder_squad_under_quota_list, 72}, {nearest_builder_squad_under_quota_list, 80}, 39, 2, {nearest_builder_squad_under_quota_list, 80}, {nearest_builder_squad_under_quota_list, 84}, 43, 2, {nearest_builder_squad_under_quota_list, 88}, {nearest_builder_squad_under_quota_list, 89}, 29, -1, {nearest_builder_squad_under_quota_list, 96}, {nearest_builder_squad_under_quota_list, 108}, 39, 3, {nearest_builder_squad_under_quota_list, 104}, {nearest_builder_squad_under_quota_list, 112}, 35, 3, {nearest_builder_squad_under_quota_list, 112}, {nearest_builder_squad_under_quota_list, 116}, 9130768u, 11683344u, 10937872u, 13511440u, 9373200u, 11779856u, 14424848u, 13573136u, 13381392u, 15773200u, 15626256u, 11652880u, 12435984u, 10525712u, 11087888u, {1347702562, -1765553560, 743788744, -1840954000, -1627260254, 2091343321, -1245273800, -1126210809, -500763113, -1072106823, 1193057428, -263356733, 1717125156, -1877529920, 162237821, 0}, {707520463, -1754538740, -109146359, 341548846}, 0u, {nearest_builder_squad_under_quota_game, 0}, 0, false, 0, 3, 2},
};
enum NearestBuilderSquadUnderQuotaCalled : uint8_t { nearest_builder_squad_under_quota_calls_position_21, nearest_builder_squad_under_quota_calls_position_23, nearest_builder_squad_under_quota_calls_position_25, nearest_builder_squad_under_quota_calls_position_27, nearest_builder_squad_under_quota_calls_position_29, nearest_builder_squad_under_quota_calls_position_31, nearest_builder_squad_under_quota_calls_position_33, nearest_builder_squad_under_quota_calls_position_35, nearest_builder_squad_under_quota_calls_position_37, nearest_builder_squad_under_quota_calls_position_39, nearest_builder_squad_under_quota_calls_position_41, nearest_builder_squad_under_quota_calls_position_43, nearest_builder_squad_under_quota_calls_position_45, nearest_builder_squad_under_quota_calls_position_47, nearest_builder_squad_under_quota_calls_position_49 };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NearestBuilderSquadUnderQuotaCall {
    NearestBuilderSquadUnderQuotaCalled called{};
    uint8_t argument_count{};
    NearestBuilderSquadUnderQuotaRef arguments[2]{};
    NearestBuilderSquadUnderQuotaRef result{};
};
inline constexpr NearestBuilderSquadUnderQuotaCall nearest_builder_squad_under_quota_calls[] = {
    {nearest_builder_squad_under_quota_calls_position_27, 2, {{nearest_builder_squad_under_quota_bsquads, 540}, {-2, 0}}, {-1, 1}},
    {nearest_builder_squad_under_quota_calls_position_31, 2, {{nearest_builder_squad_under_quota_bsquads, 620}, {-2, 0}}, {-1, 0}},
    {nearest_builder_squad_under_quota_calls_position_49, 2, {{nearest_builder_squad_under_quota_bsquads, 980}, {-2, 0}}, {-1, 43777}},
    {nearest_builder_squad_under_quota_calls_position_29, 2, {{nearest_builder_squad_under_quota_bsquads, 580}, {-2, 0}}, {-1, 256}},
    {nearest_builder_squad_under_quota_calls_position_49, 2, {{nearest_builder_squad_under_quota_bsquads, 980}, {-2, 0}}, {-1, 0}},
};
// End of reference cases nzpsxgswxg.
// clang-format on

// clang-format off
// Reference cases, generated: set mrvtvqqsyt, 7 cases. Do not edit by hand.
enum SimGateBuildingBuildBuffer : int8_t { sim_gate_building_build_squad, sim_gate_building_build_ops, sim_gate_building_build_table, sim_gate_building_build_seat, sim_gate_building_build_pool, sim_gate_building_build_state, sim_gate_building_build_list, sim_gate_building_build_units, sim_gate_building_build_udef, sim_gate_building_build_defs, sim_gate_building_build_orders, sim_gate_building_build_kinds, sim_gate_building_build_weapon, sim_gate_building_build_wobj, sim_gate_building_build_wvt, sim_gate_building_build_weapon3, sim_gate_building_build_motion, sim_gate_building_build_game, sim_gate_building_build_out, sim_gate_building_build_point, sim_gate_building_build_gathered, sim_gate_building_build_selbuf, sim_gate_building_build_bsquads, sim_gate_building_build_bstates, sim_gate_building_build_bops, sim_gate_building_build_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimGateBuildingBuildRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimGateBuildingBuildCase {
    const char* name{};
    SimGateBuildingBuildRef squad_arg{};
    SimGateBuildingBuildRef unit_arg{};
    SimGateBuildingBuildRef squad_ops{};
    SimGateBuildingBuildRef squad_table{};
    SimGateBuildingBuildRef squad_state{};
    uint32_t squad_seat_index{};
    uint32_t ops_pos{};
    SimGateBuildingBuildRef table_seat{};
    uint8_t table_seat_index{};
    uint32_t table_ready{};
    uint16_t seat_unit_limit{};
    SimGateBuildingBuildRef seat_pool{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    SimGateBuildingBuildRef units_u2_node{};
    uint32_t units_u2_flags{};
    uint32_t defs_d0_name[2]{};
    /// Bit pattern.
    uint32_t defs_d0_cost{};
    uint32_t defs_d1_name[2]{};
    /// Bit pattern.
    uint32_t defs_d1_cost{};
    uint32_t defs_d2_name[2]{};
    /// Bit pattern.
    uint32_t defs_d2_cost{};
    uint32_t defs_d3_name[2]{};
    /// Bit pattern.
    uint32_t defs_d3_cost{};
    uint32_t defs_d4_name[2]{};
    /// Bit pattern.
    uint32_t defs_d4_cost{};
    uint32_t defs_d5_name[2]{};
    /// Bit pattern.
    uint32_t defs_d5_cost{};
    uint32_t defs_d6_name[2]{};
    /// Bit pattern.
    uint32_t defs_d6_cost{};
    uint32_t defs_d7_name[2]{};
    /// Bit pattern.
    uint32_t defs_d7_cost{};
    uint8_t orders_o1_kind{};
    SimGateBuildingBuildRef orders_o1_next{};
    uint8_t orders_o2_kind{};
    SimGateBuildingBuildRef orders_o2_next{};
    uint8_t orders_o3_kind{};
    SimGateBuildingBuildRef orders_o3_next{};
    SimGateBuildingBuildRef game_defs{};
    uint8_t answers_id{};
    uint32_t answers_seed{};
    uint32_t seed{};
    SimGateBuildingBuildRef game_ptr{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into sim_gate_building_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SimGateBuildingBuildCase sim_gate_building_build_cases[] = {
    {"gate 0", {sim_gate_building_build_squad, 0}, {sim_gate_building_build_units, 624}, {sim_gate_building_build_ops, 0}, {sim_gate_building_build_table, 0}, {sim_gate_building_build_state, 0}, 3u, 8900624u, {sim_gate_building_build_seat, 0}, 3u, 0u, 30u, {sim_gate_building_build_pool, 0}, 0x3f800000u, {-1, 0}, 16777216u, {1953066581u, 48u}, 0x49742400u, {1953066581u, 49u}, 0x7fc00000u, {1953066581u, 50u}, 0x4447c000u, {1953066581u, 51u}, 0x5368d4a5u, {1953066581u, 52u}, 0x44480000u, {1953066581u, 53u}, 0x4f32d05eu, {1953066581u, 54u}, 0x7fc00000u, {1953066581u, 55u}, 0x7fc00000u, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, {sim_gate_building_build_defs, 0}, 111u, 362101537u, 362101537u, {sim_gate_building_build_game, 0}, false, 0, 0, 2},
    {"gate 3", {sim_gate_building_build_squad, 0}, {sim_gate_building_build_units, 624}, {sim_gate_building_build_ops, 0}, {sim_gate_building_build_table, 0}, {sim_gate_building_build_state, 0}, 3u, 8900624u, {sim_gate_building_build_seat, 0}, 3u, 0u, 30u, {sim_gate_building_build_pool, 0}, 0x00000000u, {sim_gate_building_build_orders, 114}, 16777216u, {1953066581u, 48u}, 0x43fa8000u, {1953066581u, 49u}, 0x7fc00000u, {1953066581u, 50u}, 0x43fa0001u, {1953066581u, 51u}, 0x7fc00000u, {1953066581u, 52u}, 0x44f9ffffu, {1953066581u, 53u}, 0x5368d4a5u, {1953066581u, 54u}, 0x42c80000u, {1953066581u, 55u}, 0x4447c000u, 174u, {sim_gate_building_build_orders, 228}, 66u, {-1, 0}, 0u, {-1, 0}, {sim_gate_building_build_defs, 0}, 66u, 2147483646u, 2147483646u, {sim_gate_building_build_game, 0}, false, 0, 2, 0},
    {"gate 6", {sim_gate_building_build_squad, 0}, {sim_gate_building_build_units, 624}, {sim_gate_building_build_ops, 0}, {sim_gate_building_build_table, 0}, {sim_gate_building_build_state, 0}, 3u, 8900624u, {sim_gate_building_build_seat, 0}, 3u, 0u, 3u, {sim_gate_building_build_pool, 0}, 0x3e99999au, {sim_gate_building_build_orders, 114}, 16777216u, {1953066581u, 48u}, 0x44f9ffffu, {1953066581u, 49u}, 0x5368d4a5u, {1953066581u, 50u}, 0x4447c000u, {1953066581u, 51u}, 0x43fa0001u, {1953066581u, 52u}, 0x42c80000u, {1953066581u, 53u}, 0x43fa0001u, {1953066581u, 54u}, 0x43fa8000u, {1953066581u, 55u}, 0x4f32d05eu, 217u, {sim_gate_building_build_orders, 228}, 47u, {-1, 0}, 0u, {-1, 0}, {sim_gate_building_build_defs, 0}, 46u, 1u, 1u, {sim_gate_building_build_game, 0}, true, 282475249u, 2, 3},
    {"gate 23", {sim_gate_building_build_squad, 0}, {sim_gate_building_build_units, 624}, {sim_gate_building_build_ops, 0}, {sim_gate_building_build_table, 0}, {sim_gate_building_build_state, 0}, 3u, 8900624u, {sim_gate_building_build_seat, 0}, 3u, 0u, 47u, {sim_gate_building_build_pool, 0}, 0x3e6eeeefu, {sim_gate_building_build_orders, 114}, 16777216u, {1953066581u, 48u}, 0x49742400u, {1953066581u, 49u}, 0x43fa0000u, {1953066581u, 50u}, 0x44480000u, {1953066581u, 51u}, 0x44fa0000u, {1953066581u, 52u}, 0x43fa0000u, {1953066581u, 53u}, 0x5368d4a5u, {1953066581u, 54u}, 0x49742400u, {1953066581u, 55u}, 0x43fa0000u, 0u, {sim_gate_building_build_orders, 228}, 151u, {-1, 0}, 0u, {-1, 0}, {sim_gate_building_build_defs, 0}, 99u, 12345u, 12345u, {sim_gate_building_build_game, 0}, true, 1790989824u, 5, 3},
    {"gate 37", {sim_gate_building_build_squad, 0}, {sim_gate_building_build_units, 624}, {sim_gate_building_build_ops, 0}, {sim_gate_building_build_table, 0}, {sim_gate_building_build_state, 0}, 3u, 8900624u, {sim_gate_building_build_seat, 0}, 3u, 0u, 0u, {sim_gate_building_build_pool, 0}, 0x3f333333u, {-1, 0}, 16777216u, {1953066581u, 48u}, 0x44554c00u, {1953066581u, 49u}, 0x7fc00000u, {1953066581u, 50u}, 0x43fa8000u, {1953066581u, 51u}, 0x43fa0000u, {1953066581u, 52u}, 0x44480000u, {1953066581u, 53u}, 0x43fa0001u, {1953066581u, 54u}, 0x44480000u, {1953066581u, 55u}, 0x4f32d05eu, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, {sim_gate_building_build_defs, 0}, 160u, 1u, 1u, {sim_gate_building_build_game, 0}, false, 0, 8, 2},
    {"gate roll equal", {sim_gate_building_build_squad, 0}, {sim_gate_building_build_units, 624}, {sim_gate_building_build_ops, 0}, {sim_gate_building_build_table, 0}, {sim_gate_building_build_state, 0}, 3u, 8900624u, {sim_gate_building_build_seat, 0}, 3u, 0u, 49u, {sim_gate_building_build_pool, 0}, 0x3f000000u, {-1, 0}, 16777216u, {1953066581u, 48u}, 0x49742400u, {1953066581u, 49u}, 0x44480000u, {1953066581u, 50u}, 0x4447c000u, {1953066581u, 51u}, 0x5368d4a5u, {1953066581u, 52u}, 0x44480000u, {1953066581u, 53u}, 0x4f32d05eu, {1953066581u, 54u}, 0x7fc00000u, {1953066581u, 55u}, 0x7fc00000u, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, {sim_gate_building_build_defs, 0}, 111u, 1u, 1u, {sim_gate_building_build_game, 0}, true, 282475249u, 10, 2},
    {"gate cost on a bound's edge", {sim_gate_building_build_squad, 0}, {sim_gate_building_build_units, 624}, {sim_gate_building_build_ops, 0}, {sim_gate_building_build_table, 0}, {sim_gate_building_build_state, 0}, 3u, 8900624u, {sim_gate_building_build_seat, 0}, 3u, 0u, 30u, {sim_gate_building_build_pool, 0}, 0x3f000000u, {-1, 0}, 16777216u, {1953066581u, 48u}, 0x49742400u, {1953066581u, 49u}, 0x4547ffffu, {1953066581u, 50u}, 0x4447c000u, {1953066581u, 51u}, 0x5368d4a5u, {1953066581u, 52u}, 0x44480000u, {1953066581u, 53u}, 0x4f32d05eu, {1953066581u, 54u}, 0x7fc00000u, {1953066581u, 55u}, 0x7fc00000u, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, {sim_gate_building_build_defs, 0}, 111u, 10u, 10u, {sim_gate_building_build_game, 0}, true, 168070u, 12, 2},
};
enum SimGateBuildingBuildCalled : uint8_t { sim_gate_building_build_calls_order_id, sim_gate_building_build_calls_piece, sim_gate_building_build_calls_issue_by_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimGateBuildingBuildCall {
    SimGateBuildingBuildCalled called{};
    uint8_t argument_count{};
    SimGateBuildingBuildRef arguments[3]{};
    SimGateBuildingBuildRef result{};
};
inline constexpr SimGateBuildingBuildCall sim_gate_building_build_calls[] = {
    {sim_gate_building_build_calls_piece, 3, {{-1, 3}, {sim_gate_building_build_units, 624}, {-1, 0}}, {-1, 3}},
    {sim_gate_building_build_calls_issue_by_name, 3, {{sim_gate_building_build_defs, 2060}, {sim_gate_building_build_units, 624}, {-1, 1}}, {-1, 0}},
    {sim_gate_building_build_calls_order_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141631}},
    {sim_gate_building_build_calls_order_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141631}},
    {sim_gate_building_build_calls_piece, 3, {{-1, 3}, {sim_gate_building_build_units, 624}, {-1, 0}}, {-1, 3}},
    {sim_gate_building_build_calls_order_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141631}},
    {sim_gate_building_build_calls_order_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141631}},
    {sim_gate_building_build_calls_piece, 3, {{-1, 3}, {sim_gate_building_build_units, 624}, {-1, 0}}, {-1, 2882338822}},
    {sim_gate_building_build_calls_piece, 3, {{-1, 3}, {sim_gate_building_build_units, 624}, {-1, 0}}, {-1, 3}},
    {sim_gate_building_build_calls_issue_by_name, 3, {{sim_gate_building_build_defs, 2060}, {sim_gate_building_build_units, 624}, {-1, 1}}, {-1, 0}},
    {sim_gate_building_build_calls_piece, 3, {{-1, 3}, {sim_gate_building_build_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_gate_building_build_calls_issue_by_name, 3, {{sim_gate_building_build_defs, 708}, {sim_gate_building_build_units, 624}, {-1, 1}}, {-1, 0}},
    {sim_gate_building_build_calls_piece, 3, {{-1, 3}, {sim_gate_building_build_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_gate_building_build_calls_issue_by_name, 3, {{sim_gate_building_build_defs, 708}, {sim_gate_building_build_units, 624}, {-1, 1}}, {-1, 0}},
};
// End of reference cases mrvtvqqsyt.
// clang-format on

// clang-format off
// Reference cases, generated: set msmzgywtnx, 3 cases. Do not edit by hand.
enum IssueScatteredBuildBuffer : int8_t { issue_scattered_build_squad, issue_scattered_build_ops, issue_scattered_build_table, issue_scattered_build_seat, issue_scattered_build_pool, issue_scattered_build_state, issue_scattered_build_list, issue_scattered_build_units, issue_scattered_build_udef, issue_scattered_build_defs, issue_scattered_build_orders, issue_scattered_build_kinds, issue_scattered_build_weapon, issue_scattered_build_wobj, issue_scattered_build_wvt, issue_scattered_build_weapon3, issue_scattered_build_motion, issue_scattered_build_game, issue_scattered_build_out, issue_scattered_build_point, issue_scattered_build_gathered, issue_scattered_build_selbuf, issue_scattered_build_bsquads, issue_scattered_build_bstates, issue_scattered_build_bops, issue_scattered_build_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IssueScatteredBuildRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IssueScatteredBuildCase {
    const char* name{};
    IssueScatteredBuildRef squad_arg{};
    IssueScatteredBuildRef unit_arg{};
    IssueScatteredBuildRef squad_ops{};
    IssueScatteredBuildRef squad_table{};
    IssueScatteredBuildRef squad_state{};
    uint32_t squad_seat_index{};
    uint32_t ops_pos{};
    IssueScatteredBuildRef table_seat{};
    uint8_t table_seat_index{};
    uint32_t table_ready{};
    uint16_t seat_unit_limit{};
    IssueScatteredBuildRef seat_pool{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t units_u0_type{};
    uint16_t units_u0_slot{};
    IssueScatteredBuildRef units_u0_motion{};
    IssueScatteredBuildRef units_u0_w0{};
    IssueScatteredBuildRef units_u0_w2{};
    IssueScatteredBuildRef units_u0_node{};
    int32_t units_u0_x{};
    int32_t units_u0_y{};
    int32_t units_u0_z{};
    uint32_t units_u0_cell{};
    uint32_t units_u0_foot{};
    IssueScatteredBuildRef units_u0_def{};
    /// Bit pattern.
    uint32_t units_u0_mana{};
    /// Bit pattern.
    uint32_t units_u0_mana_max{};
    /// Bit pattern.
    uint32_t units_u0_level{};
    int16_t units_u0_health{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    IssueScatteredBuildRef units_u1_node{};
    int32_t units_u1_x{};
    int32_t units_u1_y{};
    int32_t units_u1_z{};
    uint8_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    IssueScatteredBuildRef units_u2_node{};
    int32_t units_u2_x{};
    int32_t units_u2_y{};
    int32_t units_u2_z{};
    uint8_t units_u2_activity{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    IssueScatteredBuildRef units_u3_node{};
    int32_t units_u3_x{};
    int32_t units_u3_y{};
    int32_t units_u3_z{};
    uint8_t units_u3_activity{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_type{};
    IssueScatteredBuildRef units_u4_node{};
    int32_t units_u4_x{};
    int32_t units_u4_y{};
    int32_t units_u4_z{};
    uint8_t units_u4_activity{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_type{};
    IssueScatteredBuildRef units_u5_node{};
    int32_t units_u5_x{};
    int32_t units_u5_y{};
    int32_t units_u5_z{};
    uint8_t units_u5_activity{};
    uint32_t units_u5_flags{};
    uint16_t units_u6_type{};
    IssueScatteredBuildRef units_u6_node{};
    int32_t units_u6_x{};
    int32_t units_u6_y{};
    int32_t units_u6_z{};
    uint8_t units_u6_activity{};
    uint32_t units_u6_flags{};
    uint16_t units_u7_type{};
    IssueScatteredBuildRef units_u7_node{};
    int32_t units_u7_x{};
    int32_t units_u7_y{};
    int32_t units_u7_z{};
    uint8_t units_u7_activity{};
    uint32_t units_u7_flags{};
    uint32_t udef_max_damage{};
    int16_t udef_sight{};
    uint16_t udef_build_distance{};
    uint32_t udef_list_b{};
    uint32_t udef_trait{};
    uint32_t udef_cap{};
    int32_t weapon_range{};
    IssueScatteredBuildRef weapon_behavior{};
    IssueScatteredBuildRef wobj_table{};
    uint32_t wvt_query{};
    uint32_t motion_probe{};
    uint32_t game_tick{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    IssueScatteredBuildRef game_defs{};
    uint32_t game_phase_marks{};
    IssueScatteredBuildRef gathered_entries[16]{};
    int32_t answers_pos_x{};
    int32_t answers_pos_y{};
    int32_t answers_pos_z{};
    int32_t answers_q_x{};
    int32_t answers_q_y{};
    int32_t answers_q_z{};
    uint8_t answers_scripts[8]{};
    uint32_t answers_seed{};
    uint32_t seed{};
    IssueScatteredBuildRef game_ptr{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into issue_scattered_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IssueScatteredBuildCase issue_scattered_build_cases[] = {
    {"scatter 0", {issue_scattered_build_squad, 0}, {issue_scattered_build_units, 0}, {issue_scattered_build_ops, 0}, {issue_scattered_build_table, 0}, {issue_scattered_build_state, 0}, 3u, 8900624u, {issue_scattered_build_seat, 0}, 3u, 1131u, 0u, {issue_scattered_build_pool, 0}, 0x00000000u, 1u, 410u, {issue_scattered_build_motion, 0}, {issue_scattered_build_weapon, 0}, {-1, 0}, {-1, 0}, 33423360, 6750208, 13631488, 4225072530u, 65537u, {issue_scattered_build_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 10, 503154712u, 0u, {-1, 0}, 47579136, 2162688, 22347776, 1u, 1468334631u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 300, 100u, 1u, 572846197u, 2752698263u, 400, {issue_scattered_build_wobj, 0}, {issue_scattered_build_wvt, 0}, 4198384u, 0u, 2260u, 1024, 512, {issue_scattered_build_defs, 0}, 1u, {{issue_scattered_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 49676288, 196608, 20512768, 49741824, 0, 20447232, {7u, 7u, 3u, 7u, 3u, 0u, 7u, 0u}, 1865231294u, 1865231294u, {issue_scattered_build_game, 0}, true, 1172096087u, 0, 27},
    {"scatter 19", {issue_scattered_build_squad, 0}, {issue_scattered_build_units, 0}, {issue_scattered_build_ops, 0}, {issue_scattered_build_table, 0}, {issue_scattered_build_state, 0}, 3u, 8900624u, {issue_scattered_build_seat, 0}, 3u, 2619u, 0u, {issue_scattered_build_pool, 0}, 0x00000000u, 1u, 210u, {issue_scattered_build_motion, 0}, {issue_scattered_build_weapon, 0}, {-1, 0}, {-1, 0}, 215875584, 5505024, 18874368, 3725557344u, 65537u, {issue_scattered_build_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, -5, 1235585180u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 1000u, 600, 300u, 1u, 3218347560u, 2491039227u, 200, {issue_scattered_build_wobj, 0}, {issue_scattered_build_wvt, 0}, 4198384u, 20480u, 1391u, 4096, 512, {issue_scattered_build_defs, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 86900736, 262144, 6225920, 86966272, 0, 6160384, {7u, 65u, 0u, 0u, 7u, 3u, 65u, 3u}, 57841168u, 57841168u, {issue_scattered_build_game, 0}, true, 924143023u, 27, 27},
    {"flyer, second script 1", {issue_scattered_build_squad, 0}, {issue_scattered_build_units, 0}, {issue_scattered_build_ops, 0}, {issue_scattered_build_table, 0}, {issue_scattered_build_state, 0}, 3u, 8900624u, {issue_scattered_build_seat, 0}, 3u, 766u, 0u, {issue_scattered_build_pool, 0}, 0x00000000u, 1u, 53u, {issue_scattered_build_motion, 0}, {issue_scattered_build_weapon, 0}, {-1, 0}, {-1, 0}, 137297920, 5242880, 28639232, 1941494160u, 65537u, {issue_scattered_build_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, -5, 4250100941u, 0u, {-1, 0}, 220659712, 1114112, 6553600, 251u, 3143937910u, 0u, {-1, 0}, 220397568, 2031616, 7602176, 0u, 2680097634u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, -5, 16u, 1u, 200825294u, 4176353267u, 200, {issue_scattered_build_wobj, 0}, {issue_scattered_build_wvt, 0}, 4198384u, 0u, 2004u, 4096, 512, {issue_scattered_build_defs, 0}, 0u, {{issue_scattered_build_units, 312}, {issue_scattered_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 222494720, 2949120, 7667712, 222560256, 0, 7602176, {7u, 1u, 7u, 7u, 7u, 7u, 7u, 7u}, 1680448491u, 1680448491u, {issue_scattered_build_game, 0}, true, 1718292137u, 54, 9},
};
enum IssueScatteredBuildCalled : uint8_t { issue_scattered_build_calls_position, issue_scattered_build_calls_query_position, issue_scattered_build_calls_measure, issue_scattered_build_calls_gather, issue_scattered_build_calls_foot, issue_scattered_build_calls_script, issue_scattered_build_calls_queue, issue_scattered_build_calls_free, issue_scattered_build_calls_vec_free, issue_scattered_build_calls_vec_noop, issue_scattered_build_calls_alloc };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IssueScatteredBuildCall {
    IssueScatteredBuildCalled called{};
    uint8_t argument_count{};
    IssueScatteredBuildRef arguments[11]{};
    IssueScatteredBuildRef result{};
};
inline constexpr IssueScatteredBuildCall issue_scattered_build_calls[] = {
    {issue_scattered_build_calls_position, 2, {{issue_scattered_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {issue_scattered_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {issue_scattered_build_calls_position, 2, {{issue_scattered_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 786481}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1245232}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1179697}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1376304}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1245229}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 983084}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 655421}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1245230}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 393268}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1179693}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1703970}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 2031669}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 2031657}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1310773}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1179696}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1441846}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524698}, {-1, 1179708}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 320}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {issue_scattered_build_calls_script, 6, {{-2, 0}, {-1, 2}, {issue_scattered_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {issue_scattered_build_answers, 36}},
    {issue_scattered_build_calls_queue, 11, {{-1, 7}, {-1, 0}, {issue_scattered_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 16}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_free, 1, {{issue_scattered_build_gathered, 0}}, {-1, 0}},
    {issue_scattered_build_calls_position, 2, {{issue_scattered_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {issue_scattered_build_calls_position, 2, {{issue_scattered_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {issue_scattered_build_calls_measure, 2, {{issue_scattered_build_squad, 0}, {-1, 1}}, {-1, 200}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4291428439}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4293918765}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4293787711}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 3866751}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 983106}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4289527888}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 1638522}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 3276901}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4293460109}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4294705269}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4294574206}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4294115459}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4290379834}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4294705288}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 917589}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4292477071}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 262226}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 4294901833}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_foot, 5, {{issue_scattered_build_udef, 0}, {-1, 524498}, {-1, 786496}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1568}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {issue_scattered_build_calls_script, 6, {{-2, 0}, {-1, 2}, {issue_scattered_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {issue_scattered_build_answers, 36}},
    {issue_scattered_build_calls_queue, 11, {{-1, 7}, {-1, 0}, {issue_scattered_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 16}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_free, 1, {{issue_scattered_build_gathered, 0}}, {-1, 0}},
    {issue_scattered_build_calls_position, 2, {{issue_scattered_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {issue_scattered_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {issue_scattered_build_calls_position, 2, {{issue_scattered_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {issue_scattered_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 320}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {issue_scattered_build_calls_script, 6, {{-2, 0}, {-1, 2}, {issue_scattered_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {issue_scattered_build_answers, 36}},
    {issue_scattered_build_calls_queue, 11, {{-1, 7}, {-1, 0}, {issue_scattered_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 16}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_script, 6, {{-2, 0}, {-1, 9}, {issue_scattered_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {issue_scattered_build_answers, 37}},
    {issue_scattered_build_calls_queue, 11, {{issue_scattered_build_units, 1}, {-1, 1}, {issue_scattered_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {issue_scattered_build_calls_free, 1, {{issue_scattered_build_gathered, 0}}, {-1, 0}},
};
// End of reference cases msmzgywtnx.
// clang-format on

// clang-format off
// Reference cases, generated: set zsmsyxnjmv, 18 cases. Do not edit by hand.
enum SimSeekBuildSiteBuffer : int8_t { sim_seek_build_site_squad, sim_seek_build_site_ops, sim_seek_build_site_table, sim_seek_build_site_seat, sim_seek_build_site_pool, sim_seek_build_site_state, sim_seek_build_site_list, sim_seek_build_site_units, sim_seek_build_site_udef, sim_seek_build_site_defs, sim_seek_build_site_orders, sim_seek_build_site_kinds, sim_seek_build_site_weapon, sim_seek_build_site_wobj, sim_seek_build_site_wvt, sim_seek_build_site_weapon3, sim_seek_build_site_motion, sim_seek_build_site_game, sim_seek_build_site_out, sim_seek_build_site_point, sim_seek_build_site_gathered, sim_seek_build_site_selbuf, sim_seek_build_site_bsquads, sim_seek_build_site_bstates, sim_seek_build_site_bops, sim_seek_build_site_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimSeekBuildSiteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimSeekBuildSiteCase {
    const char* name{};
    SimSeekBuildSiteRef squad_arg{};
    SimSeekBuildSiteRef unit_arg{};
    uint32_t commit{};
    SimSeekBuildSiteRef squad_ops{};
    SimSeekBuildSiteRef squad_table{};
    SimSeekBuildSiteRef squad_state{};
    uint32_t squad_seat_index{};
    uint32_t ops_pos{};
    SimSeekBuildSiteRef table_seat{};
    uint8_t table_seat_index{};
    uint32_t table_ready{};
    uint16_t seat_unit_limit{};
    SimSeekBuildSiteRef seat_pool{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t units_u0_type{};
    uint16_t units_u0_slot{};
    SimSeekBuildSiteRef units_u0_motion{};
    SimSeekBuildSiteRef units_u0_w0{};
    SimSeekBuildSiteRef units_u0_w2{};
    SimSeekBuildSiteRef units_u0_node{};
    int32_t units_u0_x{};
    int32_t units_u0_y{};
    int32_t units_u0_z{};
    uint32_t units_u0_cell{};
    uint32_t units_u0_foot{};
    SimSeekBuildSiteRef units_u0_def{};
    /// Bit pattern.
    uint32_t units_u0_mana{};
    /// Bit pattern.
    uint32_t units_u0_mana_max{};
    /// Bit pattern.
    uint32_t units_u0_level{};
    int16_t units_u0_health{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    SimSeekBuildSiteRef units_u1_node{};
    int32_t units_u1_x{};
    int32_t units_u1_y{};
    int32_t units_u1_z{};
    uint8_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    SimSeekBuildSiteRef units_u2_node{};
    int32_t units_u2_x{};
    int32_t units_u2_y{};
    int32_t units_u2_z{};
    uint8_t units_u2_activity{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    SimSeekBuildSiteRef units_u3_node{};
    int32_t units_u3_x{};
    int32_t units_u3_y{};
    int32_t units_u3_z{};
    uint8_t units_u3_activity{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_type{};
    SimSeekBuildSiteRef units_u4_node{};
    int32_t units_u4_x{};
    int32_t units_u4_y{};
    int32_t units_u4_z{};
    uint8_t units_u4_activity{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_type{};
    SimSeekBuildSiteRef units_u5_node{};
    int32_t units_u5_x{};
    int32_t units_u5_y{};
    int32_t units_u5_z{};
    uint8_t units_u5_activity{};
    uint32_t units_u5_flags{};
    uint16_t units_u6_type{};
    SimSeekBuildSiteRef units_u6_node{};
    int32_t units_u6_x{};
    int32_t units_u6_y{};
    int32_t units_u6_z{};
    uint8_t units_u6_activity{};
    uint32_t units_u6_flags{};
    uint16_t units_u7_type{};
    SimSeekBuildSiteRef units_u7_node{};
    int32_t units_u7_x{};
    int32_t units_u7_y{};
    int32_t units_u7_z{};
    uint8_t units_u7_activity{};
    uint32_t units_u7_flags{};
    uint32_t udef_max_damage{};
    int16_t udef_sight{};
    uint16_t udef_build_distance{};
    uint32_t udef_list_b{};
    uint32_t udef_trait{};
    uint32_t udef_cap{};
    uint8_t orders_o1_kind{};
    SimSeekBuildSiteRef orders_o1_target{};
    int32_t orders_o1_x{};
    int32_t orders_o1_z{};
    uint32_t orders_o1_marks{};
    SimSeekBuildSiteRef orders_o1_next{};
    int32_t weapon_range{};
    SimSeekBuildSiteRef weapon_behavior{};
    SimSeekBuildSiteRef wobj_table{};
    uint32_t wvt_query{};
    uint32_t motion_probe{};
    uint32_t game_tick{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    SimSeekBuildSiteRef game_defs{};
    uint32_t game_phase_marks{};
    SimSeekBuildSiteRef gathered_entries[16]{};
    int32_t answers_pos_x{};
    int32_t answers_pos_y{};
    int32_t answers_pos_z{};
    int32_t answers_q_x{};
    int32_t answers_q_y{};
    int32_t answers_q_z{};
    uint8_t answers_scripts[8]{};
    uint32_t answers_seed{};
    uint32_t seed{};
    SimSeekBuildSiteRef game_ptr{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into sim_seek_build_site_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_seek_build_site_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SimSeekBuildSiteCase sim_seek_build_site_cases[] = {
    {"order marks 0", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 0u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 704u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 4u, 323u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {sim_seek_build_site_orders, 114}, 134217728, 4390912, 134217728, 1320624492u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, -5, 2748116403u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, 100, 0u, 1u, 4102705671u, 1681787302u, 1u, {-1, 0}, 0, 0, 0u, {-1, 0}, 400, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 0u, 956u, 4096, 4096, {sim_seek_build_site_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 134217728, 0, 134217728, 261029888, 0, 23396352, {3u, 7u, 7u, 3u, 0u, 3u, 3u, 7u}, 1u, 1u, {sim_seek_build_site_game, 0}, true, 16807u, 0, 0, 0, 0},
    {"order marks 2000", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 0u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 2366u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 6u, 23u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {sim_seek_build_site_orders, 114}, 134217728, 12910592, 134217728, 3368515380u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 30000, 1670144690u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, -5, 0u, 1u, 317351056u, 3484616621u, 1u, {-1, 0}, 0, 0, 8192u, {-1, 0}, 50, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 1u, 536u, 4096, 4096, {sim_seek_build_site_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 134217728, 0, 134217728, 49086464, 0, 22478848, {0u, 7u, 65u, 3u, 7u, 3u, 0u, 0u}, 1u, 1u, {sim_seek_build_site_game, 0}, true, 1115438165u, 0, 0, 0, 10},
    {"first site at once", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 0u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 1213u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 1u, 126u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {-1, 0}, 134217728, 3407872, 134217728, 770245211u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0, 2818052055u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, 600, 100u, 1u, 2079060682u, 2614183367u, 0u, {-1, 0}, 0, 0, 0u, {-1, 0}, 400, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 1u, 2023u, 4096, 4096, {sim_seek_build_site_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 134217728, 0, 134217728, 26738688, 0, 23592960, {7u, 0u, 65u, 0u, 7u, 65u, 7u, 7u}, 868486898u, 868486898u, {sim_seek_build_site_game, 0}, true, 726297834u, 0, 0, 10, 15},
    {"seek 2", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 1884u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 3u, 81u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {-1, 0}, 215154688, 524288, 1769472, 2753343287u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 10, 3340480443u, 0u, {-1, 0}, 161611776, 1966080, 11403264, 251u, 2010835335u, 0u, {-1, 0}, 156958720, 3014656, 6225920, 0u, 1775469127u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, 600, 16u, 1u, 3956308132u, 1058502091u, 0u, {-1, 0}, 0, 0, 0u, {-1, 0}, 0, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 0u, 2173u, 4096, 512, {sim_seek_build_site_defs, 0}, 1u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 157876224, 786432, 8454144, 157941760, 0, 8388608, {3u, 7u, 7u, 7u, 65u, 7u, 0u, 0u}, 841388422u, 841388422u, {sim_seek_build_site_game, 0}, true, 573369356u, 0, 0, 25, 10},
    {"seek 3", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 1876u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 4u, 175u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {sim_seek_build_site_orders, 114}, 11075584, 2490368, 13303808, 3035311381u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 10, 4222987341u, 0u, {-1, 0}, 30343168, 1245184, 24707072, 0u, 3584533133u, 0u, {-1, 0}, 28114944, 3080192, 24641536, 0u, 3850521904u, 0u, {-1, 0}, 29425664, 1507328, 29687808, 1u, 2616396685u, 0u, {-1, 0}, 30539776, 1703936, 28180480, 251u, 1565443080u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 300, 64u, 1u, 1744416879u, 1838546378u, 0u, {sim_seek_build_site_units, 312}, 37486592, 35651584, 8192u, {-1, 0}, 200, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 20480u, 385u, 2048, 512, {sim_seek_build_site_defs, 0}, 0u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {sim_seek_build_site_units, 936}, {sim_seek_build_site_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 27787264, 4718592, 27590656, 27852800, 0, 27525120, {7u, 7u, 3u, 7u, 65u, 3u, 7u, 65u}, 819826435u, 819826435u, {sim_seek_build_site_game, 0}, true, 1514712455u, 0, 0, 35, 22},
    {"seek 11", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 2666u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 5u, 74u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {-1, 0}, 32178176, 8912896, 30408704, 1527690141u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 30000, 1300750579u, 0u, {-1, 0}, 29687808, 1441792, 9895936, 1u, 1495828366u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, 300, 16u, 1u, 3587118330u, 3986193865u, 0u, {-1, 0}, 0, 0, 0u, {-1, 0}, 400, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 1u, 929u, 4096, 512, {sim_seek_build_site_defs, 0}, 0u, {{sim_seek_build_site_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 28508160, 1966080, 13238272, 28573696, 0, 13172736, {65u, 7u, 7u, 3u, 65u, 7u, 0u, 3u}, 1520411973u, 1520411973u, {sim_seek_build_site_game, 0}, true, 765642100u, 0, 0, 57, 18},
    {"seek 17", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 255u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 1800u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 1u, 483u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {-1, 0}, 4849664, 3014656, 24903680, 3024590349u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 10, 2098940793u, 0u, {-1, 0}, 42074112, 2686976, 3407872, 251u, 763924249u, 0u, {-1, 0}, 36765696, 2097152, 3014656, 1u, 2177518448u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4294967295u, -5, 300u, 1u, 233762557u, 4134860713u, 0u, {-1, 0}, 0, 0, 0u, {-1, 0}, 200, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 20480u, 2247u, 1024, 512, {sim_seek_build_site_defs, 0}, 0u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 39124992, 262144, 6225920, 39190528, 0, 6160384, {3u, 65u, 7u, 7u, 7u, 65u, 7u, 0u}, 381140731u, 381140731u, {sim_seek_build_site_game, 0}, true, 722099024u, 0, 9, 75, 21},
    {"seek 22", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1962167025u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 1728u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 3u, 39u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {-1, 0}, 74186752, 7798784, 25100288, 2432176065u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, -5, 728566176u, 0u, {-1, 0}, 89194496, 1900544, 14614528, 0u, 3992110321u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 13414u, 600, 100u, 1u, 3301769264u, 2896142307u, 0u, {-1, 0}, 0, 0, 0u, {-1, 0}, 0, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 0u, 2483u, 2048, 512, {sim_seek_build_site_defs, 0}, 0u, {{sim_seek_build_site_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 92995584, 2490368, 12386304, 93061120, 0, 12320768, {7u, 7u, 3u, 7u, 7u, 7u, 7u, 7u}, 244793242u, 244793242u, {sim_seek_build_site_game, 0}, true, 1319717257u, 9, 3, 96, 19},
    {"seek 24", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 256u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 2460u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 2u, 237u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {-1, 0}, 15466496, 5242880, 19726336, 278004482u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0, 4087556676u, 0u, {-1, 0}, 11599872, 1900544, 20316160, 0u, 1665657645u, 0u, {-1, 0}, 10027008, 851968, 20512768, 0u, 3205761195u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4294967295u, 300, 300u, 1u, 2863491255u, 3480776681u, 0u, {-1, 0}, 0, 0, 0u, {-1, 0}, 400, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 0u, 2391u, 1024, 512, {sim_seek_build_site_defs, 0}, 0u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 8650752, 589824, 19202048, 8716288, 0, 19136512, {7u, 3u, 0u, 3u, 3u, 7u, 3u, 0u}, 788291329u, 788291329u, {sim_seek_build_site_game, 0}, true, 2120272819u, 12, 0, 115, 8},
    {"seek 33", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 255u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 164u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 6u, 419u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {-1, 0}, 26542080, 12058624, 15138816, 1823456283u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0, 3386633635u, 0u, {-1, 0}, 20119552, 131072, 14548992, 0u, 1374619567u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4294967295u, -5, 16u, 1u, 3084582595u, 2785589168u, 0u, {-1, 0}, 0, 0, 0u, {-1, 0}, 0, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 20480u, 633u, 1024, 512, {sim_seek_build_site_defs, 0}, 0u, {{sim_seek_build_site_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 20774912, 5570560, 12255232, 20840448, 0, 12189696, {7u, 3u, 7u, 7u, 3u, 7u, 65u, 7u}, 1984729098u, 1984729098u, {sim_seek_build_site_game, 0}, true, 1784003180u, 12, 0, 123, 14},
    {"seek 37", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 1595u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 6u, 441u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {sim_seek_build_site_orders, 114}, 61931520, 4849664, 8912896, 1485314470u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 200, 155762706u, 0u, {-1, 0}, 80412672, 2555904, 22937600, 4u, 1475986708u, 0u, {-1, 0}, 81788928, 1769472, 23134208, 0u, 424576777u, 0u, {-1, 0}, 79888384, 1441792, 27918336, 251u, 2347732268u, 0u, {-1, 0}, 85852160, 983040, 24903680, 0u, 3642461063u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 100u, 100, 16u, 1u, 1719460296u, 2017939341u, 0u, {sim_seek_build_site_units, 624}, 79233024, 13697024, 0u, {-1, 0}, 400, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 0u, 1849u, 2048, 512, {sim_seek_build_site_defs, 0}, 0u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {sim_seek_build_site_units, 936}, {sim_seek_build_site_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 82509824, 6488064, 24903680, 82575360, 0, 24838144, {7u, 0u, 65u, 7u, 7u, 7u, 7u, 65u}, 1026357835u, 1026357835u, {sim_seek_build_site_game, 0}, true, 1407480141u, 12, 18, 137, 19},
    {"seek armed 3", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 2535u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 5u, 403u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {sim_seek_build_site_orders, 114}, 61341696, 4915200, 22478848, 2367610804u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 1000, 1236536765u, 0u, {-1, 0}, 109445120, 1835008, 18153472, 0u, 559582043u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 1000u, -5, 100u, 1u, 1643737090u, 160612802u, 0u, {sim_seek_build_site_units, 312}, 104529920, 10485760, 0u, {-1, 0}, 400, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 0u, 1127u, 4096, 512, {sim_seek_build_site_defs, 0}, 0u, {{sim_seek_build_site_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 112984064, 3473408, 20250624, 113049600, 0, 20185088, {65u, 65u, 0u, 3u, 0u, 0u, 3u, 7u}, 1804331487u, 1804331487u, {sim_seek_build_site_game, 0}, true, 782722722u, 30, 0, 156, 8},
    {"seek armed 5", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 611u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 2u, 411u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {-1, 0}, 25886720, 10354688, 19988480, 14984505u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, -5, 2380720738u, 0u, {-1, 0}, 110100480, 1507328, 23199744, 0u, 1464600151u, 0u, {-1, 0}, 110362624, 2424832, 21626880, 0u, 3574473130u, 0u, {-1, 0}, 109445120, 131072, 24117248, 251u, 2202053554u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 100u, 600, 300u, 1u, 2807535050u, 2361859529u, 0u, {-1, 0}, 0, 0, 0u, {-1, 0}, 0, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 1u, 927u, 2048, 512, {sim_seek_build_site_defs, 0}, 1u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {sim_seek_build_site_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 109903872, 0, 21299200, 109969408, 0, 21233664, {0u, 3u, 7u, 7u, 3u, 7u, 3u, 7u}, 1650540303u, 1650540303u, {sim_seek_build_site_game, 0}, true, 519411u, 30, 3, 164, 21},
    {"aimed at a selected unit 0", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 441u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 4u, 357u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {sim_seek_build_site_orders, 114}, 110755840, 8126464, 11927552, 1059091202u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 1000, 2906539179u, 0u, {-1, 0}, 64487424, 196608, 26607616, 0u, 16777217u, 0u, {-1, 0}, 66781184, 2490368, 24248320, 0u, 16777217u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 1000u, 600, 300u, 1u, 4221645317u, 232886241u, 1u, {sim_seek_build_site_units, 312}, 64684032, 26607616, 512u, {-1, 0}, 400, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 20480u, 2613u, 4096, 512, {sim_seek_build_site_defs, 0}, 0u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 63569920, 851968, 23330816, 63635456, 0, 23265280, {3u, 0u, 7u, 0u, 3u, 0u, 7u, 7u}, 1u, 1u, {sim_seek_build_site_game, 0}, true, 16807u, 33, 9, 185, 14},
    {"aimed at a point near one 2", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 524u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 4u, 198u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {sim_seek_build_site_orders, 114}, 226951168, 4325376, 17956864, 1887214061u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 1000, 2608400864u, 0u, {-1, 0}, 134742016, 1703936, 15794176, 0u, 16777217u, 0u, {-1, 0}, 134807552, 3080192, 16449536, 0u, 16777217u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, 100, 0u, 1u, 1871820421u, 775698351u, 1u, {sim_seek_build_site_units, 312}, 134938624, 15794176, 1024u, {-1, 0}, 200, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 20480u, 679u, 4096, 512, {sim_seek_build_site_defs, 0}, 1u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 137625600, 5963776, 17694720, 137691136, 0, 17629184, {65u, 7u, 3u, 3u, 3u, 3u, 0u, 7u}, 15u, 15u, {sim_seek_build_site_game, 0}, true, 252105u, 42, 9, 199, 14},
    {"aimed at a unit, not selected 2", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 2650u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 2u, 268u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {sim_seek_build_site_orders, 114}, 65208320, 10223616, 10289152, 2345409194u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 30000, 2903805511u, 0u, {-1, 0}, 122880000, 786432, 27656192, 0u, 16777217u, 0u, {-1, 0}, 119341056, 1441792, 22609920, 0u, 16777217u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 100u, 600, 100u, 1u, 345801327u, 3508732386u, 1u, {sim_seek_build_site_units, 1560}, 123076608, 27656192, 512u, {-1, 0}, 0, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 0u, 1976u, 2048, 512, {sim_seek_build_site_defs, 0}, 1u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 120520704, 3080192, 26214400, 120586240, 0, 26148864, {0u, 65u, 0u, 7u, 65u, 7u, 3u, 65u}, 15u, 15u, {sim_seek_build_site_game, 0}, true, 515375358u, 51, 9, 213, 23},
    {"selected, every cell refused", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 2535u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 5u, 143u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {-1, 0}, 51380224, 2359296, 25362432, 2251353664u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, -5, 2612527562u, 0u, {-1, 0}, 1507328, 2031616, 6422528, 0u, 16777217u, 0u, {-1, 0}, 8454144, 2359296, 5505024, 0u, 16777217u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 0, 64u, 1u, 1277342937u, 1315395582u, 0u, {-1, 0}, 0, 0, 0u, {-1, 0}, 50, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 0u, 1218u, 1024, 512, {sim_seek_build_site_defs, 0}, 1u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 4849664, 196608, 7143424, 4915200, 0, 7077888, {0u, 3u, 7u, 0u, 7u, 65u, 7u, 7u}, 1131142683u, 1131142683u, {sim_seek_build_site_game, 0}, true, 1699824355u, 60, 9, 236, 37},
    {"selected, every cell refused, hurried", {sim_seek_build_site_squad, 0}, {sim_seek_build_site_units, 0}, 1u, {sim_seek_build_site_ops, 0}, {sim_seek_build_site_table, 0}, {sim_seek_build_site_state, 0}, 3u, 8900624u, {sim_seek_build_site_seat, 0}, 3u, 1943u, 0u, {sim_seek_build_site_pool, 0}, 0x00000000u, 7u, 214u, {sim_seek_build_site_motion, 0}, {sim_seek_build_site_weapon, 0}, {-1, 0}, {sim_seek_build_site_orders, 114}, 256507904, 11468800, 5177344, 405435579u, 65537u, {sim_seek_build_site_udef, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 30000, 3718997567u, 0u, {-1, 0}, 74383360, 1900544, 14090240, 0u, 16777217u, 0u, {-1, 0}, 71696384, 1769472, 14548992, 0u, 16777217u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4294967295u, -5, 64u, 1u, 3758638185u, 1633287639u, 1u, {-1, 0}, 0, 0, 0u, {-1, 0}, 400, {sim_seek_build_site_wobj, 0}, {sim_seek_build_site_wvt, 0}, 4198384u, 1u, 2458u, 4096, 512, {sim_seek_build_site_defs, 0}, 1u, {{sim_seek_build_site_units, 312}, {sim_seek_build_site_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 73334784, 1310720, 11272192, 73400320, 0, 11206656, {65u, 7u, 7u, 3u, 7u, 7u, 7u, 7u}, 883462584u, 883462584u, {sim_seek_build_site_game, 0}, true, 673055253u, 69, 9, 273, 33},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SimSeekBuildSiteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SimSeekBuildSiteChange sim_seek_build_site_changes[] = {
    {sim_seek_build_site_selbuf, 0, 0x38},
    {sim_seek_build_site_selbuf, 1, 0x1b},
    {sim_seek_build_site_selbuf, 3, 0x38},
    {sim_seek_build_site_selbuf, 128, 0x38},
    {sim_seek_build_site_selbuf, 129, 0x1b},
    {sim_seek_build_site_selbuf, 131, 0x38},
    {sim_seek_build_site_selbuf, 132, 0x70},
    {sim_seek_build_site_selbuf, 133, 0x1c},
    {sim_seek_build_site_selbuf, 135, 0x38},
    {sim_seek_build_site_selbuf, 0, 0x38},
    {sim_seek_build_site_selbuf, 1, 0x1b},
    {sim_seek_build_site_selbuf, 3, 0x38},
    {sim_seek_build_site_selbuf, 0, 0x70},
    {sim_seek_build_site_selbuf, 1, 0x1c},
    {sim_seek_build_site_selbuf, 3, 0x38},
    {sim_seek_build_site_selbuf, 128, 0x70},
    {sim_seek_build_site_selbuf, 129, 0x1c},
    {sim_seek_build_site_selbuf, 131, 0x38},
    {sim_seek_build_site_selbuf, 132, 0xa8},
    {sim_seek_build_site_selbuf, 133, 0x1d},
    {sim_seek_build_site_selbuf, 135, 0x38},
    {sim_seek_build_site_selbuf, 256, 0x70},
    {sim_seek_build_site_selbuf, 257, 0x1c},
    {sim_seek_build_site_selbuf, 259, 0x38},
    {sim_seek_build_site_selbuf, 260, 0xa8},
    {sim_seek_build_site_selbuf, 261, 0x1d},
    {sim_seek_build_site_selbuf, 263, 0x38},
    {sim_seek_build_site_selbuf, 264, 0xe0},
    {sim_seek_build_site_selbuf, 265, 0x1e},
    {sim_seek_build_site_selbuf, 267, 0x38},
    {sim_seek_build_site_selbuf, 0, 0x38},
    {sim_seek_build_site_selbuf, 1, 0x1b},
    {sim_seek_build_site_selbuf, 3, 0x38},
    {sim_seek_build_site_selbuf, 0, 0x38},
    {sim_seek_build_site_selbuf, 1, 0x1b},
    {sim_seek_build_site_selbuf, 3, 0x38},
    {sim_seek_build_site_selbuf, 128, 0x38},
    {sim_seek_build_site_selbuf, 129, 0x1b},
    {sim_seek_build_site_selbuf, 131, 0x38},
    {sim_seek_build_site_selbuf, 132, 0x70},
    {sim_seek_build_site_selbuf, 133, 0x1c},
    {sim_seek_build_site_selbuf, 135, 0x38},
    {sim_seek_build_site_selbuf, 0, 0x38},
    {sim_seek_build_site_selbuf, 1, 0x1b},
    {sim_seek_build_site_selbuf, 3, 0x38},
    {sim_seek_build_site_selbuf, 128, 0x38},
    {sim_seek_build_site_selbuf, 129, 0x1b},
    {sim_seek_build_site_selbuf, 131, 0x38},
    {sim_seek_build_site_selbuf, 132, 0x70},
    {sim_seek_build_site_selbuf, 133, 0x1c},
    {sim_seek_build_site_selbuf, 135, 0x38},
    {sim_seek_build_site_selbuf, 0, 0x38},
    {sim_seek_build_site_selbuf, 1, 0x1b},
    {sim_seek_build_site_selbuf, 3, 0x38},
    {sim_seek_build_site_selbuf, 128, 0x38},
    {sim_seek_build_site_selbuf, 129, 0x1b},
    {sim_seek_build_site_selbuf, 131, 0x38},
    {sim_seek_build_site_selbuf, 132, 0x70},
    {sim_seek_build_site_selbuf, 133, 0x1c},
    {sim_seek_build_site_selbuf, 135, 0x38},
    {sim_seek_build_site_selbuf, 0, 0x38},
    {sim_seek_build_site_selbuf, 1, 0x1b},
    {sim_seek_build_site_selbuf, 3, 0x38},
    {sim_seek_build_site_selbuf, 128, 0x38},
    {sim_seek_build_site_selbuf, 129, 0x1b},
    {sim_seek_build_site_selbuf, 131, 0x38},
    {sim_seek_build_site_selbuf, 132, 0x70},
    {sim_seek_build_site_selbuf, 133, 0x1c},
    {sim_seek_build_site_selbuf, 135, 0x38},
    {sim_seek_build_site_selbuf, 0, 0x38},
    {sim_seek_build_site_selbuf, 1, 0x1b},
    {sim_seek_build_site_selbuf, 3, 0x38},
    {sim_seek_build_site_selbuf, 128, 0x38},
    {sim_seek_build_site_selbuf, 129, 0x1b},
    {sim_seek_build_site_selbuf, 131, 0x38},
    {sim_seek_build_site_selbuf, 132, 0x70},
    {sim_seek_build_site_selbuf, 133, 0x1c},
    {sim_seek_build_site_selbuf, 135, 0x38},
};
enum SimSeekBuildSiteCalled : uint8_t { sim_seek_build_site_calls_position, sim_seek_build_site_calls_query_position, sim_seek_build_site_calls_measure, sim_seek_build_site_calls_gather, sim_seek_build_site_calls_foot, sim_seek_build_site_calls_script, sim_seek_build_site_calls_queue, sim_seek_build_site_calls_free, sim_seek_build_site_calls_vec_free, sim_seek_build_site_calls_vec_noop, sim_seek_build_site_calls_alloc, sim_seek_build_site_calls_behavior, sim_seek_build_site_calls_reach };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimSeekBuildSiteCall {
    SimSeekBuildSiteCalled called{};
    uint8_t argument_count{};
    SimSeekBuildSiteRef arguments[11]{};
    SimSeekBuildSiteRef result{};
};
inline constexpr SimSeekBuildSiteCall sim_seek_build_site_calls[] = {
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524311}, {-1, 8454275}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524311}, {-1, 7864457}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524311}, {-1, 7012433}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524311}, {-1, 8126557}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 36}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 37}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 1}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-1, 10813591}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-1, 9961585}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-1, 9699443}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-1, 9044076}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-1, 9764985}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-1, 7995552}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-3, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524414}, {-1, 9764981}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 36}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 37}},
    {sim_seek_build_site_calls_queue, 11, {{sim_seek_build_site_units, 3}, {-1, 0}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 320}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 38}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 460}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 624}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 936}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 1248}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_noop, 3, {{-2, 0}, {sim_seek_build_site_gathered, 0}, {sim_seek_build_site_gathered, 16}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_gathered, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524463}, {-1, 2031643}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524463}, {-1, 2031636}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524463}, {-1, 1966115}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 36}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 37}},
    {sim_seek_build_site_calls_queue, 11, {{sim_seek_build_site_units, 7}, {-1, 0}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 160}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 38}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 3}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 0}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1520}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_vec_noop, 3, {{-2, 0}, {sim_seek_build_site_gathered, 0}, {sim_seek_build_site_gathered, 4}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_gathered, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524362}, {-1, 1179664}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524362}, {-1, 1966094}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524362}, {-1, 327680}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524362}, {-1, 262228}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 36}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 37}},
    {sim_seek_build_site_calls_queue, 11, {{sim_seek_build_site_units, 65}, {-1, 0}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 1120}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 38}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 1000}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 705}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 312}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 4}}, {sim_seek_build_site_selbuf, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 624}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 8}}, {sim_seek_build_site_selbuf, 128}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_noop, 3, {{-2, 0}, {sim_seek_build_site_gathered, 0}, {sim_seek_build_site_gathered, 8}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_gathered, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 36}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 37}},
    {sim_seek_build_site_calls_queue, 11, {{sim_seek_build_site_units, 3}, {-1, 0}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 505}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 65}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 38}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 128}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 1000}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 2360}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 256}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 312}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 4}}, {sim_seek_build_site_selbuf, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_noop, 3, {{-2, 0}, {sim_seek_build_site_gathered, 0}, {sim_seek_build_site_gathered, 4}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_gathered, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524327}, {-1, 852053}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524327}, {-1, 1048645}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 36}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 37}},
    {sim_seek_build_site_calls_queue, 11, {{sim_seek_build_site_units, 7}, {-1, 0}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 1760}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 38}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 3}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 25}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 36}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 37}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 3}, {-1, 0}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 38}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 160}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 256}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 312}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_noop, 3, {{-2, 0}, {sim_seek_build_site_gathered, 0}, {sim_seek_build_site_gathered, 4}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_gathered, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 36}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 37}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 3}, {-1, 0}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 38}},
    {sim_seek_build_site_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 400}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1520}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 624}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 4}}, {sim_seek_build_site_selbuf, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 936}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 8}}, {sim_seek_build_site_selbuf, 128}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 1248}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 16}}, {sim_seek_build_site_selbuf, 256}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 128}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_noop, 3, {{-2, 0}, {sim_seek_build_site_gathered, 0}, {sim_seek_build_site_gathered, 16}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_gathered, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 256}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 100}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1520}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 256}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 312}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_free, 1, {{-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 1000}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 2360}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 256}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 312}}, {-1, 5}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 4}}, {sim_seek_build_site_selbuf, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_noop, 3, {{-2, 0}, {sim_seek_build_site_gathered, 0}, {sim_seek_build_site_gathered, 12}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_gathered, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524699}, {-1, 1441897}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524699}, {-1, 1441897}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524699}, {-1, 1441897}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524699}, {-1, 1441897}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524699}, {-1, 1441897}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524699}, {-1, 1441897}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524699}, {-1, 1441897}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524699}, {-1, 1441897}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524699}, {-1, 1441897}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524699}, {-1, 262241}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 920}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 312}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 4}}, {sim_seek_build_site_selbuf, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 624}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 8}}, {sim_seek_build_site_selbuf, 128}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_free, 1, {{-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 128}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 400}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1320}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 312}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 4}}, {sim_seek_build_site_selbuf, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 624}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 8}}, {sim_seek_build_site_selbuf, 128}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_free, 1, {{-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 128}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 920}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 312}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 4}}, {sim_seek_build_site_selbuf, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 624}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 8}}, {sim_seek_build_site_selbuf, 128}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_noop, 3, {{-2, 0}, {sim_seek_build_site_gathered, 0}, {sim_seek_build_site_gathered, 8}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_gathered, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524556}, {-1, 1704053}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524556}, {-1, 1966198}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524556}, {-1, 1310836}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524556}, {-1, 1769578}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524556}, {-1, 1048689}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524556}, {-1, 852082}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 36}},
    {sim_seek_build_site_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_seek_build_site_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_seek_build_site_answers, 37}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 128}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 370}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 312}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 4}}, {sim_seek_build_site_selbuf, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 624}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 8}}, {sim_seek_build_site_selbuf, 128}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_noop, 3, {{-2, 0}, {sim_seek_build_site_gathered, 0}, {sim_seek_build_site_gathered, 8}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_gathered, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 524289}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 458761}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 458752}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 196614}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 196611}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 196610}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 393217}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 196608}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 393225}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 196614}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 327682}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 458752}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 524288}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 327685}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 393217}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 262145}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 327688}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 131089}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 327702}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 524312}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 393227}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524431}, {-1, 1179668}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 128}}, {-1, 0}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_position, 2, {{sim_seek_build_site_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_seek_build_site_calls_measure, 2, {{sim_seek_build_site_squad, 0}, {-1, 1}}, {-1, 1000}},
    {sim_seek_build_site_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1107}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 312}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 4}}, {sim_seek_build_site_selbuf, 0}},
    {sim_seek_build_site_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_behavior, 1, {{sim_seek_build_site_wobj, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_reach, 2, {{sim_seek_build_site_weapon, 0}, {sim_seek_build_site_units, 624}}, {-1, 1}},
    {sim_seek_build_site_calls_alloc, 1, {{-1, 8}}, {sim_seek_build_site_selbuf, 128}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_vec_noop, 3, {{-2, 0}, {sim_seek_build_site_gathered, 0}, {sim_seek_build_site_gathered, 8}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_gathered, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 1900618}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 1900618}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 1572942}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 327745}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 917572}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 983105}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 589885}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 655429}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 89}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 1310779}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 983110}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 524355}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 2031692}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 1114172}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 852036}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 1769552}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 917571}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_foot, 5, {{sim_seek_build_site_udef, 0}, {-1, 524502}, {-1, 786496}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_seek_build_site_calls_free, 1, {{sim_seek_build_site_selbuf, 128}}, {-1, 0}},
};
// End of reference cases zsmsyxnjmv.
// clang-format on

// clang-format off
// Reference cases, generated: set swsjzmxgjz, 32 cases. Do not edit by hand.
enum SimIssueBuildingBuildBuffer : int8_t { sim_issue_building_build_squad, sim_issue_building_build_ops, sim_issue_building_build_table, sim_issue_building_build_seat, sim_issue_building_build_pool, sim_issue_building_build_state, sim_issue_building_build_list, sim_issue_building_build_units, sim_issue_building_build_udef, sim_issue_building_build_defs, sim_issue_building_build_orders, sim_issue_building_build_kinds, sim_issue_building_build_weapon, sim_issue_building_build_wobj, sim_issue_building_build_wvt, sim_issue_building_build_weapon3, sim_issue_building_build_motion, sim_issue_building_build_game, sim_issue_building_build_out, sim_issue_building_build_point, sim_issue_building_build_gathered, sim_issue_building_build_selbuf, sim_issue_building_build_bsquads, sim_issue_building_build_bstates, sim_issue_building_build_bops, sim_issue_building_build_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimIssueBuildingBuildRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimIssueBuildingBuildCase {
    const char* name{};
    SimIssueBuildingBuildRef squad_arg{};
    SimIssueBuildingBuildRef unit_arg{};
    uint32_t commit{};
    SimIssueBuildingBuildRef squad_ops{};
    SimIssueBuildingBuildRef squad_table{};
    SimIssueBuildingBuildRef squad_state{};
    uint32_t squad_seat_index{};
    uint32_t ops_pos{};
    SimIssueBuildingBuildRef table_seat{};
    uint8_t table_seat_index{};
    uint32_t table_ready{};
    uint16_t seat_unit_limit{};
    SimIssueBuildingBuildRef seat_pool{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    int32_t state_values[8]{};
    SimIssueBuildingBuildRef state_begin{};
    SimIssueBuildingBuildRef state_end{};
    SimIssueBuildingBuildRef list_entries[16]{};
    uint16_t units_u0_type{};
    uint16_t units_u0_slot{};
    SimIssueBuildingBuildRef units_u0_motion{};
    SimIssueBuildingBuildRef units_u0_w0{};
    SimIssueBuildingBuildRef units_u0_w2{};
    SimIssueBuildingBuildRef units_u0_node{};
    int32_t units_u0_x{};
    int32_t units_u0_y{};
    int32_t units_u0_z{};
    uint32_t units_u0_cell{};
    uint32_t units_u0_foot{};
    SimIssueBuildingBuildRef units_u0_def{};
    /// Bit pattern.
    uint32_t units_u0_mana{};
    /// Bit pattern.
    uint32_t units_u0_mana_max{};
    /// Bit pattern.
    uint32_t units_u0_level{};
    int16_t units_u0_health{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    SimIssueBuildingBuildRef units_u1_node{};
    int32_t units_u1_x{};
    int32_t units_u1_y{};
    int32_t units_u1_z{};
    uint8_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    SimIssueBuildingBuildRef units_u2_node{};
    int32_t units_u2_x{};
    int32_t units_u2_y{};
    int32_t units_u2_z{};
    uint8_t units_u2_activity{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    SimIssueBuildingBuildRef units_u3_node{};
    int32_t units_u3_x{};
    int32_t units_u3_y{};
    int32_t units_u3_z{};
    uint8_t units_u3_activity{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_type{};
    SimIssueBuildingBuildRef units_u4_node{};
    int32_t units_u4_x{};
    int32_t units_u4_y{};
    int32_t units_u4_z{};
    uint8_t units_u4_activity{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_type{};
    SimIssueBuildingBuildRef units_u5_node{};
    int32_t units_u5_x{};
    int32_t units_u5_y{};
    int32_t units_u5_z{};
    uint8_t units_u5_activity{};
    uint32_t units_u5_flags{};
    uint16_t units_u6_type{};
    SimIssueBuildingBuildRef units_u6_node{};
    int32_t units_u6_x{};
    int32_t units_u6_y{};
    int32_t units_u6_z{};
    uint8_t units_u6_activity{};
    uint32_t units_u6_flags{};
    uint16_t units_u7_type{};
    SimIssueBuildingBuildRef units_u7_node{};
    int32_t units_u7_x{};
    int32_t units_u7_y{};
    int32_t units_u7_z{};
    uint8_t units_u7_activity{};
    uint32_t units_u7_flags{};
    uint32_t udef_max_damage{};
    int16_t udef_sight{};
    uint16_t udef_build_distance{};
    uint32_t udef_list_b{};
    uint32_t udef_trait{};
    uint32_t udef_cap{};
    int16_t defs_d0_fx{};
    int16_t defs_d0_fz{};
    int32_t defs_d0_list_a{};
    uint8_t defs_d0_bmcode{};
    uint32_t defs_d0_trait{};
    uint32_t defs_d0_cap{};
    int16_t defs_d1_fx{};
    int16_t defs_d1_fz{};
    int32_t defs_d1_list_a{};
    uint8_t defs_d1_bmcode{};
    uint32_t defs_d1_trait{};
    uint32_t defs_d1_cap{};
    int16_t defs_d2_fx{};
    int16_t defs_d2_fz{};
    int32_t defs_d2_list_a{};
    uint8_t defs_d2_bmcode{};
    uint32_t defs_d2_trait{};
    uint32_t defs_d2_cap{};
    int16_t defs_d3_fx{};
    int16_t defs_d3_fz{};
    int32_t defs_d3_list_a{};
    uint8_t defs_d3_bmcode{};
    uint32_t defs_d3_trait{};
    uint32_t defs_d3_cap{};
    int16_t defs_d4_fx{};
    int16_t defs_d4_fz{};
    int32_t defs_d4_list_a{};
    uint8_t defs_d4_bmcode{};
    uint32_t defs_d4_trait{};
    uint32_t defs_d4_cap{};
    int16_t defs_d5_fx{};
    int16_t defs_d5_fz{};
    int32_t defs_d5_list_a{};
    uint8_t defs_d5_bmcode{};
    uint32_t defs_d5_trait{};
    uint32_t defs_d5_cap{};
    int16_t defs_d6_fx{};
    int16_t defs_d6_fz{};
    int32_t defs_d6_list_a{};
    uint8_t defs_d6_bmcode{};
    uint32_t defs_d6_trait{};
    uint32_t defs_d6_cap{};
    int16_t defs_d7_fx{};
    int16_t defs_d7_fz{};
    int32_t defs_d7_list_a{};
    uint8_t defs_d7_bmcode{};
    uint32_t defs_d7_trait{};
    uint32_t defs_d7_cap{};
    uint8_t orders_o1_kind{};
    SimIssueBuildingBuildRef orders_o1_target{};
    int32_t orders_o1_x{};
    int32_t orders_o1_z{};
    int32_t orders_o1_count{};
    uint32_t orders_o1_marks{};
    SimIssueBuildingBuildRef orders_o1_next{};
    uint8_t orders_o2_kind{};
    int32_t orders_o2_count{};
    uint32_t orders_o2_marks{};
    SimIssueBuildingBuildRef orders_o2_next{};
    uint8_t orders_o3_kind{};
    int32_t orders_o3_count{};
    uint32_t orders_o3_marks{};
    SimIssueBuildingBuildRef orders_o3_next{};
    uint8_t orders_o4_kind{};
    int32_t orders_o4_count{};
    uint32_t orders_o4_marks{};
    SimIssueBuildingBuildRef orders_o4_next{};
    uint8_t kinds_code{};
    uint8_t kinds_code2{};
    int32_t weapon_range{};
    SimIssueBuildingBuildRef weapon_behavior{};
    SimIssueBuildingBuildRef wobj_table{};
    uint32_t wvt_query{};
    /// Bit pattern.
    uint32_t weapon3_cost{};
    uint32_t motion_probe{};
    uint32_t game_tick{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    SimIssueBuildingBuildRef game_defs{};
    uint32_t game_phase_marks{};
    SimIssueBuildingBuildRef gathered_entries[16]{};
    int32_t answers_pos_x{};
    int32_t answers_pos_y{};
    int32_t answers_pos_z{};
    int32_t answers_q_x{};
    int32_t answers_q_y{};
    int32_t answers_q_z{};
    int32_t answers_place_x{};
    int32_t answers_place_z{};
    uint8_t answers_id{};
    uint8_t answers_scripts[8]{};
    uint32_t answers_seed{};
    uint32_t seed{};
    SimIssueBuildingBuildRef game_ptr{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into sim_issue_building_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_issue_building_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SimIssueBuildingBuildCase sim_issue_building_build_cases[] = {
    {"issue 1", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2555u, 0u, {sim_issue_building_build_pool, 0}, 0x00000000u, {0, 0, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 6u, 427u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {-1, 0}, 45481984, 7929856, 2031616, 798684945u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x42c80000u, 0x3f800000u, 200, 1165959654u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 1000u, 300, 64u, 1u, 2839216131u, 3047742413u, 2, 2, 2, 1u, 65536u, 1452822072u, 4, 2, 0, 1u, 65536u, 2352551279u, 2, 4, 0, 0u, 65536u, 0u, 2, 2, 0, 0u, 65536u, 0u, 2, 2, -1, 1u, 65536u, 2147483648u, 3, 1, 0, 0u, 65536u, 2235412075u, 4, 2, 1, 0u, 65536u, 423724379u, 3, 1, 0, 0u, 65536u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 3u, 0u, 50, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x3c23d70au, 1u, 556u, 1024, 512, {sim_issue_building_build_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 30015488, 3211264, 19267584, 30081024, 0, 19202048, 30212096, 18939904, 43u, {7u, 3u, 65u, 7u, 7u, 7u, 7u, 7u}, 1699868290u, 1699868290u, {sim_issue_building_build_game, 0}, true, 1702155577u, 0, 0, 0, 17},
    {"issue 2", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 1u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 1328u, 0u, {sim_issue_building_build_pool, 0}, 0x3f333332u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 8}, {{sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 5u, 383u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {-1, 0}, 30539776, 11403264, 4194304, 3355171974u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, -5, 2410390007u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 3u, {-1, 0}, 0, 0, 0, 0u, 0u, 5u, {sim_issue_building_build_orders, 456}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, 100, 64u, 1u, 475783466u, 3095249913u, 4, 1, 2, 1u, 2981857096u, 3439887638u, 4, 1, 0, 1u, 0u, 0u, 1, 2, -1, 0u, 65536u, 2147483648u, 2, 4, -1, 1u, 65536u, 0u, 4, 1, 0, 0u, 65536u, 0u, 4, 1, -1, 0u, 65536u, 2875702553u, 1, 4, 1, 0u, 2262115071u, 0u, 1, 2, 0, 0u, 65536u, 2147483648u, 0u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 7u, 6, 8u, {-1, 0}, 3u, 3u, 0, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 1u, 2073u, 1024, 512, {sim_issue_building_build_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 15400960, 3932160, 16384000, 15466496, 0, 16318464, 15597568, 16056320, 43u, {7u, 7u, 7u, 3u, 3u, 7u, 7u, 7u}, 55820291u, 55820291u, {sim_issue_building_build_game, 0}, true, 54806349u, 0, 0, 17, 20},
    {"issue 3", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 0u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 1743u, 0u, {sim_issue_building_build_pool, 0}, 0x3f000000u, {0, 200, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 4}, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 4u, 446u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 28770304, 6684672, 25100288, 3558228600u, 65537u, {sim_issue_building_build_udef, 0}, 0x00000000u, 0x41200000u, 0x3f800000u, -5, 2675133930u, 1u, {sim_issue_building_build_orders, 228}, 58130432, 2424832, 19595264, 0u, 3440280015u, 0u, {-1, 0}, 54722560, 1703936, 17694720, 251u, 2078213967u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 0, 0u, 1u, 1473209998u, 2677388691u, 4, 3, 0, 0u, 372321285u, 3523114224u, 4, 1, 0, 0u, 2577068645u, 2802354107u, 2, 1, 2, 0u, 65536u, 2147483648u, 4, 1, 2, 0u, 0u, 0u, 1, 1, 2, 0u, 3681328686u, 2147483648u, 2, 4, 0, 0u, 65536u, 0u, 3, 4, 0, 0u, 0u, 2147483648u, 3, 1, 0, 0u, 65536u, 2147483648u, 43u, {sim_issue_building_build_units, 624}, 49479680, 27197440, 0, 1024u, {-1, 0}, 43u, 5, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 2u, 3u, 50, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x447a0000u, 0u, 2052u, 1024, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 55050240, 4718592, 16449536, 55115776, 0, 16384000, 55246848, 16121856, 43u, {0u, 7u, 7u, 65u, 0u, 0u, 3u, 0u}, 1184236090u, 1184236090u, {sim_issue_building_build_game, 0}, true, 577524234u, 0, 0, 37, 7},
    {"issue 4", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 783u, 0u, {sim_issue_building_build_pool, 0}, 0x3f333332u, {0, 5, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 7u, 383u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {-1, 0}, {sim_issue_building_build_orders, 114}, 33423360, 6094848, 32047104, 1817109825u, 65537u, {sim_issue_building_build_udef, 0}, 0x00000000u, 0x42c80000u, 0x3f800000u, 10, 3676234106u, 0u, {-1, 0}, 16646144, 65536, 28311552, 0u, 3443245135u, 0u, {-1, 0}, 16121856, 196608, 25165824, 1u, 2878893937u, 0u, {-1, 0}, 12910592, 917504, 29360128, 0u, 3720972753u, 0u, {-1, 0}, 14745600, 851968, 23724032, 1u, 31140269u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4294967295u, -5, 300u, 1u, 2188605730u, 2130674617u, 2, 1, 2, 1u, 65536u, 0u, 2, 2, -1, 0u, 0u, 3262484924u, 4, 3, -1, 0u, 0u, 0u, 3, 3, -1, 0u, 1965457958u, 2147483648u, 3, 3, 1, 0u, 0u, 0u, 4, 2, 0, 0u, 65536u, 2147483648u, 4, 4, -1, 0u, 0u, 2147483648u, 3, 2, 0, 0u, 0u, 0u, 2u, {-1, 0}, 10682368, 19595264, 0, 1024u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 1u, 2u, 400, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x447a0000u, 1u, 2549u, 1024, 512, {sim_issue_building_build_defs, 0}, 0u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {sim_issue_building_build_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 16318464, 3604480, 25559040, 16384000, 0, 25493504, 16515072, 25231360, 43u, {65u, 65u, 0u, 7u, 7u, 0u, 3u, 3u}, 626502841u, 626502841u, {sim_issue_building_build_game, 0}, false, 0, 0, 0, 44, 3},
    {"issue 10", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 0u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2964u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 5, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 4}, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 6u, 162u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {-1, 0}, {sim_issue_building_build_orders, 114}, 234487808, 5898240, 7995392, 2835917403u, 65537u, {sim_issue_building_build_udef, 0}, 0x447a0000u, 0x41200000u, 0x3f800000u, 10, 3852985513u, 1u, {sim_issue_building_build_orders, 228}, 97517568, 1900544, 9502720, 0u, 734121485u, 0u, {-1, 0}, 94371840, 720896, 9764864, 1u, 326975782u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4294967295u, -5, 100u, 1u, 1865542371u, 23634838u, 3, 3, 0, 0u, 0u, 2011695155u, 2, 3, 0, 0u, 65536u, 0u, 3, 1, 1, 0u, 2699249644u, 0u, 2, 3, 1, 0u, 2397169156u, 2147483648u, 4, 2, -1, 1u, 3592767189u, 0u, 2, 4, 0, 0u, 0u, 1863888826u, 2, 2, 2, 0u, 65536u, 1054839144u, 4, 3, 2, 0u, 0u, 2147483648u, 43u, {sim_issue_building_build_units, 624}, 90439680, 3276800, 0, 8192u, {-1, 0}, 43u, 6, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 2u, 400, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x7fc00000u, 1u, 2202u, 4096, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 93650944, 2293760, 6160384, 93716480, 0, 6094848, 93847552, 5832704, 43u, {7u, 3u, 0u, 7u, 0u, 7u, 7u, 7u}, 1862904480u, 1862904480u, {sim_issue_building_build_game, 0}, true, 1462270941u, 0, 0, 47, 17},
    {"issue 11", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 488u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 200, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 8}, {{sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 5u, 212u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 93716480, 2949120, 17563648, 3669147308u, 65537u, {sim_issue_building_build_udef, 0}, 0x7fc00000u, 0x41200000u, 0x3f800000u, 200, 3785894094u, 0u, {-1, 0}, 183369728, 393216, 17956864, 4u, 997855124u, 4u, {-1, 0}, 183369728, 786432, 12648448, 0u, 2977164088u, 4u, {sim_issue_building_build_orders, 456}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 0, 64u, 1u, 2055700595u, 442773435u, 2, 2, -1, 0u, 2242788058u, 2147483648u, 4, 4, 0, 1u, 1899299652u, 2147483648u, 2, 2, 0, 1u, 65536u, 2147483648u, 4, 3, 0, 1u, 65536u, 2147483648u, 2, 4, 0, 0u, 2699288520u, 0u, 1, 2, -1, 0u, 2427721866u, 0u, 4, 1, -1, 0u, 1985597603u, 0u, 4, 4, 0, 1u, 0u, 0u, 1u, {sim_issue_building_build_units, 312}, 192479232, 17760256, 0, 8192u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 43u, 7, 8u, {-1, 0}, 1u, 0u, 0, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x3c23d709u, 1u, 1695u, 4096, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 185860096, 5832704, 14942208, 185925632, 0, 14876672, 186056704, 14614528, 43u, {65u, 65u, 65u, 3u, 7u, 3u, 7u, 7u}, 404437300u, 404437300u, {sim_issue_building_build_game, 0}, true, 1608861819u, 0, 0, 64, 27},
    {"issue 12", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 255u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2537u, 0u, {sim_issue_building_build_pool, 0}, 0x00000000u, {0, 5, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 4}, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1u, 171u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {-1, 0}, {-1, 0}, 132710400, 4325376, 18415616, 969730902u, 65537u, {sim_issue_building_build_udef, 0}, 0x00000000u, 0x41200000u, 0x3f800000u, 0, 4259743429u, 3u, {sim_issue_building_build_orders, 228}, 216203264, 196608, 9699328, 0u, 2244674523u, 0u, {-1, 0}, 213123072, 1638400, 8257536, 0u, 3306196109u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 600, 300u, 1u, 2821534953u, 3830054291u, 3, 4, -1, 0u, 0u, 0u, 3, 3, 0, 1u, 65536u, 4292182515u, 1, 3, 0, 0u, 0u, 0u, 1, 1, 1, 0u, 0u, 2359256660u, 4, 1, 0, 0u, 65536u, 0u, 4, 2, -1, 1u, 0u, 2147483648u, 1, 4, 2, 1u, 65536u, 2147483648u, 3, 4, 0, 0u, 455082206u, 2147483648u, 0u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 43u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 1u, 0u, 50, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x3c23d70bu, 20480u, 966u, 4096, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 213516288, 917504, 9502720, 213581824, 0, 9437184, 213712896, 9175040, 43u, {7u, 7u, 3u, 7u, 3u, 7u, 7u, 65u}, 1946201379u, 1946201379u, {sim_issue_building_build_game, 0}, true, 1825192618u, 0, 9, 91, 37},
    {"issue 13", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 0u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2956u, 0u, {sim_issue_building_build_pool, 0}, 0x3f333332u, {0, 0, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 8}, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 6u, 480u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {-1, 0}, 97714176, 6291456, 65536, 3107783946u, 65537u, {sim_issue_building_build_udef, 0}, 0x00000000u, 0x42c80000u, 0x3f800000u, -5, 2749532642u, 1u, {-1, 0}, 0, 0, 0, 0u, 0u, 3u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 100u, 100, 300u, 1u, 3985795466u, 2122045391u, 3, 2, -1, 0u, 2103186900u, 1808980103u, 4, 1, 0, 0u, 0u, 2178747867u, 4, 4, -1, 0u, 65536u, 2147483648u, 1, 3, 2, 1u, 0u, 0u, 2, 4, 0, 1u, 65536u, 2147483648u, 2, 2, 2, 0u, 0u, 595791713u, 1, 4, -1, 0u, 2729026092u, 0u, 4, 4, 1, 0u, 65536u, 2514325828u, 0u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 3u, 400, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x447a0000u, 20480u, 2523u, 2048, 512, {sim_issue_building_build_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 59899904, 2031616, 23920640, 59965440, 0, 23855104, 60096512, 23592960, 43u, {0u, 3u, 3u, 0u, 7u, 7u, 3u, 0u}, 736118675u, 736118675u, {sim_issue_building_build_game, 0}, true, 2045068996u, 9, 0, 128, 16},
    {"issue 15", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2746u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 200, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 5u, 468u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {-1, 0}, {sim_issue_building_build_orders, 114}, 87687168, 4128768, 24838144, 1889246461u, 65537u, {sim_issue_building_build_udef, 0}, 0x41200000u, 0x41200000u, 0x3f800000u, 10, 1670676502u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 1000u, 0, 0u, 1u, 3126403811u, 1461917623u, 1, 3, -1, 1u, 65536u, 2147483648u, 1, 4, -1, 1u, 0u, 2147483648u, 4, 2, 1, 0u, 157170697u, 0u, 2, 4, 1, 0u, 2526245102u, 2147483648u, 1, 4, 1, 0u, 65536u, 0u, 3, 4, -1, 0u, 3839761907u, 2147483648u, 3, 1, -1, 0u, 0u, 0u, 2, 1, -1, 0u, 65536u, 2147483648u, 1u, {sim_issue_building_build_units, 624}, 65601536, 33619968, 0, 2503496515u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 0, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x42c80000u, 20480u, 2012u, 2048, 512, {sim_issue_building_build_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 76152832, 5111808, 21823488, 76218368, 0, 21757952, 76349440, 21495808, 43u, {7u, 7u, 0u, 7u, 65u, 65u, 65u, 7u}, 915198085u, 915198085u, {sim_issue_building_build_game, 0}, true, 1456334781u, 9, 0, 144, 7},
    {"issue 17", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 0u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 45u, 0u, {sim_issue_building_build_pool, 0}, 0x3f333333u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 4}, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1u, 8u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {-1, 0}, {sim_issue_building_build_orders, 114}, 49152000, 6422528, 15597568, 1840639313u, 65537u, {sim_issue_building_build_udef, 0}, 0x00000000u, 0x41200000u, 0x3f800000u, 1000, 2869953182u, 1u, {sim_issue_building_build_orders, 228}, 54984704, 2097152, 21889024, 0u, 1071628453u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 100, 300u, 1u, 113261688u, 3166204295u, 4, 4, 0, 0u, 0u, 2147483648u, 3, 3, 2, 0u, 65536u, 0u, 2, 1, 1, 0u, 65536u, 0u, 3, 1, -1, 0u, 3232059793u, 3919635822u, 4, 1, 1, 1u, 0u, 2147483648u, 1, 4, 0, 1u, 0u, 0u, 4, 3, 0, 0u, 398988622u, 0u, 1, 3, 1, 0u, 0u, 2803290131u, 2u, {sim_issue_building_build_units, 312}, 61472768, 21168128, 0, 9728u, {-1, 0}, 7u, 7, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 1u, 1u, 400, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x447a0000u, 0u, 1235u, 1024, 512, {sim_issue_building_build_defs, 0}, 0u, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 51707904, 5963776, 24510464, 51773440, 0, 24444928, 51904512, 24182784, 43u, {3u, 0u, 3u, 7u, 65u, 7u, 7u, 7u}, 797725022u, 797725022u, {sim_issue_building_build_game, 0}, true, 382187698u, 9, 0, 151, 6},
    {"issue 19", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 886u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 5, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 4}, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 5u, 188u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 105381888, 10354688, 15597568, 116286434u, 65537u, {sim_issue_building_build_udef, 0}, 0x00000000u, 0x447a0000u, 0x3f800000u, 30000, 2537565145u, 5u, {sim_issue_building_build_orders, 228}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 1000u, 300, 64u, 1u, 825441492u, 3219429821u, 3, 1, 0, 0u, 0u, 2147483648u, 3, 2, -1, 1u, 0u, 0u, 1, 3, -1, 0u, 3734918820u, 2147483648u, 4, 1, 1, 0u, 0u, 0u, 1, 4, 1, 1u, 65536u, 2147483648u, 1, 4, 1, 1u, 65536u, 2067847834u, 3, 2, -1, 0u, 65536u, 2147483648u, 2, 1, 1, 1u, 65536u, 1933266597u, 2u, {-1, 0}, 37486592, 30212096, 0, 8192u, {-1, 0}, 7u, 3, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 3u, 1u, 400, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x3c23d70bu, 0u, 958u, 2048, 512, {sim_issue_building_build_defs, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 43712512, 2621440, 24248320, 43778048, 0, 24182784, 43909120, 23920640, 43u, {0u, 65u, 7u, 7u, 3u, 7u, 7u, 3u}, 559202347u, 559202347u, {sim_issue_building_build_game, 0}, true, 207145562u, 9, 0, 157, 10},
    {"issue 20", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 1075u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 0, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 8}, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 2u, 248u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {-1, 0}, {sim_issue_building_build_orders, 114}, 122093568, 4325376, 22609920, 3903016880u, 65537u, {sim_issue_building_build_udef, 0}, 0x00000000u, 0x41200000u, 0x3f800000u, 10, 1441369906u, 1u, {sim_issue_building_build_orders, 228}, 29687808, 1114112, 15138816, 251u, 694503423u, 1u, {sim_issue_building_build_orders, 342}, 33292288, 2555904, 13369344, 0u, 92513679u, 0u, {-1, 0}, 33488896, 2031616, 11862016, 0u, 24674821u, 0u, {-1, 0}, 33030144, 1441792, 13631488, 1u, 637493785u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 1000u, 100, 64u, 1u, 3764418271u, 3938549176u, 3, 2, 1, 1u, 65536u, 0u, 1, 3, 0, 1u, 0u, 0u, 1, 2, 2, 0u, 65536u, 2147483648u, 4, 1, 2, 0u, 45557426u, 2147483648u, 2, 3, 1, 0u, 0u, 2147483648u, 4, 1, 0, 0u, 0u, 0u, 2, 1, 2, 1u, 0u, 2147483648u, 2, 4, 0, 0u, 0u, 0u, 43u, {-1, 0}, 33292288, 18939904, 0, 9728u, {-1, 0}, 43u, 6, 0u, {-1, 0}, 43u, 5, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 1u, 2u, 400, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x447a0000u, 1u, 461u, 2048, 512, {sim_issue_building_build_defs, 0}, 0u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {sim_issue_building_build_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 29949952, 3276800, 14352384, 30015488, 0, 14286848, 30146560, 14024704, 43u, {0u, 65u, 7u, 3u, 7u, 65u, 7u, 65u}, 1423316677u, 1423316677u, {sim_issue_building_build_game, 0}, true, 114697630u, 9, 0, 167, 25},
    {"issue 21", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 1u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2591u, 0u, {sim_issue_building_build_pool, 0}, 0x3f000000u, {0, 0, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 6u, 184u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {-1, 0}, 167903232, 12845056, 10747904, 3537036016u, 65537u, {sim_issue_building_build_udef, 0}, 0x447a0000u, 0x447a0000u, 0x3f800000u, 10, 731917148u, 0u, {-1, 0}, 158203904, 917504, 10813440, 0u, 960761805u, 0u, {-1, 0}, 154402816, 3211264, 8192000, 4u, 3752660166u, 0u, {-1, 0}, 154271744, 1835008, 14876672, 1u, 63131265u, 0u, {-1, 0}, 159186944, 1048576, 12910592, 251u, 2580481273u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4294967295u, 100, 64u, 1u, 3143424701u, 4051819938u, 4, 2, 0, 1u, 65536u, 2843229178u, 1, 4, 2, 0u, 65536u, 1298954813u, 3, 3, 0, 0u, 65536u, 0u, 3, 3, 1, 1u, 65536u, 0u, 4, 3, 1, 0u, 65536u, 1957326099u, 2, 4, 2, 0u, 65536u, 2147483648u, 1, 1, 2, 0u, 65536u, 0u, 2, 2, 2, 0u, 1956450421u, 1225250635u, 0u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 50, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x3c23d709u, 1u, 2727u, 4096, 512, {sim_issue_building_build_defs, 0}, 0u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {sim_issue_building_build_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 157745152, 786432, 11141120, 157810688, 0, 11075584, 157941760, 10813440, 43u, {3u, 3u, 3u, 65u, 65u, 3u, 7u, 0u}, 931069044u, 931069044u, {sim_issue_building_build_game, 0}, true, 375660427u, 9, 18, 192, 32},
    {"issue 24", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 255u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 1104u, 0u, {sim_issue_building_build_pool, 0}, 0x00000000u, {0, 0, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 8}, {{sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 4u, 381u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {-1, 0}, {-1, 0}, 94961664, 5308416, 21889024, 1016644997u, 65537u, {sim_issue_building_build_udef, 0}, 0x00000000u, 0x447a0000u, 0x3f800000u, 0, 1637518720u, 0u, {-1, 0}, 217317376, 1048576, 21299200, 4u, 1811524445u, 5u, {sim_issue_building_build_orders, 342}, 218365952, 2293760, 20774912, 0u, 4283269226u, 3u, {sim_issue_building_build_orders, 456}, 217579520, 2031616, 19267584, 1u, 1841123006u, 0u, {-1, 0}, 213123072, 2686976, 18481152, 0u, 186467444u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, -5, 100u, 1u, 2811810360u, 2254933481u, 4, 3, -1, 0u, 0u, 3742214666u, 2, 2, -1, 1u, 65536u, 2147483648u, 2, 2, 0, 0u, 65536u, 0u, 1, 2, 0, 0u, 3790235630u, 2147483648u, 4, 4, 0, 0u, 65536u, 2147483648u, 3, 1, 0, 0u, 65536u, 0u, 3, 1, 0, 0u, 2923382467u, 0u, 2, 1, 0, 1u, 65536u, 2147483648u, 0u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 7u, 7, 0u, {-1, 0}, 7u, 7, 8u, {-1, 0}, 1u, 2u, 0, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 0u, 2547u, 4096, 512, {sim_issue_building_build_defs, 0}, 0u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {sim_issue_building_build_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 216399872, 1769472, 17694720, 216465408, 0, 17629184, 216596480, 17367040, 43u, {7u, 65u, 7u, 7u, 3u, 65u, 7u, 0u}, 1629811998u, 1629811998u, {sim_issue_building_build_game, 0}, true, 925109650u, 27, 0, 224, 16},
    {"issue 29", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 0u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2265u, 0u, {sim_issue_building_build_pool, 0}, 0x3f333333u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 8}, {{sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 4u, 251u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 58589184, 4390912, 8454144, 1142031685u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x41200000u, 0x3f800000u, 10, 3350709501u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4u, {sim_issue_building_build_orders, 342}, 0, 0, 0, 0u, 0u, 4u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, 100, 300u, 1u, 1615208768u, 3586629025u, 1, 2, 1, 0u, 65536u, 1623362445u, 1, 2, 2, 1u, 0u, 2147483648u, 1, 3, 0, 1u, 0u, 4166761279u, 3, 1, 0, 1u, 0u, 1267095333u, 1, 1, 1, 1u, 0u, 0u, 1, 1, -1, 1u, 65536u, 2147483648u, 1, 3, 2, 1u, 65536u, 2147483648u, 2, 1, 2, 0u, 65536u, 1426315163u, 43u, {sim_issue_building_build_units, 312}, 55181312, 23724032, 0, 3332904002u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 7u, 2, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 1u, 200, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x3c23d70bu, 0u, 342u, 1024, 512, {sim_issue_building_build_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 48168960, 2097152, 27656192, 48234496, 0, 27590656, 48365568, 27328512, 43u, {3u, 7u, 3u, 65u, 7u, 7u, 65u, 65u}, 274385784u, 274385784u, {sim_issue_building_build_game, 0}, true, 954481579u, 27, 0, 240, 4},
    {"issue 30", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 255u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2345u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 0, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 8}, {{sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 2u, 80u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {-1, 0}, {sim_issue_building_build_orders, 114}, 47251456, 10354688, 16580608, 3460164806u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x41200000u, 0x3f800000u, 200, 2802983374u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 3u, {sim_issue_building_build_orders, 342}, 0, 0, 0, 0u, 0u, 3u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 16200u, 0, 0u, 1u, 2258030284u, 349128126u, 1, 3, -1, 0u, 65536u, 2147483648u, 1, 3, 0, 0u, 1241938511u, 2147483648u, 4, 2, 2, 0u, 0u, 4060441996u, 1, 3, 1, 0u, 65536u, 2147483648u, 3, 4, -1, 0u, 65536u, 2072032200u, 1, 2, 0, 1u, 3442225350u, 0u, 1, 2, 2, 1u, 65536u, 0u, 4, 4, 0, 0u, 65536u, 0u, 2u, {-1, 0}, 91947008, 10682368, 0, 9728u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 7u, 2, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 1u, 1u, 0, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x42c80000u, 1u, 2158u, 2048, 512, {sim_issue_building_build_defs, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 96075776, 2883584, 23068672, 96141312, 0, 23003136, 96272384, 22740992, 43u, {3u, 3u, 7u, 7u, 7u, 7u, 65u, 0u}, 1462183590u, 1462183590u, {sim_issue_building_build_game, 0}, true, 1829859592u, 27, 0, 244, 11},
    {"issue 43", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 0u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2098u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 7u, 96u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 41484288, 6225920, 18677760, 3719316225u, 65537u, {sim_issue_building_build_udef, 0}, 0x447a0000u, 0x41200000u, 0x3f800000u, -5, 2885578213u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, 300, 16u, 1u, 1480863264u, 3829054962u, 2, 4, 0, 0u, 65536u, 2147483648u, 4, 4, 0, 0u, 4209015593u, 2147483648u, 4, 2, 2, 1u, 65536u, 428150802u, 3, 1, 1, 0u, 2405639331u, 0u, 2, 4, 0, 1u, 652179722u, 3120562680u, 4, 1, 1, 1u, 65536u, 2147483648u, 3, 3, 1, 0u, 1473803880u, 3924400241u, 2, 3, 0, 0u, 65536u, 2147483648u, 2u, {sim_issue_building_build_units, 312}, 17170432, 2883584, 0, 512u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 1u, 1u, 0, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x3c23d70au, 1u, 2619u, 1024, 512, {sim_issue_building_build_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 14548992, 3801088, 7471104, 14614528, 0, 7405568, 14745600, 7143424, 43u, {7u, 7u, 7u, 65u, 7u, 7u, 0u, 7u}, 1471652163u, 1471652163u, {sim_issue_building_build_game, 0}, true, 1488741042u, 27, 0, 255, 9},
    {"issue 44", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 0u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 1506u, 0u, {sim_issue_building_build_pool, 0}, 0x3f333333u, {0, 0, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 5u, 207u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {-1, 0}, 42729472, 7864320, 23068672, 3813816926u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x42c80000u, 0x3f800000u, 1000, 3976700578u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, 600, 0u, 1u, 1691732490u, 2585833435u, 3, 4, 0, 0u, 65536u, 2147483648u, 3, 2, 2, 0u, 65536u, 0u, 4, 4, -1, 1u, 65536u, 3629854908u, 4, 3, 2, 0u, 0u, 0u, 4, 3, 2, 1u, 65536u, 2147483648u, 4, 1, 0, 0u, 1663630667u, 0u, 1, 1, 0, 0u, 0u, 2147483648u, 1, 1, 1, 0u, 4115989635u, 2147483648u, 0u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 1u, 3u, 400, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 20480u, 1999u, 1024, 512, {sim_issue_building_build_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 6225920, 262144, 18153472, 6291456, 0, 18087936, 6422528, 17825792, 43u, {3u, 7u, 7u, 7u, 7u, 65u, 7u, 3u}, 1468829527u, 1468829527u, {sim_issue_building_build_game, 0}, true, 375636042u, 27, 0, 264, 9},
    {"issue 48", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 1u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2630u, 0u, {sim_issue_building_build_pool, 0}, 0x3f333333u, {0, 200, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 8}, {{sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 2u, 332u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {-1, 0}, 16515072, 6422528, 327680, 2619027759u, 65537u, {sim_issue_building_build_udef, 0}, 0x7fc00000u, 0x42c80000u, 0x3f800000u, 1000, 3879970200u, 0u, {-1, 0}, 105054208, 2686976, 26411008, 251u, 1363001526u, 3u, {sim_issue_building_build_orders, 342}, 105644032, 327680, 27262976, 1u, 3282448373u, 1u, {sim_issue_building_build_orders, 456}, 105512960, 3080192, 25296896, 0u, 3448491341u, 0u, {-1, 0}, 108593152, 2949120, 22020096, 0u, 1132708139u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4294967295u, -5, 300u, 1u, 996835855u, 32751053u, 4, 4, 0, 0u, 65536u, 3539843897u, 3, 3, -1, 0u, 0u, 0u, 3, 2, 0, 0u, 65536u, 0u, 2, 4, 0, 1u, 65536u, 2135205439u, 1, 3, 2, 0u, 65536u, 1442906729u, 2, 2, 0, 1u, 0u, 2147483648u, 4, 1, 0, 1u, 0u, 2995449623u, 2, 2, 0, 0u, 65536u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 43u, 7, 8u, {-1, 0}, 43u, 1, 8u, {-1, 0}, 3u, 1u, 50, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x42c80000u, 0u, 1843u, 2048, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {sim_issue_building_build_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 108003328, 2818048, 25690112, 108068864, 0, 25624576, 108199936, 25362432, 43u, {7u, 0u, 7u, 3u, 65u, 7u, 7u, 3u}, 1562348295u, 1562348295u, {sim_issue_building_build_game, 0}, true, 218138599u, 27, 0, 273, 19},
    {"issue 49", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 1u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2078u, 0u, {sim_issue_building_build_pool, 0}, 0x00000000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 3u, 380u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {-1, 0}, {sim_issue_building_build_orders, 114}, 96010240, 12255232, 31522816, 2216746050u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 200, 4212150264u, 0u, {-1, 0}, 132382720, 0, 10158080, 0u, 4250517941u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 100u, 600, 300u, 1u, 1054992573u, 2552632801u, 1, 3, 1, 0u, 65536u, 0u, 3, 3, 1, 1u, 65536u, 3055888366u, 4, 3, 2, 0u, 65536u, 3158068349u, 4, 3, 0, 0u, 0u, 2147483648u, 3, 2, -1, 0u, 0u, 1550125454u, 2, 3, 0, 1u, 65536u, 2147483648u, 2, 4, 0, 0u, 65536u, 1513299107u, 4, 1, 2, 1u, 65536u, 2147483648u, 1u, {-1, 0}, 130940928, 11468800, 0, 38552451u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 3u, 3u, 50, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x7fc00000u, 20480u, 1481u, 2048, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 128909312, 4718592, 8388608, 128974848, 0, 8323072, 129105920, 8060928, 43u, {3u, 3u, 3u, 7u, 7u, 7u, 7u, 7u}, 976038313u, 976038313u, {sim_issue_building_build_game, 0}, true, 936459658u, 27, 3, 292, 20},
    {"forced, commit: drop and scatter", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 1u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2361u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 6u, 113u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 135725056, 0, 131072, 549785804u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 10, 959253518u, 3u, {-1, 0}, 88408064, 393216, 27525120, 4u, 2244275790u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 100, 64u, 1u, 2463499397u, 1842262445u, 2, 1, -1, 1u, 65536u, 2147483648u, 1, 1, -1, 0u, 65536u, 2147483648u, 3, 4, 2, 1u, 65536u, 0u, 3, 4, 0, 1u, 0u, 0u, 1, 3, 2, 0u, 0u, 2147483648u, 2, 4, 1, 0u, 65536u, 2147483648u, 1, 3, 0, 0u, 65536u, 2147483648u, 2, 3, 1, 1u, 65536u, 2406403775u, 1u, {sim_issue_building_build_units, 312}, 80740352, 10813440, 0, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 200, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 0u, 2261u, 4096, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 90439680, 5898240, 23855104, 90505216, 0, 23789568, 90636288, 23527424, 43u, {0u, 65u, 65u, 7u, 7u, 7u, 0u, 7u}, 1461828913u, 1461828913u, {sim_issue_building_build_game, 0}, true, 1940696316u, 30, 0, 312, 29},
    {"progress at the threshold", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 0u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1u, 35u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 30081024, 4784128, 13238272, 3412269931u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 30000, 4021592602u, 5u, {-1, 0}, 34865152, 458752, 3866624, 0u, 703580446u, 0u, {-1, 0}, 35389440, 131072, 2490368, 0u, 2373206724u, 0u, {-1, 0}, 32374784, 524288, 7864320, 4u, 2106523898u, 0u, {-1, 0}, 33554432, 327680, 6422528, 0u, 797238906u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 0, 300u, 1u, 375447776u, 1006506378u, 4, 3, 1, 1u, 65536u, 0u, 2, 1, 1, 0u, 65536u, 3298190890u, 1, 4, 0, 0u, 2023299056u, 0u, 3, 3, 1, 1u, 65536u, 2147483648u, 1, 4, 0, 1u, 65536u, 2147483648u, 1, 4, -1, 0u, 65536u, 2147483648u, 3, 2, 1, 0u, 0u, 0u, 4, 4, 2, 1u, 65536u, 2147483648u, 1u, {sim_issue_building_build_units, 312}, 32309248, 17891328, 0, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 0, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 20480u, 2402u, 2048, 512, {sim_issue_building_build_defs, 0}, 0u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {sim_issue_building_build_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 32505856, 3538944, 4915200, 32571392, 0, 4849664, 32702464, 4587520, 43u, {7u, 65u, 7u, 65u, 7u, 0u, 7u, 3u}, 1487724128u, 1487724128u, {sim_issue_building_build_game, 0}, true, 1027317275u, 30, 0, 341, 4},
    {"cost above mana", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 1u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 1089u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 7u, 267u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 128122880, 4063232, 13238272, 608635963u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 600, 2809883460u, 0u, {-1, 0}, 69795840, 1441792, 14221312, 4u, 3284779345u, 0u, {-1, 0}, 68812800, 2293760, 16252928, 4u, 1935508295u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 600, 64u, 1u, 3970559653u, 2628663682u, 2, 3, 0, 0u, 65536u, 2937811164u, 2, 3, 2, 0u, 2902746322u, 2048934175u, 2, 2, 0, 0u, 65536u, 2147483648u, 4, 4, 0, 0u, 2098145057u, 0u, 4, 4, -1, 0u, 65536u, 0u, 2, 1, 0, 0u, 3739097761u, 2147483648u, 2, 4, 1, 1u, 65536u, 0u, 4, 1, 1, 0u, 65536u, 2147483648u, 1u, {-1, 0}, 0, 0, 0, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 200, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x447a0001u, 1u, 989u, 2048, 512, {sim_issue_building_build_defs, 0}, 0u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 70516736, 2162688, 16646144, 70582272, 0, 16580608, 70713344, 16318464, 43u, {7u, 7u, 7u, 7u, 65u, 7u, 0u, 65u}, 1249859189u, 1249859189u, {sim_issue_building_build_game, 0}, true, 1888287567u, 30, 0, 345, 13},
    {"count zero: drop and seek", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 1u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2432u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 3u, 146u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 53673984, 9961472, 31129600, 2939846675u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 30000, 1830029068u, 1u, {sim_issue_building_build_orders, 228}, 52232192, 2424832, 22872064, 1u, 1330824264u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 0, 100u, 1u, 3870925399u, 1656073167u, 1, 4, 2, 0u, 65536u, 2147483648u, 3, 1, 1, 0u, 65536u, 2147483648u, 4, 1, 0, 1u, 1878249711u, 0u, 2, 2, 0, 1u, 0u, 0u, 1, 4, 0, 1u, 0u, 0u, 4, 4, 0, 0u, 0u, 3233231135u, 4, 2, -1, 0u, 1326731942u, 2147483648u, 3, 3, 0, 0u, 0u, 0u, 1u, {-1, 0}, 0, 0, 0, 8200u, {-1, 0}, 43u, 1, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 0, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 1u, 2332u, 1024, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 55115776, 5505024, 19529728, 55181312, 0, 19464192, 55312384, 19202048, 43u, {0u, 3u, 7u, 7u, 7u, 7u, 3u, 0u}, 1357993496u, 1357993496u, {sim_issue_building_build_game, 0}, true, 168092863u, 30, 3, 358, 17},
    {"commander plain", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 0u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 5u, 396u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 64880640, 1376256, 26279936, 24854812u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 30000, 1498899283u, 1u, {sim_issue_building_build_orders, 228}, 65142784, 2752512, 12517376, 1u, 3711763413u, 2u, {-1, 0}, 66125824, 851968, 15204352, 1u, 4187211943u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 100, 100u, 1u, 3758653047u, 50796029u, 3, 4, 0, 1u, 65536u, 0u, 2, 4, 0, 0u, 65536u, 0u, 2, 2, 0, 0u, 65536u, 4143991466u, 4, 4, 1, 0u, 2333932324u, 3934662706u, 1, 2, -1, 1u, 65536u, 2147483648u, 1, 4, 0, 0u, 1924546813u, 2147483648u, 4, 3, 2, 1u, 4114377203u, 2147483648u, 1, 3, 0, 0u, 0u, 2147483648u, 1u, {-1, 0}, 75694080, 851968, 0, 0u, {-1, 0}, 43u, 4, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 200, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 0u, 73u, 2048, 512, {sim_issue_building_build_defs, 0}, 0u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 65404928, 1245184, 11927552, 65470464, 0, 11862016, 65601536, 11599872, 43u, {0u, 7u, 7u, 7u, 7u, 7u, 3u, 0u}, 552987059u, 552987059u, {sim_issue_building_build_game, 0}, true, 1891760044u, 33, 0, 375, 11},
    {"commander plain, class 1", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 0u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 1u, 458u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 234422272, 1507328, 14024704, 1242066961u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 30000, 133386162u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 2u, {-1, 0}, 0, 0, 0, 0u, 0u, 5u, {sim_issue_building_build_orders, 456}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 100, 64u, 1u, 898900687u, 1944861110u, 3, 1, 0, 0u, 65536u, 2147483648u, 4, 4, 0, 0u, 65536u, 2147483648u, 4, 3, 0, 0u, 65536u, 2147483648u, 3, 2, 2, 0u, 2762577122u, 0u, 3, 1, 0, 0u, 65536u, 0u, 3, 4, -1, 0u, 0u, 2147483648u, 4, 3, 2, 0u, 550749952u, 3913542897u, 3, 1, 2, 1u, 0u, 2147483648u, 1u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 43u, 2, 8u, {-1, 0}, 0u, 0u, 0, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 0u, 295u, 4096, 512, {sim_issue_building_build_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 99024896, 6160384, 11599872, 99090432, 0, 11534336, 99221504, 11272192, 43u, {0u, 3u, 7u, 7u, 7u, 7u, 7u, 7u}, 1340428783u, 1340428783u, {sim_issue_building_build_game, 0}, true, 1483098851u, 33, 0, 386, 15},
    {"commander plain, class 0", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 0u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 2u, 453u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 63963136, 10944512, 18808832, 87639560u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 30000, 562343467u, 0u, {-1, 0}, 12386304, 1245184, 8060928, 0u, 3452715530u, 0u, {-1, 0}, 13172736, 3145728, 9895936, 1u, 88621968u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 100, 100u, 1u, 4243799599u, 3358999957u, 1, 4, 1, 0u, 3633749014u, 504008047u, 2, 4, 0, 0u, 736078145u, 0u, 3, 1, 0, 0u, 65536u, 2147483648u, 2, 1, 2, 1u, 65536u, 0u, 4, 2, 2, 0u, 0u, 1981527290u, 1, 2, -1, 0u, 65536u, 2147483648u, 1, 2, -1, 1u, 65536u, 2147483648u, 3, 4, 1, 0u, 1879507444u, 0u, 1u, {-1, 0}, 15925248, -1900544, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 50, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 1u, 1401u, 1024, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 14221312, 4653056, 10289152, 14286848, 0, 10223616, 14417920, 9961472, 43u, {7u, 7u, 7u, 3u, 7u, 0u, 7u, 65u}, 1315149930u, 1315149930u, {sim_issue_building_build_game, 0}, true, 1823178586u, 33, 0, 401, 16},
    {"member without order", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 0u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 1021u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 8}, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 2u, 295u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 53411840, 12451840, 10354688, 68410623u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 10, 2775387866u, 2u, {sim_issue_building_build_orders, 228}, 62128128, 393216, 24379392, 0u, 1940245613u, 2u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 300, 64u, 1u, 3987908631u, 2905639921u, 3, 2, 2, 1u, 65536u, 0u, 2, 1, 0, 0u, 0u, 3433145926u, 2, 2, 1, 0u, 65536u, 88125419u, 2, 4, 1, 1u, 65536u, 2147483648u, 2, 2, -1, 1u, 0u, 0u, 3, 1, -1, 1u, 2306984807u, 2147483648u, 4, 1, 1, 0u, 65536u, 2901980425u, 2, 2, 0, 1u, 756712234u, 0u, 1u, {sim_issue_building_build_units, 624}, 69992448, 17498112, 0, 0u, {-1, 0}, 43u, 5, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 400, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 0u, 921u, 1024, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 59244544, 4128768, 25821184, 59310080, 0, 25755648, 59441152, 25493504, 43u, {7u, 65u, 65u, 7u, 7u, 7u, 3u, 7u}, 316790087u, 316790087u, {sim_issue_building_build_game, 0}, true, 679031296u, 33, 0, 417, 4},
    {"second piece", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 0u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2876u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 4}, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 2u, 11u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 158531584, 917504, 16842752, 846828195u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 10, 3086773218u, 2u, {sim_issue_building_build_orders, 228}, 115146752, 1572864, 10420224, 251u, 3785647205u, 2u, {-1, 0}, 0, 0, 0, 0u, 0u, 4u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 600, 64u, 1u, 3467375139u, 1650192858u, 2, 4, 2, 0u, 0u, 4085477682u, 3, 3, 0, 0u, 65536u, 2147483648u, 1, 4, 0, 0u, 65536u, 2147483648u, 2, 1, 0, 0u, 3417610686u, 1509120922u, 2, 2, 0, 0u, 65536u, 0u, 4, 4, 1, 1u, 65536u, 2147483648u, 3, 1, 2, 0u, 240157475u, 3377273433u, 3, 2, 2, 0u, 65536u, 2147483648u, 1u, {sim_issue_building_build_units, 312}, 110690304, 4784128, 0, 0u, {-1, 0}, 43u, 5, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 200, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 1u, 2776u, 4096, 512, {sim_issue_building_build_defs, 0}, 1u, {{sim_issue_building_build_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 113246208, 2621440, 12058624, 113311744, 0, 11993088, 113442816, 11730944, 43u, {3u, 7u, 7u, 65u, 65u, 7u, 3u, 7u}, 963000147u, 963000147u, {sim_issue_building_build_game, 0}, true, 1706706837u, 33, 0, 421, 3},
    {"cost between hundredths", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 986u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 3u, 296u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 80281600, 4259840, 17563648, 565270370u, 65537u, {sim_issue_building_build_udef, 0}, 0x3ba3d70au, 0x447a0000u, 0x3f800000u, 1500, 3006218897u, 2u, {-1, 0}, 0, 0, 0, 0u, 0u, 2u, {sim_issue_building_build_orders, 342}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 100, 100u, 1u, 1664670245u, 553592196u, 1, 1, -1, 0u, 65536u, 2147483648u, 1, 1, 0, 0u, 4171603556u, 2147483648u, 2, 2, 2, 1u, 0u, 0u, 1, 2, 0, 0u, 65536u, 2147483648u, 4, 4, 2, 1u, 454299449u, 1493433818u, 3, 4, 0, 0u, 65536u, 2147483648u, 4, 2, -1, 0u, 0u, 0u, 1, 1, 0, 0u, 65536u, 4096622471u, 1u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 43u, 3, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 200, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x3c75c28fu, 1u, 886u, 2048, 512, {sim_issue_building_build_defs, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 24444928, 983040, 14745600, 24510464, 0, 14680064, 24641536, 14417920, 43u, {7u, 7u, 7u, 3u, 7u, 7u, 7u, 3u}, 621860657u, 621860657u, {sim_issue_building_build_game, 0}, true, 1118093702u, 33, 0, 424, 13},
    {"mana four tenths", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 256u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2895u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 6u, 327u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 42205184, 12910592, 10027008, 3802173940u, 65537u, {sim_issue_building_build_udef, 0}, 0x43c80000u, 0x447a0000u, 0x3f800000u, 1800, 1933306281u, 1u, {sim_issue_building_build_orders, 228}, 68222976, 2752512, 3932160, 0u, 3512977166u, 2u, {sim_issue_building_build_orders, 342}, 71696384, 2424832, 3211264, 4u, 622412345u, 0u, {-1, 0}, 67633152, 1572864, 7798784, 0u, 700590811u, 0u, {-1, 0}, 66519040, 3211264, 4587520, 1u, 1608527293u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, 300, 300u, 1u, 2181531204u, 815222666u, 3, 2, -1, 1u, 3511226901u, 0u, 4, 4, 0, 1u, 1109278094u, 0u, 3, 4, 2, 1u, 65536u, 2147483648u, 3, 3, 0, 1u, 65536u, 2147483648u, 3, 2, 0, 1u, 65536u, 2932146572u, 3, 4, 0, 0u, 737934633u, 542932895u, 1, 4, 0, 0u, 1897636722u, 2147483648u, 4, 2, 1, 0u, 0u, 2147483648u, 1u, {sim_issue_building_build_units, 312}, 65339392, -3997696, 0, 0u, {-1, 0}, 43u, 1, 0u, {-1, 0}, 43u, 7, 8u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 0u, 0u, 200, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x447a0001u, 1u, 2795u, 2048, 512, {sim_issue_building_build_defs, 0}, 0u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {sim_issue_building_build_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 69795840, 5570560, 4587520, 69861376, 0, 4521984, 69992448, 4259840, 43u, {7u, 0u, 3u, 0u, 7u, 0u, 7u, 7u}, 1294072834u, 1294072834u, {sim_issue_building_build_game, 0}, true, 2138258058u, 33, 0, 437, 30},
    {"placed on a cell edge", {sim_issue_building_build_squad, 0}, {sim_issue_building_build_units, 0}, 0u, {sim_issue_building_build_ops, 0}, {sim_issue_building_build_table, 0}, {sim_issue_building_build_state, 0}, 3u, 8900624u, {sim_issue_building_build_seat, 0}, 3u, 2793u, 0u, {sim_issue_building_build_pool, 0}, 0x3f800000u, {0, 10, 0, 0, 0, 0, 0, 0}, {sim_issue_building_build_list, 0}, {sim_issue_building_build_list, 0}, {{sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 4u, 336u, {sim_issue_building_build_motion, 0}, {sim_issue_building_build_weapon, 0}, {sim_issue_building_build_weapon3, 0}, {sim_issue_building_build_orders, 114}, 20119552, 10158080, 18219008, 1655641061u, 65537u, {sim_issue_building_build_udef, 0}, 0x42c80000u, 0x447a0000u, 0x3f800000u, 10, 2646836536u, 0u, {-1, 0}, 66060288, 1376256, 10485760, 4u, 1229946893u, 5u, {sim_issue_building_build_orders, 342}, 63242240, 2555904, 9109504, 0u, 1171033690u, 4u, {sim_issue_building_build_orders, 456}, 62849024, 1376256, 6684672, 4u, 1675545298u, 0u, {-1, 0}, 64684032, 3211264, 7536640, 0u, 2434371565u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 0u, {-1, 0}, 0, 0, 0, 0u, 0u, 4000u, -5, 16u, 1u, 2554980505u, 729412496u, 1, 1, 0, 0u, 65536u, 0u, 1, 1, 0, 0u, 3282666454u, 3827232457u, 1, 1, 1, 1u, 65536u, 2147483648u, 4, 3, -1, 0u, 0u, 2147483648u, 4, 1, -1, 0u, 0u, 0u, 3, 2, -1, 1u, 0u, 2147483648u, 3, 4, -1, 0u, 0u, 2519053247u, 1, 2, 2, 0u, 0u, 0u, 1u, {-1, 0}, 0, 0, 0, 0u, {-1, 0}, 0u, 0, 0u, {-1, 0}, 43u, 4, 0u, {-1, 0}, 7u, 7, 0u, {-1, 0}, 0u, 0u, 0, {sim_issue_building_build_wobj, 0}, {sim_issue_building_build_wvt, 0}, 4198384u, 0x00000000u, 1u, 2693u, 2048, 512, {sim_issue_building_build_defs, 0}, 0u, {{sim_issue_building_build_units, 312}, {sim_issue_building_build_units, 624}, {sim_issue_building_build_units, 936}, {sim_issue_building_build_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 66387968, 6029312, 8126464, 66453504, 0, 8060928, 16777215, 16777215, 43u, {3u, 0u, 3u, 7u, 65u, 7u, 7u, 3u}, 2022327478u, 2022327478u, {sim_issue_building_build_game, 0}, true, 1034241677u, 33, 0, 467, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SimIssueBuildingBuildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SimIssueBuildingBuildChange sim_issue_building_build_changes[] = {
    {sim_issue_building_build_selbuf, 0, 0x38},
    {sim_issue_building_build_selbuf, 1, 0x1b},
    {sim_issue_building_build_selbuf, 3, 0x38},
    {sim_issue_building_build_selbuf, 128, 0x38},
    {sim_issue_building_build_selbuf, 129, 0x1b},
    {sim_issue_building_build_selbuf, 131, 0x38},
    {sim_issue_building_build_selbuf, 132, 0x70},
    {sim_issue_building_build_selbuf, 133, 0x1c},
    {sim_issue_building_build_selbuf, 135, 0x38},
    {sim_issue_building_build_selbuf, 0, 0x38},
    {sim_issue_building_build_selbuf, 1, 0x1b},
    {sim_issue_building_build_selbuf, 3, 0x38},
    {sim_issue_building_build_selbuf, 128, 0x38},
    {sim_issue_building_build_selbuf, 129, 0x1b},
    {sim_issue_building_build_selbuf, 131, 0x38},
    {sim_issue_building_build_selbuf, 132, 0xa8},
    {sim_issue_building_build_selbuf, 133, 0x1d},
    {sim_issue_building_build_selbuf, 135, 0x38},
    {sim_issue_building_build_selbuf, 256, 0x38},
    {sim_issue_building_build_selbuf, 257, 0x1b},
    {sim_issue_building_build_selbuf, 259, 0x38},
    {sim_issue_building_build_selbuf, 260, 0xa8},
    {sim_issue_building_build_selbuf, 261, 0x1d},
    {sim_issue_building_build_selbuf, 263, 0x38},
    {sim_issue_building_build_selbuf, 264, 0xe0},
    {sim_issue_building_build_selbuf, 265, 0x1e},
    {sim_issue_building_build_selbuf, 267, 0x38},
    {sim_issue_building_build_selbuf, 0, 0x38},
    {sim_issue_building_build_selbuf, 1, 0x1b},
    {sim_issue_building_build_selbuf, 3, 0x38},
    {sim_issue_building_build_selbuf, 0, 0x38},
    {sim_issue_building_build_selbuf, 1, 0x1b},
    {sim_issue_building_build_selbuf, 3, 0x38},
};
enum SimIssueBuildingBuildCalled : uint8_t { sim_issue_building_build_calls_position, sim_issue_building_build_calls_query_position, sim_issue_building_build_calls_measure, sim_issue_building_build_calls_gather, sim_issue_building_build_calls_foot, sim_issue_building_build_calls_script, sim_issue_building_build_calls_queue, sim_issue_building_build_calls_free, sim_issue_building_build_calls_vec_free, sim_issue_building_build_calls_vec_noop, sim_issue_building_build_calls_alloc, sim_issue_building_build_calls_behavior, sim_issue_building_build_calls_reach, sim_issue_building_build_calls_count, sim_issue_building_build_calls_progress, sim_issue_building_build_calls_kind, sim_issue_building_build_calls_order_id, sim_issue_building_build_calls_piece, sim_issue_building_build_calls_class, sim_issue_building_build_calls_place, sim_issue_building_build_calls_probe, sim_issue_building_build_calls_phase, sim_issue_building_build_calls_clear };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimIssueBuildingBuildCall {
    SimIssueBuildingBuildCalled called{};
    uint8_t argument_count{};
    SimIssueBuildingBuildRef arguments[11]{};
    SimIssueBuildingBuildRef result{};
};
inline constexpr SimIssueBuildingBuildCall sim_issue_building_build_calls[] = {
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 65539}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524715}, {-1, 1572885}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524715}, {-1, 1441816}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524715}, {-1, 1114142}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_queue, 11, {{sim_issue_building_build_units, 7}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 160}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 3}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 65}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 420}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_vec_noop, 3, {{-2, 0}, {sim_issue_building_build_gathered, 0}, {sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524671}, {-1, 1703938}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524671}, {-1, 1966082}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524671}, {-1, 393240}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524671}, {-1, 1048582}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_queue, 11, {{sim_issue_building_build_units, 7}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 320}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 32}},
    {sim_issue_building_build_calls_progress, 2, {{sim_issue_building_build_squad, 0}, {-1, 2}}, {-1, 10}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 2}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 11206660}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 560}, {sim_issue_building_build_defs, 2704}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_phase, 2, {{sim_issue_building_build_game, 97824}, {-1, 33}}, {-1, 0}},
    {sim_issue_building_build_calls_probe, 7, {{-1, 1}, {-1, 2835917403}, {-1, 65537}, {-1, 4294901842}, {-1, 917520}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_phase, 2, {{sim_issue_building_build_game, 97824}, {-1, 34}}, {-1, 0}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 14}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 16783879}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 4}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 3}},
    {sim_issue_building_build_calls_progress, 2, {{sim_issue_building_build_squad, 0}, {-1, 2}}, {-1, 100}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 2}},
    {sim_issue_building_build_calls_class, 2, {{-1, 3}, {-1, 2}}, {-1, 5}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 131077}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524500}, {-1, 1573036}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524500}, {-1, 786603}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524500}, {-1, 1048755}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524500}, {-1, 1245366}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524500}, {-1, 458930}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524500}, {-1, 1245361}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524500}, {-1, 852134}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524500}, {-1, 1114275}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_queue, 11, {{sim_issue_building_build_units, 65}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 160}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 65}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 65}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 2}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 100}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 800}, {sim_issue_building_build_defs, 1352}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_phase, 2, {{sim_issue_building_build_game, 97824}, {-1, 33}}, {-1, 0}},
    {sim_issue_building_build_calls_probe, 7, {{-1, 20480}, {-1, 969730902}, {-1, 65537}, {-1, 4294246585}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_phase, 2, {{sim_issue_building_build_game, 97824}, {-1, 34}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 100}},
    {sim_issue_building_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 824}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_behavior, 1, {{sim_issue_building_build_wobj, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_reach, 2, {{sim_issue_building_build_weapon, 0}, {sim_issue_building_build_units, 312}}, {-1, 1}},
    {sim_issue_building_build_calls_alloc, 1, {{-1, 4}}, {sim_issue_building_build_selbuf, 0}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_behavior, 1, {{sim_issue_building_build_wobj, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_reach, 2, {{sim_issue_building_build_weapon, 0}, {sim_issue_building_build_units, 624}}, {-1, 1}},
    {sim_issue_building_build_calls_alloc, 1, {{-1, 8}}, {sim_issue_building_build_selbuf, 128}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_selbuf, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_vec_noop, 3, {{-2, 0}, {sim_issue_building_build_gathered, 0}, {sim_issue_building_build_gathered, 8}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524459}, {-1, 393416}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524459}, {-1, 1179846}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524459}, {-1, 1048783}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524459}, {-1, 1310935}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524459}, {-1, 786643}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524459}, {-1, 65738}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524459}, {-1, 590015}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524459}, {-1, 458942}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_queue, 11, {{sim_issue_building_build_units, 7}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 224}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 3}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_selbuf, 128}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 11206660}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 800}, {sim_issue_building_build_defs, 2704}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_probe, 7, {{-1, 20480}, {-1, 3107783946}, {-1, 65537}, {-1, 196646}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 14}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_queue, 11, {{sim_issue_building_build_units, 3}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 560}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 3}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 39}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 11206660}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 100}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 560}, {sim_issue_building_build_defs, 2704}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_probe, 7, {{-1, 20480}, {-1, 1889246461}, {-1, 65537}, {-1, 1245256}, {-1, 262145}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 11206660}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 32}},
    {sim_issue_building_build_calls_progress, 2, {{sim_issue_building_build_squad, 0}, {-1, 2}}, {-1, 100}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1000}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 2}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 560}, {sim_issue_building_build_defs, 1352}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_probe, 7, {{-1, 1}, {-1, 3903016880}, {-1, 65537}, {-1, 524312}, {-1, 655369}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 3}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 800}, {sim_issue_building_build_defs, 2028}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_probe, 7, {{-1, 1}, {-1, 3903016880}, {-1, 65537}, {-1, 589847}, {-1, 589836}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 14}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524536}, {-1, 655389}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524536}, {-1, 131106}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524536}, {-1, 458772}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_queue, 11, {{sim_issue_building_build_units, 65}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 160}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 39}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 3}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 800}, {sim_issue_building_build_defs, 676}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_probe, 7, {{-1, 1}, {-1, 3537036016}, {-1, 65537}, {-1, 262290}, {-1, 786441}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 14}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 6659}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 324}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_behavior, 1, {{sim_issue_building_build_wobj, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_reach, 2, {{sim_issue_building_build_weapon, 0}, {sim_issue_building_build_units, 312}}, {-1, 1}},
    {sim_issue_building_build_calls_alloc, 1, {{-1, 4}}, {sim_issue_building_build_selbuf, 0}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_behavior, 1, {{sim_issue_building_build_wobj, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_reach, 2, {{sim_issue_building_build_weapon, 0}, {sim_issue_building_build_units, 936}}, {-1, 1}},
    {sim_issue_building_build_calls_alloc, 1, {{-1, 8}}, {sim_issue_building_build_selbuf, 128}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_selbuf, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_behavior, 1, {{sim_issue_building_build_wobj, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_reach, 2, {{sim_issue_building_build_weapon, 0}, {sim_issue_building_build_units, 1248}}, {-1, 1}},
    {sim_issue_building_build_calls_alloc, 1, {{-1, 16}}, {sim_issue_building_build_selbuf, 256}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_selbuf, 128}}, {-1, 0}},
    {sim_issue_building_build_calls_vec_noop, 3, {{-2, 0}, {sim_issue_building_build_gathered, 0}, {sim_issue_building_build_gathered, 16}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 3}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 39}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 65}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_selbuf, 256}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524669}, {-1, 201}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524669}, {-1, 1573056}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524669}, {-1, 524491}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_queue, 11, {{sim_issue_building_build_units, 7}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 320}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 65}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 7}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 32}},
    {sim_issue_building_build_calls_progress, 2, {{sim_issue_building_build_squad, 0}, {-1, 2}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1120}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 3}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 16}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_queue, 11, {{sim_issue_building_build_units, 3}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 65539}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 3000}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 3056}, {sim_issue_building_build_defs, 2028}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_probe, 7, {{-1, 1}, {-1, 3719316225}, {-1, 65537}, {-1, 327692}, {-1, 196613}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 14}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 16783879}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 3}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1000}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 2528}, {sim_issue_building_build_defs, 676}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1000}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 65539}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 800}, {sim_issue_building_build_defs, 2028}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_phase, 2, {{sim_issue_building_build_game, 97824}, {-1, 33}}, {-1, 0}},
    {sim_issue_building_build_calls_phase, 2, {{sim_issue_building_build_game, 97824}, {-1, 34}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 14}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 6663}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 3}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524620}, {-1, 1441898}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524620}, {-1, 1507435}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524620}, {-1, 2031716}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524620}, {-1, 1900647}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 32}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 100}},
    {sim_issue_building_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1400}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_behavior, 1, {{sim_issue_building_build_wobj, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_reach, 2, {{sim_issue_building_build_weapon, 0}, {sim_issue_building_build_units, 312}}, {-1, 1}},
    {sim_issue_building_build_calls_alloc, 1, {{-1, 4}}, {sim_issue_building_build_selbuf, 0}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_vec_noop, 3, {{-2, 0}, {sim_issue_building_build_gathered, 0}, {sim_issue_building_build_gathered, 4}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 3}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 38}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 3}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_selbuf, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 3}},
    {sim_issue_building_build_calls_clear, 2, {{sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 100}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 1507379}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 655460}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 3145828}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 4293918802}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 1835045}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 4292935730}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 1835086}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 1704042}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 4293263441}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 1114250}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 3866672}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 4293591085}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 524419}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 1507438}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 720987}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 917598}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-1, 1376350}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524401}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1120}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 32}},
    {sim_issue_building_build_calls_progress, 2, {{sim_issue_building_build_squad, 0}, {-1, 2}}, {-1, 10}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 3}},
    {sim_issue_building_build_calls_clear, 2, {{sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 320}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 7}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 16}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_queue, 11, {{sim_issue_building_build_units, 7}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 32}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 0}},
    {sim_issue_building_build_calls_clear, 2, {{sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 1000}},
    {sim_issue_building_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1760}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_behavior, 1, {{sim_issue_building_build_wobj, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_reach, 2, {{sim_issue_building_build_weapon, 0}, {sim_issue_building_build_units, 312}}, {-1, 1}},
    {sim_issue_building_build_calls_alloc, 1, {{-1, 4}}, {sim_issue_building_build_selbuf, 0}},
    {sim_issue_building_build_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_vec_noop, 3, {{-2, 0}, {sim_issue_building_build_gathered, 0}, {sim_issue_building_build_gathered, 4}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524434}, {-1, 1376305}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_selbuf, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 32}},
    {sim_issue_building_build_calls_progress, 2, {{sim_issue_building_build_squad, 0}, {-1, 2}}, {-1, 0}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 65538}},
    {sim_issue_building_build_calls_class, 2, {{-1, 3}, {-1, 65538}}, {-1, 4}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 196613}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 100}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 560}, {sim_issue_building_build_defs, 3380}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 14}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 32}},
    {sim_issue_building_build_calls_progress, 2, {{sim_issue_building_build_squad, 0}, {-1, 2}}, {-1, 0}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 65538}},
    {sim_issue_building_build_calls_class, 2, {{-1, 3}, {-1, 65538}}, {-1, 1}},
    {sim_issue_building_build_calls_class, 2, {{-1, 3}, {-1, 65538}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 400}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 800}, {sim_issue_building_build_defs, 1352}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 196613}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 400}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 1120}, {sim_issue_building_build_defs, 3380}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 14}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 0}},
    {sim_issue_building_build_calls_kind, 1, {{sim_issue_building_build_orders, 118}}, {sim_issue_building_build_kinds, 32}},
    {sim_issue_building_build_calls_progress, 2, {{sim_issue_building_build_squad, 0}, {-1, 2}}, {-1, 0}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 65538}},
    {sim_issue_building_build_calls_class, 2, {{-1, 3}, {-1, 65538}}, {-1, 0}},
    {sim_issue_building_build_calls_class, 2, {{-1, 3}, {-1, 65538}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 100}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 560}, {sim_issue_building_build_defs, 1352}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_phase, 2, {{sim_issue_building_build_game, 97824}, {-1, 33}}, {-1, 0}},
    {sim_issue_building_build_calls_probe, 7, {{-1, 1}, {-1, 87639560}, {-1, 65537}, {-1, 196614}, {-1, 851983}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_phase, 2, {{sim_issue_building_build_game, 97824}, {-1, 34}}, {-1, 0}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 14}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 16783879}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 2}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 65538}},
    {sim_issue_building_build_calls_order_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141615}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 65541}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 3}},
    {sim_issue_building_build_calls_progress, 2, {{sim_issue_building_build_squad, 0}, {-1, 2}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_query_position, 2, {{-1, 3}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 320}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 7}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 16}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 9}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 37}},
    {sim_issue_building_build_calls_queue, 11, {{sim_issue_building_build_units, 7}, {-1, 1}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_count, 2, {{sim_issue_building_build_squad, 0}, {-1, 4}}, {-1, 3}},
    {sim_issue_building_build_calls_progress, 2, {{sim_issue_building_build_squad, 0}, {-1, 2}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 25}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4291297332}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4294312008}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4294901820}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4294836292}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 393247}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 983108}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4293001332}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 131151}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 262204}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4292673563}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4291231779}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 720987}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4294311980}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4293525627}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 524354}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4291559464}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 3342387}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 131138}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_foot, 5, {{sim_issue_building_build_udef, 0}, {-1, 524615}, {-1, 4294901790}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_gather, 5, {{-1, 3}, {-2, 0}, {-1, 1120}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 2}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 7}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 16}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_free, 1, {{sim_issue_building_build_gathered, 0}}, {-1, 0}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 0}}, {-1, 65538}},
    {sim_issue_building_build_calls_position, 2, {{sim_issue_building_build_squad, 0}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_measure, 2, {{sim_issue_building_build_squad, 0}, {-1, 1}}, {-1, 100}},
    {sim_issue_building_build_calls_place, 5, {{-1, 3}, {-2, 0}, {-1, 560}, {sim_issue_building_build_defs, 1352}, {-2, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_probe, 7, {{-1, 1}, {-1, 1655641061}, {-1, 65537}, {-1, 917518}, {-1, 196611}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {sim_issue_building_build_calls_piece, 3, {{-1, 3}, {sim_issue_building_build_units, 0}, {-1, 1}}, {-1, 0}},
    {sim_issue_building_build_calls_script, 6, {{-2, 0}, {-1, 14}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 0}}, {sim_issue_building_build_answers, 36}},
    {sim_issue_building_build_calls_queue, 11, {{-1, 16783875}, {-1, 0}, {sim_issue_building_build_units, 0}, {-1, 0}, {-2, 0}, {-1, 2}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases swsjzmxgjz.
// clang-format on

constexpr uint32_t k_order_bytes = 0x72;
constexpr int32_t k_tiles = 258;
constexpr uint8_t k_sea = 10;

struct AnyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct Row {
    const char* called{};
    uint32_t argc{};
    AnyRef args[11]{};
    AnyRef result{};
    const LoggedPoint* point{};
};

struct Test {
    World w{};
    World before{};
    const char* name = "";
    Row rows[400]{};
    uint32_t row_count = 0;
    uint32_t next = 0;
    uint32_t random = 0;
    uint32_t seed = 0;
    bool cleared = false;
    KingdomsUnit* unit = nullptr;
    SeatPicture pictures[k_seat_count]{};
    SeatPicture* seats[k_seat_count]{};
    KingdomsUnit* near[16]{};
    MapPlot plots[k_tiles * k_tiles]{};
    KingdomsOrder orders[7]{};
    uint8_t used[7]{};
    KingdomsPlayer owner{};
    OrderQueueEnv queue{};
    OrderPieceStore store{};
    OrderPieceEnv pieces{};
    oa::kingdoms::sim::map::MapWorld map_world{};
    oa::kingdoms::sim::map::FootprintHooks footprint{};
    OrderChoiceHooks choice{};
    VtolBuildHooks build_hooks{};
    BuildSiteHooks hooks{};
};

Test t;

uint8_t* at(int8_t buffer, uint64_t offset) {
    return t.w.bytes + t.w.base[buffer] + offset;
}

template <typename R>
R& rec(int8_t buffer, uint32_t offset = 0) {
    return *reinterpret_cast<R*>(at(buffer, offset));
}

uint32_t read32(const uint8_t* p) {
    uint32_t word = 0;
    std::memcpy(&word, p, 4);
    return word;
}

uint32_t encode(int8_t buffer, int64_t offset) {
    if (buffer == -1)
        return static_cast<uint32_t>(offset);
    if (buffer < 0)
        return 0;
    if (buffer == buffer_orders)
        return static_cast<uint32_t>(offset) / k_order_bytes;
    return (static_cast<uint32_t>(buffer + 1) << 20) | static_cast<uint32_t>(offset);
}

template <typename E>
constexpr uint32_t width() {
    if constexpr (requires(E e) { e.buffer; })
        return 4;
    else
        return sizeof(E);
}

template <typename T>
void put_field(World& w, int8_t buffer, uint32_t offset, const T& value) {
    uint8_t* to = w.bytes + w.base[buffer] + offset;
    if constexpr (std::is_array_v<T>) {
        using E = std::remove_cv_t<std::remove_extent_t<T>>;
        for (std::size_t i = 0; i < std::extent_v<T>; ++i)
            put_field(w, buffer, offset + static_cast<uint32_t>(i) * width<E>(), value[i]);
    } else if constexpr (requires { value.buffer; }) {
        const uint32_t word = encode(value.buffer, value.offset);
        std::memcpy(to, &word, 4);
    } else {
        std::memcpy(to, &value, sizeof(T));
    }
}

uint8_t* decode(uint32_t ref) {
    if (ref == 0)
        return nullptr;
    if (ref < (1u << 20))
        return at(buffer_orders, static_cast<uint64_t>(ref) * k_order_bytes);
    return at(static_cast<int8_t>((ref >> 20) - 1), ref & 0xfffffu);
}

template <typename R>
R* as(uint32_t ref) {
    return reinterpret_cast<R*>(decode(ref));
}

const uint8_t* address_of(const AnyRef& ref) {
    if (ref.buffer < 0)
        return nullptr;
    return at(ref.buffer, static_cast<uint64_t>(ref.offset));
}

void fail(const char* what) {
    std::printf("case %s: %s\n", t.name, what);
    OA_CHECK(false);
}

void same_ref(const AnyRef& ref, const void* engine, const char* what) {
    const bool null_ref = ref.buffer == -1 && ref.offset == 0;
    if (null_ref ? engine != nullptr : address_of(ref) != engine)
        fail(what);
}

void same_value(const AnyRef& ref, int64_t value, const char* what) {
    // A word that happened to read as an address on the game's stack or in its image was not
    // kept.
    if (ref.buffer == -2 || ref.buffer == -3)
        return;
    if (ref.buffer != -1 || static_cast<uint32_t>(ref.offset) != static_cast<uint32_t>(value))
        fail(what);
}

void same_point(const Row& row, const CellPoint& point, const char* what) {
    if (row.point == nullptr || row.point->x != point.x || row.point->y != point.y ||
        row.point->z != point.z)
        fail(what);
}

bool skipped(const char* called) {
    for (const char* name : {"gather", "foot", "free", "vec_free", "vec_noop", "alloc"}) {
        if (std::strcmp(called, name) == 0)
            return true;
    }
    return false;
}

const Row& expect(const char* called) {
    static const Row none{""};
    while (t.next < t.row_count && skipped(t.rows[t.next].called))
        ++t.next;
    if (t.next >= t.row_count) {
        std::printf("case %s: a call to %s the game did not make\n", t.name, called);
        OA_CHECK(false);
        return none;
    }
    const Row& row = t.rows[t.next++];
    if (oa::platform::environment_value("OA_TEST_TRACE").has_value())
        std::printf("  %s: %s\n", t.name, row.called);
    if (std::strncmp(row.called, called, std::strlen(called)) != 0) {
        std::printf("case %s: called %s where the game called %s\n", t.name, called, row.called);
        OA_CHECK(false);
    }
    return row;
}

// The answers buffer: what the game's stubs wrote.
int32_t answer(uint32_t offset) {
    return static_cast<int32_t>(read32(at(buffer_answers, offset)));
}

template <typename Ref>
AnyRef any(const Ref& ref) {
    return AnyRef{ref.buffer, ref.offset};
}

template <typename Case, typename Call, std::size_t N>
void take_calls(
    const Case& c,
    const Call (&calls)[N],
    const char* const* names,
    const LoggedPoint* points,
    std::size_t point_count
) {
    t.row_count = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const uint32_t index = c.first_call + i;
        const Call& call = calls[index];
        Row& row = t.rows[t.row_count++];
        row.called = names[call.called];
        row.argc = call.argument_count;
        for (uint32_t a = 0; a < call.argument_count; ++a)
            row.args[a] = any(call.arguments[a]);
        row.result = any(call.result);
        row.point = nullptr;
        for (std::size_t p = 0; p < point_count; ++p) {
            if (points[p].call == index)
                row.point = &points[p];
        }
    }
}

// Fakes of the calls the game made.

uint8_t fake_position(void*, const BuildSquad& squad, CellPoint& point) {
    const Row& row = expect("position");
    same_ref(row.args[0], &squad, "position: squad");
    if (std::strcmp(row.called, "position") == 0) {
        point = {answer(0x0), answer(0x4), answer(0x8)};
    } else {
        const int32_t slot = static_cast<int32_t>(std::strtol(row.called + 9, nullptr, 10));
        const int32_t k = (slot - builder_slot_first) / 2;
        point = {
            answer(0x2c + 4 * static_cast<uint32_t>(k)),
            0,
            answer(0x6c + 4 * static_cast<uint32_t>(k % 4))
        };
    }
    return static_cast<uint8_t>(row.result.offset);
}

void fake_query_position(void*, uint32_t seat_index, CellPoint& point) {
    const Row& row = expect("query_position");
    same_value(row.args[0], seat_index, "query position: seat");
    point = {answer(0xc), answer(0x10), answer(0x14)};
}

int32_t tally(const char* called, const BuildSquad& squad, int32_t which) {
    const Row& row = expect(called);
    same_ref(row.args[0], &squad, "tally: squad");
    same_value(row.args[1], which, "tally: which");
    return static_cast<int32_t>(row.result.offset);
}

int32_t fake_measure(void*, const BuildSquad& squad, int32_t which) {
    return tally("measure", squad, which);
}

int32_t fake_count(void*, const BuildSquad& squad, int32_t which) {
    return tally("count", squad, which);
}

int32_t fake_progress(void*, const BuildSquad& squad, int32_t which) {
    return tally("progress", squad, which);
}

const ScriptKind* fake_order_kind(void*, uint8_t) {
    const Row& row = expect("kind");
    return reinterpret_cast<const ScriptKind*>(address_of(row.result));
}

uint8_t fake_order_id(void*, const char*) {
    expect("order_id");
    return static_cast<uint8_t>(answer(0x20));
}

uint32_t fake_piece(void*, uint32_t seat_index, const KingdomsUnit& unit, int32_t flag) {
    const Row& row = expect("piece");
    same_value(row.args[0], seat_index, "piece: seat");
    same_ref(row.args[1], &unit, "piece: unit");
    same_value(row.args[2], flag, "piece: flag");
    return static_cast<uint32_t>(row.result.offset);
}

int32_t fake_class(void*, uint32_t seat_index, uint32_t piece) {
    const Row& row = expect("class");
    same_value(row.args[0], seat_index, "class: seat");
    same_value(row.args[1], piece, "class: piece");
    return static_cast<int32_t>(row.result.offset);
}

uint8_t fake_place(
    void*,
    uint32_t seat_index,
    const CellPoint& position,
    int32_t radius,
    const KingdomsUnitDef& definition,
    CellPoint& out
) {
    const Row& row = expect("place");
    same_value(row.args[0], seat_index, "place: seat");
    same_point(row, position, "place: position");
    same_value(row.args[2], radius, "place: radius");
    same_ref(row.args[3], &definition, "place: definition");
    out.x = answer(0x18);
    out.z = answer(0x1c);
    return static_cast<uint8_t>(row.result.offset);
}

uint8_t fake_probe(
    void*,
    void*,
    int32_t origin,
    int32_t ones,
    int32_t cell,
    int32_t pair,
    int32_t one,
    int32_t water
) {
    const Row& row = expect("probe");
    same_value(row.args[1], origin, "probe: unit cell");
    same_value(row.args[2], ones, "probe: ones");
    same_value(row.args[3], cell, "probe: cell");
    same_value(row.args[4], pair, "probe: footprint");
    same_value(row.args[5], one, "probe: one");
    same_value(row.args[6], water, "probe: zero");
    return static_cast<uint8_t>(row.result.offset);
}

void fake_phase(void*, KingdomsPhaseTimer&, int32_t mark) {
    const Row& row = expect("phase");
    same_value(row.args[1], mark, "phase: mark");
}

float fake_shot_cost(void*, const KingdomsWeapon& weapon, const KingdomsUnit&) {
    // The cost over the unit's level factor; every case's level factor is 1.
    float cost = 0;
    std::memcpy(&cost, reinterpret_cast<const uint8_t*>(&weapon) + 0xd4, 4);
    return cost;
}

int32_t fake_reach(void*, const KingdomsWeapon& weapon, const KingdomsUnit& other) {
    const Row& row = expect("reach");
    same_ref(row.args[0], &weapon, "reach: weapon");
    same_ref(row.args[1], &other, "reach: unit");
    return static_cast<int32_t>(row.result.offset);
}

uint8_t fake_behavior(void*, const KingdomsWeapon&) {
    const Row& row = expect("behavior");
    return static_cast<uint8_t>(row.result.offset);
}

void fake_note(void*, oa_ref32 seat, int32_t slot, int32_t zero) {
    const Row& row = expect("note");
    same_ref(row.args[0], decode(seat), "note: seat");
    same_value(row.args[1], slot, "note: slot");
    same_value(row.args[2], zero, "note: zero");
}

void fake_queue(
    void*,
    uint8_t script,
    int32_t second,
    KingdomsUnit* unit,
    int32_t fourth,
    const CellPoint* point,
    int32_t sixth,
    int32_t seventh,
    int32_t eighth,
    int32_t ninth,
    int32_t tenth,
    int32_t eleventh
) {
    const Row& row = expect("queue");
    if ((static_cast<uint64_t>(row.args[0].offset) & 0xffu) != script)
        fail("queue: script");
    same_value(row.args[1], second, "queue: second");
    same_ref(row.args[2], unit, "queue: unit");
    same_value(row.args[3], fourth, "queue: fourth");
    same_point(row, *point, "queue: point");
    const int32_t rest[] = {sixth, seventh, eighth, ninth, tenth, eleventh};
    for (uint32_t k = 0; k < 6; ++k)
        same_value(row.args[5 + k], rest[k], "queue: words");
}

// The routines of other units this unit calls, answering through their own calls.

uint8_t fake_script_index(void*, const char* name) {
    const Row& row = expect("script");
    const bool flyer =
        (rec<KingdomsUnitDef>(buffer_udef).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    const char* wanted = "";
    switch (row.args[1].offset) {
    case 2:
        wanted = flyer ? "VTOL_MOVE" : "MOVE_GROUND";
        break;
    case 9:
        wanted = flyer ? "VTOL_PATROL" : "PATROL";
        break;
    case 14:
        wanted = flyer ? "VTOL_MOBILEBUILD" : "MOBILEBUILD";
        break;
    default:
        break;
    }
    if (std::strcmp(name, wanted) != 0)
        fail("script: kind");
    same_ref(row.args[2], t.unit, "script: unit");
    return *address_of(row.result);
}

const KingdomsUnitDef* choice_definition(void*, const KingdomsUnit& unit) {
    return as<KingdomsUnitDef>(unit.def);
}

void release_build_piece(void*, uint32_t) {
    const Row& row = expect("clear");
    same_ref(row.args[0], t.unit, "clear: unit");
    same_value(row.args[1], 0, "clear: flag");
    t.cleared = true;
}

// The issue by name asks for the type, then adjusts the count by the amount it was given,
// which the game's call received as its third word. An empty piece list issues that amount.
int64_t g_amount = 0;
// Set when the type is asked for, cleared when the amount is issued: the gate always issues.
bool g_issue_owed = false;

uint16_t fake_type_id(void*, const char* name) {
    const Row& row = expect("issue_by_name");
    same_ref(row.args[0], name, "issue by name: name");
    same_ref(row.args[1], t.unit, "issue by name: unit");
    g_amount = row.args[2].offset;
    g_issue_owed = true;
    return 1;
}

uint8_t fake_named_index(void*, const char*) {
    return 1;
}

const OrderScript* fake_script(void*, uint8_t) {
    static const OrderScript script{};
    return &script;
}

// Resolvers.

template <typename R>
R* resolve(void*, oa_ref32 ref) {
    return as<R>(ref);
}

oa_ref32 list_entry(void*, oa_ref32 position) {
    return read32(decode(position));
}

void* motion_probe(void*, oa_ref32 motion) {
    uint8_t* word = decode(motion) + 4;
    return read32(word) != 0 ? word : nullptr;
}

void bind() {
    BuildSiteHooks& h = t.hooks;
    h = {};
    h.links.seat_at = resolve<KingdomsPlayer>;
    h.links.table_at = resolve<BuildSquadTable>;
    h.links.squad_at = resolve<BuildSquad>;
    h.links.state_at = resolve<SquadState>;
    h.links.list_entry = list_entry;
    h.links.unit_at = resolve<KingdomsUnit>;
    h.order_at = resolve<KingdomsOrder>;
    h.unit_definition = [](void*, oa_ref32 ref) -> const KingdomsUnitDef* {
        return as<KingdomsUnitDef>(ref);
    };
    h.definition_array = [](void*, oa_ref32 ref) -> const KingdomsUnitDef* {
        return as<KingdomsUnitDef>(ref);
    };
    h.weapon_at = [](void*, oa_ref32 ref) -> const KingdomsWeapon* {
        return as<KingdomsWeapon>(ref);
    };
    h.pool_at = [](void*, oa_ref32 ref) -> const KingdomsPlayerPool* {
        return as<KingdomsPlayerPool>(ref);
    };
    h.motion_probe = motion_probe;
    h.squad_position = fake_position;
    h.query_position = fake_query_position;
    h.site_measure = fake_measure;
    h.order_count = fake_count;
    h.build_progress = fake_progress;
    h.order_kind = fake_order_kind;
    h.order_id = fake_order_id;
    h.piece_index = fake_piece;
    h.piece_class = fake_class;
    h.place_footprint = fake_place;
    h.probe_cell = fake_probe;
    h.phase_mark = fake_phase;
    h.shot_cost = fake_shot_cost;
    h.weapon_reach = fake_reach;
    h.weapon_behavior = fake_behavior;
    h.note_empty_slot = fake_note;
    h.queue_script = fake_queue;

    t.choice = {};
    t.choice.script_index = fake_script_index;
    t.choice.definition_of = choice_definition;
    h.choice = &t.choice;

    for (int32_t s = 0; s < k_seat_count; ++s) {
        t.pictures[s] = {};
        t.seats[s] = &t.pictures[s];
    }
    h.seat_pictures = t.seats;

    // Keep the recorded six order slots and a spare for a new build.
    std::memcpy(t.orders, at(buffer_orders, 0), sizeof(KingdomsOrder) * 6);
    for (uint32_t i = 1; i < 6; ++i) {
        t.used[i] = 1;
        t.orders[i].link_pad = i;
        if (t.orders[i].kind == 0)
            t.orders[i].kind = 1;
    }
    t.used[6] = 0;
    t.store = {t.orders, t.used, 7, 5};
    t.owner.occupied = 1;
    t.owner.status = 1;
    t.queue.game = &rec<KingdomsGame>(buffer_game);
    t.queue.orders = &t.store;
    t.queue.units = &rec<KingdomsUnit>(buffer_units);
    t.queue.unit_count = 8;
    t.queue.hooks.release_piece = release_build_piece;
    t.queue.hooks.player_from_ref = [](void*, oa_ref32) { return &t.owner; };
    t.queue.hooks.script_at = fake_script;
    t.pieces = {};
    t.pieces.queue = &t.queue;
    t.pieces.draw_state = &t.random;
    t.pieces.hooks.script_by_kind = fake_script;
    h.pieces = &t.pieces;

    t.map_world = {};
    t.map_world.game = &rec<KingdomsGame>(buffer_game);
    t.map_world.plots = t.plots;
    t.map_world.units = &rec<KingdomsUnit>(buffer_units);
    t.map_world.units_end = &rec<KingdomsUnit>(buffer_units, 0x138 * 7);
    t.footprint = {};
    h.map_world = &t.map_world;
    h.footprint = &t.footprint;

    t.build_hooks = {};
    t.build_hooks.type_id = fake_type_id;
    t.build_hooks.find_named_index = fake_named_index;
    h.build_by_name = &t.build_hooks;
}

/// Lays the buffers out, loads the case, and gives the engine what the routines it calls read.
template <typename Case>
void begin(const Case& c, const char* routine) {
    t.name = routine;
    if constexpr (requires { c.name; })
        t.name = c.name;
    if (oa::platform::environment_value("OA_TEST_TRACE").has_value())
        std::printf("begin %s\n", t.name);
    std::memset(t.w.bytes, 0, sizeof t.w.bytes);
    uint32_t place = 0;
    for (int8_t b = 0; b < buffer_count; ++b) {
        t.w.base[b] = place;
        place += (buffer_sizes[b] + 15u) & ~15u;
    }
    load_fields(c, t.w);
    t.row_count = 0;
    t.next = 0;
    t.cleared = false;
    t.unit = nullptr;
    bind();
    t.seed = static_cast<uint32_t>(answer(0x7c));
    t.random = t.seed;

    // The footprint test's map: every cell refused unless the game was told a cell is legal.
    KingdomsGame& game = rec<KingdomsGame>(buffer_game);
    game.map_tiles_x = k_tiles;
    game.map_tiles_y = k_tiles;
    game.sea_level = k_sea;
    game.periodic_seat = 0xff;
    for (MapPlot& plot : t.plots)
        plot = MapPlot{0, 0, 0, 0, 0, 0, oa::kingdoms::sim::map::feature_none, 0, 0, 0};
    // A flagged order the piece drop must leave alone: only a drop with a nonzero flag walks it.
    rec<KingdomsUnit>(buffer_units).flagged_node_list = 5;
    KingdomsUnitDef& own = rec<KingdomsUnitDef>(buffer_udef);
    own.bmcode = 1;
    own.footprint_x = 1;
    own.footprint_z = 1;
}

/// Paints the cells the game tested, gives the gather its units, and keeps the bytes before.
void ready() {
    for (uint32_t i = 0; i < t.row_count; ++i) {
        const Row& row = t.rows[i];
        if (std::strcmp(row.called, "foot") != 0)
            continue;
        if (row.args[2].buffer != -1)
            continue; // a cell word that reads as an address is off the map, and refused there
        const auto cell = static_cast<uint32_t>(row.args[2].offset);
        const auto x = static_cast<int32_t>(cell & 0xffffu);
        const auto z = static_cast<int32_t>(cell >> 16);
        if (x + 1 >= k_tiles || z + 1 >= k_tiles) {
            if (row.result.offset != 0)
                fail("a legal cell is off the painted map");
            continue;
        }
        const uint8_t height = row.result.offset != 0 ? k_sea : 0;
        MapPlot& plot = t.plots[z * k_tiles + x];
        plot.low_height = height;
        plot.high_height = height;
    }
    int32_t count = 0;
    for (uint32_t k = 0; k < 16; ++k) {
        const uint32_t ref = read32(at(buffer_gathered, 4 * k));
        if (ref != 0)
            t.near[count++] = as<KingdomsUnit>(ref);
    }
    const uint8_t seat = rec<BuildSquadTable>(buffer_table).seat_index;
    if (seat < k_seat_count)
        t.pictures[seat].primary = {t.near, count, 16};
    std::memcpy(t.before.bytes, t.w.bytes, sizeof t.w.bytes);
}

/// Every call the game made was made, and the draw state is the game's.
template <typename Case>
void finish(const Case& c) {
    if (g_issue_owed) {
        OA_CHECK(t.used[6] == 1 && t.orders[6].kind == 1);
        OA_CHECK(t.orders[6].extra == g_amount);
        OA_CHECK(t.unit != nullptr && t.unit->node_list == 6);
        g_issue_owed = false;
    }
    while (t.next < t.row_count && skipped(t.rows[t.next].called))
        ++t.next;
    if (t.next != t.row_count) {
        std::printf("case %s: the game called %s next\n", t.name, t.rows[t.next].called);
        OA_CHECK(false);
    }
    if constexpr (requires { c.seed_written; }) {
        // The recorder states only the bytes of the draw state that changed; an unchanged byte
        // reads as zero there.
        uint32_t wanted = t.seed;
        if (c.seed_written) {
            wanted = 0;
            for (uint32_t k = 0; k < 32; k += 8) {
                const uint32_t after = (c.seed_after >> k) & 0xffu;
                const uint32_t kept = (t.seed >> k) & 0xffu;
                const uint32_t mine = (t.random >> k) & 0xffu;
                wanted |= (after == 0 && mine == kept ? kept : after) << k;
            }
        }
        if (oa::platform::environment_value("OA_TEST_TRACE").has_value())
            std::printf(
                "  %s: draw %u, game %u, written %d\n",
                t.name,
                t.random,
                c.seed_after,
                c.seed_written ? 1 : 0
            );
        if (t.random != wanted) {
            std::printf("case %s: draw state %u, the game's %u\n", t.name, t.random, wanted);
            OA_CHECK(false);
        }
    }
}

/// The buffers hold the bytes before, with the game's changes. A dropped piece unlinks the
/// unit's first order. Issuing a build installs the new head on the issuing unit. Both
/// calls were stubbed in these cases.
template <typename Change, std::size_t N>
void check_bytes(const Change (&changes)[N], uint32_t first, uint32_t count) {
    static uint8_t wanted[k_world_bytes];
    std::memcpy(wanted, t.before.bytes, sizeof wanted);
    for (uint32_t i = first; i < first + count && i < N; ++i)
        wanted[t.w.base[changes[i].buffer] + changes[i].offset] = changes[i].value;
    if (t.used[6] != 0 && t.unit != nullptr) {
        const auto unit_offset = reinterpret_cast<const uint8_t*>(t.unit) - t.w.bytes;
        const oa_ref32 head = 6;
        std::memcpy(wanted + unit_offset + offsetof(KingdomsUnit, node_list), &head, sizeof head);
    }
    for (int8_t b = 0; b < buffer_count; ++b) {
        if (b == buffer_selbuf)
            continue;
        for (uint32_t k = 0; k < buffer_sizes[b]; ++k) {
            const uint32_t at_byte = t.w.base[b] + k;
            if (t.cleared && b == buffer_units && k >= 0x60 && k < 0x64)
                continue;
            if (t.w.bytes[at_byte] != wanted[at_byte]) {
                std::printf("case %s: buffer %d byte %u\n", t.name, b, k);
                OA_CHECK(false);
                return;
            }
        }
    }
}

struct NoChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

constexpr NoChange k_no_changes[1] = {};

template <typename Case>
void check_unchanged(const Case&) {
    check_bytes(k_no_changes, 0, 0);
}

template <typename Case, typename Change, std::size_t N>
void check_changes(const Case& c, const Change (&changes)[N]) {
    check_bytes(changes, c.first_change, c.change_count);
}

KingdomsGame& game_of() {
    return rec<KingdomsGame>(buffer_game);
}

BuildSquad& squad_of() {
    return rec<BuildSquad>(buffer_squad);
}

template <typename Ref>
KingdomsUnit* unit_of(const Ref& ref) {
    return reinterpret_cast<KingdomsUnit*>(decode(encode(ref.buffer, ref.offset)));
}

void run_spacing() {
    for (const auto& c : build_spacing_cases)
        OA_CHECK(build_spacing(c.mode) == c.result);
    for (const auto& c : build_spacing_scaled_cases)
        OA_CHECK(build_spacing_scaled(c.mode) == c.result);
}

void run_radius() {
    for (const auto& c : build_search_radius_cases) {
        begin(c, "radius");
        take_calls(c, build_search_radius_calls, build_search_radius_called_names, nullptr, 0);
        ready();
        int32_t& out = rec<int32_t>(buffer_out);
        OA_CHECK(build_search_radius(squad_of(), c.mode, out, t.hooks) == c.result);
        finish(c);
        check_changes(c, build_search_radius_changes);
    }
}

void run_yard() {
    for (const auto& c : squad_has_yard_solid_piece_cases) {
        begin(c, "yard");
        ready();
        const auto* definitions = as<KingdomsUnitDef>(read32(at(buffer_game, 0x175c4)));
        OA_CHECK(squad_has_yard_solid_piece(squad_of(), definitions, t.hooks) == c.result);
        finish(c);
        check_unchanged(c);
    }
}

void run_saved() {
    for (const auto& c : saved_build_unit_cases) {
        begin(c, "saved");
        ready();
        auto* pool = as<KingdomsUnit>(read32(at(buffer_game, 0x14e84)));
        auto* pool_end = as<KingdomsUnit>(read32(at(buffer_game, 0x14e88)));
        const KingdomsUnit* got = saved_build_unit(squad_of(), pool, pool_end, t.hooks.links);
        same_ref(any(c.result), got, "saved unit");
        finish(c);
        check_unchanged(c);
    }
}

void run_remember() {
    for (const auto& c : remember_build_unit_cases) {
        begin(c, "remember");
        ready();
        remember_build_unit(squad_of(), unit_of(c.unit_arg), t.hooks.links);
        finish(c);
        check_changes(c, remember_build_unit_changes);
    }
}

void run_paired() {
    for (const auto& c : paired_squad_count_cases) {
        begin(c, "paired");
        ready();
        OA_CHECK(paired_squad_count(squad_of(), t.hooks.links) == c.result);
        finish(c);
        check_unchanged(c);
    }
}

void run_slots() {
    for (const auto& c : open_builder_slot_cases) {
        begin(c, "open slot");
        take_calls(c, open_builder_slot_calls, open_builder_slot_called_names, nullptr, 0);
        ready();
        OA_CHECK(open_builder_slot(rec<BuildSquadTable>(buffer_table), t.hooks) == c.result);
        finish(c);
        check_changes(c, open_builder_slot_changes);
    }
    for (const auto& c : find_empty_high_squad_slot_cases) {
        begin(c, "high slot");
        ready();
        OA_CHECK(
            find_empty_high_squad_slot(rec<BuildSquadTable>(buffer_table), t.hooks.links) ==
            c.result
        );
        finish(c);
        check_unchanged(c);
    }
}

void run_nearest() {
    for (const auto& c : nearest_builder_squad_cases) {
        begin(c, "nearest");
        take_calls(c, nearest_builder_squad_calls, nearest_builder_squad_called_names, nullptr, 0);
        ready();
        const CellPoint& point = rec<CellPoint>(buffer_point);
        OA_CHECK(
            nearest_builder_squad(rec<BuildSquadTable>(buffer_table), point, t.hooks) == c.result
        );
        finish(c);
        check_unchanged(c);
    }
    for (const auto& c : nearest_builder_squad_under_quota_cases) {
        begin(c, "nearest under quota");
        take_calls(
            c,
            nearest_builder_squad_under_quota_calls,
            nearest_builder_squad_under_quota_called_names,
            nullptr,
            0
        );
        ready();
        const CellPoint& point = rec<CellPoint>(buffer_point);
        OA_CHECK(
            nearest_builder_squad_under_quota(rec<BuildSquadTable>(buffer_table), point, t.hooks) ==
            c.result
        );
        finish(c);
        check_unchanged(c);
    }
}

void run_gate() {
    for (const auto& c : sim_gate_building_build_cases) {
        begin(c, "gate");
        take_calls(
            c, sim_gate_building_build_calls, sim_gate_building_build_called_names, nullptr, 0
        );
        ready();
        t.unit = unit_of(c.unit_arg);
        sim_gate_building_build(squad_of(), *t.unit, game_of(), t.random, t.hooks);
        finish(c);
        check_unchanged(c);
    }
}

void run_scatter() {
    for (const auto& c : issue_scattered_build_cases) {
        begin(c, "scatter");
        take_calls(
            c,
            issue_scattered_build_calls,
            issue_scattered_build_called_names,
            issue_scattered_build_points,
            std::size(issue_scattered_build_points)
        );
        ready();
        t.unit = unit_of(c.unit_arg);
        issue_scattered_build(squad_of(), *t.unit, game_of(), t.random, t.hooks);
        finish(c);
        check_unchanged(c);
    }
}

void run_seek() {
    for (const auto& c : sim_seek_build_site_cases) {
        begin(c, "seek");
        take_calls(
            c,
            sim_seek_build_site_calls,
            sim_seek_build_site_called_names,
            sim_seek_build_site_points,
            std::size(sim_seek_build_site_points)
        );
        ready();
        t.unit = unit_of(c.unit_arg);
        sim_seek_build_site(squad_of(), *t.unit, c.commit, game_of(), t.random, t.hooks);
        finish(c);
        check_changes(c, sim_seek_build_site_changes);
    }
}

void run_issue() {
    for (const auto& c : sim_issue_building_build_cases) {
        begin(c, "issue");
        take_calls(
            c,
            sim_issue_building_build_calls,
            sim_issue_building_build_called_names,
            sim_issue_building_build_points,
            std::size(sim_issue_building_build_points)
        );
        ready();
        t.unit = unit_of(c.unit_arg);
        sim_issue_building_build(squad_of(), *t.unit, c.commit, game_of(), t.random, t.hooks);
        finish(c);
        check_changes(c, sim_issue_building_build_changes);
    }
}

/// The squad records keep the game's offsets on every host.
void test_records() {
    OA_CHECK(sizeof(SquadState) == 0xc4);
    OA_CHECK(offsetof(SquadState, values) == 0xc);
    OA_CHECK(offsetof(SquadState, units_begin) == 0xb8);
    OA_CHECK(sizeof(BuildSquad) == 0x14);
    OA_CHECK(offsetof(BuildSquad, seat_index) == 0x10);
    OA_CHECK(sizeof(BuildSquadTable) == 0x1a7);
    OA_CHECK(offsetof(BuildSquadTable, ready_tick) == 0xd);
    OA_CHECK(offsetof(BuildSquadTable, squads) == 0x11);
    OA_CHECK(offsetof(BuildSquadTable, opening_done) == 0x1a6);
}

#ifndef _WIN32
/// Runs `body` in a child and tells whether it ended the program naming `text`.
bool ends_naming(void (*body)(), const char* text) {
    int fds[2];
    if (pipe(fds) != 0)
        return false;
    std::fflush(stdout);
    const pid_t child = fork();
    if (child == 0) {
        dup2(fds[1], 2);
        close(fds[0]);
        body();
        _exit(0);
    }
    close(fds[1]);
    char text_read[512]{};
    const ssize_t got = read(fds[0], text_read, sizeof text_read - 1);
    close(fds[0]);
    int status = 0;
    waitpid(child, &status, 0);
    return WIFSIGNALED(status) && got > 0 && std::strstr(text_read, text) != nullptr;
}

std::size_t g_probe_case = 0;

void paired_with_slot(int32_t slot) {
    begin(paired_squad_count_cases[0], "paired");
    ready();
    rec<SquadState>(buffer_state).values[squad_value_paired_slot] = slot;
    static_cast<void>(paired_squad_count(squad_of(), t.hooks.links));
}

void issue_without_motion() {
    const auto& c = sim_issue_building_build_cases[g_probe_case];
    begin(c, "issue");
    take_calls(
        c,
        sim_issue_building_build_calls,
        sim_issue_building_build_called_names,
        sim_issue_building_build_points,
        std::size(sim_issue_building_build_points)
    );
    ready();
    t.unit = unit_of(c.unit_arg);
    t.unit->motion = 0;
    sim_issue_building_build(squad_of(), *t.unit, c.commit, game_of(), t.random, t.hooks);
}

/// A reference that names nothing ends the program and says what was missing.
void test_missing_records() {
    OA_CHECK(ends_naming([] { paired_with_slot(-1); }, "missing record: squad slot"));
    OA_CHECK(
        ends_naming([] { paired_with_slot(squad_table_slot_count); }, "missing record: squad slot")
    );
    OA_CHECK(ends_naming([] { paired_with_slot(0); }, "missing record: squad\n"));
    bool found = false;
    for (std::size_t k = 0; k < std::size(sim_issue_building_build_cases) && !found; ++k) {
        const auto& c = sim_issue_building_build_cases[k];
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto called = sim_issue_building_build_calls[c.first_call + i].called;
            if (std::strcmp(sim_issue_building_build_called_names[called], "probe") == 0) {
                g_probe_case = k;
                found = true;
                break;
            }
        }
    }
    OA_CHECK(found);
    OA_CHECK(ends_naming(issue_without_motion, "missing record: unit motion"));
}
#endif

void run_all() {
    test_records();
    run_spacing();
    run_radius();
    run_yard();
    run_saved();
    run_remember();
    run_paired();
    run_slots();
    run_nearest();
    run_gate();
    run_scatter();
    run_seek();
    run_issue();
#ifndef _WIN32
    test_missing_records();
#endif
}

} // namespace

int main() {
    OA_CHECK(build_sites_not_implemented.size() == 0);
    run_all();
    return oa::test::check_exit_status();
}
