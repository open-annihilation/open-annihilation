// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A ground-only map with wide links, narrow plot slots and separate gates.
#include "oa/sim/occupancy_shared.hpp"
#include "oa/test/check.hpp"

#include "landing_cases.hpp"

#include <array>
#include <cstdio>
#include <vector>

namespace {
namespace shared = oa::sim::occupancy_shared;
using shared::Cell;
using shared::Layer;
using shared::Change;
using shared::BucketIndex;

struct Tile {
    uint32_t terrain{};
    uint8_t low_height{}, high_height{}, owner{}, marks{};
    int32_t area{};
};

struct Block {
    uint32_t altitude{}, margin{}, head{};
};

struct Piece {
    uint32_t flags{}, sibling{}, passenger{};
    int32_t east{}, south{};
    uint8_t number{};
    bool living{true}, yields{}, aboard{}, linked{}, opened{}, flying{};
    BucketIndex block{};
    Cell at{1, 1}, extent{1, 1};
    std::span<const uint8_t> cells{};
};

struct Board {
    uint32_t terrain_width{25}, terrain_height{17}, bucket_width{4}, bucket_height{3};
    uint8_t sea_level{20};
    std::array<Piece, 6> units{};
    std::array<Tile, 425> plots{};
    std::array<Block, 12> buckets{};
    Block outside_bucket{};
    int writes{}, ticks{};

    /// Returns the plot whose heights the placement tests read.
    const Tile& terrain(std::size_t index) const { return plots[index]; }
};

enum class Result {
    none,
    malformed_world,
    invalid_unit_id,
    broken_bucket_chain,
    spatial_bucket_out_of_range,
    invalid_yard_mask
};

struct Events {
    int refreshes{}, notifications{}, departures{}, restores{};
    Cell origin{}, size{};

    void refresh_plot_height_range(Cell cell, Cell span) {
        ++refreshes;
        origin = cell;
        size = span;
    }

    void notify_footprint_changed(Cell cell, Cell span) {
        ++notifications;
        OA_CHECK(cell[0] == 2 && cell[1] == 3 && span[0] == 2 && span[1] == 1);
    }
};

struct Rules {
    using World = Board;
    using Unit = Piece;
    using Plot = Tile;
    using Bucket = Block;
    using Error = Result;
    static constexpr uint32_t structure = 8, other = 16, pending = 32;
    static constexpr bool reject_invalid = false, skip_empty_bounds = true;

    static bool valid(const Board& b) {
        return b.terrain_width * b.terrain_height == b.plots.size();
    }

    static uint8_t slot(const Piece& u) { return u.number; }

    static Cell cell(const Piece& u) { return u.at; }

    static Cell size(const Piece& u) { return u.extent; }

    static int32_t x(const Piece& u) { return u.east; }

    static int32_t z(const Piece& u) { return u.south; }

    static auto yard(const Board&, const Piece& u) { return u.cells; }

    static bool is_open(const Piece& u) { return u.opened; }

    static bool foreign(const Board& b, const Piece& u, uint8_t id) {
        return id < b.units.size() && b.units[id].living && &b.units[id] != &u;
    }

    static uint32_t link(const Piece& u) { return u.number + 1u; }

    static uint32_t child(const Piece& u) { return u.passenger; }

    static uint32_t next(const Piece& u) { return u.sibling; }

    static void set_next(Piece& u, uint32_t n) { u.sibling = n; }

    static bool carried(const Piece& u) { return u.aboard; }

    static bool filed(const Piece& u) { return u.linked; }

    static BucketIndex bucket(const Piece& u, const Board&) { return u.block; }

    static void file(Piece& u, BucketIndex n, Board&) {
        u.block = n;
        u.linked = true;
    }

    static void unfile(Piece& u) { u.linked = false; }

    static Piece* lookup(Board& b, uint32_t id) {
        return id < b.units.size() ? &b.units[id] : nullptr;
    }

    static Piece* linked_unit(Board& b, uint32_t n) { return lookup(b, n - 1); }

    static bool alive(const Piece& u) { return u.living; }

    static bool yields(const Board&, const Piece& u, const Piece&) { return u.yields; }

    static Layer layer(const Piece& u, Change) { return u.flying ? Layer::none : Layer::ground; }

    static uint8_t occupant(const Tile& tile, Layer) { return tile.owner; }

    static void write(Tile& tile, Layer, uint8_t id) { tile.owner = id; }

    static void note(Board& b, const Tile&) { ++b.writes; }

