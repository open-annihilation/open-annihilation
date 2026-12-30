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
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <type_traits>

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
    if constexpr (requires { c.units_u0_flags; })
        put_field(w, buffer_units, 0x130, c.units_u0_flags);
    if constexpr (requires { c.units_u1_type; })
        put_field(w, buffer_units, 0x138, c.units_u1_type);
    if constexpr (requires { c.units_u1_slot; })
        put_field(w, buffer_units, 0x13a, c.units_u1_slot);
    if constexpr (requires { c.units_u1_node; })
        put_field(w, buffer_units, 0x198, c.units_u1_node);
    if constexpr (requires { c.units_u1_x; })
        put_field(w, buffer_units, 0x1a0, c.units_u1_x);
    if constexpr (requires { c.units_u1_y; })
        put_field(w, buffer_units, 0x1a4, c.units_u1_y);
    if constexpr (requires { c.units_u1_z; })
        put_field(w, buffer_units, 0x1a8, c.units_u1_z);
    if constexpr (requires { c.units_u1_activity; })
        put_field(w, buffer_units, 0x24c, c.units_u1_activity);
    if constexpr (requires { c.units_u1_flags; })
        put_field(w, buffer_units, 0x268, c.units_u1_flags);
    if constexpr (requires { c.units_u2_type; })
        put_field(w, buffer_units, 0x270, c.units_u2_type);
    if constexpr (requires { c.units_u2_node; })
        put_field(w, buffer_units, 0x2d0, c.units_u2_node);
    if constexpr (requires { c.units_u2_x; })
        put_field(w, buffer_units, 0x2d8, c.units_u2_x);
    if constexpr (requires { c.units_u2_y; })
        put_field(w, buffer_units, 0x2dc, c.units_u2_y);
    if constexpr (requires { c.units_u2_z; })
        put_field(w, buffer_units, 0x2e0, c.units_u2_z);
    if constexpr (requires { c.units_u2_activity; })
        put_field(w, buffer_units, 0x384, c.units_u2_activity);
    if constexpr (requires { c.units_u2_flags; })
        put_field(w, buffer_units, 0x3a0, c.units_u2_flags);
    if constexpr (requires { c.units_u3_type; })
        put_field(w, buffer_units, 0x3a8, c.units_u3_type);
    if constexpr (requires { c.units_u3_node; })
        put_field(w, buffer_units, 0x408, c.units_u3_node);
    if constexpr (requires { c.units_u3_x; })
        put_field(w, buffer_units, 0x410, c.units_u3_x);
    if constexpr (requires { c.units_u3_y; })
        put_field(w, buffer_units, 0x414, c.units_u3_y);
    if constexpr (requires { c.units_u3_z; })
        put_field(w, buffer_units, 0x418, c.units_u3_z);
    if constexpr (requires { c.units_u3_activity; })
        put_field(w, buffer_units, 0x4bc, c.units_u3_activity);
    if constexpr (requires { c.units_u3_flags; })
        put_field(w, buffer_units, 0x4d8, c.units_u3_flags);
    if constexpr (requires { c.units_u4_type; })
        put_field(w, buffer_units, 0x4e0, c.units_u4_type);
    if constexpr (requires { c.units_u4_node; })
        put_field(w, buffer_units, 0x540, c.units_u4_node);
    if constexpr (requires { c.units_u4_x; })
        put_field(w, buffer_units, 0x548, c.units_u4_x);
    if constexpr (requires { c.units_u4_y; })
        put_field(w, buffer_units, 0x54c, c.units_u4_y);
    if constexpr (requires { c.units_u4_z; })
        put_field(w, buffer_units, 0x550, c.units_u4_z);
    if constexpr (requires { c.units_u4_activity; })
        put_field(w, buffer_units, 0x5f4, c.units_u4_activity);
    if constexpr (requires { c.units_u4_flags; })
        put_field(w, buffer_units, 0x610, c.units_u4_flags);
    if constexpr (requires { c.units_u5_type; })
        put_field(w, buffer_units, 0x618, c.units_u5_type);
    if constexpr (requires { c.units_u5_slot; })
        put_field(w, buffer_units, 0x61a, c.units_u5_slot);
    if constexpr (requires { c.units_u5_node; })
        put_field(w, buffer_units, 0x678, c.units_u5_node);
    if constexpr (requires { c.units_u5_x; })
        put_field(w, buffer_units, 0x680, c.units_u5_x);
    if constexpr (requires { c.units_u5_y; })
        put_field(w, buffer_units, 0x684, c.units_u5_y);
    if constexpr (requires { c.units_u5_z; })
        put_field(w, buffer_units, 0x688, c.units_u5_z);
    if constexpr (requires { c.units_u5_activity; })
        put_field(w, buffer_units, 0x72c, c.units_u5_activity);
    if constexpr (requires { c.units_u5_flags; })
        put_field(w, buffer_units, 0x748, c.units_u5_flags);
    if constexpr (requires { c.units_u6_type; })
        put_field(w, buffer_units, 0x750, c.units_u6_type);
    if constexpr (requires { c.units_u6_node; })
        put_field(w, buffer_units, 0x7b0, c.units_u6_node);
    if constexpr (requires { c.units_u6_x; })
        put_field(w, buffer_units, 0x7b8, c.units_u6_x);
    if constexpr (requires { c.units_u6_y; })
        put_field(w, buffer_units, 0x7bc, c.units_u6_y);
    if constexpr (requires { c.units_u6_z; })
        put_field(w, buffer_units, 0x7c0, c.units_u6_z);
    if constexpr (requires { c.units_u6_activity; })
        put_field(w, buffer_units, 0x864, c.units_u6_activity);
    if constexpr (requires { c.units_u6_flags; })
        put_field(w, buffer_units, 0x880, c.units_u6_flags);
    if constexpr (requires { c.units_u7_type; })
        put_field(w, buffer_units, 0x888, c.units_u7_type);
    if constexpr (requires { c.units_u7_node; })
        put_field(w, buffer_units, 0x8e8, c.units_u7_node);
    if constexpr (requires { c.units_u7_x; })
        put_field(w, buffer_units, 0x8f0, c.units_u7_x);
    if constexpr (requires { c.units_u7_y; })
        put_field(w, buffer_units, 0x8f4, c.units_u7_y);
    if constexpr (requires { c.units_u7_z; })
        put_field(w, buffer_units, 0x8f8, c.units_u7_z);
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
    if constexpr (requires { c.orders_o2_count; })
        put_field(w, buffer_orders, 0x132, c.orders_o2_count);
    if constexpr (requires { c.orders_o2_marks; })
        put_field(w, buffer_orders, 0x13e, c.orders_o2_marks);
    if constexpr (requires { c.orders_o2_next; })
        put_field(w, buffer_orders, 0x14a, c.orders_o2_next);
    if constexpr (requires { c.orders_o3_kind; })
        put_field(w, buffer_orders, 0x15a, c.orders_o3_kind);
    if constexpr (requires { c.orders_o3_count; })
        put_field(w, buffer_orders, 0x1a4, c.orders_o3_count);
    if constexpr (requires { c.orders_o3_marks; })
        put_field(w, buffer_orders, 0x1b0, c.orders_o3_marks);
    if constexpr (requires { c.orders_o3_next; })
        put_field(w, buffer_orders, 0x1bc, c.orders_o3_next);
    if constexpr (requires { c.orders_o4_kind; })
        put_field(w, buffer_orders, 0x1cc, c.orders_o4_kind);
    if constexpr (requires { c.orders_o4_count; })
        put_field(w, buffer_orders, 0x216, c.orders_o4_count);
    if constexpr (requires { c.orders_o4_marks; })
        put_field(w, buffer_orders, 0x222, c.orders_o4_marks);
    if constexpr (requires { c.orders_o4_next; })
        put_field(w, buffer_orders, 0x22e, c.orders_o4_next);
    if constexpr (requires { c.orders_o5_count; })
        put_field(w, buffer_orders, 0x288, c.orders_o5_count);
    if constexpr (requires { c.orders_o5_marks; })
        put_field(w, buffer_orders, 0x294, c.orders_o5_marks);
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
    if constexpr (requires { c.gathered_entries; })
        put_field(w, buffer_gathered, 0x0, c.gathered_entries);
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
    if constexpr (requires { c.bsquads_bs25_ops; })
        put_field(w, buffer_bsquads, 0x1f4, c.bsquads_bs25_ops);
    if constexpr (requires { c.bsquads_bs25_table; })
        put_field(w, buffer_bsquads, 0x1f8, c.bsquads_bs25_table);
    if constexpr (requires { c.bsquads_bs25_state; })
        put_field(w, buffer_bsquads, 0x1fc, c.bsquads_bs25_state);
    if constexpr (requires { c.bsquads_bs27_ops; })
        put_field(w, buffer_bsquads, 0x21c, c.bsquads_bs27_ops);
    if constexpr (requires { c.bsquads_bs27_table; })
        put_field(w, buffer_bsquads, 0x220, c.bsquads_bs27_table);
    if constexpr (requires { c.bsquads_bs27_state; })
        put_field(w, buffer_bsquads, 0x224, c.bsquads_bs27_state);
    if constexpr (requires { c.bsquads_bs29_ops; })
        put_field(w, buffer_bsquads, 0x244, c.bsquads_bs29_ops);
    if constexpr (requires { c.bsquads_bs29_table; })
        put_field(w, buffer_bsquads, 0x248, c.bsquads_bs29_table);
    if constexpr (requires { c.bsquads_bs29_state; })
        put_field(w, buffer_bsquads, 0x24c, c.bsquads_bs29_state);
    if constexpr (requires { c.bsquads_bs31_ops; })
        put_field(w, buffer_bsquads, 0x26c, c.bsquads_bs31_ops);
    if constexpr (requires { c.bsquads_bs31_table; })
        put_field(w, buffer_bsquads, 0x270, c.bsquads_bs31_table);
    if constexpr (requires { c.bsquads_bs31_state; })
        put_field(w, buffer_bsquads, 0x274, c.bsquads_bs31_state);
    if constexpr (requires { c.bsquads_bs33_ops; })
        put_field(w, buffer_bsquads, 0x294, c.bsquads_bs33_ops);
    if constexpr (requires { c.bsquads_bs33_table; })
        put_field(w, buffer_bsquads, 0x298, c.bsquads_bs33_table);
    if constexpr (requires { c.bsquads_bs33_state; })
        put_field(w, buffer_bsquads, 0x29c, c.bsquads_bs33_state);
    if constexpr (requires { c.bsquads_bs35_ops; })
        put_field(w, buffer_bsquads, 0x2bc, c.bsquads_bs35_ops);
    if constexpr (requires { c.bsquads_bs35_table; })
        put_field(w, buffer_bsquads, 0x2c0, c.bsquads_bs35_table);
    if constexpr (requires { c.bsquads_bs35_state; })
        put_field(w, buffer_bsquads, 0x2c4, c.bsquads_bs35_state);
    if constexpr (requires { c.bsquads_bs37_ops; })
        put_field(w, buffer_bsquads, 0x2e4, c.bsquads_bs37_ops);
    if constexpr (requires { c.bsquads_bs37_table; })
        put_field(w, buffer_bsquads, 0x2e8, c.bsquads_bs37_table);
    if constexpr (requires { c.bsquads_bs37_state; })
        put_field(w, buffer_bsquads, 0x2ec, c.bsquads_bs37_state);
    if constexpr (requires { c.bsquads_bs39_ops; })
        put_field(w, buffer_bsquads, 0x30c, c.bsquads_bs39_ops);
    if constexpr (requires { c.bsquads_bs39_table; })
        put_field(w, buffer_bsquads, 0x310, c.bsquads_bs39_table);
    if constexpr (requires { c.bsquads_bs39_state; })
        put_field(w, buffer_bsquads, 0x314, c.bsquads_bs39_state);
    if constexpr (requires { c.bsquads_bs41_ops; })
        put_field(w, buffer_bsquads, 0x334, c.bsquads_bs41_ops);
    if constexpr (requires { c.bsquads_bs41_table; })
        put_field(w, buffer_bsquads, 0x338, c.bsquads_bs41_table);
    if constexpr (requires { c.bsquads_bs41_state; })
        put_field(w, buffer_bsquads, 0x33c, c.bsquads_bs41_state);
    if constexpr (requires { c.bsquads_bs43_ops; })
        put_field(w, buffer_bsquads, 0x35c, c.bsquads_bs43_ops);
    if constexpr (requires { c.bsquads_bs43_table; })
        put_field(w, buffer_bsquads, 0x360, c.bsquads_bs43_table);
    if constexpr (requires { c.bsquads_bs43_state; })
        put_field(w, buffer_bsquads, 0x364, c.bsquads_bs43_state);
    if constexpr (requires { c.bsquads_bs45_ops; })
        put_field(w, buffer_bsquads, 0x384, c.bsquads_bs45_ops);
    if constexpr (requires { c.bsquads_bs45_table; })
        put_field(w, buffer_bsquads, 0x388, c.bsquads_bs45_table);
    if constexpr (requires { c.bsquads_bs45_state; })
        put_field(w, buffer_bsquads, 0x38c, c.bsquads_bs45_state);
    if constexpr (requires { c.bsquads_bs47_ops; })
        put_field(w, buffer_bsquads, 0x3ac, c.bsquads_bs47_ops);
    if constexpr (requires { c.bsquads_bs47_table; })
        put_field(w, buffer_bsquads, 0x3b0, c.bsquads_bs47_table);
    if constexpr (requires { c.bsquads_bs47_state; })
        put_field(w, buffer_bsquads, 0x3b4, c.bsquads_bs47_state);
    if constexpr (requires { c.bsquads_bs49_ops; })
        put_field(w, buffer_bsquads, 0x3d4, c.bsquads_bs49_ops);
    if constexpr (requires { c.bsquads_bs49_table; })
        put_field(w, buffer_bsquads, 0x3d8, c.bsquads_bs49_table);
    if constexpr (requires { c.bsquads_bs49_state; })
        put_field(w, buffer_bsquads, 0x3dc, c.bsquads_bs49_state);
    if constexpr (requires { c.bsquads_bs51_ops; })
        put_field(w, buffer_bsquads, 0x3fc, c.bsquads_bs51_ops);
    if constexpr (requires { c.bsquads_bs51_table; })
        put_field(w, buffer_bsquads, 0x400, c.bsquads_bs51_table);
    if constexpr (requires { c.bsquads_bs51_state; })
        put_field(w, buffer_bsquads, 0x404, c.bsquads_bs51_state);
    if constexpr (requires { c.bsquads_bs53_ops; })
        put_field(w, buffer_bsquads, 0x424, c.bsquads_bs53_ops);
    if constexpr (requires { c.bsquads_bs53_table; })
        put_field(w, buffer_bsquads, 0x428, c.bsquads_bs53_table);
    if constexpr (requires { c.bsquads_bs53_state; })
        put_field(w, buffer_bsquads, 0x42c, c.bsquads_bs53_state);
    if constexpr (requires { c.bsquads_bs55_ops; })
        put_field(w, buffer_bsquads, 0x44c, c.bsquads_bs55_ops);
    if constexpr (requires { c.bsquads_bs55_table; })
        put_field(w, buffer_bsquads, 0x450, c.bsquads_bs55_table);
    if constexpr (requires { c.bsquads_bs55_state; })
        put_field(w, buffer_bsquads, 0x454, c.bsquads_bs55_state);
    if constexpr (requires { c.bsquads_bs57_ops; })
        put_field(w, buffer_bsquads, 0x474, c.bsquads_bs57_ops);
    if constexpr (requires { c.bsquads_bs57_table; })
        put_field(w, buffer_bsquads, 0x478, c.bsquads_bs57_table);
    if constexpr (requires { c.bsquads_bs57_state; })
        put_field(w, buffer_bsquads, 0x47c, c.bsquads_bs57_state);
    if constexpr (requires { c.bsquads_bs59_ops; })
        put_field(w, buffer_bsquads, 0x49c, c.bsquads_bs59_ops);
    if constexpr (requires { c.bsquads_bs59_table; })
        put_field(w, buffer_bsquads, 0x4a0, c.bsquads_bs59_table);
    if constexpr (requires { c.bsquads_bs59_state; })
        put_field(w, buffer_bsquads, 0x4a4, c.bsquads_bs59_state);
    if constexpr (requires { c.bsquads_bs61_ops; })
        put_field(w, buffer_bsquads, 0x4c4, c.bsquads_bs61_ops);
    if constexpr (requires { c.bsquads_bs61_table; })
        put_field(w, buffer_bsquads, 0x4c8, c.bsquads_bs61_table);
    if constexpr (requires { c.bsquads_bs61_state; })
        put_field(w, buffer_bsquads, 0x4cc, c.bsquads_bs61_state);
    if constexpr (requires { c.bsquads_bs63_ops; })
        put_field(w, buffer_bsquads, 0x4ec, c.bsquads_bs63_ops);
    if constexpr (requires { c.bsquads_bs63_table; })
        put_field(w, buffer_bsquads, 0x4f0, c.bsquads_bs63_table);
    if constexpr (requires { c.bsquads_bs63_state; })
        put_field(w, buffer_bsquads, 0x4f4, c.bsquads_bs63_state);
    if constexpr (requires { c.bsquads_bs65_ops; })
        put_field(w, buffer_bsquads, 0x514, c.bsquads_bs65_ops);
    if constexpr (requires { c.bsquads_bs65_table; })
        put_field(w, buffer_bsquads, 0x518, c.bsquads_bs65_table);
    if constexpr (requires { c.bsquads_bs65_state; })
        put_field(w, buffer_bsquads, 0x51c, c.bsquads_bs65_state);
    if constexpr (requires { c.bsquads_bs67_ops; })
        put_field(w, buffer_bsquads, 0x53c, c.bsquads_bs67_ops);
    if constexpr (requires { c.bsquads_bs67_table; })
        put_field(w, buffer_bsquads, 0x540, c.bsquads_bs67_table);
    if constexpr (requires { c.bsquads_bs67_state; })
        put_field(w, buffer_bsquads, 0x544, c.bsquads_bs67_state);
    if constexpr (requires { c.bsquads_bs69_ops; })
        put_field(w, buffer_bsquads, 0x564, c.bsquads_bs69_ops);
    if constexpr (requires { c.bsquads_bs69_table; })
        put_field(w, buffer_bsquads, 0x568, c.bsquads_bs69_table);
    if constexpr (requires { c.bsquads_bs69_state; })
        put_field(w, buffer_bsquads, 0x56c, c.bsquads_bs69_state);
    if constexpr (requires { c.bsquads_bs71_ops; })
        put_field(w, buffer_bsquads, 0x58c, c.bsquads_bs71_ops);
    if constexpr (requires { c.bsquads_bs71_table; })
        put_field(w, buffer_bsquads, 0x590, c.bsquads_bs71_table);
    if constexpr (requires { c.bsquads_bs71_state; })
        put_field(w, buffer_bsquads, 0x594, c.bsquads_bs71_state);
    if constexpr (requires { c.bsquads_bs73_ops; })
        put_field(w, buffer_bsquads, 0x5b4, c.bsquads_bs73_ops);
    if constexpr (requires { c.bsquads_bs73_table; })
        put_field(w, buffer_bsquads, 0x5b8, c.bsquads_bs73_table);
    if constexpr (requires { c.bsquads_bs73_state; })
        put_field(w, buffer_bsquads, 0x5bc, c.bsquads_bs73_state);
    if constexpr (requires { c.bsquads_bs75_ops; })
        put_field(w, buffer_bsquads, 0x5dc, c.bsquads_bs75_ops);
    if constexpr (requires { c.bsquads_bs75_table; })
        put_field(w, buffer_bsquads, 0x5e0, c.bsquads_bs75_table);
    if constexpr (requires { c.bsquads_bs75_state; })
        put_field(w, buffer_bsquads, 0x5e4, c.bsquads_bs75_state);
    if constexpr (requires { c.bsquads_bs77_ops; })
        put_field(w, buffer_bsquads, 0x604, c.bsquads_bs77_ops);
    if constexpr (requires { c.bsquads_bs77_table; })
        put_field(w, buffer_bsquads, 0x608, c.bsquads_bs77_table);
    if constexpr (requires { c.bsquads_bs77_state; })
        put_field(w, buffer_bsquads, 0x60c, c.bsquads_bs77_state);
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
    if constexpr (requires { c.bsquads_bs98_ops; })
        put_field(w, buffer_bsquads, 0x7a8, c.bsquads_bs98_ops);
    if constexpr (requires { c.bsquads_bs98_table; })
        put_field(w, buffer_bsquads, 0x7ac, c.bsquads_bs98_table);
    if constexpr (requires { c.bsquads_bs98_state; })
        put_field(w, buffer_bsquads, 0x7b0, c.bsquads_bs98_state);
    if constexpr (requires { c.bstates_st20_begin; })
        put_field(w, buffer_bstates, 0x1008, c.bstates_st20_begin);
    if constexpr (requires { c.bstates_st20_end; })
        put_field(w, buffer_bstates, 0x100c, c.bstates_st20_end);
    if constexpr (requires { c.bstates_st21_cleared; })
        put_field(w, buffer_bstates, 0x1034, c.bstates_st21_cleared);
    if constexpr (requires { c.bstates_st21_begin; })
        put_field(w, buffer_bstates, 0x10cc, c.bstates_st21_begin);
    if constexpr (requires { c.bstates_st21_end; })
        put_field(w, buffer_bstates, 0x10d0, c.bstates_st21_end);
    if constexpr (requires { c.bstates_st22_begin; })
        put_field(w, buffer_bstates, 0x1190, c.bstates_st22_begin);
    if constexpr (requires { c.bstates_st22_end; })
        put_field(w, buffer_bstates, 0x1194, c.bstates_st22_end);
    if constexpr (requires { c.bstates_st23_cleared; })
        put_field(w, buffer_bstates, 0x11bc, c.bstates_st23_cleared);
    if constexpr (requires { c.bstates_st23_begin; })
        put_field(w, buffer_bstates, 0x1254, c.bstates_st23_begin);
    if constexpr (requires { c.bstates_st23_end; })
        put_field(w, buffer_bstates, 0x1258, c.bstates_st23_end);
    if constexpr (requires { c.bstates_st25_cleared; })
        put_field(w, buffer_bstates, 0x1344, c.bstates_st25_cleared);
    if constexpr (requires { c.bstates_st25_begin; })
        put_field(w, buffer_bstates, 0x13dc, c.bstates_st25_begin);
    if constexpr (requires { c.bstates_st25_end; })
        put_field(w, buffer_bstates, 0x13e0, c.bstates_st25_end);
    if constexpr (requires { c.bstates_st27_cleared; })
        put_field(w, buffer_bstates, 0x14cc, c.bstates_st27_cleared);
    if constexpr (requires { c.bstates_st27_begin; })
        put_field(w, buffer_bstates, 0x1564, c.bstates_st27_begin);
    if constexpr (requires { c.bstates_st27_end; })
        put_field(w, buffer_bstates, 0x1568, c.bstates_st27_end);
    if constexpr (requires { c.bstates_st29_cleared; })
        put_field(w, buffer_bstates, 0x1654, c.bstates_st29_cleared);
    if constexpr (requires { c.bstates_st29_begin; })
        put_field(w, buffer_bstates, 0x16ec, c.bstates_st29_begin);
    if constexpr (requires { c.bstates_st29_end; })
        put_field(w, buffer_bstates, 0x16f0, c.bstates_st29_end);
    if constexpr (requires { c.bstates_st31_cleared; })
        put_field(w, buffer_bstates, 0x17dc, c.bstates_st31_cleared);
    if constexpr (requires { c.bstates_st31_begin; })
        put_field(w, buffer_bstates, 0x1874, c.bstates_st31_begin);
    if constexpr (requires { c.bstates_st31_end; })
        put_field(w, buffer_bstates, 0x1878, c.bstates_st31_end);
    if constexpr (requires { c.bstates_st33_cleared; })
        put_field(w, buffer_bstates, 0x1964, c.bstates_st33_cleared);
    if constexpr (requires { c.bstates_st33_begin; })
        put_field(w, buffer_bstates, 0x19fc, c.bstates_st33_begin);
    if constexpr (requires { c.bstates_st33_end; })
        put_field(w, buffer_bstates, 0x1a00, c.bstates_st33_end);
    if constexpr (requires { c.bstates_st35_cleared; })
        put_field(w, buffer_bstates, 0x1aec, c.bstates_st35_cleared);
    if constexpr (requires { c.bstates_st35_begin; })
        put_field(w, buffer_bstates, 0x1b84, c.bstates_st35_begin);
    if constexpr (requires { c.bstates_st35_end; })
        put_field(w, buffer_bstates, 0x1b88, c.bstates_st35_end);
    if constexpr (requires { c.bstates_st37_cleared; })
        put_field(w, buffer_bstates, 0x1c74, c.bstates_st37_cleared);
    if constexpr (requires { c.bstates_st37_begin; })
        put_field(w, buffer_bstates, 0x1d0c, c.bstates_st37_begin);
    if constexpr (requires { c.bstates_st37_end; })
        put_field(w, buffer_bstates, 0x1d10, c.bstates_st37_end);
    if constexpr (requires { c.bstates_st39_cleared; })
        put_field(w, buffer_bstates, 0x1dfc, c.bstates_st39_cleared);
    if constexpr (requires { c.bstates_st39_begin; })
        put_field(w, buffer_bstates, 0x1e94, c.bstates_st39_begin);
    if constexpr (requires { c.bstates_st39_end; })
        put_field(w, buffer_bstates, 0x1e98, c.bstates_st39_end);
    if constexpr (requires { c.bstates_st41_cleared; })
        put_field(w, buffer_bstates, 0x1f84, c.bstates_st41_cleared);
    if constexpr (requires { c.bstates_st41_begin; })
        put_field(w, buffer_bstates, 0x201c, c.bstates_st41_begin);
    if constexpr (requires { c.bstates_st41_end; })
        put_field(w, buffer_bstates, 0x2020, c.bstates_st41_end);
    if constexpr (requires { c.bstates_st43_cleared; })
        put_field(w, buffer_bstates, 0x210c, c.bstates_st43_cleared);
    if constexpr (requires { c.bstates_st43_begin; })
        put_field(w, buffer_bstates, 0x21a4, c.bstates_st43_begin);
    if constexpr (requires { c.bstates_st43_end; })
        put_field(w, buffer_bstates, 0x21a8, c.bstates_st43_end);
    if constexpr (requires { c.bstates_st45_cleared; })
        put_field(w, buffer_bstates, 0x2294, c.bstates_st45_cleared);
    if constexpr (requires { c.bstates_st45_begin; })
        put_field(w, buffer_bstates, 0x232c, c.bstates_st45_begin);
    if constexpr (requires { c.bstates_st45_end; })
        put_field(w, buffer_bstates, 0x2330, c.bstates_st45_end);
    if constexpr (requires { c.bstates_st47_cleared; })
        put_field(w, buffer_bstates, 0x241c, c.bstates_st47_cleared);
    if constexpr (requires { c.bstates_st47_begin; })
        put_field(w, buffer_bstates, 0x24b4, c.bstates_st47_begin);
    if constexpr (requires { c.bstates_st47_end; })
        put_field(w, buffer_bstates, 0x24b8, c.bstates_st47_end);
    if constexpr (requires { c.bstates_st49_cleared; })
        put_field(w, buffer_bstates, 0x25a4, c.bstates_st49_cleared);
    if constexpr (requires { c.bstates_st49_begin; })
        put_field(w, buffer_bstates, 0x263c, c.bstates_st49_begin);
    if constexpr (requires { c.bstates_st49_end; })
        put_field(w, buffer_bstates, 0x2640, c.bstates_st49_end);
    if constexpr (requires { c.bstates_st51_cleared; })
        put_field(w, buffer_bstates, 0x272c, c.bstates_st51_cleared);
    if constexpr (requires { c.bstates_st51_begin; })
        put_field(w, buffer_bstates, 0x27c4, c.bstates_st51_begin);
    if constexpr (requires { c.bstates_st51_end; })
        put_field(w, buffer_bstates, 0x27c8, c.bstates_st51_end);
    if constexpr (requires { c.bstates_st53_cleared; })
        put_field(w, buffer_bstates, 0x28b4, c.bstates_st53_cleared);
    if constexpr (requires { c.bstates_st53_begin; })
        put_field(w, buffer_bstates, 0x294c, c.bstates_st53_begin);
    if constexpr (requires { c.bstates_st53_end; })
        put_field(w, buffer_bstates, 0x2950, c.bstates_st53_end);
    if constexpr (requires { c.bstates_st55_cleared; })
        put_field(w, buffer_bstates, 0x2a3c, c.bstates_st55_cleared);
    if constexpr (requires { c.bstates_st55_begin; })
        put_field(w, buffer_bstates, 0x2ad4, c.bstates_st55_begin);
    if constexpr (requires { c.bstates_st55_end; })
        put_field(w, buffer_bstates, 0x2ad8, c.bstates_st55_end);
    if constexpr (requires { c.bstates_st57_cleared; })
        put_field(w, buffer_bstates, 0x2bc4, c.bstates_st57_cleared);
    if constexpr (requires { c.bstates_st57_begin; })
        put_field(w, buffer_bstates, 0x2c5c, c.bstates_st57_begin);
    if constexpr (requires { c.bstates_st57_end; })
        put_field(w, buffer_bstates, 0x2c60, c.bstates_st57_end);
    if constexpr (requires { c.bstates_st59_cleared; })
        put_field(w, buffer_bstates, 0x2d4c, c.bstates_st59_cleared);
    if constexpr (requires { c.bstates_st59_begin; })
        put_field(w, buffer_bstates, 0x2de4, c.bstates_st59_begin);
    if constexpr (requires { c.bstates_st59_end; })
        put_field(w, buffer_bstates, 0x2de8, c.bstates_st59_end);
    if constexpr (requires { c.bstates_st61_cleared; })
        put_field(w, buffer_bstates, 0x2ed4, c.bstates_st61_cleared);
    if constexpr (requires { c.bstates_st61_begin; })
        put_field(w, buffer_bstates, 0x2f6c, c.bstates_st61_begin);
    if constexpr (requires { c.bstates_st61_end; })
        put_field(w, buffer_bstates, 0x2f70, c.bstates_st61_end);
    if constexpr (requires { c.bstates_st63_cleared; })
        put_field(w, buffer_bstates, 0x305c, c.bstates_st63_cleared);
    if constexpr (requires { c.bstates_st63_begin; })
        put_field(w, buffer_bstates, 0x30f4, c.bstates_st63_begin);
    if constexpr (requires { c.bstates_st63_end; })
        put_field(w, buffer_bstates, 0x30f8, c.bstates_st63_end);
    if constexpr (requires { c.bstates_st65_cleared; })
        put_field(w, buffer_bstates, 0x31e4, c.bstates_st65_cleared);
    if constexpr (requires { c.bstates_st65_begin; })
        put_field(w, buffer_bstates, 0x327c, c.bstates_st65_begin);
    if constexpr (requires { c.bstates_st65_end; })
        put_field(w, buffer_bstates, 0x3280, c.bstates_st65_end);
    if constexpr (requires { c.bstates_st67_cleared; })
        put_field(w, buffer_bstates, 0x336c, c.bstates_st67_cleared);
    if constexpr (requires { c.bstates_st67_begin; })
        put_field(w, buffer_bstates, 0x3404, c.bstates_st67_begin);
    if constexpr (requires { c.bstates_st67_end; })
        put_field(w, buffer_bstates, 0x3408, c.bstates_st67_end);
    if constexpr (requires { c.bstates_st69_cleared; })
        put_field(w, buffer_bstates, 0x34f4, c.bstates_st69_cleared);
    if constexpr (requires { c.bstates_st69_begin; })
        put_field(w, buffer_bstates, 0x358c, c.bstates_st69_begin);
    if constexpr (requires { c.bstates_st69_end; })
        put_field(w, buffer_bstates, 0x3590, c.bstates_st69_end);
    if constexpr (requires { c.bstates_st71_cleared; })
        put_field(w, buffer_bstates, 0x367c, c.bstates_st71_cleared);
    if constexpr (requires { c.bstates_st71_begin; })
        put_field(w, buffer_bstates, 0x3714, c.bstates_st71_begin);
    if constexpr (requires { c.bstates_st71_end; })
        put_field(w, buffer_bstates, 0x3718, c.bstates_st71_end);
    if constexpr (requires { c.bstates_st73_cleared; })
        put_field(w, buffer_bstates, 0x3804, c.bstates_st73_cleared);
    if constexpr (requires { c.bstates_st73_begin; })
        put_field(w, buffer_bstates, 0x389c, c.bstates_st73_begin);
    if constexpr (requires { c.bstates_st73_end; })
        put_field(w, buffer_bstates, 0x38a0, c.bstates_st73_end);
    if constexpr (requires { c.bstates_st75_cleared; })
        put_field(w, buffer_bstates, 0x398c, c.bstates_st75_cleared);
    if constexpr (requires { c.bstates_st75_begin; })
        put_field(w, buffer_bstates, 0x3a24, c.bstates_st75_begin);
    if constexpr (requires { c.bstates_st75_end; })
        put_field(w, buffer_bstates, 0x3a28, c.bstates_st75_end);
    if constexpr (requires { c.bstates_st77_cleared; })
        put_field(w, buffer_bstates, 0x3b14, c.bstates_st77_cleared);
    if constexpr (requires { c.bstates_st77_begin; })
        put_field(w, buffer_bstates, 0x3bac, c.bstates_st77_begin);
    if constexpr (requires { c.bstates_st77_end; })
        put_field(w, buffer_bstates, 0x3bb0, c.bstates_st77_end);
    if constexpr (requires { c.bstates_st79_cleared; })
        put_field(w, buffer_bstates, 0x3c9c, c.bstates_st79_cleared);
    if constexpr (requires { c.bstates_st79_begin; })
        put_field(w, buffer_bstates, 0x3d34, c.bstates_st79_begin);
    if constexpr (requires { c.bstates_st79_end; })
        put_field(w, buffer_bstates, 0x3d38, c.bstates_st79_end);
    if constexpr (requires { c.bstates_st80_begin; })
        put_field(w, buffer_bstates, 0x3df8, c.bstates_st80_begin);
    if constexpr (requires { c.bstates_st80_end; })
        put_field(w, buffer_bstates, 0x3dfc, c.bstates_st80_end);
    if constexpr (requires { c.bstates_st98_begin; })
        put_field(w, buffer_bstates, 0x4bc0, c.bstates_st98_begin);
    if constexpr (requires { c.bstates_st98_end; })
        put_field(w, buffer_bstates, 0x4bc4, c.bstates_st98_end);
    if constexpr (requires { c.bops_bo20_pos; })
        put_field(w, buffer_bops, 0x148, c.bops_bo20_pos);
    if constexpr (requires { c.bops_bo21_pos; })
        put_field(w, buffer_bops, 0x158, c.bops_bo21_pos);
    if constexpr (requires { c.bops_bo22_pos; })
        put_field(w, buffer_bops, 0x168, c.bops_bo22_pos);
    if constexpr (requires { c.bops_bo23_pos; })
        put_field(w, buffer_bops, 0x178, c.bops_bo23_pos);
    if constexpr (requires { c.bops_bo25_pos; })
        put_field(w, buffer_bops, 0x198, c.bops_bo25_pos);
    if constexpr (requires { c.bops_bo27_pos; })
        put_field(w, buffer_bops, 0x1b8, c.bops_bo27_pos);
    if constexpr (requires { c.bops_bo29_pos; })
        put_field(w, buffer_bops, 0x1d8, c.bops_bo29_pos);
    if constexpr (requires { c.bops_bo31_pos; })
        put_field(w, buffer_bops, 0x1f8, c.bops_bo31_pos);
    if constexpr (requires { c.bops_bo33_pos; })
        put_field(w, buffer_bops, 0x218, c.bops_bo33_pos);
    if constexpr (requires { c.bops_bo35_pos; })
        put_field(w, buffer_bops, 0x238, c.bops_bo35_pos);
    if constexpr (requires { c.bops_bo37_pos; })
        put_field(w, buffer_bops, 0x258, c.bops_bo37_pos);
    if constexpr (requires { c.bops_bo39_pos; })
        put_field(w, buffer_bops, 0x278, c.bops_bo39_pos);
    if constexpr (requires { c.bops_bo41_pos; })
        put_field(w, buffer_bops, 0x298, c.bops_bo41_pos);
    if constexpr (requires { c.bops_bo43_pos; })
        put_field(w, buffer_bops, 0x2b8, c.bops_bo43_pos);
    if constexpr (requires { c.bops_bo45_pos; })
        put_field(w, buffer_bops, 0x2d8, c.bops_bo45_pos);
    if constexpr (requires { c.bops_bo47_pos; })
        put_field(w, buffer_bops, 0x2f8, c.bops_bo47_pos);
    if constexpr (requires { c.bops_bo49_pos; })
        put_field(w, buffer_bops, 0x318, c.bops_bo49_pos);
    if constexpr (requires { c.bops_bo51_pos; })
        put_field(w, buffer_bops, 0x338, c.bops_bo51_pos);
    if constexpr (requires { c.bops_bo53_pos; })
        put_field(w, buffer_bops, 0x358, c.bops_bo53_pos);
    if constexpr (requires { c.bops_bo55_pos; })
        put_field(w, buffer_bops, 0x378, c.bops_bo55_pos);
    if constexpr (requires { c.bops_bo57_pos; })
        put_field(w, buffer_bops, 0x398, c.bops_bo57_pos);
    if constexpr (requires { c.bops_bo59_pos; })
        put_field(w, buffer_bops, 0x3b8, c.bops_bo59_pos);
    if constexpr (requires { c.bops_bo61_pos; })
        put_field(w, buffer_bops, 0x3d8, c.bops_bo61_pos);
    if constexpr (requires { c.bops_bo63_pos; })
        put_field(w, buffer_bops, 0x3f8, c.bops_bo63_pos);
    if constexpr (requires { c.bops_bo65_pos; })
        put_field(w, buffer_bops, 0x418, c.bops_bo65_pos);
    if constexpr (requires { c.bops_bo67_pos; })
        put_field(w, buffer_bops, 0x438, c.bops_bo67_pos);
    if constexpr (requires { c.bops_bo69_pos; })
        put_field(w, buffer_bops, 0x458, c.bops_bo69_pos);
    if constexpr (requires { c.bops_bo71_pos; })
        put_field(w, buffer_bops, 0x478, c.bops_bo71_pos);
    if constexpr (requires { c.bops_bo73_pos; })
        put_field(w, buffer_bops, 0x498, c.bops_bo73_pos);
    if constexpr (requires { c.bops_bo75_pos; })
        put_field(w, buffer_bops, 0x4b8, c.bops_bo75_pos);
    if constexpr (requires { c.bops_bo77_pos; })
        put_field(w, buffer_bops, 0x4d8, c.bops_bo77_pos);
    if constexpr (requires { c.bops_bo79_pos; })
        put_field(w, buffer_bops, 0x4f8, c.bops_bo79_pos);
    if constexpr (requires { c.bops_bo80_pos; })
        put_field(w, buffer_bops, 0x508, c.bops_bo80_pos);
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
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/build_sites_test.txt"};

