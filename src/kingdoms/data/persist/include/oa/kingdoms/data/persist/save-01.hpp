// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The sight grid stored in a saved game, and the path of a command-line save.
#pragma once

#include "oa/kingdoms/core/game.hpp"

#include <cstdint>

namespace oa::kingdoms::data::persist {

/// Description stored in every Kingdoms saved game.
inline constexpr const char* savegame_description = "Kingdoms Saved Game v1";

/// Calls that read and write the sight grid on a saved-game bank.
///
/// `context` is the bank. Each function must be set before it is called. A
/// call through an unset one ends the program and names the hook. The save's
/// section writer binds these to the bank.
///
/// `open_account` and `open_blob` are tested on every bit of the value they
/// return. Any value other than zero means the account was already present,
/// or the blob already holds bytes. Zero means the account was created, or
/// the blob is empty.
///
/// `blob_size` returns the blob's size in bytes, every bit of it.
///
/// `write_blob` and `read_blob` take the sight-grid reference and a byte
/// count. The reference is the word the match record stores. The binder
/// resolves it to bytes. Their results are ignored.
struct SightGridHooks {
    void* context{};

    /// Opens account `name` on the bank in `context`. Must be set.
    ///
    /// Any return other than zero means the account was already present.
    /// Zero means it was created.
    int32_t (*open_account)(void* context, const char* name){};

    /// Opens blob `name` on the bank in `context`. Must be set.
    ///
    /// Any return other than zero means the blob already holds bytes.
    /// Zero means it is empty.
    int32_t (*open_blob)(void* context, const char* name){};

    /// Byte count of the open blob. Must be set when a read compares sizes.
    ///
    /// Every bit of the return is the size in bytes.
    uint32_t (*blob_size)(void* context){};

    /// Writes `bytes` from the sight grid `grid`. Must be set on a write.
    ///
    /// `grid` is the reference stored on the match record. The result is ignored.
    void (*write_blob)(void* context, uint32_t grid, uint32_t bytes){};

    /// Reads `bytes` into the sight grid `grid`. Must be set when a read copies.
    ///
    /// `grid` is the reference stored on the match record. The result is ignored.
    void (*read_blob)(void* context, uint32_t grid, uint32_t bytes){};
};

/// Calls that name a command-line save and write its sections.
///
/// `context` is the command the token call reads. Each function must be set
/// before it is called. A call through an unset one ends the program and
/// names the hook. The file layer binds the directory call. The section
/// writer binds the write.
struct CommandSaveHooks {
    void* context{};

    /// Token at `index`, or `fallback` when `index` is outside the count.
    /// Must be set when a second token is present.
    ///
    /// `index` is signed. An index below zero, or not below the count the
    /// caller already tested, returns `fallback`. Otherwise it returns the
    /// token text. The text is a string.
    const char* (*token)(void* context, int32_t index, const char* fallback){};

    /// Creates each component of `path`. Must be set when a second token is present.
    ///
    /// The result is ignored. A path of one component creates that directory.
    void (*make_directory)(void* context, const char* path){};

    /// Writes the save sections at `path`. Must be set when a second token is present.
    ///
    /// `description` is the text stored with the save, and `game_id` is its id.
    /// The result is ignored.
    void (*write_sections)(
        void* context, const char* path, const char* description, int32_t game_id
    ){};
};

/// Writes the sight grid under account Mapping, blob Data.
///
/// The byte count is half the product of the tile counts, after the high bit
/// of that product is cleared. The tile counts are read before the blob
/// opens. The grid reference is read after the blob opens. Both opens run,
/// and the write runs, when the account is new, when the blob is empty, and
/// when the count is zero.
///
/// @param game match record holding the tile counts and the sight-grid reference
/// @param hooks bank calls; an unset call ends the program and names the hook
void save_write_terrain_mapping(KingdomsGame& game, const SightGridHooks& hooks);

/// Reads the sight grid from account Mapping, blob Data.
///
/// Copies nothing when the account was created, the blob holds no bytes, or
/// the blob size is not the byte count. The byte count is half the product of
/// the tile counts, after the high bit of that product is cleared. The tile
/// counts are read after the blob is open and holds bytes. The grid reference
/// is read after the size matches.
///
/// @param game match record holding the tile counts and the sight-grid reference
/// @param hooks bank calls; an unset call ends the program and names the hook
void save_read_terrain_mapping(KingdomsGame& game, const SightGridHooks& hooks);

/// Writes a command-line save when a second token is present.
///
/// A signed token count of one or less returns before any call. Otherwise the
/// token at index 1 is formatted as `savegame\<name>.sav` into a 256-byte
/// buffer, the directory `savegame` is created, and the sections are written
/// with the description `Generic Game Description` and game id `0x29a`. A
/// name that does not fit the buffer is cut so the path stays inside it.
///
/// @param token_count signed count of command tokens
/// @param hooks token, directory and section calls; an unset call ends
///        the program and names the hook
void save_prepare_multiplayer_savegame_path(int32_t token_count, const CommandSaveHooks& hooks);

} // namespace oa::kingdoms::data::persist
