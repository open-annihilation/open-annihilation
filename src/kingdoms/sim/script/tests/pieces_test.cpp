// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks the carry chain of a script's bound unit.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdint>

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::script::calls::PieceMachine;
using oa::kingdoms::sim::script::pieces::cob_chain_has_id;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/script/tests/cases/pieces_test.txt"
};

enum CobChainHasIdBuffer : int8_t {
    cob_chain_has_id_vm,
    cob_chain_has_id_table,
    cob_chain_has_id_carrier,
    cob_chain_has_id_front,
    cob_chain_has_id_back
};

struct CobChainHasIdCase {
    const char* name{};
    oa::test::Ref machine{};
    uint32_t query{};
    oa::test::Ref vm_object{};
    oa::test::Ref table_unit{};
    uint16_t carrier_slot{};
    oa::test::Ref carrier_head{};
    uint16_t front_slot{};
    oa::test::Ref front_next{};
    uint16_t back_slot{};
    oa::test::Ref back_next{};
    uint32_t result{};
};

inline const auto& cob_chain_has_id_cases =
    reference_file.cases<CobChainHasIdCase, 11>("cob_chain_has_id");

constexpr oa_ref32 unit_array_begin = 1;

/// Maps the recorded child buffers to places in the match's unit array.
oa_ref32 carry_link(oa::test::Ref ref) {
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
    check_chain_queries();
    check_chain_bounds();
}