    static void mark(Board& b, std::size_t index, const Piece&, uint8_t mask, Change change) {
        auto& tile = b.plots[index];
        if (change == Change::remove)
            tile.marks = 0;
        else if (change == Change::insert)
            tile.marks = 1;
        else
            tile.marks = mask;
    }

    static void stamp_tick(Piece&, Board& b) { ++b.ticks; }

    static void removed(Piece&, Board&, Events& e) { ++e.departures; }

    static void before_unlink(Piece& u, Board&, Events& e) {
        if (u.flying && u.linked)
            ++e.restores;
    }
};

using Ops = shared::Occupancy<Rules>;
using Grid = shared::Grid<Rules>;

void yard_changes() {
    Board b;
    Events e;
    auto& u = b.units[2];
    u.number = 2;
    u.at = {2, 3};
    u.extent = {2, 1};
    u.flags = 8;
    const std::array<uint8_t, 2> cells{5, 2};
    u.cells = cells;
    auto& left = b.plots[77];
    auto& right = b.plots[78];
    right.owner = 3;
    OA_CHECK(Ops::register_unit(u, b, e) == Result::none);
    OA_CHECK(left.owner == 2 && left.marks == 1 && right.owner == 3 && right.marks == 0);
    OA_CHECK(b.buckets[0].head == 3 && b.ticks == 1 && b.writes == 1);
    OA_CHECK(e.refreshes == 1 && e.notifications == 1);
    OA_CHECK(e.origin[0] == 1 && e.origin[1] == 2 && e.size[0] == 4 && e.size[1] == 3);
    OA_CHECK(Ops::can_change_yard(u, 0, b));
    OA_CHECK(!Ops::can_change_yard(u, 2, b));
    b.units[3].living = false;
    OA_CHECK(Ops::can_change_yard(u, 1, b));
    u.opened = true;
    OA_CHECK(Ops::refresh_footprint_occupancy(u, b, e) == Result::none);
    OA_CHECK(left.owner == 0 && right.owner == 2 && left.marks == 5 && right.marks == 2);
    OA_CHECK(b.writes == 3 && u.flags == 8 && e.notifications == 2);
    OA_CHECK(Ops::remove_unit(u, b, e) == Result::none);
    OA_CHECK(!u.linked && b.buckets[0].head == 0 && e.departures == 1 && e.refreshes == 2);
    OA_CHECK(left.marks == 0 && right.owner == 0 && right.marks == 2 && b.writes == 4);
    u.cells = {};
    OA_CHECK(!Ops::can_change_yard(u, 0, b));
    OA_CHECK(Ops::register_unit(u, b, e) == Result::invalid_yard_mask);
    u.cells = cells;
    u.at = {0, 1};
    OA_CHECK(!Ops::can_change_yard(u, 0, b));
    u.at = {23, 1};
    OA_CHECK(!Ops::can_change_yard(u, 0, b));
    u.at = {1, 16};
    OA_CHECK(!Ops::can_change_yard(u, 0, b));
}

void displacement() {
    Board b;
    Events e;
    auto& a = b.units[1];
    auto& c = b.units[4];
    a.number = 1;
    c.number = 4;
    auto& tile = b.plots[26];
    tile.owner = 99;
    OA_CHECK(Ops::register_unit(a, b, e) == Result::none);
    OA_CHECK(tile.owner == 1);
    OA_CHECK(Ops::register_unit(c, b, e) == Result::none);
    OA_CHECK(a.flags == 16 && c.flags == 32 && tile.owner == 1);
    OA_CHECK(b.buckets[0].head == 5 && c.sibling == 2);
    OA_CHECK(Ops::remove_unit(a, b, e) == Result::none);
    OA_CHECK(tile.owner == 4 && c.flags == 0 && a.flags == 0 && c.sibling == 0);
    c.yields = true;
    OA_CHECK(Ops::register_unit(a, b, e) == Result::none);
    OA_CHECK(tile.owner == 1 && c.flags == 32 && a.flags == 16);
    c.at = {-1, 0};
    OA_CHECK(Ops::update_occupancy(c, b) == Result::malformed_world);
    OA_CHECK(c.flags == 0);
    OA_CHECK(Ops::register_unit(c, b, e) == Result::none);
    OA_CHECK(b.outside_bucket.head == 5 && a.sibling == 0 && !c.block);
    c.flying = true;
    OA_CHECK(Ops::remove_unit(c, b, e) == Result::none);
    OA_CHECK(e.restores == 1 && b.outside_bucket.head == 0);
    OA_CHECK(e.refreshes == 0);
    a.at = {1, -1};
    a.flags = 32;
    OA_CHECK(Ops::update_occupancy(a, b) == Result::malformed_world);
    a.at = {1, 1};
    a.flags = 40;
    a.extent = {0, 1};
    OA_CHECK(Ops::update_occupancy(a, b) == Result::none);
    OA_CHECK(Ops::register_unit(b.units[0], b, e) == Result::invalid_unit_id);
    Piece copy = a;
    OA_CHECK(Ops::register_unit(copy, b, e) == Result::invalid_unit_id);
    b.terrain_width = 10;
    OA_CHECK(Ops::remove_occupancy(a, b, e) == Result::malformed_world);
}

void bucket_walk() {
    Board b;
    Events e;
    auto& a = b.units[1];
    auto& c = b.units[3];
    a.number = 1;
    c.number = 3;
    a.east = 256 << 16;
    a.south = 128 << 16;
    a.at = {8, 8};
    a.flying = true;
    OA_CHECK(Ops::register_unit(a, b, e) == Result::none);
    OA_CHECK(a.block == 6 && b.buckets[6].head == 2 && b.writes == 0);
    a.passenger = 4;
    c.aboard = true;
    c.at = {7, 7};
    OA_CHECK(Grid::move_bucket(c, 1, b) == Result::none);
    OA_CHECK(c.block == 1 && b.buckets[1].head == 0);
    uint32_t seen = 0;
    const auto visit = [&](Piece& u) {
        seen = seen * 10 + u.number;
        return Result::none;
    };
    OA_CHECK(Grid::visit_overlapping_units({7, 7}, {1, 1}, b, visit) == Result::none);
    OA_CHECK(seen == 3);
    seen = 0;
    OA_CHECK(Grid::visit_overlapping_units({7, 8}, {1, 1}, b, visit) == Result::none);
    OA_CHECK(seen == 0);
    OA_CHECK(Grid::visit_overlapping_units({7, 7}, {2, 2}, b, visit) == Result::none);
    OA_CHECK(seen == 13);
    const auto stop = [](Piece&) { return Result::invalid_unit_id; };
    OA_CHECK(Grid::visit_overlapping_units({7, 7}, {2, 2}, b, stop) == Result::invalid_unit_id);
    OA_CHECK(Grid::visit_overlapping_units({7, 7}, {1, 1}, b, stop) == Result::invalid_unit_id);
    // The allocated last row is outside a shorter playable grid.
    b.bucket_height = 2;
    a.south = 256 << 16;
    OA_CHECK(Ops::register_unit(a, b, e) == Result::spatial_bucket_out_of_range);
    OA_CHECK(a.block == 6 && b.buckets[6].head == 2);
    a.south = 128 << 16;
    b.buckets[9].head = 99;
    OA_CHECK(Grid::visit_overlapping_units({7, 7}, {2, 2}, b, visit) == Result::none);
    b.bucket_height = 3;
    b.buckets[9].head = 0;
    a.passenger = 99;
    OA_CHECK(
        Grid::visit_overlapping_units({7, 7}, {1, 1}, b, visit) == Result::broken_bucket_chain
    );
    a.passenger = 0;
    a.sibling = 2;
    OA_CHECK(
        Grid::visit_overlapping_units({7, 7}, {1, 1}, b, visit) == Result::broken_bucket_chain
    );
    OA_CHECK(Grid::bucket_unlink(b.buckets[6], c, b) == Result::broken_bucket_chain);
    a.sibling = 0;
    OA_CHECK(Grid::move_bucket(a, 12, b) == Result::spatial_bucket_out_of_range);
    a.east = 512 << 16;
    OA_CHECK(Ops::register_unit(a, b, e) == Result::spatial_bucket_out_of_range);
    a.east = 0;
    a.south = 384 << 16;
    OA_CHECK(Ops::register_unit(a, b, e) == Result::spatial_bucket_out_of_range);
    a.block = 12;
    OA_CHECK(Ops::remove_unit(a, b, e) == Result::spatial_bucket_out_of_range);
}

// Reference cases, generated: set krgshxzhyg, 10 cases. Do not edit by hand.
enum BaseHeightBuffer : int8_t {
    base_height_game,
    base_height_kind,
    base_height_yard,
    base_height_terrain
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BaseHeightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BaseHeightCase {
    BaseHeightRef definition{};
    uint32_t cell{};
    int32_t game_width{};
    int32_t game_depth{};
    uint8_t game_sea{};
    BaseHeightRef game_plots{};
    int16_t kind_columns{};
    int16_t kind_rows{};
    BaseHeightRef kind_mask{};
    int8_t kind_line{};
    uint32_t yard_cells{};
    uint8_t terrain_low0{};
    uint8_t terrain_high0{};
    uint8_t terrain_low1{};
    uint8_t terrain_high1{};
    uint8_t terrain_low2{};
    uint8_t terrain_high2{};
    uint8_t terrain_low3{};
    uint8_t terrain_high3{};
    BaseHeightRef game_ptr{};
    uint8_t result{};
};

inline constexpr BaseHeightCase base_height_cases[] = {
    {{base_height_kind, 0},
     65537u,
     6,
     5,
     17u,
     {base_height_terrain, 0},
     2,
     2,
     {base_height_yard, 0},
     3,
     134744072u,
     19u,
     20u,
     21u,
     22u,
     18u,
     23u,
     11u,
     14u,
     {base_height_game, 0},
     11u},
    {{base_height_kind, 0},
     65537u,
     6,
     5,
     17u,
     {base_height_terrain, 0},
     2,
     2,
     {base_height_yard, 0},
     3,
     269488136u,
     19u,
     20u,
     21u,
     22u,
     18u,
     23u,
     11u,
     14u,
     {base_height_game, 0},
     19u},
    {{base_height_kind, 0},
     65537u,
     6,
     5,
     17u,
     {base_height_terrain, 0},
     2,
     2,
     {base_height_yard, 0},
     3,
     134217728u,
     19u,
     20u,
     21u,
     22u,
     18u,
     23u,
     11u,
     14u,
     {base_height_game, 0},
     11u},
    {{base_height_kind, 0},
     65537u,
     6,
     5,
     17u,
     {base_height_terrain, 0},
     2,
     2,
     {base_height_yard, 0},
     20,
     269488144u,
     19u,
     20u,
     21u,
     22u,
     18u,
     23u,
     11u,
     14u,
     {base_height_game, 0},
     253u},
    {{base_height_kind, 0},
     65537u,
     6,
     5,
     17u,
     {base_height_terrain, 0},
     2,
     2,
     {base_height_yard, 0},
     -8,
     0u,
     19u,
     20u,
     21u,
     22u,
     18u,
     23u,
     11u,
     14u,
     {base_height_game, 0},
     25u},
    {{base_height_kind, 0},
     65536u,
     6,
     5,
     17u,
     {base_height_terrain, 0},
     2,
     2,
     {base_height_yard, 0},
     1,
     8u,
     19u,
     20u,
     21u,
     22u,
     18u,
     23u,
     11u,
     14u,
     {base_height_game, 0},
     0u},
    {{base_height_kind, 0},
     1u,
     6,
     5,
     17u,
     {base_height_terrain, 0},
     2,
     2,
     {base_height_yard, 0},
     1,
     8u,
     19u,
     20u,
     21u,
     22u,
     18u,
     23u,
     11u,
     14u,
     {base_height_game, 0},
     0u},
    {{base_height_kind, 0},
     65540u,
     6,
     5,
     17u,
     {base_height_terrain, 0},
     2,
     2,
     {base_height_yard, 0},
     1,
     8u,
     19u,
     20u,
     21u,
     22u,
     18u,
     23u,
     11u,
     14u,
     {base_height_game, 0},
     0u},
    {{base_height_kind, 0},
     196609u,
     6,
     5,
     17u,
     {base_height_terrain, 0},
     2,
     2,
     {base_height_yard, 0},
     1,
     8u,
     19u,
     20u,
     21u,
     22u,
     18u,
     23u,
     11u,
     14u,
     {base_height_game, 0},
     0u},
    {{base_height_kind, 0},
     65537u,
     6,
     5,
     17u,
     {base_height_terrain, 0},
     2,
     2,
     {base_height_yard, 0},
     1,
     2048u,
     19u,
     20u,
     21u,
     22u,
     18u,
     23u,
     11u,
     14u,
     {base_height_game, 0},
     21u},
};
// End of reference cases krgshxzhyg.

void foundation_heights() {
    for (const auto& sample : base_height_cases) {
        Board b;
        b.sea_level = sample.game_sea;
        b.terrain_width = static_cast<uint32_t>(sample.game_width);
        b.terrain_height = static_cast<uint32_t>(sample.game_depth);
        const std::array<uint8_t, 4> lows{
            sample.terrain_low0, sample.terrain_low1, sample.terrain_low2, sample.terrain_low3
        };
        const std::array<uint8_t, 4> highs{
            sample.terrain_high0, sample.terrain_high1, sample.terrain_high2, sample.terrain_high3
        };
        std::array<uint8_t, 4> mask{};
        for (std::size_t i = 0; i < 4; ++i) {
            auto& tile = b.plots[7 + i % 2 + (i / 2) * 6];
            tile.low_height = lows[i];
            tile.high_height = highs[i];
            mask[i] = static_cast<uint8_t>(sample.yard_cells >> (8 * i));
        }

        struct Terrain {
            uint32_t terrain_width{}, terrain_height{};
            uint8_t sea_level{};
            std::span<const Tile> plots{};

            const Tile& terrain(std::size_t index) const { return plots[index]; }
        };

        const Terrain map{
            b.terrain_width, b.terrain_height, b.sea_level, std::span(b.plots).first(30)
        };
        const shared::Footprint rect{
            static_cast<int16_t>(sample.cell),
            static_cast<int16_t>(sample.cell >> 16),
            sample.kind_columns,
            sample.kind_rows
        };
        OA_CHECK(
            shared::footprint_build_height(rect, mask, sample.kind_line, map) == sample.result
        );
    }
}

// Reference cases, generated: set zzhphpgzhr, 16 cases. Do not edit by hand.
enum YardSiteBuffer : int8_t {
    yard_site_game,
    yard_site_kind,
    yard_site_yard,
    yard_site_terrain,
    yard_site_features
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct YardSiteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct YardSiteCase {
    YardSiteRef definition{};
    uint32_t origin{};
    uint32_t ignore{};
    uint32_t seat{};
    int32_t moving{};
    int32_t game_width{};
    int32_t game_depth{};
    uint8_t game_sea{};
    YardSiteRef game_plots{};
    int32_t game_count{};
    YardSiteRef game_features{};
    int16_t kind_columns{};
    int16_t kind_rows{};
    YardSiteRef kind_mask{};
    int8_t kind_line{};
    uint8_t kind_slope{};
    int16_t kind_deep{};
    int16_t kind_shallow{};
    uint32_t yard_cells{};
    uint8_t terrain_low0{};
    uint8_t terrain_high0{};
    uint8_t terrain_low1{};
    uint8_t terrain_high1{};
    uint16_t terrain_feature{};
    uint16_t terrain_other{};
    uint8_t terrain_mark{};
    int16_t features_wide{};
    int16_t features_tall{};
    /// Bit pattern.
    uint32_t features_value{};
    uint32_t features_bits{};
    YardSiteRef game_ptr{};
    int32_t accepted{};
    int32_t result{};
    bool accepted_written{};
    int32_t accepted_after{};
};

inline constexpr YardSiteCase yard_site_cases[] = {
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     2056u,
     17u,
     19u,
     18u,
     21u,
     65535u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     1,
     true,
     17},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     2056u,
     16u,
     19u,
     18u,
     21u,
     65535u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     0,
     true,
     0},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     2056u,
     17u,
     19u,
     18u,
     22u,
     65535u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     0,
     true,
     0},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     2056u,
     20u,
     21u,
     16u,
     21u,
     65535u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     0,
     true,
     0},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     2057u,
     17u,
     19u,
     18u,
     21u,
     65535u,
     65535u,
     16u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     0,
     true,
     0},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     2057u,
     17u,
     19u,
     18u,
     21u,
     65535u,
     65535u,
     32u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     1,
     true,
     17},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     34952u,
     17u,
     19u,
     18u,
     21u,
     0u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     0,
     true,
     0},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     34952u,
     17u,
     19u,
     18u,
     21u,
     0u,
     0u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     1,
     true,
     17},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     34952u,
     17u,
     19u,
     18u,
     21u,
     65535u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     0,
     true,
     0},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     2088u,
     17u,
     19u,
     18u,
     21u,
     0u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     32u,
     {yard_site_game, 0},
     999,
     0,
     true,
     0},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     2120u,
     17u,
     19u,
     18u,
     21u,
     0u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     256u,
     {yard_site_game, 0},
     999,
     0,
     true,
     0},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     2120u,
     17u,
     19u,
     18u,
     21u,
     0u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     32u,
     {yard_site_game, 0},
     999,
     1,
     true,
     17},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     -1,
     4u,
     3,
     -1,
     4112u,
     17u,
     19u,
     18u,
     21u,
     65535u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     1,
     true,
     21},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     4112u,
     17u,
     19u,
     18u,
     21u,
     65535u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     0,
     true,
     0},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     4104u,
     17u,
     19u,
     18u,
     17u,
     65535u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     1,
     true,
     17},
    {{yard_site_kind, 0},
     65537u,
     0u,
     0u,
     0,
     6,
     5,
     20u,
     {yard_site_terrain, 0},
     1,
     {yard_site_features, 0},
     2,
     1,
     {yard_site_yard, 0},
     0,
     4u,
     3,
     -1,
     4104u,
     17u,
     19u,
     18u,
     18u,
     65535u,
     65535u,
     0u,
     2,
     1,
     0x3f800000u,
     0u,
     {yard_site_game, 0},
     999,
     0,
     true,
     0},
};
// End of reference cases zzhphpgzhr.

