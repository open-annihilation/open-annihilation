// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks the carry chain of a script's bound unit and the pending piece operations.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::script::calls::PieceMachine;
using oa::kingdoms::sim::script::pieces::cob_chain_has_id;

// Reference cases, generated: set svrrrgkkqn, 11 cases. Do not edit by hand.
enum CobChainHasIdBuffer : int8_t {
    cob_chain_has_id_vm,
    cob_chain_has_id_table,
    cob_chain_has_id_carrier,
    cob_chain_has_id_front,
    cob_chain_has_id_back
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CobChainHasIdRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CobChainHasIdCase {
    const char* name{};
    CobChainHasIdRef machine{};
    uint32_t query{};
    CobChainHasIdRef vm_object{};
    CobChainHasIdRef table_unit{};
    uint16_t carrier_slot{};
    CobChainHasIdRef carrier_head{};
    uint16_t front_slot{};
    CobChainHasIdRef front_next{};
    uint16_t back_slot{};
    CobChainHasIdRef back_next{};
    uint32_t result{};
};

inline constexpr CobChainHasIdCase cob_chain_has_id_cases[] = {
    {"empty",
     {cob_chain_has_id_vm, 0},
     77u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {-1, 0},
     77u,
     {cob_chain_has_id_back, 0},
     65535u,
     {-1, 0},
     0u},
    {"carrier id",
     {cob_chain_has_id_vm, 0},
     11u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {cob_chain_has_id_front, 0},
     77u,
     {cob_chain_has_id_back, 0},
     65535u,
     {-1, 0},
     0u},
    {"first",
     {cob_chain_has_id_vm, 0},
     77u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {cob_chain_has_id_front, 0},
     77u,
     {cob_chain_has_id_back, 0},
     65535u,
     {-1, 0},
     1u},
    {"last",
     {cob_chain_has_id_vm, 0},
     65535u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {cob_chain_has_id_front, 0},
     77u,
     {cob_chain_has_id_back, 0},
     65535u,
     {-1, 0},
     1u},
    {"full width",
     {cob_chain_has_id_vm, 0},
     65613u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {cob_chain_has_id_front, 0},
     77u,
     {cob_chain_has_id_back, 0},
     65535u,
     {-1, 0},
     0u},
    {"missing",
     {cob_chain_has_id_vm, 0},
     9u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {cob_chain_has_id_front, 0},
     77u,
     {cob_chain_has_id_back, 0},
     65535u,
     {-1, 0},
     0u},
    {"single",
     {cob_chain_has_id_vm, 0},
     65535u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {cob_chain_has_id_back, 0},
     77u,
     {cob_chain_has_id_back, 0},
     65535u,
     {-1, 0},
     1u},
    {"unlinked",
     {cob_chain_has_id_vm, 0},
     65535u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {cob_chain_has_id_front, 0},
     77u,
     {-1, 0},
     65535u,
     {-1, 0},
     0u},
    {"zero id",
     {cob_chain_has_id_vm, 0},
     0u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {cob_chain_has_id_front, 0},
     0u,
     {cob_chain_has_id_back, 0},
     65535u,
     {-1, 0},
     1u},
    {"no truncation",
     {cob_chain_has_id_vm, 0},
     4294967295u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {cob_chain_has_id_front, 0},
     77u,
     {cob_chain_has_id_back, 0},
     65535u,
     {-1, 0},
     0u},
    {"high bit",
     {cob_chain_has_id_vm, 0},
     32768u,
     {cob_chain_has_id_table, 0},
     {cob_chain_has_id_carrier, 0},
     11u,
     {cob_chain_has_id_front, 0},
     128u,
     {cob_chain_has_id_back, 0},
     32768u,
     {-1, 0},
     1u},
};
// End of reference cases svrrrgkkqn.

constexpr oa_ref32 unit_array_begin = 1;

/// Maps the recorded child buffers to places in the match's unit array.
oa_ref32 carry_link(CobChainHasIdRef ref) {
    OA_CHECK(ref.offset == 0);
    switch (ref.buffer) {
    case -1:
        return 0;
    case cob_chain_has_id_front:
        return unit_array_begin + 2 * sizeof(KingdomsUnit);
    case cob_chain_has_id_back:
        return unit_array_begin + 3 * sizeof(KingdomsUnit);
    default:
        OA_CHECK(false);
        return 0;
    }
}

/// Checks each query with the piece table and links from the case.
void check_chain_queries() {
    for (const auto& row : cob_chain_has_id_cases) {
        OA_CHECK(row.machine.buffer == cob_chain_has_id_vm && row.machine.offset == 0);
        OA_CHECK(row.vm_object.buffer == cob_chain_has_id_table && row.vm_object.offset == 0);
        OA_CHECK(row.table_unit.buffer == cob_chain_has_id_carrier && row.table_unit.offset == 0);
        PieceMachine table{};
        table.unit = 2;
        std::array<KingdomsUnit, 4> units{};
        units[1].slot_index = row.carrier_slot;
        units[1].chain = carry_link(row.carrier_head);
        units[2].slot_index = row.front_slot;
        units[2].chain_next = carry_link(row.front_next);
        units[3].slot_index = row.back_slot;
        units[3].chain_next = carry_link(row.back_next);
        OA_CHECK(cob_chain_has_id(table, units, unit_array_begin, row.query) == row.result);
    }
}

/// Checks that a cycle or a link outside the active pool ends the search.
void check_chain_bounds() {
    PieceMachine table{};
    table.unit = 2;
    KingdomsUnit units[4]{};
    units[1].chain = unit_array_begin + 2 * sizeof(KingdomsUnit);
    units[2].chain_next = units[1].chain;
    units[3].slot_index = 17;
    OA_CHECK(cob_chain_has_id(table, units, unit_array_begin, 17) == 0);
    units[2].chain_next = unit_array_begin + 3 * sizeof(KingdomsUnit);
    OA_CHECK(cob_chain_has_id(table, std::span(units).first(3), unit_array_begin, 17) == 0);
    table.unit = 0;
    OA_CHECK(cob_chain_has_id(table, units, unit_array_begin, 17) == 0);
}

} // namespace

/// Checks the piece group through the module's test driver.
void check_pieces() {
    using oa::kingdoms::sim::script::pieces::shadow_bit;
    OA_CHECK(shadow_bit == 3);
    OA_CHECK((1U << shadow_bit) == 8U);
    constexpr std::string_view expected[] = {
        "cob_script_bit3",
    };
    OA_CHECK(std::ranges::equal(oa::kingdoms::sim::script::not_implemented_routines(), expected));
    check_chain_queries();
    check_chain_bounds();
}