enum BuildSpacingBuffer : int8_t { build_spacing_squad, build_spacing_ops, build_spacing_table, build_spacing_seat, build_spacing_pool, build_spacing_state, build_spacing_list, build_spacing_units, build_spacing_udef, build_spacing_defs, build_spacing_orders, build_spacing_kinds, build_spacing_weapon, build_spacing_wobj, build_spacing_wvt, build_spacing_weapon3, build_spacing_motion, build_spacing_game, build_spacing_out, build_spacing_point, build_spacing_gathered, build_spacing_selbuf, build_spacing_bsquads, build_spacing_bstates, build_spacing_bops, build_spacing_answers };

struct BuildSpacingCase {
    const char* name{};
    int32_t mode{};
    uint32_t seed{};
    oa::test::Ref game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};

inline const auto& build_spacing_cases = reference_file.cases<BuildSpacingCase, 5>("build_spacing");

// clang-format on

// clang-format off
enum BuildSpacingScaledBuffer : int8_t { build_spacing_scaled_squad, build_spacing_scaled_ops, build_spacing_scaled_table, build_spacing_scaled_seat, build_spacing_scaled_pool, build_spacing_scaled_state, build_spacing_scaled_list, build_spacing_scaled_units, build_spacing_scaled_udef, build_spacing_scaled_defs, build_spacing_scaled_orders, build_spacing_scaled_kinds, build_spacing_scaled_weapon, build_spacing_scaled_wobj, build_spacing_scaled_wvt, build_spacing_scaled_weapon3, build_spacing_scaled_motion, build_spacing_scaled_game, build_spacing_scaled_out, build_spacing_scaled_point, build_spacing_scaled_gathered, build_spacing_scaled_selbuf, build_spacing_scaled_bsquads, build_spacing_scaled_bstates, build_spacing_scaled_bops, build_spacing_scaled_answers };

