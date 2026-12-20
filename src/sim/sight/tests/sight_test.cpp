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

void check_cells_and_bits() {
    OA_CHECK(sight::cell_shift == 5 && sight::queue_capacity == 20);
    OA_CHECK(sight::high_word(0x00201234u) == 32);
    OA_CHECK(sight::high_word(0x0000ffffu) == 0);
    OA_CHECK(sight::high_word(0xffff0000u) == -1);
    OA_CHECK(sight::high_word(0x7fff0000u) == 32767);
    OA_CHECK(sight::high_word(0x8000ffffu) == -32768);

    OA_CHECK(sight::seat_bit(0) == 1u && sight::seat_bit(5) == 0x20u);
    OA_CHECK(sight::seat_bit(15) == 0x8000u);
    OA_CHECK(sight::seat_bit(16) == 0u && sight::seat_bit(17) == 0u && sight::seat_bit(31) == 0u);
    OA_CHECK(sight::seat_bit(32) == 1u && sight::seat_bit(33) == 2u);
    OA_CHECK(sight::seat_bit(47) == 0x8000u);
    OA_CHECK(sight::mapped_bit_set(0x0021u, 0) && sight::mapped_bit_set(0x0021u, 5));
    OA_CHECK(!sight::mapped_bit_set(0x0021u, 1) && !sight::mapped_bit_set(0xffffu, 16));
    OA_CHECK(sight::mapped_bit_set(0x0002u, 33));

    const auto inside = sight::cell_at(100, 64, 200, 6, 8);
    OA_CHECK(inside && (*inside)[0] == 3 && (*inside)[1] == 5);
    // Asymmetric bounds distinguish width from height and x from z.
    const auto edge = sight::cell_at(160, 2, 225, 6, 8);
    OA_CHECK(edge && (*edge)[0] == 5 && (*edge)[1] == 7);
    OA_CHECK(!sight::cell_at(192, 0, 224, 6, 8));
    OA_CHECK(!sight::cell_at(160, 0, 256, 6, 8));
    OA_CHECK(!sight::cell_at(-1, 0, 32, 6, 8));
    OA_CHECK(!sight::cell_at(32, 66, 32, 6, 8));
    const auto neg_y = sight::cell_at(32, -2, 31, 6, 8);
    OA_CHECK(neg_y && (*neg_y)[0] == 1 && (*neg_y)[1] == 1);

    const std::array<uint32_t, 3> point{
        static_cast<uint32_t>(100) << 16U,
        static_cast<uint32_t>(64) << 16U,
        static_cast<uint32_t>(200) << 16U,
    };
    const auto projected = sight::point_cell(point, 6, 8);
    OA_CHECK(projected && (*projected)[0] == 3 && (*projected)[1] == 5);
    OA_CHECK(!sight::point_cell(point, 3, 8));
    OA_CHECK(!sight::point_cell(point, 6, 5));
    // Index is row * width + column on an asymmetric grid.
    OA_CHECK(sight::index_at(100, 64, 200, 6, 8) == std::optional<std::size_t>{33});
    OA_CHECK(sight::index_at(160, 2, 225, 6, 8) == std::optional<std::size_t>{47});
    OA_CHECK(sight::point_index(point, 6, 8) == std::optional<std::size_t>{33});
    OA_CHECK(!sight::index_at(192, 0, 224, 6, 8));
    OA_CHECK(!sight::point_index(point, 3, 8));

    // Footprint corners: near corner short-circuits, far corner adds width and depth.
    std::array<std::array<uint32_t, 3>, 2> visited{};
    std::size_t count = 0;
    const bool far_hit =
        sight::footprint_visible(2, 5, 3, 4, 48, [&](const std::array<uint32_t, 3>& corner) {
            visited.at(count++) = corner;
            return count == 2;
        });
    OA_CHECK(far_hit && count == 2);
    OA_CHECK(
        visited[0][0] == (32u << 16U) && visited[0][1] == (48u << 16U) &&
        visited[0][2] == (80u << 16U)
    );
    OA_CHECK(
        visited[1][0] == (80u << 16U) && visited[1][1] == (48u << 16U) &&
        visited[1][2] == (144u << 16U)
    );

    count = 0;
    const bool near_hit =
        sight::footprint_visible(2, 5, 3, 4, 48, [&](const std::array<uint32_t, 3>&) {
            ++count;
            return true;
        });
    OA_CHECK(near_hit && count == 1);

    // Plot coordinates wrap to signed 16-bit whole units when scaled by 16.
    std::array<uint32_t, 3> wrapped{};
    OA_CHECK(!sight::footprint_visible(2048, -1, 0, 0, -2, [&](const std::array<uint32_t, 3>& c) {
        wrapped = c;
        return false;
    }));
    OA_CHECK(wrapped[0] == 0x80000000u && wrapped[1] == 0xfffe0000u && wrapped[2] == 0xfff00000u);
}

void check_floor_choice_and_restamp() {
    OA_CHECK(sight::floor_above_sea(0) == 65536);
    OA_CHECK(sight::floor_above_sea(1) == 131072);
    OA_CHECK(sight::floor_above_sea(7) == 524288);
    OA_CHECK(sight::floor_above_sea(255) == 16777216);

    int count_calls = 0;
    int mapped_calls = 0;
    const auto counted = [&](bool result) {
        return [&, result] {
            ++count_calls;
            return result;
        };
    };
    const auto mapped = [&](bool result) {
        return [&, result] {
            ++mapped_calls;
            return result;
        };
    };
    OA_CHECK(sight::visible_choice(false, mapped(true), counted(false)));
    OA_CHECK(count_calls == 0 && mapped_calls == 1);
    OA_CHECK(!sight::visible_choice(false, mapped(false), counted(true)));
    OA_CHECK(count_calls == 0 && mapped_calls == 2);
    OA_CHECK(sight::visible_choice(true, mapped(false), counted(true)));
    OA_CHECK(count_calls == 1 && mapped_calls == 2);
    OA_CHECK(!sight::visible_choice(true, mapped(true), counted(false)));
    OA_CHECK(count_calls == 2 && mapped_calls == 2);

    // Same cell with a height move of 5 stays; 6 moves, in remove/record/stamp order.
    std::array<int, 3> order{};
    std::size_t steps = 0;
    sight::RestampPlacement placed{2, 3, 105, true};
    auto run = [&](int32_t old_height) {
        steps = 0;
        return sight::restamp_moved(
            2,
            3,
            old_height,
            [&] { return placed; },
            [&] { order.at(steps++) = 1; },
            [&](const sight::RestampPlacement& p) {
                order.at(steps++) = 2;
                OA_CHECK(p.cell_x == placed.cell_x && p.height == placed.height);
            },
            [&](const sight::RestampPlacement&) { order.at(steps++) = 3; }
        );
    };
    OA_CHECK(!run(100) && steps == 0);
    OA_CHECK(!run(110) && steps == 0);
    const auto moved = run(111);
    OA_CHECK(moved && steps == 3 && order[0] == 1 && order[1] == 2 && order[2] == 3);
    // A cell change moves even with no height change; outside the grid it records but never stamps.
    placed = {4, 3, 100, false};
    const auto outside = run(100);
    OA_CHECK(outside && !outside->inside && steps == 2 && order[0] == 1 && order[1] == 2);
    placed = {2, 4, 100, true};
    OA_CHECK(run(100) && steps == 3);
}

} // namespace

int main() {
    check_buffers();
    check_queue();
    check_cells_and_bits();
    check_floor_choice_and_restamp();
    return oa::test::check_exit_status();
}