/// Reads a board's plots by index, as the placement tests hand them.
struct Features {
    const Board& board;

    bool claimed(std::size_t index) const { return (board.plots[index].marks & 16) != 0; }

    bool blocking(std::size_t index) const { return (board.plots[index].terrain & 32) != 0; }

    bool indestructible(std::size_t index) const { return (board.plots[index].terrain & 256) != 0; }

    std::optional<int32_t> site_area(std::size_t index) const {
        const auto& p = board.plots[index];
        if (!p.area)
            return std::nullopt;
        return p.area;
    }
};

void sites() {
    for (const auto& s : yard_site_cases) {
        Board b;
        b.terrain_width = static_cast<uint32_t>(s.game_width);
        b.terrain_height = static_cast<uint32_t>(s.game_depth);
        b.sea_level = s.game_sea;
        const auto tile = [&](uint16_t index, uint8_t low, uint8_t high, uint8_t marks) {
            const bool present = index < s.game_count;
            return Tile{
                present ? s.features_bits : 0u,
                low,
                high,
                0,
                marks,
                present && s.features_value != 0 ? s.features_wide * s.features_tall : 0
            };
        };
        b.plots[7] = tile(s.terrain_feature, s.terrain_low0, s.terrain_high0, s.terrain_mark);
        b.plots[8] = tile(s.terrain_other, s.terrain_low1, s.terrain_high1, 0);
        const std::array<uint8_t, 2> masks{
            static_cast<uint8_t>(s.yard_cells), static_cast<uint8_t>(s.yard_cells >> 8)
        };
        const shared::Footprint rect{
            static_cast<int16_t>(s.origin),
            static_cast<int16_t>(s.origin >> 16),
            s.kind_columns,
            s.kind_rows
        };
        const shared::SiteLimits limits{s.kind_slope, s.kind_deep, s.kind_shallow, s.kind_line, 0};
        const auto result = shared::building_site(
            b, rect, masks, limits, true, Features{b}, [&b](std::size_t index, bool visible) {
                return visible && b.plots[index].owner != 0;
            }
        );
        OA_CHECK(result.has_value() == (s.result != 0));
        OA_CHECK(s.accepted_written && result.value_or(0) == s.accepted_after);
    }
}

