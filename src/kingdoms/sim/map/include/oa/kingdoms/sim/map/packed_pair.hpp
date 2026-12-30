// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The 33-byte packed pair and the records its two lists hold.
// The mission module's packing routine fills a PackedPair from a kept pair.
#pragma once

#include "oa/base/layout.h"

#include <cstdint>

namespace oa::kingdoms::sim::map {

/// One element of a packed pair's first list. The packing routine fills it.
struct PackedRule {
    uint8_t bytes[0x13]{};
};

OA_ASSERT_SIZE(PackedRule, 0x13);

#pragma pack(push, 1)

/// One packed pair: a mark byte, a list of 19-byte rules, and a list of
/// 87-byte fields. Each field is a TypedField, as decode_typed_fields writes
/// it from one 324-byte entry. The three words of each list are the begin, end and end
/// the packing routine stores. This unit keeps the record the hook writes
/// and does not copy those element bytes itself.
struct PackedPair {
    uint8_t mark{};
    uint8_t rule_tag{};
    uint8_t rule_pad[3]{};
    int32_t rule_begin{};
    int32_t rule_end{};
    int32_t rule_cap{};
    uint8_t field_tag{};
    uint8_t field_pad[3]{};
    int32_t field_begin{};
    int32_t field_end{};
    int32_t field_cap{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PackedPair, 33);
OA_ASSERT_OFFSET(PackedPair, rule_begin, 5);
OA_ASSERT_OFFSET(PackedPair, field_begin, 0x15);
OA_ASSERT_OFFSET(PackedPair, field_tag, 0x11);

} // namespace oa::kingdoms::sim::map
