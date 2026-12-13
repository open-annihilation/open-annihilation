// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit-value group declares no routine. The highest selector is 46.
// Releasing every occupied flying piece walks 100 slots in order and leaves
// an empty slot alone. Expected counts are literals.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/sim/debris_pool.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>

namespace {

using oa::kingdoms::sim::script::calls::FlyingSlot;

void check_release_occupied() {
    namespace pool = oa::sim::debris_pool;
    FlyingSlot slots[100];
    for (int32_t index = 0; index < 100; ++index) {
        slots[index].live = false;
        slots[index].block = 0x5a5a0000u + static_cast<uint32_t>(index);
    }
    slots[0].live = true;
    slots[0].block = 11;
    slots[7].live = true;
    slots[7].block = 22;
    slots[99].live = true;
    slots[99].block = 33;

    uint32_t seen[3] = {};
    int32_t count = 0;
    pool::release_all(slots, 100, &FlyingSlot::live, [&](FlyingSlot& slot) {
        OA_CHECK(slot.live);
        OA_CHECK(count < 3);
        if (count < 3)
            seen[count] = slot.block;
        count += 1;
    });
    OA_CHECK(count == 3);
    OA_CHECK(seen[0] == 11);
    OA_CHECK(seen[1] == 22);
    OA_CHECK(seen[2] == 33);
    OA_CHECK(slots[0].live == false);
    OA_CHECK(slots[7].live == false);
    OA_CHECK(slots[99].live == false);
    OA_CHECK(slots[0].block == 11);
    OA_CHECK(slots[1].live == false);
    OA_CHECK(slots[1].block == 0x5a5a0001);
    OA_CHECK(slots[98].live == false);
    OA_CHECK(slots[98].block == 0x5a5a0062);

    FlyingSlot full[100];
    for (int32_t index = 0; index < 100; ++index) {
        full[index].live = true;
        full[index].block = static_cast<uint32_t>(index);
    }
    uint32_t order[100] = {};
    int32_t walked = 0;
    pool::release_all(full, 100, &FlyingSlot::live, [&](FlyingSlot& slot) {
        OA_CHECK(slot.live);
        OA_CHECK(walked < 100);
        if (walked < 100)
            order[walked] = slot.block;
        walked += 1;
    });
    OA_CHECK(walked == 100);
    OA_CHECK(order[0] == 0);
    OA_CHECK(order[50] == 50);
    OA_CHECK(order[99] == 99);
    OA_CHECK(full[0].live == false);
    OA_CHECK(full[99].live == false);
    std::printf("flying slots released=%d walked=%d\n", count, walked);
}

} // namespace

void check_values() {
    using namespace oa::kingdoms::sim::script::values;
    std::printf("last_unit_value=%d\n", last_unit_value);
    OA_CHECK(not_implemented_routines().empty());
    OA_CHECK(last_unit_value == 46);
    check_release_occupied();
}
