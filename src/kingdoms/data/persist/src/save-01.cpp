// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The sight grid stored in a saved game, and the path of a command-line save.

#include "oa/kingdoms/data/persist.hpp"

#include <cstdint>
#include <cstdio>

namespace oa::kingdoms::data::persist {
static_assert(savegame_description[0] != '\0', "a save carries a description");

void save_write_terrain_mapping(KingdomsGame& game, const SightGridHooks& hooks) {
    if (hooks.open_account == nullptr) {
        not_implemented("open_account");
    }
    hooks.open_account(hooks.context, "Mapping");
    const uint32_t tiles_y = static_cast<uint32_t>(game.map_tiles_y);
    const uint32_t tiles_x = static_cast<uint32_t>(game.map_tiles_x);
    // Clear the high bit, then keep half. The mask binds looser than the shift.
    const uint32_t bytes = (tiles_y * tiles_x & 0x7fffffffu) >> 1;
    if (hooks.open_blob == nullptr) {
        not_implemented("open_blob");
    }
    hooks.open_blob(hooks.context, "Data");
    const uint32_t grid = game.sight_grid;
    if (hooks.write_blob == nullptr) {
        not_implemented("write_blob");
    }
    hooks.write_blob(hooks.context, grid, bytes);
}

void save_read_terrain_mapping(KingdomsGame& game, const SightGridHooks& hooks) {
    if (hooks.open_account == nullptr) {
        not_implemented("open_account");
    }
    if (hooks.open_account(hooks.context, "Mapping") == 0) {
        return;
    }
    if (hooks.open_blob == nullptr) {
        not_implemented("open_blob");
    }
    if (hooks.open_blob(hooks.context, "Data") == 0) {
        return;
    }
    const uint32_t tiles_y = static_cast<uint32_t>(game.map_tiles_y);
    const uint32_t tiles_x = static_cast<uint32_t>(game.map_tiles_x);
    // Clear the high bit, then keep half. The mask binds looser than the shift.
    const uint32_t bytes = (tiles_y * tiles_x & 0x7fffffffu) >> 1;
    if (hooks.blob_size == nullptr) {
        not_implemented("blob_size");
    }
    if (hooks.blob_size(hooks.context) != bytes) {
        return;
    }
    const uint32_t grid = game.sight_grid;
    if (hooks.read_blob == nullptr) {
        not_implemented("read_blob");
    }
    hooks.read_blob(hooks.context, grid, bytes);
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