void mobile_and_hidden() {
    Board b;
    auto& p = b.plots[26];
    p.low_height = 17;
    p.high_height = 20;
    const std::array<uint8_t, 3> level_cells{8, 8, 8};
    p.high_height = 17;
    OA_CHECK(shared::footprint_build_height({1, 1, 1, 1}, level_cells, 1, b) == 17);
    p.high_height = 20;
    p.owner = 2;
    const shared::Footprint area{1, 1, 1, 1};
    const shared::SiteLimits limits{3, 3, 0, 1, 15};
    const auto occupied = [&b](std::size_t index, bool visible) {
        return visible && b.plots[index].owner != 0;
    };
    OA_CHECK(!shared::building_site(b, area, {}, limits, true, Features{b}, occupied));
    OA_CHECK(shared::building_site(b, area, {}, limits, false, Features{b}, occupied) == 17);
    p.marks = 16;
    p.owner = 0;
    OA_CHECK(shared::building_site(b, area, {}, limits, false, Features{b}, occupied) == 17);
    p.owner = 2;
    const auto move = [&](int32_t mode, bool mobile, bool allow_moving, int32_t x = 1) {
        return shared::can_occupy(
            b,
            {x, 1, 1, 1},
            limits,
            mobile,
            mode,
            [&](std::size_t index) {
                return Features{b}.blocking(index) || (b.plots[index].owner != 0 && !allow_moving);
            },
            [](const auto& type, bool underwater) { return underwater ? type.max_slope : 1; }
        );
    };
    OA_CHECK(move(1, true, false) == false);
    OA_CHECK(move(1, true, true) == true);
    OA_CHECK(move(2, true, false, 24) == true);
    OA_CHECK(move(1, true, true, 24) == false);
    OA_CHECK(move(0, true, false) == true);
    OA_CHECK(!move(1, false, false).has_value());
    p.low_height = 15;
    p.high_height = 16;
    OA_CHECK(move(1, true, true) == false);
    p.low_height = 16;
    p.high_height = 20;
    OA_CHECK(move(1, true, true) == false);
    p.low_height = 20;
    p.high_height = 21;
    OA_CHECK(move(1, true, true) == false);
}

