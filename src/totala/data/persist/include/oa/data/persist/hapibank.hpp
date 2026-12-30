// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// HAPIBANK: Total Annihilation's savegame container. The bank, its accounts
// and the block codec live in the shared saved-game bank. This header keeps
// this game's record layout and description, and the calls its sources
// already make.
#pragma once

#include "oa/data/save_bank/bank.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::data::persist {

using save_bank::BankFieldType;
using save_bank::BankField;
using save_bank::BankBlob;
using save_bank::BankAccount;
using save_bank::BankAccounts;
using save_bank::Bank;
using save_bank::ByteImage;
using save_bank::byte_image_free;
using save_bank::byte_image_assign;
using save_bank::bank_init;
using save_bank::bank_destroy;
using save_bank::bank_reset;
using save_bank::bank_open_account;
using save_bank::bank_find_field;
using save_bank::bank_has_field;
using save_bank::bank_set_int;
using save_bank::bank_set_real;
using save_bank::bank_set_text;
using save_bank::bank_get_int;
using save_bank::bank_get_real;
using save_bank::bank_get_text;
using save_bank::bank_find_blob_id;
using save_bank::bank_find_blob_name;
using save_bank::bank_open_blob_id;
using save_bank::bank_blob_ids;
using save_bank::bank_open_blob_name;
using save_bank::bank_blob_size;
using save_bank::bank_blob_seek;
using save_bank::bank_blob_read;
using save_bank::bank_blob_write;
using save_bank::bank_image_byte_limit;
using save_bank::bank_pool_append;
using save_bank::bank_format_audit;
using save_bank::BankError;
using save_bank::FileSink;
using save_bank::FileSource;
using save_bank::stdio_file_sink;
using save_bank::stdio_file_source;
using save_bank::BankLayout;

// On-disk layout of a Total Annihilation saved-game bank.
inline constexpr char bank_magic[8] = {'H', 'A', 'P', 'I', 'B', 'A', 'N', 'K'};
inline constexpr uint32_t bank_header_bytes = 0x22;
inline constexpr uint32_t bank_format_version = 1;
inline constexpr uint32_t account_header_bytes = 0x20;
inline constexpr uint32_t int_entry_bytes = 8;
inline constexpr uint32_t real_entry_bytes = 12;
inline constexpr uint32_t text_entry_bytes = 8;
inline constexpr uint32_t blob_entry_bytes = 16;

namespace bank_header {
inline constexpr std::size_t magic = 0x0, description = 0x8, pool_offset = 0xc,
                             first_account = 0x10, version = 0x14, pool_packed = 0x18;
} // namespace bank_header

namespace account_header {
inline constexpr std::size_t size = 0x0, name = 0x4, int_count = 0x8, real_count = 0xc,
                             text_count = 0x10, blob_count = 0x14, packed = 0x18;
} // namespace account_header

/// Returns the record layout of a Total Annihilation saved-game bank.
///
/// @return header, account and entry positions for this game's files
inline constexpr BankLayout totala_bank_layout() {
    BankLayout layout{};
    layout.header_bytes = bank_header_bytes;
    layout.format_version = bank_format_version;
    for (std::size_t i = 0; i < sizeof(bank_magic); ++i)
        layout.magic[i] = bank_magic[i];
    layout.magic_bytes = static_cast<uint32_t>(sizeof(bank_magic));
    layout.magic_at = static_cast<uint32_t>(bank_header::magic);
    layout.description_at = static_cast<uint32_t>(bank_header::description);
    layout.pool_offset_at = static_cast<uint32_t>(bank_header::pool_offset);
    layout.first_account_at = static_cast<uint32_t>(bank_header::first_account);
    layout.version_at = static_cast<uint32_t>(bank_header::version);
    layout.pool_packed_at = static_cast<uint32_t>(bank_header::pool_packed);
    layout.account_header_bytes = account_header_bytes;
    layout.account_size_at = static_cast<uint32_t>(account_header::size);
    layout.account_name_at = static_cast<uint32_t>(account_header::name);
    layout.account_int_count_at = static_cast<uint32_t>(account_header::int_count);
    layout.account_real_count_at = static_cast<uint32_t>(account_header::real_count);
    layout.account_text_count_at = static_cast<uint32_t>(account_header::text_count);
    layout.account_blob_count_at = static_cast<uint32_t>(account_header::blob_count);
    layout.account_packed_at = static_cast<uint32_t>(account_header::packed);
    layout.packed_flag = 1;
    layout.int_stride = int_entry_bytes;
    layout.int_name_at = 0;
    layout.int_value_at = 4;
    layout.real_stride = real_entry_bytes;
    layout.real_name_at = 0;
    layout.real_bits_at = 4;
    layout.text_stride = text_entry_bytes;
    layout.text_name_at = 0;
    layout.text_value_at = 4;
    layout.blob_stride = blob_entry_bytes;
    layout.blob_name_at = 0;
    layout.blob_id_at = 4;
    layout.blob_data_at = 8;
    layout.blob_size_at = 12;
    layout.blob_id_marker = -1;
    layout.carry_real_name_into_blob_id = true;
    layout.blob_id_initial = 0;
    return layout;
}

