// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The sight grid stored in a saved game, and the path of a command-line save.
#pragma once

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/game.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::data::persist {

/// Description stored in every Kingdoms saved game.
inline constexpr const char* savegame_description = "Kingdoms Saved Game v1";

/// Record sizes and field positions in a Kingdoms saved game.
inline constexpr oa::data::save_bank::BankLayout bank_layout{
    .header_bytes = 0x22,
    .format_version = 1,
    .magic = {'H', 'A', 'P', 'I', 'B', 'A', 'N', 'K'},
    .magic_bytes = 8,
    .magic_at = 0,
    .description_at = 0x08,
    .pool_offset_at = 0x0c,
    .first_account_at = 0x10,
    .version_at = 0x14,
    .pool_packed_at = 0x18,
    .account_header_bytes = 0x20,
    .account_size_at = 0,
    .account_name_at = 4,
    .account_int_count_at = 8,
    .account_real_count_at = 0x0c,
    .account_text_count_at = 0x10,
    .account_blob_count_at = 0x14,
    .account_packed_at = 0x18,
    .packed_flag = 1,
    .int_stride = 8,
    .int_name_at = 0,
    .int_value_at = 4,
    .real_stride = 12,
    .real_name_at = 0,
    .real_bits_at = 4,
    .text_stride = 8,
    .text_name_at = 0,
    .text_value_at = 4,
    .blob_stride = 16,
    .blob_name_at = 0,
    .blob_id_at = 4,
    .blob_data_at = 8,
    .blob_size_at = 0x0c,
    .blob_id_marker = -1,
    // Named blobs ignore the id slot. In seven saves it never takes a real
    // field's name offset. Before any blob with an id, 58 of 88 named blobs
    // have 0x22 there. The others keep 2, 24 or 61 from an earlier account,
    // which a fixed starting value cannot reproduce.
    .carry_real_name_into_blob_id = false,
    .blob_id_initial = 0x22,
};

/// The owner's storage and the match reference of its first byte.
struct SightGridStorage {
    uint32_t first{};
    std::span<uint8_t> bytes{};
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
    /// The command parser binds this when a second token is present.
    ///
    /// `index` is signed. An index below zero, or not below the count the
    /// caller already tested, returns `fallback`. Otherwise it returns the
    /// token text. The text is a string.
    const char* (*token)(void* context, int32_t index, const char* fallback){};

    /// Creates each component of `path`. The file layer binds this required call.
    ///
    /// The result is ignored. A path of one component creates that directory.
    void (*make_directory)(void* context, const char* path){};

    /// Writes the save sections at `path`. The mission section writer binds this required call.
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
/// @param[in,out] bank initialized bank whose open account and blob change
/// @param storage must cover the referenced grid for a nonzero transfer
void save_write_terrain_mapping(
    const KingdomsGame& game, oa::data::save_bank::Bank& bank, SightGridStorage storage
);

/// Reads the sight grid from account Mapping, blob Data.
///
/// Copies nothing when the account was created, the blob holds no bytes, or
/// the blob size is not the byte count. The byte count is half the product of
/// the tile counts, after the high bit of that product is cleared. The tile
/// counts are read after the blob is open and holds bytes. The grid reference
/// is read after the size matches.
///
/// @param game match record holding the tile counts and the sight-grid reference
/// @param[in,out] bank initialized bank whose open account and blob change
/// @param[out] storage must cover the referenced grid for a nonzero transfer
void save_read_terrain_mapping(
    const KingdomsGame& game, oa::data::save_bank::Bank& bank, SightGridStorage storage
);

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