struct BuildSpacingScaledCase {
    const char* name{};
    int32_t mode{};
    uint32_t seed{};
    oa::test::Ref game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};

inline const auto& build_spacing_scaled_cases = reference_file.cases<BuildSpacingScaledCase, 2>("build_spacing_scaled");

// clang-format on

// clang-format off
enum BuildSearchRadiusBuffer : int8_t { build_search_radius_squad, build_search_radius_ops, build_search_radius_table, build_search_radius_seat, build_search_radius_pool, build_search_radius_state, build_search_radius_list, build_search_radius_units, build_search_radius_udef, build_search_radius_defs, build_search_radius_orders, build_search_radius_kinds, build_search_radius_weapon, build_search_radius_wobj, build_search_radius_wvt, build_search_radius_weapon3, build_search_radius_motion, build_search_radius_game, build_search_radius_out, build_search_radius_point, build_search_radius_gathered, build_search_radius_selbuf, build_search_radius_bsquads, build_search_radius_bstates, build_search_radius_bops, build_search_radius_answers };

struct BuildSearchRadiusCase {
    const char* name{};
    oa::test::Ref squad_arg{};
    int32_t mode{};
    oa::test::Ref out_arg{};
    oa::test::Ref squad_ops{};
    oa::test::Ref squad_table{};
    oa::test::Ref squad_state{};
    uint32_t squad_seat_index{};
    uint32_t ops_pos{};
    oa::test::Ref table_seat{};
    uint8_t table_seat_index{};
    uint32_t table_ready{};
    uint16_t seat_unit_limit{};
    oa::test::Ref seat_pool{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint32_t out_word{};
    int32_t answers_pos_x{};
    int32_t answers_pos_y{};
    int32_t answers_pos_z{};
    uint32_t seed{};
    oa::test::Ref game_ptr{};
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

enum BuildSearchRadiusCalled : uint8_t { build_search_radius_calls_position, build_search_radius_calls_measure };

inline const auto& build_search_radius_cases = reference_file.cases<BuildSearchRadiusCase, 2>("build_search_radius");
inline const auto& build_search_radius_changes = reference_file.changes<4>("build_search_radius");
inline const auto& build_search_radius_calls = reference_file.calls<BuildSearchRadiusCalled, 2, 3>("build_search_radius");

// clang-format on

// clang-format off
enum SquadHasYardSolidPieceBuffer : int8_t { squad_has_yard_solid_piece_squad, squad_has_yard_solid_piece_ops, squad_has_yard_solid_piece_table, squad_has_yard_solid_piece_seat, squad_has_yard_solid_piece_pool, squad_has_yard_solid_piece_state, squad_has_yard_solid_piece_list, squad_has_yard_solid_piece_units, squad_has_yard_solid_piece_udef, squad_has_yard_solid_piece_defs, squad_has_yard_solid_piece_orders, squad_has_yard_solid_piece_kinds, squad_has_yard_solid_piece_weapon, squad_has_yard_solid_piece_wobj, squad_has_yard_solid_piece_wvt, squad_has_yard_solid_piece_weapon3, squad_has_yard_solid_piece_motion, squad_has_yard_solid_piece_game, squad_has_yard_solid_piece_out, squad_has_yard_solid_piece_point, squad_has_yard_solid_piece_gathered, squad_has_yard_solid_piece_selbuf, squad_has_yard_solid_piece_bsquads, squad_has_yard_solid_piece_bstates, squad_has_yard_solid_piece_bops, squad_has_yard_solid_piece_answers };

struct SquadHasYardSolidPieceCase {
    const char* name{};
    oa::test::Ref squad_arg{};
    oa::test::Ref squad_state{};
    oa::test::Ref state_begin{};
    oa::test::Ref state_end{};
    oa::test::Ref list_entries[16]{};
    oa::test::Ref units_u1_node{};
    oa::test::Ref units_u2_node{};
    oa::test::Ref units_u3_node{};
    oa::test::Ref units_u4_node{};
    oa::test::Ref units_u5_node{};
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
    oa::test::Ref game_defs{};
    uint32_t seed{};
    oa::test::Ref game_ptr{};
    uint8_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};

inline const auto& squad_has_yard_solid_piece_cases = reference_file.cases<SquadHasYardSolidPieceCase, 2>("squad_has_yard_solid_piece");

// clang-format on

// clang-format off
enum SavedBuildUnitBuffer : int8_t { saved_build_unit_squad, saved_build_unit_ops, saved_build_unit_table, saved_build_unit_seat, saved_build_unit_pool, saved_build_unit_state, saved_build_unit_list, saved_build_unit_units, saved_build_unit_udef, saved_build_unit_defs, saved_build_unit_orders, saved_build_unit_kinds, saved_build_unit_weapon, saved_build_unit_wobj, saved_build_unit_wvt, saved_build_unit_weapon3, saved_build_unit_motion, saved_build_unit_game, saved_build_unit_out, saved_build_unit_point, saved_build_unit_gathered, saved_build_unit_selbuf, saved_build_unit_bsquads, saved_build_unit_bstates, saved_build_unit_bops, saved_build_unit_answers };

struct SavedBuildUnitCase {
    const char* name{};
    oa::test::Ref squad_arg{};
    oa::test::Ref squad_state{};
    int32_t state_values[8]{};
    uint32_t units_u0_flags{};
    uint32_t units_u1_flags{};
    uint32_t units_u2_flags{};
    uint32_t units_u3_flags{};
    uint32_t units_u4_flags{};
    uint32_t units_u5_flags{};
    uint32_t units_u6_flags{};
    uint32_t units_u7_flags{};
    oa::test::Ref game_units_begin{};
    oa::test::Ref game_units_end{};
    uint32_t seed{};
    oa::test::Ref game_ptr{};
    oa::test::Ref result{};
    bool seed_written{};
    uint32_t seed_after{};
};

inline const auto& saved_build_unit_cases = reference_file.cases<SavedBuildUnitCase, 3>("saved_build_unit");

// clang-format on

// clang-format off
enum RememberBuildUnitBuffer : int8_t { remember_build_unit_squad, remember_build_unit_ops, remember_build_unit_table, remember_build_unit_seat, remember_build_unit_pool, remember_build_unit_state, remember_build_unit_list, remember_build_unit_units, remember_build_unit_udef, remember_build_unit_defs, remember_build_unit_orders, remember_build_unit_kinds, remember_build_unit_weapon, remember_build_unit_wobj, remember_build_unit_wvt, remember_build_unit_weapon3, remember_build_unit_motion, remember_build_unit_game, remember_build_unit_out, remember_build_unit_point, remember_build_unit_gathered, remember_build_unit_selbuf, remember_build_unit_bsquads, remember_build_unit_bstates, remember_build_unit_bops, remember_build_unit_answers };

struct RememberBuildUnitCase {
    const char* name{};
    oa::test::Ref squad_arg{};
    oa::test::Ref unit_arg{};
    oa::test::Ref squad_state{};
    int32_t state_values[8]{};
    uint16_t units_u1_slot{};
    uint32_t units_u1_flags{};
    uint16_t units_u5_slot{};
    uint32_t units_u5_flags{};
    uint32_t seed{};
    oa::test::Ref game_ptr{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into remember_build_unit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& remember_build_unit_cases = reference_file.cases<RememberBuildUnitCase, 3>("remember_build_unit");
inline const auto& remember_build_unit_changes = reference_file.changes<12>("remember_build_unit");

// clang-format on

// clang-format off
enum PairedSquadCountBuffer : int8_t { paired_squad_count_squad, paired_squad_count_ops, paired_squad_count_table, paired_squad_count_seat, paired_squad_count_pool, paired_squad_count_state, paired_squad_count_list, paired_squad_count_units, paired_squad_count_udef, paired_squad_count_defs, paired_squad_count_orders, paired_squad_count_kinds, paired_squad_count_weapon, paired_squad_count_wobj, paired_squad_count_wvt, paired_squad_count_weapon3, paired_squad_count_motion, paired_squad_count_game, paired_squad_count_out, paired_squad_count_point, paired_squad_count_gathered, paired_squad_count_selbuf, paired_squad_count_bsquads, paired_squad_count_bstates, paired_squad_count_bops, paired_squad_count_answers };

struct PairedSquadCountCase {
    const char* name{};
    oa::test::Ref squad_arg{};
    oa::test::Ref squad_table{};
    oa::test::Ref squad_state{};
    oa::test::Ref table_squads[99]{};
    int32_t state_values[8]{};
    oa::test::Ref state_begin{};
    oa::test::Ref state_end{};
    oa::test::Ref bsquads_bs20_ops{};
    oa::test::Ref bsquads_bs20_table{};
    oa::test::Ref bsquads_bs20_state{};
    oa::test::Ref bsquads_bs21_ops{};
    oa::test::Ref bsquads_bs21_table{};
    oa::test::Ref bsquads_bs21_state{};
    oa::test::Ref bsquads_bs22_ops{};
    oa::test::Ref bsquads_bs22_table{};
    oa::test::Ref bsquads_bs22_state{};
    oa::test::Ref bsquads_bs49_ops{};
    oa::test::Ref bsquads_bs49_table{};
    oa::test::Ref bsquads_bs49_state{};
    oa::test::Ref bsquads_bs51_ops{};
    oa::test::Ref bsquads_bs51_table{};
    oa::test::Ref bsquads_bs51_state{};
    oa::test::Ref bsquads_bs80_ops{};
    oa::test::Ref bsquads_bs80_table{};
    oa::test::Ref bsquads_bs80_state{};
    oa::test::Ref bsquads_bs98_ops{};
    oa::test::Ref bsquads_bs98_table{};
    oa::test::Ref bsquads_bs98_state{};
    oa::test::Ref bstates_st20_begin{};
    oa::test::Ref bstates_st20_end{};
    oa::test::Ref bstates_st21_begin{};
    oa::test::Ref bstates_st21_end{};
    oa::test::Ref bstates_st22_begin{};
    oa::test::Ref bstates_st22_end{};
    oa::test::Ref bstates_st49_begin{};
    oa::test::Ref bstates_st49_end{};
    oa::test::Ref bstates_st51_begin{};
    oa::test::Ref bstates_st51_end{};
    oa::test::Ref bstates_st80_begin{};
    oa::test::Ref bstates_st80_end{};
    oa::test::Ref bstates_st98_begin{};
    oa::test::Ref bstates_st98_end{};
    uint32_t bops_bo20_pos{};
    uint32_t bops_bo21_pos{};
    uint32_t bops_bo22_pos{};
    uint32_t bops_bo49_pos{};
    uint32_t bops_bo51_pos{};
    uint32_t bops_bo80_pos{};
    uint32_t bops_bo98_pos{};
    uint32_t seed{};
    oa::test::Ref game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};

inline const auto& paired_squad_count_cases = reference_file.cases<PairedSquadCountCase, 11>("paired_squad_count");

// clang-format on

// clang-format off
enum OpenBuilderSlotBuffer : int8_t { open_builder_slot_squad, open_builder_slot_ops, open_builder_slot_table, open_builder_slot_seat, open_builder_slot_pool, open_builder_slot_state, open_builder_slot_list, open_builder_slot_units, open_builder_slot_udef, open_builder_slot_defs, open_builder_slot_orders, open_builder_slot_kinds, open_builder_slot_weapon, open_builder_slot_wobj, open_builder_slot_wvt, open_builder_slot_weapon3, open_builder_slot_motion, open_builder_slot_game, open_builder_slot_out, open_builder_slot_point, open_builder_slot_gathered, open_builder_slot_selbuf, open_builder_slot_bsquads, open_builder_slot_bstates, open_builder_slot_bops, open_builder_slot_answers };

struct OpenBuilderSlotCase {
    const char* name{};
    oa::test::Ref table_arg{};
    oa::test::Ref table_seat{};
    oa::test::Ref table_squads[99]{};
    oa::test::Ref bsquads_bs21_ops{};
    oa::test::Ref bsquads_bs21_table{};
    oa::test::Ref bsquads_bs21_state{};
    oa::test::Ref bsquads_bs23_ops{};
    oa::test::Ref bsquads_bs23_table{};
    oa::test::Ref bsquads_bs23_state{};
    oa::test::Ref bsquads_bs25_ops{};
    oa::test::Ref bsquads_bs25_table{};
    oa::test::Ref bsquads_bs25_state{};
    oa::test::Ref bsquads_bs27_ops{};
    oa::test::Ref bsquads_bs27_table{};
    oa::test::Ref bsquads_bs27_state{};
    oa::test::Ref bsquads_bs29_ops{};
    oa::test::Ref bsquads_bs29_table{};
    oa::test::Ref bsquads_bs29_state{};
    oa::test::Ref bsquads_bs31_ops{};
    oa::test::Ref bsquads_bs31_table{};
    oa::test::Ref bsquads_bs31_state{};
    oa::test::Ref bsquads_bs33_ops{};
    oa::test::Ref bsquads_bs33_table{};
    oa::test::Ref bsquads_bs33_state{};
    oa::test::Ref bsquads_bs35_ops{};
    oa::test::Ref bsquads_bs35_table{};
    oa::test::Ref bsquads_bs35_state{};
    oa::test::Ref bsquads_bs37_ops{};
    oa::test::Ref bsquads_bs37_table{};
    oa::test::Ref bsquads_bs37_state{};
    oa::test::Ref bsquads_bs39_ops{};
    oa::test::Ref bsquads_bs39_table{};
    oa::test::Ref bsquads_bs39_state{};
    oa::test::Ref bsquads_bs41_ops{};
    oa::test::Ref bsquads_bs41_table{};
    oa::test::Ref bsquads_bs41_state{};
    oa::test::Ref bsquads_bs43_ops{};
    oa::test::Ref bsquads_bs43_table{};
    oa::test::Ref bsquads_bs43_state{};
    oa::test::Ref bsquads_bs45_ops{};
    oa::test::Ref bsquads_bs45_table{};
    oa::test::Ref bsquads_bs45_state{};
    oa::test::Ref bsquads_bs47_ops{};
    oa::test::Ref bsquads_bs47_table{};
    oa::test::Ref bsquads_bs47_state{};
    oa::test::Ref bsquads_bs49_ops{};
    oa::test::Ref bsquads_bs49_table{};
    oa::test::Ref bsquads_bs49_state{};
    int32_t bstates_st21_cleared{};
    oa::test::Ref bstates_st21_begin{};
    oa::test::Ref bstates_st21_end{};
    int32_t bstates_st23_cleared{};
    oa::test::Ref bstates_st23_begin{};
    oa::test::Ref bstates_st23_end{};
    int32_t bstates_st25_cleared{};
    oa::test::Ref bstates_st25_begin{};
    oa::test::Ref bstates_st25_end{};
    int32_t bstates_st27_cleared{};
    oa::test::Ref bstates_st27_begin{};
    oa::test::Ref bstates_st27_end{};
    int32_t bstates_st29_cleared{};
    oa::test::Ref bstates_st29_begin{};
    oa::test::Ref bstates_st29_end{};
    int32_t bstates_st31_cleared{};
    oa::test::Ref bstates_st31_begin{};
    oa::test::Ref bstates_st31_end{};
    int32_t bstates_st33_cleared{};
    oa::test::Ref bstates_st33_begin{};
    oa::test::Ref bstates_st33_end{};
    int32_t bstates_st35_cleared{};
    oa::test::Ref bstates_st35_begin{};
    oa::test::Ref bstates_st35_end{};
    int32_t bstates_st37_cleared{};
    oa::test::Ref bstates_st37_begin{};
    oa::test::Ref bstates_st37_end{};
    int32_t bstates_st39_cleared{};
    oa::test::Ref bstates_st39_begin{};
    oa::test::Ref bstates_st39_end{};
    int32_t bstates_st41_cleared{};
    oa::test::Ref bstates_st41_begin{};
    oa::test::Ref bstates_st41_end{};
    int32_t bstates_st43_cleared{};
    oa::test::Ref bstates_st43_begin{};
    oa::test::Ref bstates_st43_end{};
    int32_t bstates_st45_cleared{};
    oa::test::Ref bstates_st45_begin{};
    oa::test::Ref bstates_st45_end{};
    int32_t bstates_st47_cleared{};
    oa::test::Ref bstates_st47_begin{};
    oa::test::Ref bstates_st47_end{};
    int32_t bstates_st49_cleared{};
    oa::test::Ref bstates_st49_begin{};
    oa::test::Ref bstates_st49_end{};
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
    oa::test::Ref game_ptr{};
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

enum OpenBuilderSlotCalled : uint8_t { open_builder_slot_calls_note };

inline const auto& open_builder_slot_cases = reference_file.cases<OpenBuilderSlotCase, 3>("open_builder_slot");
inline const auto& open_builder_slot_changes = reference_file.changes<8>("open_builder_slot");
inline const auto& open_builder_slot_calls = reference_file.calls<OpenBuilderSlotCalled, 3, 2>("open_builder_slot");

// clang-format on

// clang-format off
enum FindEmptyHighSquadSlotBuffer : int8_t { find_empty_high_squad_slot_squad, find_empty_high_squad_slot_ops, find_empty_high_squad_slot_table, find_empty_high_squad_slot_seat, find_empty_high_squad_slot_pool, find_empty_high_squad_slot_state, find_empty_high_squad_slot_list, find_empty_high_squad_slot_units, find_empty_high_squad_slot_udef, find_empty_high_squad_slot_defs, find_empty_high_squad_slot_orders, find_empty_high_squad_slot_kinds, find_empty_high_squad_slot_weapon, find_empty_high_squad_slot_wobj, find_empty_high_squad_slot_wvt, find_empty_high_squad_slot_weapon3, find_empty_high_squad_slot_motion, find_empty_high_squad_slot_game, find_empty_high_squad_slot_out, find_empty_high_squad_slot_point, find_empty_high_squad_slot_gathered, find_empty_high_squad_slot_selbuf, find_empty_high_squad_slot_bsquads, find_empty_high_squad_slot_bstates, find_empty_high_squad_slot_bops, find_empty_high_squad_slot_answers };

struct FindEmptyHighSquadSlotCase {
    const char* name{};
    oa::test::Ref table_arg{};
    oa::test::Ref table_seat{};
    oa::test::Ref table_squads[99]{};
    oa::test::Ref bsquads_bs51_ops{};
    oa::test::Ref bsquads_bs51_table{};
    oa::test::Ref bsquads_bs51_state{};
    oa::test::Ref bsquads_bs53_ops{};
    oa::test::Ref bsquads_bs53_table{};
    oa::test::Ref bsquads_bs53_state{};
    oa::test::Ref bsquads_bs55_ops{};
    oa::test::Ref bsquads_bs55_table{};
    oa::test::Ref bsquads_bs55_state{};
    oa::test::Ref bsquads_bs57_ops{};
    oa::test::Ref bsquads_bs57_table{};
    oa::test::Ref bsquads_bs57_state{};
    oa::test::Ref bsquads_bs59_ops{};
    oa::test::Ref bsquads_bs59_table{};
    oa::test::Ref bsquads_bs59_state{};
    oa::test::Ref bsquads_bs61_ops{};
    oa::test::Ref bsquads_bs61_table{};
    oa::test::Ref bsquads_bs61_state{};
    oa::test::Ref bsquads_bs63_ops{};
    oa::test::Ref bsquads_bs63_table{};
    oa::test::Ref bsquads_bs63_state{};
    oa::test::Ref bsquads_bs65_ops{};
    oa::test::Ref bsquads_bs65_table{};
    oa::test::Ref bsquads_bs65_state{};
    oa::test::Ref bsquads_bs67_ops{};
    oa::test::Ref bsquads_bs67_table{};
    oa::test::Ref bsquads_bs67_state{};
    oa::test::Ref bsquads_bs69_ops{};
    oa::test::Ref bsquads_bs69_table{};
    oa::test::Ref bsquads_bs69_state{};
    oa::test::Ref bsquads_bs71_ops{};
    oa::test::Ref bsquads_bs71_table{};
    oa::test::Ref bsquads_bs71_state{};
    oa::test::Ref bsquads_bs73_ops{};
    oa::test::Ref bsquads_bs73_table{};
    oa::test::Ref bsquads_bs73_state{};
    oa::test::Ref bsquads_bs75_ops{};
    oa::test::Ref bsquads_bs75_table{};
    oa::test::Ref bsquads_bs75_state{};
    oa::test::Ref bsquads_bs77_ops{};
    oa::test::Ref bsquads_bs77_table{};
    oa::test::Ref bsquads_bs77_state{};
    oa::test::Ref bsquads_bs79_ops{};
    oa::test::Ref bsquads_bs79_table{};
    oa::test::Ref bsquads_bs79_state{};
    int32_t bstates_st51_cleared{};
    oa::test::Ref bstates_st51_begin{};
    oa::test::Ref bstates_st51_end{};
    int32_t bstates_st53_cleared{};
    oa::test::Ref bstates_st53_begin{};
    oa::test::Ref bstates_st53_end{};
    int32_t bstates_st55_cleared{};
    oa::test::Ref bstates_st55_begin{};
    oa::test::Ref bstates_st55_end{};
    int32_t bstates_st57_cleared{};
    oa::test::Ref bstates_st57_begin{};
    oa::test::Ref bstates_st57_end{};
    int32_t bstates_st59_cleared{};
    oa::test::Ref bstates_st59_begin{};
    oa::test::Ref bstates_st59_end{};
    int32_t bstates_st61_cleared{};
    oa::test::Ref bstates_st61_begin{};
    oa::test::Ref bstates_st61_end{};
    int32_t bstates_st63_cleared{};
    oa::test::Ref bstates_st63_begin{};
    oa::test::Ref bstates_st63_end{};
    int32_t bstates_st65_cleared{};
    oa::test::Ref bstates_st65_begin{};
    oa::test::Ref bstates_st65_end{};
    int32_t bstates_st67_cleared{};
    oa::test::Ref bstates_st67_begin{};
    oa::test::Ref bstates_st67_end{};
    int32_t bstates_st69_cleared{};
    oa::test::Ref bstates_st69_begin{};
    oa::test::Ref bstates_st69_end{};
    int32_t bstates_st71_cleared{};
    oa::test::Ref bstates_st71_begin{};
    oa::test::Ref bstates_st71_end{};
    int32_t bstates_st73_cleared{};
    oa::test::Ref bstates_st73_begin{};
    oa::test::Ref bstates_st73_end{};
    int32_t bstates_st75_cleared{};
    oa::test::Ref bstates_st75_begin{};
    oa::test::Ref bstates_st75_end{};
    int32_t bstates_st77_cleared{};
    oa::test::Ref bstates_st77_begin{};
    oa::test::Ref bstates_st77_end{};
    int32_t bstates_st79_cleared{};
    oa::test::Ref bstates_st79_begin{};
    oa::test::Ref bstates_st79_end{};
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
    oa::test::Ref game_ptr{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};

inline const auto& find_empty_high_squad_slot_cases = reference_file.cases<FindEmptyHighSquadSlotCase, 2>("find_empty_high_squad_slot");

// clang-format on

// clang-format off
enum SimGateBuildingBuildBuffer : int8_t { sim_gate_building_build_squad, sim_gate_building_build_ops, sim_gate_building_build_table, sim_gate_building_build_seat, sim_gate_building_build_pool, sim_gate_building_build_state, sim_gate_building_build_list, sim_gate_building_build_units, sim_gate_building_build_udef, sim_gate_building_build_defs, sim_gate_building_build_orders, sim_gate_building_build_kinds, sim_gate_building_build_weapon, sim_gate_building_build_wobj, sim_gate_building_build_wvt, sim_gate_building_build_weapon3, sim_gate_building_build_motion, sim_gate_building_build_game, sim_gate_building_build_out, sim_gate_building_build_point, sim_gate_building_build_gathered, sim_gate_building_build_selbuf, sim_gate_building_build_bsquads, sim_gate_building_build_bstates, sim_gate_building_build_bops, sim_gate_building_build_answers };

struct SimGateBuildingBuildCase {
    const char* name{};
    oa::test::Ref squad_arg{};
    oa::test::Ref unit_arg{};
    oa::test::Ref squad_ops{};
    oa::test::Ref squad_table{};
    oa::test::Ref squad_state{};
    uint32_t squad_seat_index{};
    uint32_t ops_pos{};
    oa::test::Ref table_seat{};
    uint8_t table_seat_index{};
    uint32_t table_ready{};
    uint16_t seat_unit_limit{};
    oa::test::Ref seat_pool{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    oa::test::Ref units_u2_node{};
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
    oa::test::Ref orders_o1_next{};
    uint8_t orders_o2_kind{};
    oa::test::Ref orders_o2_next{};
    uint8_t orders_o3_kind{};
    oa::test::Ref orders_o3_next{};
    oa::test::Ref game_defs{};
    uint8_t answers_id{};
    uint32_t answers_seed{};
    uint32_t seed{};
    oa::test::Ref game_ptr{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into sim_gate_building_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SimGateBuildingBuildCalled : uint8_t { sim_gate_building_build_calls_order_id, sim_gate_building_build_calls_piece, sim_gate_building_build_calls_issue_by_name };

inline const auto& sim_gate_building_build_cases = reference_file.cases<SimGateBuildingBuildCase, 7>("sim_gate_building_build");
inline const auto& sim_gate_building_build_calls = reference_file.calls<SimGateBuildingBuildCalled, 3, 14>("sim_gate_building_build");

// clang-format on

// clang-format off
enum IssueScatteredBuildBuffer : int8_t { issue_scattered_build_squad, issue_scattered_build_ops, issue_scattered_build_table, issue_scattered_build_seat, issue_scattered_build_pool, issue_scattered_build_state, issue_scattered_build_list, issue_scattered_build_units, issue_scattered_build_udef, issue_scattered_build_defs, issue_scattered_build_orders, issue_scattered_build_kinds, issue_scattered_build_weapon, issue_scattered_build_wobj, issue_scattered_build_wvt, issue_scattered_build_weapon3, issue_scattered_build_motion, issue_scattered_build_game, issue_scattered_build_out, issue_scattered_build_point, issue_scattered_build_gathered, issue_scattered_build_selbuf, issue_scattered_build_bsquads, issue_scattered_build_bstates, issue_scattered_build_bops, issue_scattered_build_answers };

struct IssueScatteredBuildCase {
    const char* name{};
    oa::test::Ref squad_arg{};
    oa::test::Ref unit_arg{};
    oa::test::Ref squad_ops{};
    oa::test::Ref squad_table{};
    oa::test::Ref squad_state{};
    uint32_t squad_seat_index{};
    uint32_t ops_pos{};
    oa::test::Ref table_seat{};
    uint8_t table_seat_index{};
    uint32_t table_ready{};
    uint16_t seat_unit_limit{};
    oa::test::Ref seat_pool{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t units_u0_type{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_w0{};
    oa::test::Ref units_u0_w2{};
    oa::test::Ref units_u0_node{};
    int32_t units_u0_x{};
    int32_t units_u0_y{};
    int32_t units_u0_z{};
    uint32_t units_u0_cell{};
    uint32_t units_u0_foot{};
    oa::test::Ref units_u0_def{};
    /// Bit pattern.
    uint32_t units_u0_mana{};
    /// Bit pattern.
    uint32_t units_u0_mana_max{};
    /// Bit pattern.
    uint32_t units_u0_level{};
    int16_t units_u0_health{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    oa::test::Ref units_u1_node{};
    int32_t units_u1_x{};
    int32_t units_u1_y{};
    int32_t units_u1_z{};
    uint8_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    oa::test::Ref units_u2_node{};
    int32_t units_u2_x{};
    int32_t units_u2_y{};
    int32_t units_u2_z{};
    uint8_t units_u2_activity{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    oa::test::Ref units_u3_node{};
    int32_t units_u3_x{};
    int32_t units_u3_y{};
    int32_t units_u3_z{};
    uint8_t units_u3_activity{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_type{};
    oa::test::Ref units_u4_node{};
    int32_t units_u4_x{};
    int32_t units_u4_y{};
    int32_t units_u4_z{};
    uint8_t units_u4_activity{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_type{};
    oa::test::Ref units_u5_node{};
    int32_t units_u5_x{};
    int32_t units_u5_y{};
    int32_t units_u5_z{};
    uint8_t units_u5_activity{};
    uint32_t units_u5_flags{};
    uint16_t units_u6_type{};
    oa::test::Ref units_u6_node{};
    int32_t units_u6_x{};
    int32_t units_u6_y{};
    int32_t units_u6_z{};
    uint8_t units_u6_activity{};
    uint32_t units_u6_flags{};
    uint16_t units_u7_type{};
    oa::test::Ref units_u7_node{};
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
    oa::test::Ref weapon_behavior{};
    oa::test::Ref wobj_table{};
    uint32_t wvt_query{};
    uint32_t motion_probe{};
    uint32_t game_tick{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    oa::test::Ref game_defs{};
    uint32_t game_phase_marks{};
    oa::test::Ref gathered_entries[16]{};
    int32_t answers_pos_x{};
    int32_t answers_pos_y{};
    int32_t answers_pos_z{};
    int32_t answers_q_x{};
    int32_t answers_q_y{};
    int32_t answers_q_z{};
    uint8_t answers_scripts[8]{};
    uint32_t answers_seed{};
    uint32_t seed{};
    oa::test::Ref game_ptr{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into issue_scattered_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum IssueScatteredBuildCalled : uint8_t { issue_scattered_build_calls_position, issue_scattered_build_calls_query_position, issue_scattered_build_calls_measure, issue_scattered_build_calls_gather, issue_scattered_build_calls_foot, issue_scattered_build_calls_script, issue_scattered_build_calls_queue, issue_scattered_build_calls_free, issue_scattered_build_calls_vec_free, issue_scattered_build_calls_vec_noop, issue_scattered_build_calls_alloc };

inline const auto& issue_scattered_build_cases = reference_file.cases<IssueScatteredBuildCase, 3>("issue_scattered_build");
inline const auto& issue_scattered_build_calls = reference_file.calls<IssueScatteredBuildCalled, 11, 63>("issue_scattered_build");

// clang-format on

// clang-format off
enum SimSeekBuildSiteBuffer : int8_t { sim_seek_build_site_squad, sim_seek_build_site_ops, sim_seek_build_site_table, sim_seek_build_site_seat, sim_seek_build_site_pool, sim_seek_build_site_state, sim_seek_build_site_list, sim_seek_build_site_units, sim_seek_build_site_udef, sim_seek_build_site_defs, sim_seek_build_site_orders, sim_seek_build_site_kinds, sim_seek_build_site_weapon, sim_seek_build_site_wobj, sim_seek_build_site_wvt, sim_seek_build_site_weapon3, sim_seek_build_site_motion, sim_seek_build_site_game, sim_seek_build_site_out, sim_seek_build_site_point, sim_seek_build_site_gathered, sim_seek_build_site_selbuf, sim_seek_build_site_bsquads, sim_seek_build_site_bstates, sim_seek_build_site_bops, sim_seek_build_site_answers };

struct SimSeekBuildSiteCase {
    const char* name{};
    oa::test::Ref squad_arg{};
    oa::test::Ref unit_arg{};
    uint32_t commit{};
    oa::test::Ref squad_ops{};
    oa::test::Ref squad_table{};
    oa::test::Ref squad_state{};
    uint32_t squad_seat_index{};
    uint32_t ops_pos{};
    oa::test::Ref table_seat{};
    uint8_t table_seat_index{};
    uint32_t table_ready{};
    uint16_t seat_unit_limit{};
    oa::test::Ref seat_pool{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint16_t units_u0_type{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_w0{};
    oa::test::Ref units_u0_w2{};
    oa::test::Ref units_u0_node{};
    int32_t units_u0_x{};
    int32_t units_u0_y{};
    int32_t units_u0_z{};
    uint32_t units_u0_cell{};
    uint32_t units_u0_foot{};
    oa::test::Ref units_u0_def{};
    /// Bit pattern.
    uint32_t units_u0_mana{};
    /// Bit pattern.
    uint32_t units_u0_mana_max{};
    /// Bit pattern.
    uint32_t units_u0_level{};
    int16_t units_u0_health{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    oa::test::Ref units_u1_node{};
    int32_t units_u1_x{};
    int32_t units_u1_y{};
    int32_t units_u1_z{};
    uint8_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    oa::test::Ref units_u2_node{};
    int32_t units_u2_x{};
    int32_t units_u2_y{};
    int32_t units_u2_z{};
    uint8_t units_u2_activity{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    oa::test::Ref units_u3_node{};
    int32_t units_u3_x{};
    int32_t units_u3_y{};
    int32_t units_u3_z{};
    uint8_t units_u3_activity{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_type{};
    oa::test::Ref units_u4_node{};
    int32_t units_u4_x{};
    int32_t units_u4_y{};
    int32_t units_u4_z{};
    uint8_t units_u4_activity{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_type{};
    oa::test::Ref units_u5_node{};
    int32_t units_u5_x{};
    int32_t units_u5_y{};
    int32_t units_u5_z{};
    uint8_t units_u5_activity{};
    uint32_t units_u5_flags{};
    uint16_t units_u6_type{};
    oa::test::Ref units_u6_node{};
    int32_t units_u6_x{};
    int32_t units_u6_y{};
    int32_t units_u6_z{};
    uint8_t units_u6_activity{};
    uint32_t units_u6_flags{};
    uint16_t units_u7_type{};
    oa::test::Ref units_u7_node{};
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
    oa::test::Ref orders_o1_target{};
    int32_t orders_o1_x{};
    int32_t orders_o1_z{};
    uint32_t orders_o1_marks{};
    oa::test::Ref orders_o1_next{};
    int32_t weapon_range{};
    oa::test::Ref weapon_behavior{};
    oa::test::Ref wobj_table{};
    uint32_t wvt_query{};
    uint32_t motion_probe{};
    uint32_t game_tick{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    oa::test::Ref game_defs{};
    uint32_t game_phase_marks{};
    oa::test::Ref gathered_entries[16]{};
    int32_t answers_pos_x{};
    int32_t answers_pos_y{};
    int32_t answers_pos_z{};
    int32_t answers_q_x{};
    int32_t answers_q_y{};
    int32_t answers_q_z{};
    uint8_t answers_scripts[8]{};
    uint32_t answers_seed{};
    uint32_t seed{};
    oa::test::Ref game_ptr{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into sim_seek_build_site_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_seek_build_site_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SimSeekBuildSiteCalled : uint8_t { sim_seek_build_site_calls_position, sim_seek_build_site_calls_query_position, sim_seek_build_site_calls_measure, sim_seek_build_site_calls_gather, sim_seek_build_site_calls_foot, sim_seek_build_site_calls_script, sim_seek_build_site_calls_queue, sim_seek_build_site_calls_free, sim_seek_build_site_calls_vec_free, sim_seek_build_site_calls_vec_noop, sim_seek_build_site_calls_alloc, sim_seek_build_site_calls_behavior, sim_seek_build_site_calls_reach };

inline const auto& sim_seek_build_site_cases = reference_file.cases<SimSeekBuildSiteCase, 18>("sim_seek_build_site");
inline const auto& sim_seek_build_site_changes = reference_file.changes<78>("sim_seek_build_site");
inline const auto& sim_seek_build_site_calls = reference_file.calls<SimSeekBuildSiteCalled, 11, 306>("sim_seek_build_site");

// clang-format on

// clang-format off
enum SimIssueBuildingBuildBuffer : int8_t { sim_issue_building_build_squad, sim_issue_building_build_ops, sim_issue_building_build_table, sim_issue_building_build_seat, sim_issue_building_build_pool, sim_issue_building_build_state, sim_issue_building_build_list, sim_issue_building_build_units, sim_issue_building_build_udef, sim_issue_building_build_defs, sim_issue_building_build_orders, sim_issue_building_build_kinds, sim_issue_building_build_weapon, sim_issue_building_build_wobj, sim_issue_building_build_wvt, sim_issue_building_build_weapon3, sim_issue_building_build_motion, sim_issue_building_build_game, sim_issue_building_build_out, sim_issue_building_build_point, sim_issue_building_build_gathered, sim_issue_building_build_selbuf, sim_issue_building_build_bsquads, sim_issue_building_build_bstates, sim_issue_building_build_bops, sim_issue_building_build_answers };

struct SimIssueBuildingBuildCase {
    const char* name{};
    oa::test::Ref squad_arg{};
    oa::test::Ref unit_arg{};
    uint32_t commit{};
    oa::test::Ref squad_ops{};
    oa::test::Ref squad_table{};
    oa::test::Ref squad_state{};
    uint32_t squad_seat_index{};
    uint32_t ops_pos{};
    oa::test::Ref table_seat{};
    uint8_t table_seat_index{};
    uint32_t table_ready{};
    uint16_t seat_unit_limit{};
    oa::test::Ref seat_pool{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    int32_t state_values[8]{};
    oa::test::Ref state_begin{};
    oa::test::Ref state_end{};
    oa::test::Ref list_entries[16]{};
    uint16_t units_u0_type{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_w0{};
    oa::test::Ref units_u0_w2{};
    oa::test::Ref units_u0_node{};
    int32_t units_u0_x{};
    int32_t units_u0_y{};
    int32_t units_u0_z{};
    uint32_t units_u0_cell{};
    uint32_t units_u0_foot{};
    oa::test::Ref units_u0_def{};
    /// Bit pattern.
    uint32_t units_u0_mana{};
    /// Bit pattern.
    uint32_t units_u0_mana_max{};
    /// Bit pattern.
    uint32_t units_u0_level{};
    int16_t units_u0_health{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    oa::test::Ref units_u1_node{};
    int32_t units_u1_x{};
    int32_t units_u1_y{};
    int32_t units_u1_z{};
    uint8_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    oa::test::Ref units_u2_node{};
    int32_t units_u2_x{};
    int32_t units_u2_y{};
    int32_t units_u2_z{};
    uint8_t units_u2_activity{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    oa::test::Ref units_u3_node{};
    int32_t units_u3_x{};
    int32_t units_u3_y{};
    int32_t units_u3_z{};
    uint8_t units_u3_activity{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_type{};
    oa::test::Ref units_u4_node{};
    int32_t units_u4_x{};
    int32_t units_u4_y{};
    int32_t units_u4_z{};
    uint8_t units_u4_activity{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_type{};
    oa::test::Ref units_u5_node{};
    int32_t units_u5_x{};
    int32_t units_u5_y{};
    int32_t units_u5_z{};
    uint8_t units_u5_activity{};
    uint32_t units_u5_flags{};
    uint16_t units_u6_type{};
    oa::test::Ref units_u6_node{};
    int32_t units_u6_x{};
    int32_t units_u6_y{};
    int32_t units_u6_z{};
    uint8_t units_u6_activity{};
    uint32_t units_u6_flags{};
    uint16_t units_u7_type{};
    oa::test::Ref units_u7_node{};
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
    oa::test::Ref orders_o1_target{};
    int32_t orders_o1_x{};
    int32_t orders_o1_z{};
    int32_t orders_o1_count{};
    uint32_t orders_o1_marks{};
    oa::test::Ref orders_o1_next{};
    uint8_t orders_o2_kind{};
    int32_t orders_o2_count{};
    uint32_t orders_o2_marks{};
    oa::test::Ref orders_o2_next{};
    uint8_t orders_o3_kind{};
    int32_t orders_o3_count{};
    uint32_t orders_o3_marks{};
    oa::test::Ref orders_o3_next{};
    uint8_t orders_o4_kind{};
    int32_t orders_o4_count{};
    uint32_t orders_o4_marks{};
    oa::test::Ref orders_o4_next{};
    uint8_t kinds_code{};
    uint8_t kinds_code2{};
    int32_t weapon_range{};
    oa::test::Ref weapon_behavior{};
    oa::test::Ref wobj_table{};
    uint32_t wvt_query{};
    /// Bit pattern.
    uint32_t weapon3_cost{};
    uint32_t motion_probe{};
    uint32_t game_tick{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    oa::test::Ref game_defs{};
    uint32_t game_phase_marks{};
    oa::test::Ref gathered_entries[16]{};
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
    oa::test::Ref game_ptr{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into sim_issue_building_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_issue_building_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SimIssueBuildingBuildCalled : uint8_t { sim_issue_building_build_calls_position, sim_issue_building_build_calls_query_position, sim_issue_building_build_calls_measure, sim_issue_building_build_calls_gather, sim_issue_building_build_calls_foot, sim_issue_building_build_calls_script, sim_issue_building_build_calls_queue, sim_issue_building_build_calls_free, sim_issue_building_build_calls_vec_free, sim_issue_building_build_calls_vec_noop, sim_issue_building_build_calls_alloc, sim_issue_building_build_calls_behavior, sim_issue_building_build_calls_reach, sim_issue_building_build_calls_count, sim_issue_building_build_calls_progress, sim_issue_building_build_calls_kind, sim_issue_building_build_calls_order_id, sim_issue_building_build_calls_piece, sim_issue_building_build_calls_class, sim_issue_building_build_calls_place, sim_issue_building_build_calls_probe, sim_issue_building_build_calls_phase, sim_issue_building_build_calls_clear };

inline const auto& sim_issue_building_build_cases = reference_file.cases<SimIssueBuildingBuildCase, 32>("sim_issue_building_build");
inline const auto& sim_issue_building_build_changes = reference_file.changes<33>("sim_issue_building_build");
inline const auto& sim_issue_building_build_calls = reference_file.calls<SimIssueBuildingBuildCalled, 11, 476>("sim_issue_building_build");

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

const ScriptKind* fake_script(void*, uint8_t) {
    static const ScriptKind script{};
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
    oa::test::expect_abort_with("missing record: squad slot", [] { paired_with_slot(-1); });
    oa::test::expect_abort_with("missing record: squad slot", [] {
        paired_with_slot(squad_table_slot_count);
    });
    oa::test::expect_abort_with("missing record: squad\n", [] { paired_with_slot(0); });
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
    oa::test::expect_abort_with("missing record: unit motion", issue_without_motion);
}

void run_all() {
    test_records();
    run_spacing();
    run_radius();
    run_yard();
    run_saved();
    run_remember();
    run_paired();
    run_slots();
    run_gate();
    run_scatter();
    run_seek();
    run_issue();
    test_missing_records();
}

} // namespace

int main() {
    run_all();
    return oa::test::check_exit_status();
}