/// Serializes a bank as a HAPIBANK file image.
///
/// The header comes first, then one record per account (accounts with
/// neither fields nor blobs are omitted), then the string pool, which is
/// LZ77-packed when that is smaller. The image uses this game's record layout.
///
/// @param bank bank to write; must hold at least one account
/// @param description description stored in the pool; null counts as ""
/// @param pack_accounts true to LZ77-pack each account payload that gets smaller
/// @param[out] out image; its previous contents are replaced
/// @return false when the bank is empty or a buffer cannot grow
/// @quirk The pool's packing budget uses the zlib percentage although LZ77 packs it.
inline bool
bank_write_image(const Bank* bank, const char* description, bool pack_accounts, ByteImage* out) {
    return save_bank::bank_write_image(bank, description, pack_accounts, out, totala_bank_layout());
}

/// Appends one account record to an image; its names and strings go to a pool.
///
/// The record holds a 32-byte header, then the integer, double, string and
/// blob entry tables and the blob bytes; blob data offsets are file positions
/// of the unpacked record. Blobs of size 0 are left out. The record uses this
/// game's layout.
///
/// @param bank bank holding the account
/// @param account account index
/// @param[in,out] file image to append to
/// @param[in,out] pool string pool that collects the account's strings
/// @param pack true to LZ77-pack the payload when that is smaller
/// @return false when a buffer cannot grow; an account with neither fields nor
///     blobs writes nothing and succeeds
/// @quirk This game's layout carries a double's name offset into the id slot
///     of a later named blob, and starts that slot at 0. An id-addressed blob
///     stores its id there for a named blob that follows it. A reader ignores
///     the slot of a named blob.
inline bool
bank_write_account(const Bank* bank, int32_t account, ByteImage* file, ByteImage* pool, bool pack) {
    return save_bank::bank_write_account(bank, account, file, pool, pack, totala_bank_layout());
}

/// Replaces a bank with the accounts of a HAPIBANK image.
///
/// The header, layout and (optionally) description are checked before the
/// bank is reset; the string pool is unpacked when packed. The image is read
/// as this game's record layout.
///
/// @param[in,out] bank bank to replace
/// @param image file image
/// @param size image size in bytes
/// @param description required description, compared case-insensitively; null
///     accepts any
/// @param only_account when not null, the only account read; the others are skipped
/// @param[out] error receives a message on failure (cleared first); may be null
/// @return false when the image is not a version-1 HAPIBANK, is out of range,
///     fails to unpack, has another description or holds a malformed account
inline bool bank_read_image(
    Bank* bank,
    const uint8_t* image,
    uint32_t size,
    const char* description,
    const char* only_account,
    BankError* error
) {
    return save_bank::bank_read_image(
        bank, image, size, description, only_account, error, totala_bank_layout()
    );
}

/// Writes a bank to a file.
///
/// With `audit`, the audit listing is written first beside it (same name with
/// its extension replaced by .cpa, however long the path); a failed audit
/// write is ignored. The file uses this game's record layout.
///
/// @param bank bank to write; must hold at least one account
/// @param path file path
/// @param description description stored in the file
/// @param pack_accounts true to LZ77-pack account payloads
/// @param audit true to write the .cpa listing too
/// @param files file boundary
/// @return false when the bank is empty, an argument is null, or the image
///     cannot be built or written
inline bool bank_write_file(
    const Bank* bank,
    const char* path,
    const char* description,
    bool pack_accounts,
    bool audit,
    const FileSink* files
) {
    return save_bank::bank_write_file(
        bank, path, description, pack_accounts, audit, files, totala_bank_layout()
    );
}

/// Replaces a bank with the accounts of a HAPIBANK file.
///
/// @param[in,out] bank bank to replace
/// @param path file path
/// @param description required description (see bank_read_image); null accepts any
/// @param only_account when not null, the only account read
/// @param files file boundary
/// @param[out] error receives a message on failure; may be null
/// @return false when the file cannot be read or bank_read_image fails
inline bool bank_read_file(
    Bank* bank,
    const char* path,
    const char* description,
    const char* only_account,
    const FileSource* files,
    BankError* error
) {
    return save_bank::bank_read_file(
        bank, path, description, only_account, files, error, totala_bank_layout()
    );
}

// Description string the game stores in every save.
inline constexpr const char* savegame_description = "Total Annihilation 3.0";

} // namespace oa::data::persist
