// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight with wide coverage counts and a small queue with the deadline first.
#include "oa/sim/sight.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace {
namespace sight = oa::sim::sight;

struct Mark {
    uint32_t until{};
    uint16_t owner{};
    uint16_t cell{};
};

void check_buffers() {
    std::array<uint32_t, 3> mapped{2, 3, 4};
    uint32_t counts[3][2]{{3, 3}, {4, 4}, {5, 5}};
    uint16_t players[]{25, 0, 50};
    Mark units[]{{0, 25, 1}, {0, 50, 1}, {}, {0, 25, 0}};
    const auto fill = [&](bool mapping, bool los) {
        sight::refill(
            std::as_writable_bytes(std::span{mapped}.first(2)),
            mapping,
            los,
            std::span{players, 3},
            [&](std::size_t index, uint16_t owner) -> std::span<uint32_t> {
                if (owner == 0)
                    return {};
                return counts[index];
            },
            std::span{units, 4},
            [](const Mark& mark) { return mark.owner != 0; },
            [&](std::size_t index, const Mark& mark) {
                OA_CHECK(index == 1 || index == 3);
                ++counts[mark.owner == 50 ? 2 : 0][mark.cell];
            }
        );
    };
    fill(false, false);
    OA_CHECK(mapped[0] == 0xffffffffu && mapped[1] == 0xffffffffu && mapped[2] == 4);
    OA_CHECK(counts[0][0] == 2 && counts[0][1] == 1);
    OA_CHECK(counts[1][0] == 4 && counts[1][1] == 4);
    OA_CHECK(counts[2][0] == 1 && counts[2][1] == 2);
    fill(true, true);
    OA_CHECK(mapped[0] == 0 && mapped[1] == 0 && mapped[2] == 4);
    OA_CHECK(counts[0][0] == 1 && counts[0][1] == 0);
    OA_CHECK(counts[2][0] == 0 && counts[2][1] == 1);
}

void check_queue() {
    Mark entries[]{{9, 5, 8}, {10, 3, 7}, {7, 2, 6}, {11, 4, 9}};
    int32_t count = 4;
    auto until = [](const Mark& mark) { return mark.until; };
    std::array<uint16_t, 2> removed{};
    std::size_t calls = 0;
    sight::expire(entries, count, 10, true, until, [&](const Mark& mark) {
        OA_CHECK(entries[0].owner == 5 && count == 4);
        removed.at(calls++) = mark.owner;
    });
    OA_CHECK(calls == 2 && removed[0] == 5 && removed[1] == 2);
    OA_CHECK(count == 2 && entries[0].owner == 3 && entries[0].cell == 7);
    OA_CHECK(entries[1].owner == 4 && entries[1].cell == 9);
    OA_CHECK(entries[2].owner == 2 && entries[3].owner == 4);
    count = -1;
    sight::expire(entries, count, 10, true, until, [](const Mark&) { OA_CHECK(false); });
    OA_CHECK(count == 0);
    OA_CHECK(sight::deadline(0xfffffff0u, 32) == 16);
}

} // namespace

int main() {
    check_buffers();
    check_queue();
    return oa::test::check_exit_status();
}
