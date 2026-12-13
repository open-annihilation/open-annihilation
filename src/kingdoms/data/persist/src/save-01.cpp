// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The sight grid stored in a saved game, and the path of a command-line save.

#include "oa/kingdoms/data/persist.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::data::persist {
namespace {

/// Counts two tiles per byte, discarding the high bit of the 32-bit product.
uint32_t grid_bytes(const KingdomsGame& game) {
    const uint32_t tiles_y = static_cast<uint32_t>(game.map_tiles_y);
    const uint32_t tiles_x = static_cast<uint32_t>(game.map_tiles_x);
    constexpr uint32_t tile_mask = 0x7fffffffu;
    return (tiles_y * tiles_x & tile_mask) >> 1;
}

/// Resolves the match reference without forming a pointer outside the owner's storage.
uint8_t* grid_data(SightGridStorage storage, uint32_t grid, uint32_t bytes) {
    if (bytes == 0)
        return nullptr;
    const uint32_t offset = grid - storage.first;
    if (grid < storage.first || offset > storage.bytes.size() ||
        bytes > storage.bytes.size() - offset) {
        std::fputs("sight grid outside its storage\n", stderr);
        std::abort();
    }
    return storage.bytes.data() + offset;
}

} // namespace

void save_write_terrain_mapping(
    const KingdomsGame& game, oa::data::save_bank::Bank& bank, SightGridStorage storage
) {
    oa::data::save_bank::bank_open_account(&bank, "Mapping");
    const uint32_t bytes = grid_bytes(game);
    oa::data::save_bank::bank_open_blob_name(&bank, "Data");
    const uint32_t grid = game.sight_grid;
    oa::data::save_bank::bank_blob_write(&bank, grid_data(storage, grid, bytes), bytes);
}

void save_read_terrain_mapping(
    const KingdomsGame& game, oa::data::save_bank::Bank& bank, SightGridStorage storage
) {
    if (!oa::data::save_bank::bank_open_account(&bank, "Mapping"))
        return;
    if (!oa::data::save_bank::bank_open_blob_name(&bank, "Data"))
        return;
    const uint32_t bytes = grid_bytes(game);
    if (oa::data::save_bank::bank_blob_size(&bank) != static_cast<int32_t>(bytes))
        return;
    const uint32_t grid = game.sight_grid;
    oa::data::save_bank::bank_blob_read(&bank, grid_data(storage, grid, bytes), bytes);
}

void save_prepare_multiplayer_savegame_path(int32_t token_count, const CommandSaveHooks& hooks) {
    if (token_count <= 1) {
        return;
    }
    if (hooks.token == nullptr) {
        not_implemented("token");
    }
    static constexpr char fallback[] = "";
    const char* name = hooks.token(hooks.context, 1, fallback);
    char path[256];
    std::snprintf(path, sizeof path, "savegame\\%s.sav", name);
    if (hooks.make_directory == nullptr) {
        not_implemented("make_directory");
    }
    hooks.make_directory(hooks.context, "savegame");
    if (hooks.write_sections == nullptr) {
        not_implemented("write_sections");
    }
    hooks.write_sections(hooks.context, path, "Generic Game Description", 0x29a);
}

} // namespace oa::kingdoms::data::persist