/// The heights of a recorded map. Only the two plots of the footprint are set.
struct LandingGround {
    const LandingCase& c;
    uint32_t terrain_width, terrain_height;
    int32_t sea_level;

    explicit LandingGround(const LandingCase& landing)
        : c(landing), terrain_width(static_cast<uint32_t>(landing.game_width)),
          terrain_height(static_cast<uint32_t>(landing.game_depth)), sea_level(landing.game_sea) {}

    Tile terrain(std::size_t index) const {
        if (index == 7)
            return {0, c.terrain_low0, c.terrain_high0};
        if (index == 8)
            return {0, c.terrain_low1, c.terrain_high1};
        return {};
    }

    bool holds_other(uint16_t slot) const {
        constexpr uint32_t live = 0x1000000;
        return (slot == 2 && (c.units_flags2 & live) != 0) ||
               (slot == 3 && (c.units_flags3 & live) != 0);
    }

    bool blocked(std::size_t index) const {
        if (index != 7 && index != 8)
            return false;
        const bool first = index == 7;
        const uint16_t feature = first ? c.terrain_feature0 : c.terrain_feature1;
        const uint16_t marks = first ? c.terrain_marks0 : c.terrain_marks1;
        const uint32_t bits = feature == 0 ? c.features_bits0 : c.features_bits1;
        return (feature < 2 && (bits & 32) != 0) || (marks & 0x1000) != 0 ||
               holds_other(first ? c.terrain_ground0 : c.terrain_ground1) ||
               holds_other(first ? c.terrain_air0 : c.terrain_air1);
    }
};

