// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The terrain loader's input cells, loaded sections and match references.
#include "oa/kingdoms/core/game/terrain.h"
#include "oa/test/check.hpp"

#include <type_traits>

namespace {
using namespace oa::kingdoms;

static_assert(alignof(KingdomsTerrainLoad) == 1 && alignof(KingdomsGraphicCell) == 1);
static_assert(alignof(KingdomsTerrainTileSet) == 1 && alignof(KingdomsTerrainTile) == 1);
static_assert(alignof(KingdomsTerrainTexel) == 1);
static_assert(std::is_trivially_copyable_v<KingdomsTerrainLoad>);
static_assert(std::is_trivially_copyable_v<KingdomsGraphicCell>);
static_assert(std::is_trivially_copyable_v<KingdomsTerrainTileSet>);
static_assert(std::is_trivially_copyable_v<KingdomsTerrainTile>);
static_assert(std::is_trivially_copyable_v<KingdomsTerrainTexel>);

void check_match() {
    static KingdomsGame game{};
    game.map_load_percent = 100;
    game.terrain_load_percent = 25;
    game.plot_load_percent = 40;
    game.unit_load_percent = 42;
    game.wreck_load_percent = 44;
    game.reload_unit_defs = 1;
    game.path_setup_percent = 66;
    game.sort_line_count = 72;
    game.map_bits_x = 9;
    game.view_rows = 24;
    game.sort_columns = 66;
    game.minimap = 26;
    game.full_screen_radar = 12;
    game.height_count = 80;
    game.map_fixed_y = 80 << 16;
    game.terrain_tile_set = 0x11223344;
    game.terrain_texels = 0x55667788;
    const auto* bytes = reinterpret_cast<const unsigned char*>(&game);
    OA_CHECK(sizeof(game) == 0x19f98);
    OA_CHECK(bytes[0x175d3] == 100 && bytes[0x175d4] == 25 && bytes[0x175d8] == 66);
    OA_CHECK(bytes[0x175c0] == 1 && bytes[0x175d5] == 40);
    OA_CHECK(bytes[0x175d6] == 42 && bytes[0x175d7] == 44);
    OA_CHECK(bytes[0x19e6c] == 72 && bytes[0x19ea0] == 9);
    OA_CHECK(bytes[0x19eac] == 24 && bytes[0x19eb8] == 66);
    OA_CHECK(bytes[0x19ed4] == 26 && bytes[0x19ed8] == 12);
    OA_CHECK(bytes[0x19f14] == 80 && bytes[0x19f2e] == 80);
    OA_CHECK(bytes[0x19efc] == 0x44 && bytes[0x19eff] == 0x11);
    OA_CHECK(bytes[0x19f00] == 0x88 && bytes[0x19f03] == 0x55);
}

void check_source_cells() {
    KingdomsTerrainLoad load{};
    load.version = 0x4000;
    load.width = 16;
    load.height = 12;
    load.graphic_cells = 0x1234;
    const auto* bytes = reinterpret_cast<const unsigned char*>(&load);
    OA_CHECK(sizeof(load) == 0x3c);
    OA_CHECK(bytes[1] == 0x40 && bytes[4] == 16 && bytes[8] == 12);
    OA_CHECK(bytes[0x24] == 0x34 && bytes[0x25] == 0x12);

    KingdomsGraphicCell cells[2]{};
    cells[1].texture_name = 0x89abcdef;
    cells[1].column = 11;
    cells[1].row = 5;
    bytes = reinterpret_cast<const unsigned char*>(&cells);
    OA_CHECK(sizeof(cells) == 16);
    OA_CHECK(bytes[8] == 0xef && bytes[11] == 0x89);
    OA_CHECK(bytes[12] == 11 && bytes[13] == 5 && bytes[14] == 0 && bytes[15] == 0);
}

void check_sections() {
    KingdomsTerrainTileSet set{};
    set.count = 2;
    set.sections = 3;
    set.palette = 4;
    set.grey = 5;
    const auto* bytes = reinterpret_cast<const unsigned char*>(&set);
    OA_CHECK(sizeof(set) == 16);
    OA_CHECK(bytes[0] == 2 && bytes[4] == 3 && bytes[8] == 4 && bytes[12] == 5);

    KingdomsTerrainTile tiles[2]{};
    tiles[1].texture_name = 0x89abcdef;
    tiles[1].section_row = 1;
    tiles[1].section_column = 2;
    tiles[1].u_period = 256;
    tiles[1].v_period = 512;
    tiles[1].texture = 0xfedcba98;
    bytes = reinterpret_cast<const unsigned char*>(&tiles);
    OA_CHECK(sizeof(tiles) == 32);
    OA_CHECK(bytes[16] == 0xef && bytes[19] == 0x89);
    OA_CHECK(bytes[20] == 1 && bytes[22] == 2);
    OA_CHECK(bytes[25] == 1 && bytes[27] == 2);
    OA_CHECK(bytes[28] == 0x98 && bytes[31] == 0xfe);

    KingdomsTerrainTexel texels[2]{};
    texels[1].tile = 0x1234;
    texels[1].u = 3;
    texels[1].v = 5;
    bytes = reinterpret_cast<const unsigned char*>(&texels);
    OA_CHECK(sizeof(texels) == 8);
    OA_CHECK(bytes[4] == 0x34 && bytes[5] == 0x12 && bytes[6] == 3 && bytes[7] == 5);
}
} // namespace

int main() {
    check_match();
    check_source_cells();
    check_sections();
    return oa::test::check_exit_status();
}
