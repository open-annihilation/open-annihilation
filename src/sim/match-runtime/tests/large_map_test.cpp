// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A map of 2,040 attribute cells, the largest side a game finishes building,
// parses. A seeded match routes a unit from 20,000 pixels to 32,000, past
// the 20,480 pixels of the side the original games ship, and reaches the
// match-state digest recorded from one build. A side of 1,281 is past that
// shipped side, and a side of 2,041 is past the largest side.
#include "combat_fixture.hpp"

#include "oa/base/game_loop.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/sim/ground_orders/navigator.hpp"
#include "oa/sim/state_hash.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace combat_fixture;
namespace tnt = oa::formats::tnt;

constexpr uint32_t largest_side = 2040;
constexpr uint32_t shipped_side = 1280;
// 2,040 cells is 32,640 pixels. The bucket grid of that width is 255.
constexpr uint32_t largest_buckets = 255;

void put32(std::vector<uint8_t>& bytes, std::size_t at, uint32_t value) {
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8U);
    bytes[at + 2] = static_cast<uint8_t>(value >> 16U);
    bytes[at + 3] = static_cast<uint8_t>(value >> 24U);
}

/// A version 0x2000 file whose header names `side` cells, with one blank tile
/// and no features. The body is present only when `body` is set: the side
/// check happens before the body is read.
std::vector<uint8_t> square_map(uint32_t side, bool body) {
    const uint32_t tiles_across = side / tnt::layout::attribute_cells_per_tile_edge;
    const std::size_t tile_map_bytes =
        static_cast<std::size_t>(tiles_across) * tiles_across * sizeof(uint16_t);
    const std::size_t attribute_bytes =
        static_cast<std::size_t>(side) * side * tnt::layout::current_attribute_bytes;
    const std::size_t tile_map_at = tnt::layout::header_bytes;
    const std::size_t attributes_at = tile_map_at + tile_map_bytes;
    const std::size_t tiles_at = attributes_at + attribute_bytes;
    const std::size_t features_at = tiles_at + tnt::layout::tile_bytes;
    std::vector<uint8_t> bytes(body ? features_at : tnt::layout::header_bytes);
    put32(bytes, 0, static_cast<uint32_t>(tnt::Version::total_annihilation));
    put32(bytes, 4, side);
    put32(bytes, 8, side);
    if (!body)
        return bytes;
    put32(bytes, 12, static_cast<uint32_t>(tile_map_at));
    put32(bytes, 16, static_cast<uint32_t>(attributes_at));
    put32(bytes, 20, static_cast<uint32_t>(tiles_at));
    put32(bytes, 24, 1);
    put32(bytes, 28, 0);
    put32(bytes, 32, static_cast<uint32_t>(features_at));
    return bytes;
}

void largest_map_parses_only_at_the_raised_limit() {
    const auto raised = tnt::parse(square_map(largest_side, true));
    OA_CHECK(raised.ok());
    if (raised.ok()) {
        OA_CHECK(raised.map->attribute_width == largest_side);
        OA_CHECK(raised.map->attribute_height == largest_side);
    }
    const auto shipped = tnt::parse(
        square_map(largest_side, false), tnt::Accepted::total_annihilation, shipped_side
    );
    OA_CHECK(!shipped.ok() && shipped.error->code == tnt::ErrorCode::dimension_limit);
    const auto past_shipped = tnt::parse(
        square_map(shipped_side + 1, false), tnt::Accepted::total_annihilation, shipped_side
    );
    OA_CHECK(!past_shipped.ok() && past_shipped.error->code == tnt::ErrorCode::dimension_limit);
    const auto at_shipped = tnt::parse(
        square_map(shipped_side, false), tnt::Accepted::total_annihilation, shipped_side
    );
    // The side is accepted; the header-only file has no body, so the next
    // failure is a missing section, not the side.
    OA_CHECK(!at_shipped.ok() && at_shipped.error->code != tnt::ErrorCode::dimension_limit);
    const auto past_largest = tnt::parse(square_map(largest_side + 1, false));
    OA_CHECK(!past_largest.ok() && past_largest.error->code == tnt::ErrorCode::dimension_limit);
}

/// One seeded match that routes a unit from inside the shipped side to past it.
///
/// 1,280 attribute cells is 20,480 pixels. The unit starts at 20,000 pixels
/// and is ordered to 32,000. The digest is the one that build recorded.
///
/// @return its match-state digest once the unit has crossed 20,480 pixels
uint64_t play_across_the_shipped_side() {
    constexpr uint32_t start_px = 20000;
    constexpr uint32_t goal_px = 32000;
    constexpr int32_t shipped_px = 20480;
    Options options;
    options.map_cells = largest_side;
    options.limits.map_side.cells = largest_side;
    Fixture fixture(options);
    CHECK(fixture.match->spatial().bucket_width == largest_buckets);
    CHECK(fixture.match->spatial().bucket_height == largest_buckets);
    auto& unit = fixture.spawn(0, start_px, 48);
    const auto& move = fixture.match->issue_ground_move(
        unit.unit_index, {static_cast<int32_t>(goal_px << 16), 0, 48 << 16}, false
    );
    CHECK(!fixture.match->order_refused(move));
    fixture.run(80);
    const auto* ground = fixture.match->ground_runtime(unit.unit_index);
    CHECK(ground != nullptr);
    CHECK(oa::sim::ground_orders::route_present(ground->navigation));
    fixture.run(500);
    CHECK(unit.unit->position[0] > (shipped_px << 16));
    return oa::sim::trace::match_state_hash(
        *fixture.match, oa::base::game_loop::Timing{}, 0, 0, nullptr
    );
}

void crossed_side_is_stable() {
    // Recorded from the farm's gcc build of this match.
    constexpr uint64_t recorded_digest = 0xa44ab34100e7d7eeULL;
    const uint64_t digest = play_across_the_shipped_side();
    std::cout << "match_state_hash 0x" << std::hex << digest << std::dec << '\n';
    OA_CHECK(digest == recorded_digest);
}

} // namespace

int main() {
    try {
        largest_map_parses_only_at_the_raised_limit();
        crossed_side_is_stable();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return oa::test::check_exit_status();
}