void landings() {
    for (const auto& c : landing_cases) {
        // The caller answers for unseen ground before the landing test.
        if ((c.sight_word[0] & (1u << c.units_seat)) == 0)
            continue;
        const LandingGround ground(c);
        const auto cell = [](int32_t position, int32_t size) {
            return (position - size * 0x80000 + 0x80000) >> 20;
        };
        const shared::Footprint area{
            cell(c.point_x, c.units_columns),
            cell(c.point_z, c.units_rows),
            c.units_columns,
            c.units_rows
        };
        const bool avoids_water = (c.kind_traits & 0x200800) == 0x800;
        const bool open = shared::can_land(
            ground,
            area,
            {c.kind_slope, c.kind_deep, c.kind_shallow},
            avoids_water,
            [&](std::size_t index) { return ground.blocked(index); }
        );
        if (open != (c.result != 0))
            std::fprintf(stderr, "%s: %d\n", c.name, open);
        OA_CHECK(open == (c.result != 0));
    }
}

/// An 8 by 6 board of cell grades that records which cells are asked for.
struct GradeBoard {
    static constexpr int32_t columns = 8, rows = 6;
    uint32_t terrain_width{columns}, terrain_height{rows};
    std::array<int32_t, columns * rows> grades{};
    std::vector<std::size_t> asked{};

