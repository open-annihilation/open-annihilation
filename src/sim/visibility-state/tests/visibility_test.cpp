// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/visibility_state.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
    } while (false)
using namespace oa::sim::visibility_state;

namespace {
struct SpeedRecorder final : SpeedHost {
    int speed{-1};

    void set_speed(int32_t terrain_sum) override { speed = terrain_sum; }
};

PlayerSightGrid make_grid(int32_t width, int32_t height, uint8_t viewpoint) {
    PlayerSightGrid grid;
    grid.width = width;
    grid.height = height;
    grid.coverage.resize(static_cast<std::size_t>(width * height));
    grid.player_bits.resize(static_cast<std::size_t>(width * height));
    grid.viewpoint_player = viewpoint;
    return grid;
}

// Coverage of the viewer in the grid, every other player in `others`.
SightContext make_context(
    PlayerSightGrid& grid,
    std::vector<std::vector<uint16_t>>& others,
    std::span<const SightMask> masks,
    uint16_t rules
) {
    SightContext context;
    context.grid = &grid;
    others.assign(OA_PLAYER_COUNT, std::vector<uint16_t>(grid.coverage.size()));
    for (std::size_t player = 0; player < OA_PLAYER_COUNT; ++player)
        context.coverage[player] = player == grid.viewpoint_player
                                       ? std::span<uint16_t>(grid.coverage)
                                       : std::span<uint16_t>(others[player]);
    context.masks = masks;
    context.visibility_flags = rules;
    return context;
}

// The fog and radar passes caught up with the last stamp.
void clear_marks(PlayerSightGrid& grid) {
    grid.game->visibility_flags =
        static_cast<uint8_t>(grid.game->visibility_flags | OA_VISIBILITY_FOG_MASK_CURRENT);
    grid.game->radar_blink_flags =
        static_cast<uint16_t>(grid.game->radar_blink_flags & ~OA_RADAR_MAPPED_DIRTY);
}

// A stamp of the viewpoint's sight left the fog edge mask stale
// (OA_VISIBILITY_FOG_MASK_CURRENT clear) and the mapped radar dirty
// (OA_RADAR_MAPPED_DIRTY set).
bool marked(const PlayerSightGrid& grid) {
    return (grid.game->visibility_flags & OA_VISIBILITY_FOG_MASK_CURRENT) == 0 &&
           (grid.game->radar_blink_flags & OA_RADAR_MAPPED_DIRTY) != 0;
}

// A shared map gives the receiver the sharer's mapped cells and nothing
// else; a new cell for the viewpoint player marks the fog and radar stale.
void shared_maps() {
    oa::Game game{};
    auto grid = make_grid(4, 2, 1);
    grid.game = &game;
    grid.player_bits = {0x0001, 0x0003, 0x0000, 0x0004, 0x0001, 0x0000, 0x0005, 0x0002};
    clear_marks(grid);
    share_mapped_cells(grid, 0, 1);
    CHECK(
        (grid.player_bits ==
         std::vector<uint16_t>{0x0003, 0x0003, 0x0000, 0x0004, 0x0003, 0x0000, 0x0007, 0x0002})
    );
    CHECK(marked(grid));
    clear_marks(grid);
    share_mapped_cells(grid, 0, 1);
    CHECK(!marked(grid));
    share_mapped_cells(grid, 2, 3);
    CHECK(grid.player_bits[3] == 0x000c && grid.player_bits[6] == 0x000f && !marked(grid));
    share_mapped_cells(grid, 16, 1);
    share_mapped_cells(grid, 0, 16);
    CHECK(grid.player_bits[2] == 0 && grid.player_bits[5] == 0);
}

void standard_stamps() {
    // A 3x2 mask with its origin one cell in; pixel value 0 is transparent.
    const SightMask masks[2]{
        {3, 2, 1, 1, 0, {1, 0, 1, 1, 1, 0}},
        {1, 1, 0, 0, 0, {1}},
    };
    const auto game = std::make_unique<oa::Game>();
    auto grid = make_grid(4, 3, 2);
    grid.game = game.get();
    clear_marks(grid);
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(grid, others, masks, update_sight_grid | terrain_mapping);
    CHECK(sight_context_error(context) == nullptr);

    // Sight 160 is band 0 (160/32 - 5). Y below the sea floor is raised to
    // one unit, which adds nothing to Z; X 3 and Z 2 cells, less the mask origin.
    SightStamp stamp{2, 0, 0, 160, 0, 9, 3 * 0x200000, 65536, 2 * 0x200000};
    auto cell = project_sight_cell(stamp, context);
    CHECK(cell.center_x == 2 && cell.center_z == 1 && cell.band == 0);
    // 64 units of height raise the stamp one row; the division truncates.
    stamp.position_y = 64 << 16;
    CHECK(project_sight_cell(stamp, context).center_z == 0);
    stamp.position_y = 63 << 16;
    CHECK(project_sight_cell(stamp, context).center_z == 1);
    stamp.position_x = -(0x200000 - 1);
    CHECK(project_sight_cell(stamp, context).center_x == -1);
    stamp.position_x = 3 * 0x200000;
    stamp.sight_distance = 5000;
    CHECK(project_sight_cell(stamp, context).band == 1);
    stamp.sight_distance = -31;
    CHECK(project_sight_cell(stamp, context).band == 0);
    stamp.sight_distance = 160;

    refresh_area_coverage(stamp, context);
    CHECK(stamp.center_x == 2 && stamp.center_z == 1 && stamp.band == 0);
    // The mask's third column falls off the grid's right edge.
    CHECK(grid.coverage == std::vector<uint16_t>({0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1}));
    CHECK(grid.player_bits[6] == 4 && grid.player_bits[10] == 4 && grid.player_bits[11] == 4);
    CHECK(grid.player_bits[7] == 0 && marked(grid));

    // Adding and removing the same stamp is symmetric, and counts wrap: the
    // simulation reads 255 below none, as 3.1c's byte does.
    add_area_coverage(stamp, context);
    CHECK(grid.coverage[6] == 2 && grid.coverage[10] == 2 && grid.coverage[11] == 2);
    remove_area_coverage(stamp, context);
    remove_area_coverage(stamp, context);
    CHECK(grid.coverage == std::vector<uint16_t>(12));
    remove_area_coverage(stamp, context);
    CHECK(static_cast<uint8_t>(grid.coverage[6]) == 255 && grid.coverage[7] == 0);
    CHECK(static_cast<uint8_t>(grid.coverage[10]) == 255);
    CHECK(count_in_sight(grid.coverage[6], SightReading::simulation));
    CHECK(count_in_sight(grid.coverage[6], SightReading::player));
    CHECK(!count_in_sight(grid.coverage[7], SightReading::simulation));
    CHECK(!count_in_sight(grid.coverage[7], SightReading::player));
    add_area_coverage(stamp, context);
    CHECK(grid.coverage == std::vector<uint16_t>(12));
    // Mapped bits are never taken back.
    CHECK(grid.player_bits[6] == 4);

    // The viewer's stamp marks the views stale even off the grid.
    clear_marks(grid);
    SightStamp off_grid = stamp;
    off_grid.center_x = 100;
    off_grid.center_z = 100;
    add_area_coverage(off_grid, context);
    CHECK(marked(grid) && grid.coverage == std::vector<uint16_t>(12));
    // A stamp hanging off the top-left corner keeps its in-grid cells.
    SightStamp corner = stamp;
    corner.center_x = -1;
    corner.center_z = -1;
    add_area_coverage(corner, context);
    CHECK(grid.coverage[0] == 1 && grid.coverage[1] == 0);
    remove_area_coverage(corner, context);

    // Another player's stamp counts in its own grid and leaves the views.
    clear_marks(grid);
    SightStamp enemy = stamp;
    enemy.owner = 5;
    add_area_coverage(enemy, context);
    CHECK(others[5][6] == 1 && others[5][10] == 1 && grid.coverage[6] == 0 && !marked(grid));
    // Mapping sets its own bit; an already mapped cell changes nothing and
    // an enemy never marks the views.
    map_area(enemy, context);
    CHECK(grid.player_bits[6] == (4 | 32) && !marked(grid));
    map_area(stamp, context);
    CHECK(!marked(grid));
    // A cell newly mapped for the viewer marks them.
    grid.player_bits[6] = 32;
    map_area(stamp, context);
    CHECK(grid.player_bits[6] == (4 | 32) && marked(grid));

    // Mapping takes its mask from the sight distance, coverage from the band.
    auto banded = make_grid(4, 3, 2);
    auto band_context = make_context(banded, others, masks, update_sight_grid);
    SightStamp mixed = stamp;
    mixed.band = 1;
    mixed.center_x = 0;
    mixed.center_z = 0;
    add_area_coverage(mixed, band_context);
    map_area(mixed, band_context);
    CHECK(banded.coverage == std::vector<uint16_t>({1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    CHECK(banded.player_bits[0] == 4 && banded.player_bits[2] == 4 && banded.player_bits[5] == 4);
    // A band past the table stamps nothing.
    mixed.band = 2;
    add_area_coverage(mixed, band_context);
    CHECK(banded.coverage[0] == 1);
}

// A player whose coverage entry is empty gets its grid from the context's
// owner the first time a stamp counts for it; without an owner its stamps
// are not counted.
void coverage_made_when_counted() {
    const SightMask masks[1]{{1, 1, 0, 0, 0, {1}}};
    const auto game = std::make_unique<oa::Game>();
    auto grid = make_grid(4, 3, 2);
    grid.game = game.get();
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(grid, others, masks, update_sight_grid);
    context.coverage[5] = {};

    struct Owner {
        std::vector<uint16_t> made;
        int asked{};
    } owner;

    SightStamp stamp{5, 1, 1, 32, 0, 0, 0x200000, 65536, 0x200000};
    add_area_coverage(stamp, context);
    CHECK(owner.asked == 0 && others[5] == std::vector<uint16_t>(12));
    context.coverage_owner = &owner;
    context.coverage_for = [](void* holder, uint8_t player) -> std::span<uint16_t> {
        auto& made = *static_cast<Owner*>(holder);
        ++made.asked;
        CHECK(player == 5);
        made.made.assign(12, 0);
        return made.made;
    };
    add_area_coverage(stamp, context);
    CHECK(owner.asked == 1 && owner.made[1 * 4 + 1] == 1);
    // The entry views the made grid from then on.
    add_area_coverage(stamp, context);
    CHECK(owner.asked == 1 && owner.made[1 * 4 + 1] == 2);
    CHECK(context.coverage[5].data() == owner.made.data());
    // A player whose entry holds a grid is never asked for.
    stamp.owner = 3;
    add_area_coverage(stamp, context);
    CHECK(owner.asked == 1 && others[3][1 * 4 + 1] == 1);
}

void moving_stamps() {
    const SightMask masks[1]{{1, 1, 0, 0, 0, {1}}};
    auto grid = make_grid(4, 3, 0);
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(grid, others, masks, update_sight_grid);
    SightStamp stamp{0, 0, 0, 160, 0, 0, 1 * 0x200000, 65536, 1 * 0x200000};
    refresh_area_coverage(stamp, context);
    CHECK(grid.coverage[5] == 1 && grid.player_bits[5] == 1);
    // In the same cell nothing is restamped.
    stamp.position_x += 0x100000;
    update_area_coverage(stamp, context);
    CHECK(grid.coverage[5] == 1 && stamp.center_x == 1);
    // One cell on: the count moves; mapping needs the mapping rule here.
    stamp.position_x = 2 * 0x200000;
    update_area_coverage(stamp, context);
    CHECK(
        stamp.center_x == 2 && grid.coverage[5] == 0 && grid.coverage[6] == 1 &&
        grid.player_bits[6] == 0
    );
    context.visibility_flags = update_sight_grid | terrain_mapping;
    stamp.position_x = 3 * 0x200000;
    update_area_coverage(stamp, context);
    CHECK(grid.coverage[6] == 0 && grid.coverage[7] == 1 && grid.player_bits[7] == 1);
    // Without line of sight the stamp follows the unit and only maps.
    context.visibility_flags = terrain_mapping;
    stamp.position_z = 2 * 0x200000;
    update_area_coverage(stamp, context);
    CHECK(
        stamp.center_z == 2 && grid.coverage[7] == 1 && grid.coverage[11] == 0 &&
        grid.player_bits[11] == 1
    );
    // A fresh stamp needs line of sight and leaves the band alone without it.
    stamp.band = 7;
    refresh_area_coverage(stamp, context);
    CHECK(stamp.band == 7);
}

void altitude_stamps() {
    std::vector<AltitudeCell> heights(25, AltitudeCell{20, 21});
    AltitudeSightPattern empty_pattern;
    AltitudeSightPattern radius_one{{SightRay{{{{1, 0}}, {{2, 0}}}}}};
    std::vector<AltitudeSightPattern> patterns{radius_one, empty_pattern};
    AltitudeSightData altitude{5, 5, heights, patterns};
    auto grid = make_grid(5, 5, 1);
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(
        grid, others, {}, update_sight_grid | altitude_sight_algorithm | terrain_mapping
    );
    CHECK(std::string_view(sight_context_error(context)) == "altitude sight data is required");
    context.altitude = &altitude;
    CHECK(sight_context_error(context) == nullptr);

    // Sight 32 selects ray table 1, stored first. The stamp sits at altitude
    // 8 + 2 = 10: X 64 >> 5 = 2, Z (128 - 10/2) >> 5 = 3.
    SightStamp stamp{1, 0, 0, 32, 2, 0, 64 << 16, 8 << 16, 128 << 16};
    refresh_area_coverage(stamp, context);
    CHECK(stamp.center_x == 2 && stamp.center_z == 3 && stamp.band == 10);
    // The first ray cell always clears; the second's top (20 - 10) does not
    // clear twice the first's bottom (21 - 10).
    CHECK(grid.coverage[17] == 1 && grid.coverage[18] == 1 && grid.coverage[19] == 0);
    CHECK(grid.player_bits[17] == 2 && grid.player_bits[18] == 2 && grid.player_bits[19] == 0);

    // Under 6 of altitude in the same cell keeps the stamp.
    stamp.position_y = 13 << 16;
    auto unchanged = grid.coverage;
    update_area_coverage(stamp, context);
    CHECK(grid.coverage == unchanged && stamp.band == 10);
    stamp.position_y = 8 << 16;
    stamp.position_x = 96 << 16;
    update_area_coverage(stamp, context);
    CHECK(
        stamp.center_x == 3 && grid.coverage[17] == 0 && grid.coverage[18] == 1 &&
        grid.coverage[19] == 1
    );
    // Removing mirrors adding.
    remove_area_coverage(stamp, context);
    CHECK(grid.coverage == std::vector<uint16_t>(25));
    add_area_coverage(stamp, context);
    CHECK(grid.coverage[18] == 1 && grid.coverage[19] == 1);

    // Leaving the grid removes the stamp and stores band 0.
    stamp.position_x = 200 << 16;
    update_area_coverage(stamp, context);
    CHECK(stamp.band == 0 && stamp.center_x == 6 && grid.coverage == std::vector<uint16_t>(25));
    // Without the sight-grid rule a moved stamp records and maps but adds
    // no coverage count.
    auto uncounted = make_grid(5, 5, 1);
    auto uncounted_context =
        make_context(uncounted, others, {}, altitude_sight_algorithm | terrain_mapping);
    uncounted_context.altitude = &altitude;
    SightStamp uncounted_stamp{1, 0, 0, 32, 2, 0, 64 << 16, 8 << 16, 128 << 16};
    update_area_coverage(uncounted_stamp, uncounted_context);
    CHECK(uncounted_stamp.center_x == 2 && uncounted_stamp.band == 10);
    CHECK(uncounted.coverage == std::vector<uint16_t>(25));
    CHECK(uncounted.player_bits[17] == 2 && uncounted.player_bits[18] == 2);

    // A stamp stored at altitude 0 is never removed.
    SightStamp ground = stamp;
    ground.position_x = 64 << 16;
    ground.position_y = 0;
    ground.position_z = 100 << 16;
    ground.model_height = 0;
    update_area_coverage(ground, context);
    CHECK(ground.band == 0 && grid.coverage[17] == 1 && grid.coverage[18] == 1);
    ground.position_x = 96 << 16;
    update_area_coverage(ground, context);
    CHECK(grid.coverage[17] == 1 && grid.coverage[18] == 2 && grid.coverage[19] == 1);

    // Sight under 32 selects band 0, which has no ray table: only the cell counts.
    auto low = make_grid(5, 5, 1);
    auto low_context = make_context(low, others, {}, update_sight_grid | altitude_sight_algorithm);
    low_context.altitude = &altitude;
    SightStamp short_sight{1, 0, 0, 31, 2, 0, 64 << 16, 8 << 16, 128 << 16};
    refresh_area_coverage(short_sight, low_context);
    CHECK(low.coverage[17] == 1 && low.coverage[18] == 0);
    // Past the table the clamp stops one entry short: the last table (here
    // the empty one) is never read.
    SightStamp long_sight = short_sight;
    long_sight.sight_distance = 1000;
    long_sight.center_x = 0;
    refresh_area_coverage(long_sight, low_context);
    CHECK(low.coverage[17] == 2 && low.coverage[18] == 1);
}

// Under altitude sight every ray through a cell counts it, so a crowd counts
// the cells beside it hundreds of times. A cell counted 256 times is out of
// the simulation's sight, as in 3.1c, but in the player's.
void crowded_altitude_sight() {
    std::vector<AltitudeCell> heights(25, AltitudeCell{20, 20});
    const std::string_view lines[]{"1, 0, 1", "2, 0, 1, 0, 2"};
    std::vector<AltitudeSightPattern> patterns{build_altitude_pattern(lines), {}};
    AltitudeSightData altitude{5, 5, heights, patterns};
    auto grid = make_grid(5, 5, 1);
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(grid, others, {}, update_sight_grid | altitude_sight_algorithm);
    context.altitude = &altitude;
    // At altitude 20 + 10 the stamp is cell (2, 2); both north rays start
    // in the cell above it, and the longer one goes on to the top row.
    std::vector<SightStamp> crowd(
        128, SightStamp{1, 0, 0, 32, 10, 0, 64 << 16, 20 << 16, 79 << 16}
    );
    for (auto& unit : crowd)
        refresh_area_coverage(unit, context);
    CHECK(crowd[0].center_x == 2 && crowd[0].center_z == 2 && crowd[0].band == 30);
    CHECK(grid.coverage[12] == 128 && grid.coverage[2] == 128 && grid.coverage[7] == 256);
    CHECK(count_in_sight(grid.coverage[12], SightReading::simulation));
    CHECK(!count_in_sight(grid.coverage[7], SightReading::simulation));
    CHECK(count_in_sight(grid.coverage[7], SightReading::player));
    // One unit more brings the cell back into the simulation's sight.
    auto last = crowd.back();
    add_area_coverage(last, context);
    CHECK(count_in_sight(grid.coverage[7], SightReading::simulation));
    remove_area_coverage(last, context);
    for (const auto& unit : crowd)
        remove_area_coverage(unit, context);
    CHECK(grid.coverage == std::vector<uint16_t>(25));
}

void unit_stamps() {
    const SightMask masks[1]{{1, 1, 0, 0, 0, {1}}};
    auto grid = make_grid(4, 3, 0);
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(grid, others, masks, update_sight_grid | terrain_mapping);
    context.minimum_height_cell = 3;
    oa::Player owner{};
    owner.index = 4;
    oa::UnitDef def{};
    def.sight_distance = 200;
    def.model_height = 0x00050000;
    oa::Unit unit{};
    unit.position = {2 * 0x200000, 0, 1 * 0x200000};
    unit.sight_center_x = 0x7777;
    unit.sight_band = 9;
    stamp_unit_sight(unit, def, owner, context);
    // The Y floor is four units, which is under one row.
    CHECK(unit.sight_center_x == 2 && unit.sight_center_z == 1 && unit.sight_band == 0);
    CHECK(others[4][6] == 1 && grid.player_bits[6] == 16 && grid.coverage[6] == 0);
    CHECK(unit.position.y == 0);
    unit.position.x = 3 * 0x200000;
    move_unit_sight(unit, def, owner, context);
    CHECK(
        unit.sight_center_x == 3 && others[4][6] == 0 && others[4][7] == 1 &&
        grid.player_bits[7] == 16
    );
    // Death takes the count back and leaves the stamp words and mapped bits.
    unit.position.x = 0;
    clear_unit_sight(unit, def, owner, context);
    CHECK(others[4][7] == 0 && unit.sight_center_x == 3 && grid.player_bits[7] == 16);
}

void remembered_sight() {
    const SightMask masks[1]{{1, 1, 0, 0, 0, {1}}};
    auto grid = make_grid(4, 3, 2);
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(grid, others, masks, terrain_mapping);
    context.minimum_height_cell = 2;
    EyeballMemory memory;
    memory.slots[0].stamp.center_x = 99;
    const oa::FixedVec3 at{3 * 0x200000, 1, 2 * 0x200000};
    remember_sight(memory, at, 160, 9, 0x20, 0xfffffff0U, context);
    CHECK(memory.count == 0 && memory.slots[0].stamp.center_x == 99);

    context.visibility_flags = update_sight_grid;
    remember_sight(memory, at, 160, 9, 0x20, 0xfffffff0U, context);
    const auto& first = memory.slots[0];
    CHECK(memory.count == 1 && first.stamp.owner == 2 && first.stamp.model_height == 9);
    CHECK(first.stamp.position_y == 3 * 65536 && first.expiry == 0x10);
    CHECK(first.stamp.center_x == 3 && first.stamp.center_z == 2 && first.stamp.band == 0);
    CHECK(grid.coverage[11] == 1 && grid.player_bits[11] == 4);

    remember_sight(memory, {0, 5 * 65536, 0}, 160, 1, 1, 10, context);
    remember_sight(memory, {0x200000, 0, 0}, 160, 1, 90, 10, context);
    CHECK(memory.count == 3 && memory.slots[1].expiry == 11 && memory.slots[2].expiry == 100);
    CHECK(grid.coverage[0] == 1 && grid.coverage[1] == 1);

    // An expiry equal to the tick is still live.
    CHECK(
        !remembered_sight_expired(memory.slots[1], 11) &&
        remembered_sight_expired(memory.slots[1], 12)
    );
    expire_remembered_sight(memory, 11, true, context);
    CHECK(memory.count == 3 && grid.coverage[0] == 1);
    // The first two lapse; the third moves down and the stale copy stays.
    expire_remembered_sight(memory, 50, true, context);
    CHECK(
        memory.count == 1 && memory.slots[0].expiry == 100 && memory.slots[0].stamp.center_x == 1
    );
    CHECK(memory.slots[2].expiry == 100);
    CHECK(grid.coverage == std::vector<uint16_t>({0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    CHECK(grid.player_bits[11] == 4);

    // Compaction keeps the live records in order.
    EyeballMemory list;
    const uint32_t expiries[5]{5, 100, 3, 200, 7};
    for (uint32_t i = 0; i < 5; ++i) {
        list.slots[i].expiry = expiries[i];
        list.slots[i].stamp.sight_distance = static_cast<int16_t>(i);
    }
    list.count = 5;
    CHECK(compact_remembered_sight(list, 10) == 2);
    CHECK(list.slots[0].stamp.sight_distance == 1 && list.slots[1].stamp.sight_distance == 3);
    CHECK(list.slots[2].stamp.sight_distance == 2 && list.count == 5);
    CHECK(compact_remembered_sight(list, 0) == 5);

    // A full memory, or a corrupt negative count, takes nothing.
    memory.count = eyeball_capacity;
    remember_sight(memory, at, 160, 0, 1, 0, context);
    CHECK(memory.count == eyeball_capacity);
    memory.count = -1;
    remember_sight(memory, at, 160, 0, 1, 0, context);
    CHECK(memory.count == -1);
}

void remembered_altitude_sight() {
    std::vector<AltitudeCell> heights(25, AltitudeCell{20, 21});
    AltitudeSightPattern radius_one{{SightRay{{{{1, 0}}, {{2, 0}}}}}};
    std::vector<AltitudeSightPattern> patterns{radius_one, {}};
    AltitudeSightData altitude{5, 5, heights, patterns};
    auto grid = make_grid(5, 5, 1);
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(
        grid, others, {}, update_sight_grid | altitude_sight_algorithm | terrain_mapping
    );
    context.altitude = &altitude;
    // A reused record keeps its old cell: altitude 0 + 2 is within 6 of the
    // cleared band there, so nothing is stamped.
    EyeballMemory memory;
    memory.slots[0].stamp.center_x = 2;
    memory.slots[0].stamp.center_z = 3;
    memory.slots[0].stamp.band = 9;
    remember_sight(memory, {64 << 16, 0, 128 << 16}, 32, 2, 60, 10, context);
    CHECK(
        memory.count == 1 && memory.slots[0].stamp.band == 0 &&
        memory.slots[0].stamp.position_y == 65536
    );
    CHECK(memory.slots[0].expiry == 70 && grid.coverage == std::vector<uint16_t>(25));
    remember_sight(memory, {64 << 16, 0, 128 << 16}, 32, 2, 60, 10, context);
    CHECK(memory.count == 2 && memory.slots[1].stamp.band == 3);
    CHECK(
        grid.coverage[17] == 1 && grid.coverage[18] == 1 && grid.coverage[19] == 0 &&
        grid.player_bits[17] == 2
    );
}

void context_errors() {
    const SightMask short_mask[1]{{2, 2, 0, 0, 0, {1}}};
    auto grid = make_grid(4, 3, 0);
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(grid, others, {}, update_sight_grid);
    CHECK(std::string_view(sight_context_error(context)) == "sight mask table is empty");
    context.masks = short_mask;
    CHECK(std::string_view(sight_context_error(context)) == "sight mask pixels are truncated");
    const SightMask mask[1]{{1, 1, 0, 0, 0, {1}}};
    context.masks = mask;
    std::vector<uint16_t> small(3);
    context.coverage[7] = small;
    CHECK(std::string_view(sight_context_error(context)) == "coverage grid dimensions are invalid");
    context.coverage[7] = {};
    CHECK(sight_context_error(context) == nullptr);
    std::vector<AltitudeCell> heights(12);
    std::vector<AltitudeSightPattern> one{AltitudeSightPattern{}};
    AltitudeSightData altitude{4, 3, heights, one};
    context.visibility_flags = altitude_sight_algorithm;
    context.altitude = &altitude;
    CHECK(
        std::string_view(sight_context_error(context)) ==
        "altitude sight requires at least two table entries"
    );
    AltitudeSightData wrong_size{5, 3, heights, one};
    context.altitude = &wrong_size;
    CHECK(
        std::string_view(sight_context_error(context)) ==
        "altitude and sight grid dimensions differ"
    );
}
} // namespace

// Seats players 0..count-1 in a game: in use, local, each allied with itself.
void seat_players(oa::Game& game, uint8_t count) {
    for (uint8_t player = 0; player < count; ++player) {
        auto& record = game.players[player];
        record.index = player;
        record.in_use = 1;
        record.status = OA_PLAYER_STATUS_LOCAL;
        record.alliance[player] = 1;
    }
}

// Allied vision (intel.allied-los-sharing): a stamp counts for every player
// its owner allies, one way, then for the owner; players another machine
// simulates count only while viewed, and every count marks the views.
void allied_vision_stamps() {
    const SightMask masks[1]{{1, 1, 0, 0, 0, {1}}};
    const auto game = std::make_unique<oa::Game>();
    seat_players(*game, 4);
    game->viewpoint_player = 0;
    auto grid = make_grid(4, 3, 0);
    grid.game = game.get();
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(grid, others, masks, update_sight_grid);
    // Player 1 allies 0 and 2; 0 allies 1 back; 3 allies 1 but 1 does not ally 3.
    game->players[1].alliance[0] = 1;
    game->players[1].alliance[2] = 1;
    game->players[0].alliance[1] = 1;
    game->players[3].alliance[1] = 1;
    constexpr std::size_t cell = 5;
    SightStamp stamp{1, 0, 0, 160, 0, 0, 1 * 0x200000, 65536, 1 * 0x200000};

    // Off, the stamp counts for its owner alone.
    auto plain = stamp;
    refresh_area_coverage(plain, context);
    CHECK(others[1][cell] == 1 && grid.coverage[cell] == 0 && others[2][cell] == 0);
    remove_area_coverage(plain, context);
    CHECK(others[1][cell] == 0);

    context.allied_vision = true;
    clear_marks(grid);
    refresh_area_coverage(stamp, context);
    CHECK(others[1][cell] == 1 && grid.coverage[cell] == 1 && others[2][cell] == 1);
    CHECK(others[3][cell] == 0 && stamp.owner == 1);
    // The owner's own row decides: player 0's stamp reaches 1, not 3.
    SightStamp own{0, 0, 0, 160, 0, 0, 2 * 0x200000, 65536, 1 * 0x200000};
    refresh_area_coverage(own, context);
    CHECK(grid.coverage[cell + 1] == 1 && others[1][cell + 1] == 1 && others[3][cell + 1] == 0);
    // Removal takes it out of the same grids.
    remove_area_coverage(stamp, context);
    CHECK(others[1][cell] == 0 && grid.coverage[cell] == 0 && others[2][cell] == 0);

    // Another player's stamp marks the views under allied vision even when
    // it reaches no one else.
    SightStamp lone{3, 3, 2, 160, 0, 0, 3 * 0x200000, 65536, 2 * 0x200000};
    clear_marks(grid);
    add_area_coverage(lone, context);
    CHECK(others[3][11] == 1 && marked(grid));

    // A player not in use is skipped.
    game->players[2].in_use = 0;
    add_area_coverage(stamp, context);
    CHECK(others[2][cell] == 0 && others[1][cell] == 1 && grid.coverage[cell] == 1);
    remove_area_coverage(stamp, context);
    game->players[2].in_use = 1;

    // A player another machine simulates counts only while viewed.
    game->players[2].status = OA_PLAYER_STATUS_MIRRORED;
    add_area_coverage(stamp, context);
    CHECK(others[2][cell] == 0 && others[1][cell] == 1);
    remove_area_coverage(stamp, context);
    game->viewpoint_player = 2;
    add_area_coverage(stamp, context);
    CHECK(others[2][cell] == 1);
    remove_area_coverage(stamp, context);
    game->viewpoint_player = 0;
    game->players[2].status = OA_PLAYER_STATUS_LOCAL;

    // An owner another machine simulates keeps no coverage here unless viewed.
    game->players[1].status = OA_PLAYER_STATUS_MIRRORED;
    add_area_coverage(stamp, context);
    CHECK(others[1][cell] == 0 && grid.coverage[cell] == 1 && others[2][cell] == 1);
    remove_area_coverage(stamp, context);
    game->viewpoint_player = 1;
    add_area_coverage(stamp, context);
    CHECK(others[1][cell] == 1);
    std::cout << "allied vision stamps passed\n";
}

// Under allied vision a stamp whose owner keeps no coverage here is left
// owned by the last ally it was counted for: a move adds it again for that
// ally and the ally's own allies, and mapping marks the ally's cells.
void allied_vision_keeps_last_ally() {
    const SightMask masks[1]{{1, 1, 0, 0, 0, {1}}};
    const auto game = std::make_unique<oa::Game>();
    seat_players(*game, 3);
    game->viewpoint_player = 0;
    // Player 1 is simulated elsewhere and allies 0; 0 allies 2; 1 does not ally 2.
    game->players[1].status = OA_PLAYER_STATUS_MIRRORED;
    game->players[1].alliance[0] = 1;
    game->players[0].alliance[2] = 1;
    auto grid = make_grid(4, 3, 0);
    grid.game = game.get();
    std::vector<std::vector<uint16_t>> others;
    auto context = make_context(grid, others, masks, update_sight_grid | terrain_mapping);
    context.allied_vision = true;
    SightStamp stamp{1, 0, 0, 160, 0, 0, 1 * 0x200000, 65536, 1 * 0x200000};
    refresh_area_coverage(stamp, context);
    // Counted for player 0 only, then mapped for player 0, whose stamp it now is.
    CHECK(grid.coverage[5] == 1 && others[1][5] == 0 && others[2][5] == 0);
    CHECK(stamp.owner == 0 && grid.player_bits[5] == 0x0001);

    // A fresh descriptor of the same unit moves one cell: the removal comes
    // out of player 0's coverage, and the stamp goes back in for player 0's
    // allies (player 2) and player 0.
    SightStamp moved{
        1, stamp.center_x, stamp.center_z, 160, 0, stamp.band, 2 * 0x200000, 65536, 1 * 0x200000
    };
    update_area_coverage(moved, context);
    CHECK(grid.coverage[5] == 0 && grid.coverage[6] == 1 && others[2][6] == 1);
    CHECK(others[1][6] == 0 && moved.owner == 0 && grid.player_bits[6] == 0x0001);

    // Owned by a player kept here, the stamp ends with its own owner.
    game->players[1].status = OA_PLAYER_STATUS_LOCAL;
    SightStamp local{1, 0, 0, 160, 0, 0, 3 * 0x200000, 65536, 1 * 0x200000};
    refresh_area_coverage(local, context);
    CHECK(local.owner == 1 && others[1][7] == 1 && grid.coverage[7] == 1);
    CHECK(grid.player_bits[7] == 0x0002);
    std::cout << "allied vision keeps the last ally passed\n";
}

// Counts what visit_covered_cells walks, cell by cell, in a grid's layout.
struct WalkCounts {
    int32_t width{};
    std::vector<uint16_t> counts;
};

void count_walked(void* context, int32_t x, int32_t z) {
    auto* walked = static_cast<WalkCounts*>(context);
    const auto at = static_cast<std::size_t>(z) * static_cast<std::size_t>(walked->width) +
                    static_cast<std::size_t>(x);
    walked->counts.at(at) = static_cast<uint16_t>(walked->counts.at(at) + 1U);
}

// Circular mask bands of different sizes, one per band.
std::vector<SightMask> round_masks(std::size_t count) {
    std::vector<SightMask> made(count);
    for (std::size_t band = 0; band < made.size(); ++band) {
        auto& mask = made[band];
        const auto size = static_cast<uint16_t>(5 + band * 2);
        const int32_t half = size / 2;
        mask.width = mask.height = size;
        mask.offset_x = mask.offset_z = static_cast<int16_t>(half);
        mask.transparent = 0;
        mask.pixels.assign(static_cast<std::size_t>(size) * size, 0);
        for (int32_t z = 0; z < size; ++z)
            for (int32_t x = 0; x < size; ++x)
                if ((x - half) * (x - half) + (z - half) * (z - half) <= half * half)
                    mask.pixels[static_cast<std::size_t>(z) * size + static_cast<std::size_t>(x)] =
                        1;
    }
    return made;
}

// Ray tables of straight rays in eight directions, three cells longer each;
// the east ray is listed twice, so its cells count twice. The last table is
// never read.
std::vector<AltitudeSightPattern> straight_rays(std::size_t count) {
    std::vector<AltitudeSightPattern> made(count);
    const int16_t directions[8][2]{
        {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}
    };
    for (std::size_t table = 0; table + 1 < made.size(); ++table)
        for (const auto& direction : directions) {
            SightRay ray;
            const auto length = static_cast<int16_t>(3 + 3 * table);
            for (int16_t step = 1; step <= length; ++step)
                ray.offsets.push_back(
                    {static_cast<int16_t>(direction[0] * step),
                     static_cast<int16_t>(direction[1] * step)}
                );
            made[table].rays.push_back(ray);
            if (direction[0] == 1 && direction[1] == 0)
                made[table].rays.push_back(ray);
        }
    return made;
}

// Each case stamps afresh through the match's own path, then places and
// walks the same stamp without counting it: the cells and their counts agree.
void covered_cells_match_stamps() {
    constexpr int32_t side = 24;
    constexpr uint8_t sea_cell = 12;
    const auto masks = round_masks(3);
    // A ridge across the middle and a pit, under rays of three lengths.
    std::vector<AltitudeCell> terrain(static_cast<std::size_t>(side * side), AltitudeCell{30, 25});
    for (int32_t x = 0; x < side; ++x)
        terrain[static_cast<std::size_t>(12 * side + x)] = AltitudeCell{90, 70};
    terrain[static_cast<std::size_t>(5 * side + 5)] = AltitudeCell{10, 5};
    const auto patterns = straight_rays(4);
    AltitudeSightData altitude{side, side, terrain, patterns};
    const uint16_t rule_sets[] = {
        update_sight_grid,
        update_sight_grid | terrain_mapping,
        update_sight_grid | altitude_sight_algorithm,
        update_sight_grid | altitude_sight_algorithm | terrain_mapping,
    };

    struct Case {
        int32_t x{}, y{}, z{};
        int16_t sight{};
        uint8_t model{};
    };

    const Case cases[] = {
        {300, 40, 300, 160, 10},
        {64, 0, 700, 200, 4},
        {700, 120, 100, 230, 20},
        {10, 90, 10, 64, 2},
        {760, 30, 760, 500, 0},
        {400, 95, 395, 100, 30},
        {180, 8, 180, 31, 6},
        {900, 40, 300, 160, 10},
    };
    for (const uint16_t rule : rule_sets) {
        for (const auto& one : cases) {
            auto grid = make_grid(side, side, 1);
            std::vector<std::vector<uint16_t>> others;
            auto context = make_context(grid, others, masks, rule);
            context.altitude = &altitude;
            context.minimum_height_cell = sea_cell;
            CHECK(sight_context_error(context) == nullptr);
            oa::UnitDef type{};
            type.sight_distance = one.sight;
            type.model_height = static_cast<oa::oa_fixed>(static_cast<uint32_t>(one.model) << 16U);
            const oa::FixedVec3 at{
                static_cast<oa::oa_fixed>(one.x * 65536),
                static_cast<oa::oa_fixed>(one.y * 65536),
                static_cast<oa::oa_fixed>(one.z * 65536)
            };
            auto stamped = type_sight_stamp(type, at, 1, sea_cell);
            // A stamp never placed before sits nowhere on the grid.
            stamped.center_x = stamped.center_z = -1000;
            refresh_area_coverage(stamped, context);
            const SightTables tables{side, side, masks, &altitude, rule, sea_cell};
            const SightStamp placed =
                place_sight_stamp(type_sight_stamp(type, at, 1, sea_cell), tables);
            CHECK(placed.center_x == stamped.center_x && placed.center_z == stamped.center_z);
            CHECK(placed.band == stamped.band);
            WalkCounts walked{side, std::vector<uint16_t>(grid.coverage.size())};
            const uint32_t visits = visit_covered_cells(placed, tables, &walked, count_walked);
            CHECK(walked.counts == grid.coverage);
            uint32_t total = 0;
            for (const auto count : walked.counts)
                total += count;
            CHECK(total == visits);
            // Walking counts nothing: a second walk finds the same.
            WalkCounts again{side, std::vector<uint16_t>(grid.coverage.size())};
            CHECK(visit_covered_cells(placed, tables, &again, count_walked) == visits);
            CHECK(again.counts == walked.counts);
        }
    }
    // Altitude sight with no altitude tables walks nothing.
    const SightTables bare{
        side, side, masks, nullptr, update_sight_grid | altitude_sight_algorithm, 0
    };
    oa::UnitDef viewer{};
    viewer.sight_distance = 200;
    const SightStamp lost =
        place_sight_stamp(type_sight_stamp(viewer, {300 << 16, 0, 300 << 16}, 1, 0), bare);
    CHECK(lost.band == 0 && visit_covered_cells(lost, bare, nullptr, nullptr) == 0);
    // The stamp a type carries is the stamp a unit of it carries, but for the
    // unit's stored cell and band.
    oa::Unit unit{};
    unit.position = {100 << 16, 3 << 16, 200 << 16};
    unit.sight_center_x = 7;
    unit.sight_center_z = 9;
    unit.sight_band = 4;
    oa::Player owner{};
    owner.index = 3;
    viewer.model_height = 12 << 16;
    const auto from_unit = unit_sight_stamp(unit, viewer, owner, sea_cell);
    const auto from_type = type_sight_stamp(viewer, unit.position, 3, sea_cell);
    CHECK(
        from_unit.owner == from_type.owner && from_unit.sight_distance == from_type.sight_distance
    );
    CHECK(from_unit.model_height == 12 && from_type.model_height == 12);
    CHECK(from_unit.position_y == from_type.position_y);
    CHECK(from_type.position_y == (sea_cell + 1) << 16);
    CHECK(from_type.center_x == 0 && from_type.band == 0 && from_unit.center_x == 7);
    // A point's cell: X over 32, and Z less half the height, over 32.
    const auto bits = [](int32_t x, int32_t y, int32_t z) {
        return std::array<uint32_t, 3>{
            static_cast<uint32_t>(x * 65536),
            static_cast<uint32_t>(y * 65536),
            static_cast<uint32_t>(z * 65536)
        };
    };
    const auto cell = point_sight_cell(bits(100, 64, 200), side, side);
    CHECK(cell && (*cell)[0] == 3 && (*cell)[1] == 5);
    CHECK(!point_sight_cell(bits(-1, 0, 10), side, side));
    CHECK(!point_sight_cell(bits(10, 100, 10), side, side));
    CHECK(!point_sight_cell(bits(side * 32, 0, 10), side, side));
    // Asymmetric bounds and shared queue capacity.
    CHECK(eyeball_capacity == oa::sim::sight::queue_capacity);
    const auto rect = point_sight_cell(bits(100, 64, 200), 6, 8);
    CHECK(rect && (*rect)[0] == 3 && (*rect)[1] == 5);
    CHECK(!point_sight_cell(bits(100, 64, 200), 3, 8));
    CHECK(!point_sight_cell(bits(100, 64, 200), 6, 5));
}

int main() {
    std::vector<TerrainCell> cells(9);
    for (unsigned i = 0; i < 9; ++i)
        cells[i].movement_cost = static_cast<uint8_t>(i);
    std::vector<uint8_t> flat_heights(16, 12);
    const auto built_heights = build_altitude_cells(flat_heights, 4, 4, 3);
    CHECK(built_heights.size() == 4);
    for (const auto cell : built_heights)
        CHECK(cell.high_height >= cell.low_height);
    const std::string_view los_line = "2, 1, 2, 3, 4";
    const auto built_pattern = build_altitude_pattern(std::span(&los_line, 1));
    CHECK(
        built_pattern.rays.size() == 4 && built_pattern.rays[0].offsets[0][0] == 1 &&
        built_pattern.rays[0].offsets[0][1] == -2
    );
    CHECK(built_pattern.rays[1].offsets[1][0] == 4 && built_pattern.rays[1].offsets[1][1] == 3);
    const std::string_view signed_los_line = "+1, +2, -3";
    const auto signed_pattern = build_altitude_pattern(std::span(&signed_los_line, 1));
    CHECK(signed_pattern.rays[0].offsets[0][0] == 2 && signed_pattern.rays[0].offsets[0][1] == 3);
    CHECK(!signed_pattern.error);
    // A line with fewer pairs than its count, or a value that is not an
    // integer, refuses the table.
    const std::string_view short_los_line = "2, 1, 2";
    const auto short_pattern = build_altitude_pattern(std::span(&short_los_line, 1));
    CHECK(short_pattern.error && short_pattern.rays.empty());
    const std::string_view word_los_line = "1, x, 2";
    CHECK(build_altitude_pattern(std::span(&word_los_line, 1)).error);
    CHECK(build_altitude_cells(flat_heights, 4, 3, 3).empty());
    TerrainGrid terrain{3, 3, cells};
    SpeedUnit speed{2.5F, 1, 1, 2, 2, 0, true};
    SpeedRecorder h;
    auto r = initialize_terrain_speed(speed, terrain, &h);
    CHECK(r.updated && r.terrain_sum == 28 && speed.speed == 70 && h.speed == 28);
    std::vector<TerrainCell> huge(256, TerrainCell{255});
    TerrainGrid large{256, 1, huge};
    SpeedUnit wrapped{1.0F, 0, 0, static_cast<int16_t>(256), 1, 0, true};
    r = initialize_terrain_speed(wrapped, large, &h);
    CHECK(r.terrain_sum == 0 && wrapped.speed == 0 && h.speed == 0);
    huge.resize(129);
    large = {129, 1, huge};
    wrapped.footprint_x = 129;
    r = initialize_terrain_speed(wrapped, large, &h);
    CHECK(r.terrain_sum == 33024 && wrapped.speed == -32512 && h.speed == -32512);
    SpeedUnit stopped;
    CHECK(!initialize_terrain_speed(stopped, terrain, &h).updated);
    shared_maps();
    standard_stamps();
    coverage_made_when_counted();
    moving_stamps();
    altitude_stamps();
    crowded_altitude_sight();
    unit_stamps();
    remembered_sight();
    remembered_altitude_sight();
    context_errors();
    allied_vision_stamps();
    allied_vision_keeps_last_ally();
    covered_cells_match_stamps();
}
