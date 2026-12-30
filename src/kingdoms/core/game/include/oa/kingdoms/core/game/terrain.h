// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#ifndef OA_KINGDOMS_CORE_GAME_TERRAIN_H
#define OA_KINGDOMS_CORE_GAME_TERRAIN_H

#include "oa/kingdoms/core/game.h"

#ifdef __cplusplus
namespace oa::kingdoms {
#endif

#pragma pack(push, 1)

/* One 32-pixel square in a source picture. The coordinates count squares. */
typedef struct KingdomsGraphicCell {
    uint32_t texture_name;
    uint8_t column;
    uint8_t row;
    uint16_t reserved; /* cleared when the three texture grids are joined */
} KingdomsGraphicCell;

OA_ASSERT_SIZE(KingdomsGraphicCell, 8);
OA_ASSERT_OFFSET(KingdomsGraphicCell, texture_name, 0);
OA_ASSERT_OFFSET(KingdomsGraphicCell, column, 4);
OA_ASSERT_OFFSET(KingdomsGraphicCell, row, 5);
OA_ASSERT_OFFSET(KingdomsGraphicCell, reserved, 6);

/* Map data during loading. The dimensions count 16-pixel cells. */
typedef struct KingdomsTerrainLoad {
    uint32_t version;
    int32_t width;
    int32_t height;
    uint32_t sea_level;
    int32_t feature_count;
    oa_ref32 feature_names;
    oa_ref32 legacy_tile_pixels;
    int32_t legacy_tile_count;
    oa_ref32 legacy_tile_map;
    oa_ref32 graphic_cells; /* KingdomsGraphicCell array, half the width and height */
    oa_ref32 attributes;    /* height, feature word and a cleared byte per cell */
    uint32_t owns_attributes;
    uint32_t feature_index_limit;
    oa_ref32 minimap;
    oa_ref32 full_screen_radar;
} KingdomsTerrainLoad;

OA_ASSERT_SIZE(KingdomsTerrainLoad, 0x3c);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, version, 0x00);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, width, 0x04);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, height, 0x08);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, sea_level, 0x0c);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, feature_count, 0x10);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, feature_names, 0x14);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, legacy_tile_pixels, 0x18);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, legacy_tile_count, 0x1c);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, legacy_tile_map, 0x20);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, graphic_cells, 0x24);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, attributes, 0x28);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, owns_attributes, 0x2c);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, feature_index_limit, 0x30);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, minimap, 0x34);
OA_ASSERT_OFFSET(KingdomsTerrainLoad, full_screen_radar, 0x38);

/* One loaded section of a picture. The section row precedes the column. */
typedef struct KingdomsTerrainTile {
    uint32_t texture_name;
    uint16_t section_row;
    uint16_t section_column;
    uint16_t u_period; /* section width in pixels */
    uint16_t v_period; /* section height in pixels */
    oa_ref32 texture;  /* device texture */
} KingdomsTerrainTile;

OA_ASSERT_SIZE(KingdomsTerrainTile, 0x10);
OA_ASSERT_OFFSET(KingdomsTerrainTile, texture_name, 0x00);
OA_ASSERT_OFFSET(KingdomsTerrainTile, section_row, 0x04);
OA_ASSERT_OFFSET(KingdomsTerrainTile, section_column, 0x06);
OA_ASSERT_OFFSET(KingdomsTerrainTile, u_period, 0x08);
OA_ASSERT_OFFSET(KingdomsTerrainTile, v_period, 0x0a);
OA_ASSERT_OFFSET(KingdomsTerrainTile, texture, 0x0c);

typedef struct KingdomsTerrainTileSet {
    int32_t count;
    oa_ref32 sections; /* KingdomsTerrainTile array */
    oa_ref32 palette;  /* device palette for this kingdom */
    oa_ref32 grey;     /* palette index lookup for explored ground outside sight */
} KingdomsTerrainTileSet;

OA_ASSERT_SIZE(KingdomsTerrainTileSet, 0x10);
OA_ASSERT_OFFSET(KingdomsTerrainTileSet, count, 0x00);
OA_ASSERT_OFFSET(KingdomsTerrainTileSet, sections, 0x04);
OA_ASSERT_OFFSET(KingdomsTerrainTileSet, palette, 0x08);
OA_ASSERT_OFFSET(KingdomsTerrainTileSet, grey, 0x0c);

/* One graphic cell after loading. U and V count 32-pixel squares within the section. */
typedef struct KingdomsTerrainTexel {
    uint16_t tile; /* index in the section array */
    uint8_t u;
    uint8_t v;
} KingdomsTerrainTexel;

OA_ASSERT_SIZE(KingdomsTerrainTexel, 4);
OA_ASSERT_OFFSET(KingdomsTerrainTexel, tile, 0);
OA_ASSERT_OFFSET(KingdomsTerrainTexel, u, 2);
OA_ASSERT_OFFSET(KingdomsTerrainTexel, v, 3);

/* A projected corner shared by the map, battle display and graphics handler. */
typedef struct KingdomsDrawVertex {
    float x;
    float y;
    float z;
    float rhw;
    uint32_t colour;
    uint32_t specular;
    float u;
    float v;
} KingdomsDrawVertex;

OA_ASSERT_SIZE(KingdomsDrawVertex, 32);
OA_ASSERT_OFFSET(KingdomsDrawVertex, x, 0);
OA_ASSERT_OFFSET(KingdomsDrawVertex, y, 4);
OA_ASSERT_OFFSET(KingdomsDrawVertex, z, 8);
OA_ASSERT_OFFSET(KingdomsDrawVertex, rhw, 12);
OA_ASSERT_OFFSET(KingdomsDrawVertex, colour, 16);
OA_ASSERT_OFFSET(KingdomsDrawVertex, specular, 20);
OA_ASSERT_OFFSET(KingdomsDrawVertex, u, 24);
OA_ASSERT_OFFSET(KingdomsDrawVertex, v, 28);

#pragma pack(pop)

#ifdef __cplusplus
} // namespace oa::kingdoms
#endif

#endif