    explicit GradeBoard(int32_t grade) { grades.fill(grade); }

    int32_t& at(int32_t x, int32_t z) { return grades[static_cast<std::size_t>(z * columns + x)]; }

    /// The cell rule: the board's grade, noting the cell asked for.
    auto cell() {
        return [this](int32_t x, int32_t z, std::size_t index) {
            OA_CHECK(index == static_cast<std::size_t>(z * columns + x));
            asked.push_back(index);
            return grades[index];
        };
    }

    int32_t rectangle(shared::Footprint area, int32_t best) {
        asked.clear();
        return shared::grade_rectangle(*this, area, best, cell());
    }

    int32_t border(shared::Footprint area, shared::GradeBands bands) {
        asked.clear();
        return shared::grade_with_border(*this, area, bands, cell());
    }
};

/// The bands of the two games: Total Annihilation's, then Kingdoms'.
constexpr shared::GradeBands three_grades{3, 3, 1};
constexpr shared::GradeBands seven_grades{7, 6, 4};

void grade_rectangles() {
    GradeBoard board(6);
    const shared::Footprint area{2, 1, 3, 2};
    OA_CHECK(board.rectangle(area, 7) == 6);
    OA_CHECK((board.asked == std::vector<std::size_t>{10, 11, 12, 18, 19, 20}));
    // The lowest cell counts wherever it is, and a zero ends the walk.
    board.at(3, 1) = 2;
    board.at(2, 2) = 5;
    OA_CHECK(board.rectangle(area, 7) == 2);
    OA_CHECK(board.asked.size() == 6);
    board.at(4, 1) = 0;
    OA_CHECK(board.rectangle(area, 7) == 0);
    OA_CHECK((board.asked == std::vector<std::size_t>{10, 11, 12}));
    // No cell raises the best grade, and an empty rectangle keeps it.
    OA_CHECK(board.rectangle({5, 3, 1, 1}, 3) == 3);
    OA_CHECK(board.rectangle({5, 3, 0, 1}, 3) == 3);
    OA_CHECK(board.asked.empty());
    // Off the map, or on its last column or row, no cell is asked for.
    for (const shared::Footprint out : {
             shared::Footprint{-1, 1, 2, 1},
             shared::Footprint{1, -1, 1, 2},
             shared::Footprint{6, 1, 2, 1},
             shared::Footprint{1, 4, 1, 2},
         }) {
        OA_CHECK(board.rectangle(out, 7) == 0);
        OA_CHECK(board.asked.empty());
    }
}

void grade_borders() {
    const shared::Footprint area{3, 2, 1, 1};
    // The cell itself, then the strips north, east, south and west.
    const std::vector<std::size_t> walk{19, 10, 11, 12, 20, 27, 28, 18, 26};
    GradeBoard board(3);
    OA_CHECK(board.border(area, three_grades) == 3);
    OA_CHECK(board.asked == walk);
    GradeBoard open(6);
    open.at(3, 2) = 7;
    OA_CHECK(open.border(area, seven_grades) == 7);
    OA_CHECK(open.asked == walk);

    // A body at the edge grade or below keeps its grade and has no border.
    for (const int32_t body : {0, 1}) {
        board.at(3, 2) = body;
        OA_CHECK(board.border(area, three_grades) == body);
        OA_CHECK(board.asked.size() == 1);
    }
    board.at(3, 2) = 3;
    for (const int32_t body : {0, 1, 4}) {
        open.at(3, 2) = body;
        OA_CHECK(open.border(area, seven_grades) == body);
        OA_CHECK(open.asked.size() == 1);
    }
    open.at(3, 2) = 6;

    // One worse cell anywhere on the border gives the edge grade. The walk
    // ends with its strip, or at the cell when it is blocked.
    struct Border {
        int32_t x{}, z{};
        std::size_t strip_end{}, cell_end{};
    };

    for (const Border b : {
             Border{2, 1, 3, 2},
             Border{3, 1, 3, 3},
             Border{4, 1, 5, 4},
             Border{4, 2, 5, 5},
             Border{3, 3, 7, 6},
             Border{4, 3, 7, 7},
             Border{2, 2, 9, 8},
             Border{2, 3, 9, 9},
         }) {
        board.at(b.x, b.z) = 1;
        OA_CHECK(board.border(area, three_grades) == 1);
        board.at(b.x, b.z) = 0;
        OA_CHECK(board.border(area, three_grades) == 1);
        OA_CHECK(board.asked.size() == b.cell_end);
        board.at(b.x, b.z) = 3;
        open.at(b.x, b.z) = 5;
        OA_CHECK(open.border(area, seven_grades) == 4);
        OA_CHECK(open.asked.size() == b.strip_end);
        open.at(b.x, b.z) = 0;
        OA_CHECK(open.border(area, seven_grades) == 4);
        OA_CHECK(open.asked.size() == b.cell_end);
        open.at(b.x, b.z) = 6;
    }
    // A strip off the map is worse than any grade.
    OA_CHECK(board.border({0, 2, 1, 1}, three_grades) == 1);
    OA_CHECK(open.border({6, 2, 1, 1}, seven_grades) == 4);
}
} // namespace

int main() {
    yard_changes();
    displacement();
    bucket_walk();
    foundation_heights();
    sites();
    mobile_and_hidden();
    landings();
    grade_rectangles();
    grade_borders();
    return oa::test::check_exit_status();
}
