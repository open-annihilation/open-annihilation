// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saved-game bank. A bank holds named accounts; an account holds typed fields
// (integer, double, string) and byte blobs addressed by id or name. Field and
// blob calls act on the currently open account, and blob byte I/O on that
// account's open blob. The file image's record sizes and field positions come
// from a BankLayout the caller supplies. The description text, the account
// names and the file source are the caller's too.
#pragma once

#include <cstddef>
#include <cstdint>

namespace oa::data::save_bank {

enum class BankFieldType : int32_t { unset = 0, integer = 1, real = 2, text = 3 };

struct BankField {
    char* name{};
    BankFieldType type{};
    int32_t integer{};
    double real{};
    char* text{}; // owned when type == text
};

struct BankBlob {
    int32_t named{}; // 0: addressed by id, 1: by name
    int32_t id{};
    char* name{};
    int32_t size{};
    int32_t position{};
    uint8_t* data{};
};

struct BankAccount {
    char* name{};
    int32_t field_count{};
    int32_t blob_count{};
    int32_t open_blob{}; // -1 none
    BankField* fields{};
    BankBlob* blobs{};
};

struct BankAccounts {
    int32_t count{};
    BankAccount* items{};
    int32_t open{}; // -1 none
};

// A bank: its account table.
struct Bank {
    BankAccounts* accounts{};
};

// Growable byte buffer used for bank images, audit text and file contents.
struct ByteImage {
    uint8_t* data{};
    uint32_t size{};
    uint32_t capacity{};
};

// Image rows: width/height header then `height` rows of `width` pixels.
struct ImageRows {
    uint32_t width{};
    uint32_t height{};
    uint32_t stride{}; ///< signed byte step stored as a 32-bit word
    const uint8_t* pixels{};
};

/// Writes an image into the open blob from its start: width and height as
/// 32-bit words, then `height` rows of `width` pixels.
///
/// @param image image with a readable row at every step from pixels
/// @param[in,out] bank bank with an open account and blob
/// @param pixel_bytes bytes per pixel in each row, independent of row padding
void save_write_image_rows(const ImageRows* image, Bank* bank, uint32_t pixel_bytes = 1);

/// Frees a byte buffer and empties it.
///
/// @param[in,out] image buffer to release
void byte_image_free(ByteImage* image);

/// Replaces a byte buffer's contents, reusing its storage when it is large enough.
///
/// @param[in,out] image buffer to fill; its size is 0 when the call fails
/// @param data bytes to copy; may be null when `size` is 0
/// @param size number of bytes; at most bank_image_byte_limit
/// @return false when the buffer cannot grow
bool byte_image_assign(ByteImage* image, const uint8_t* data, uint32_t size);

/// Clears the account-table pointer without releasing it.
///
/// @param[out] bank bank to reset
void bank_init(Bank* bank);

/// Releases every account, field, string and blob, and the account table.
///
/// @param[in,out] bank bank to release; left with no account table
void bank_destroy(Bank* bank);

/// Releases the bank and starts an empty account table with no open account.
///
/// @param[in,out] bank bank to reset
/// @return false when the table cannot be allocated (the bank is left without one)
bool bank_reset(Bank* bank);

/// Opens an account by name, creating it when absent.
///
/// Opening an account closes its open blob.
///
/// @param[in,out] bank bank with an account table
/// @param name account name, matched case-insensitively; copied for a new account
/// @return true when the account already existed; false when it was created,
///     when there is no table or no name, or when the creation failed (which
///     leaves no account open)
bool bank_open_account(Bank* bank, const char* name);

/// Finds a field in the open account, optionally appending an unset one.
///
/// @param[in,out] bank bank with an open account
/// @param name field name, matched case-insensitively; copied for a new field
/// @param create true to append the field when it is absent
/// @return field index, or -1 when absent (and not created), when no account
///     is open or `name` is null
int32_t bank_find_field(Bank* bank, const char* name, bool create);

/// Tests whether the open account has a field, of any type.
///
/// @param[in,out] bank bank with an open account
/// @param name field name, matched case-insensitively
/// @return true when the field exists
bool bank_has_field(Bank* bank, const char* name);

/// Stores an integer field in the open account, replacing any value of any type.
///
/// @param[in,out] bank bank with an open account
/// @param name field name, matched case-insensitively
/// @param value value to store
/// @return false when no account is open or the field cannot be created
bool bank_set_int(Bank* bank, const char* name, int32_t value);

/// Stores a double field in the open account, replacing any value of any type.
///
/// @param[in,out] bank bank with an open account
/// @param name field name, matched case-insensitively
/// @param value value to store
/// @return false when no account is open or the field cannot be created
bool bank_set_real(Bank* bank, const char* name, double value);

/// Stores a copy of a string field in the open account, replacing any value of any type.
///
/// @param[in,out] bank bank with an open account
/// @param name field name, matched case-insensitively
/// @param value NUL-terminated text to copy
/// @return false when `value` is null, no account is open or an allocation fails
bool bank_set_text(Bank* bank, const char* name, const char* value);

/// Reads an integer field of the open account.
///
/// @param[in,out] bank bank with an open account
/// @param name field name, matched case-insensitively
/// @param fallback value returned when the field is missing or not an integer
/// @return the stored integer, or `fallback`
int32_t bank_get_int(Bank* bank, const char* name, int32_t fallback);

/// Reads a double field of the open account.
///
/// @param[in,out] bank bank with an open account
/// @param name field name, matched case-insensitively
/// @param fallback value returned when the field is missing or not a double
/// @return the stored double, or `fallback`
double bank_get_real(Bank* bank, const char* name, double fallback);

/// Reads a string field of the open account.
///
/// @param[in,out] bank bank with an open account
/// @param name field name, matched case-insensitively
/// @param fallback value returned when the field is missing or not a string
/// @return the stored text, owned by the bank, or `fallback`
const char* bank_get_text(Bank* bank, const char* name, const char* fallback);

/// Finds an id-addressed blob in the open account, optionally appending an empty one.
///
/// @param[in,out] bank bank with an open account
/// @param id blob id
/// @param create true to append the blob when it is absent
/// @return blob index, or -1 when absent (and not created) or no account is open
int32_t bank_find_blob_id(Bank* bank, int32_t id, bool create);

/// Finds a name-addressed blob in the open account, optionally appending an empty one.
///
/// @param[in,out] bank bank with an open account
/// @param name blob name, matched case-insensitively; copied for a new blob
/// @param create true to append the blob when it is absent
/// @return blob index, or -1 when absent (and not created), when no account is
///     open or `name` is null
int32_t bank_find_blob_name(Bank* bank, const char* name, bool create);

/// Makes an id-addressed blob of the open account current, creating it when absent.
///
/// The blob keeps its read/write position.
///
/// @param[in,out] bank bank with an open account
/// @param id blob id
/// @return true when the blob holds data
bool bank_open_blob_id(Bank* bank, int32_t id);

/// Makes a name-addressed blob of the open account current, creating it when absent.
///
/// The blob keeps its read/write position.
///
/// @param[in,out] bank bank with an open account
/// @param name blob name, matched case-insensitively
/// @return true when the blob holds data
bool bank_open_blob_name(Bank* bank, const char* name);

/// Lists the ids of the open account's id-addressed blobs below a count.
///
/// A walk over saved units visits these rather than every id below a count
/// the save supplies, since opening an absent id adds a blob to the account.
/// They are copied out because restoring a unit opens blobs by name, which
/// can grow the blob table.
///
/// @param bank bank with an open account
/// @param count exclusive upper bound on the ids
/// @param[out] ids malloc'd ascending ids without repeats, freed by the
///     caller; null when there are none
/// @return number of ids
int32_t bank_blob_ids(const Bank* bank, int32_t count, int32_t** ids);

/// Returns the size of the open blob.
///
/// @param bank bank with an open account and blob
/// @return size in bytes, or 0 when no blob is open
int32_t bank_blob_size(const Bank* bank);

/// Moves the open blob's read/write position.
///
/// @param[in,out] bank bank with an open account and blob; nothing happens without one
/// @param position byte offset, clamped to [0, size]
void bank_blob_seek(Bank* bank, int32_t position);

/// Reads bytes from the open blob at its position and advances it.
///
/// @param[in,out] bank bank with an open account and blob
/// @param[out] out destination for up to `bytes` bytes
/// @param bytes number of bytes wanted
/// @return number of bytes read: fewer at the end of the blob, 0 when no blob is open
uint32_t bank_blob_read(Bank* bank, void* out, uint32_t bytes);

/// Writes bytes into the open blob at its position, growing the blob, and advances it.
///
/// @param[in,out] bank bank with an open account and blob
/// @param data bytes to write
/// @param bytes number of bytes
/// @return `bytes`, or 0 when no blob is open, the blob would pass 2 GiB or it
///     cannot grow
uint32_t bank_blob_write(Bank* bank, const void* data, uint32_t bytes);

/// Largest bank image read or written, in bytes: the file, an account's
/// unpacked data, the unpacked name pool, and the blob bytes and the string
/// bytes one read copies in all. A save of the most units the engine plays, 65,530, stays under
/// 260 MB.
inline constexpr uint32_t bank_image_byte_limit = 512u << 20;

/// Largest bank or account header the codec will write, in bytes.
inline constexpr uint32_t layout_record_limit = 256;

/// Largest field or blob entry the codec will write, in bytes.
inline constexpr uint32_t layout_entry_limit = 64;

// Sizes and field positions of one game's on-disk bank records. The caller
// fills this; the codec does not assume a game's layout. A header larger
// than layout_record_limit, or an entry larger than layout_entry_limit, is
// rejected. A pool byte of zero means the pool is stored as written, and any
// other byte means it is packed. The writer stores the low byte of
// packed_flag when it keeps a packed pool, and the whole packed_flag on a
// packed account.
struct BankLayout {
    uint32_t header_bytes{};
    uint32_t format_version{};
    char magic[8]{};
    uint32_t magic_bytes{};
    uint32_t magic_at{};
    uint32_t description_at{};
    uint32_t pool_offset_at{};
    uint32_t first_account_at{};
    uint32_t version_at{};
    uint32_t pool_packed_at{};
    uint32_t account_header_bytes{};
    uint32_t account_size_at{};
    uint32_t account_name_at{};
    uint32_t account_int_count_at{};
    uint32_t account_real_count_at{};
    uint32_t account_text_count_at{};
    uint32_t account_blob_count_at{};
    uint32_t account_packed_at{};
    uint32_t packed_flag{};
    uint32_t int_stride{};
    uint32_t int_name_at{};
    uint32_t int_value_at{};
    uint32_t real_stride{};
    uint32_t real_name_at{};
    uint32_t real_bits_at{};
    uint32_t text_stride{};
    uint32_t text_name_at{};
    uint32_t text_value_at{};
    uint32_t blob_stride{};
    uint32_t blob_name_at{};
    uint32_t blob_id_at{};
    uint32_t blob_data_at{};
    uint32_t blob_size_at{};
    int32_t blob_id_marker{};
    /// When true, a double's name-pool offset is written into the id slot a
    /// later named blob stores. Total Annihilation sets this. A reader must
    /// ignore that slot on a named blob.
    bool carry_real_name_into_blob_id{};
    /// Value a named blob's id slot starts with in each account, before a
    /// carried double name or an id-addressed blob. Total Annihilation starts
    /// at 0. The value Kingdoms leaves before the first id-addressed blob is
    /// leftover memory no layout can reproduce. A reader must ignore the slot
    /// of a named blob.
    uint32_t blob_id_initial{};
};

/// Serializes a bank as a file image in the caller's record layout.
///
/// The header comes first, then one record per account (accounts with
/// neither fields nor blobs are omitted), then the string pool, which is
/// LZ77-packed when that is smaller. The value stored for the first account
/// is the header size.
///
/// @param bank bank to write; must hold at least one account
/// @param description description stored in the pool; null counts as ""
/// @param pack_accounts true to LZ77-pack each account payload that gets smaller
/// @param[out] out image; its previous contents are replaced
/// @param layout sizes and field positions of the records
/// @return false when the bank is empty, the layout does not fit or a buffer
///     cannot grow
/// @quirk The pool's packing budget uses the zlib percentage although LZ77 packs it.
bool bank_write_image(
    const Bank* bank,
    const char* description,
    bool pack_accounts,
    ByteImage* out,
    const BankLayout& layout
);

/// Appends one account record to an image; its names and strings go to a pool.
///
/// The record holds the account header, then the integer, double, string and
/// blob entry tables and the blob bytes; blob data offsets are file positions
/// of the unpacked record. Blobs of size 0 are left out.
///
/// @param bank bank holding the account
/// @param account account index
/// @param[in,out] file image to append to
/// @param[in,out] pool string pool that collects the account's strings
/// @param pack true to LZ77-pack the payload when that is smaller
/// @param layout sizes and field positions of the records
/// @return false when the layout does not fit or a buffer cannot grow; an
///     account with neither fields nor blobs writes nothing and succeeds
/// @quirk A named blob's id slot starts at layout.blob_id_initial. When
///     layout.carry_real_name_into_blob_id is set, the last double's name
///     offset replaces that start. An id-addressed blob stores its id in the
///     slot, and a named blob after it repeats that id. A reader must ignore
///     the slot of a named blob.
bool bank_write_account(
    const Bank* bank,
    int32_t account,
    ByteImage* file,
    ByteImage* pool,
    bool pack,
    const BankLayout& layout
);

/// Appends a NUL-terminated string to a pool.
///
/// @param[in,out] pool string pool
/// @param text text to append, with its terminator
/// @return the string's offset in the pool, or -1 when the pool cannot grow
int32_t bank_pool_append(ByteImage* pool, const char* text);

/// Formats the human-readable account listing written next to a save on request.
///
/// Lists every account with its fields (value and type) and blobs (id or name
/// and size). Line ends are CRLF.
///
/// @param bank bank to list
/// @param[out] out text; its previous contents are replaced
/// @return false when the bank has no account table or the buffer cannot grow
bool bank_format_audit(const Bank* bank, ByteImage* out);

struct BankError {
    char message[160]{};
};

/// Replaces a bank with the accounts of a bank image.
///
/// The header, layout and (optionally) description are checked before the
/// bank is reset; the string pool is unpacked when its packed byte is not zero.
///
/// @param[in,out] bank bank to replace
/// @param image file image
/// @param size image size in bytes
/// @param description required description, compared case-insensitively; null
///     accepts any
/// @param only_account when not null, the only account read; the others are skipped
/// @param[out] error receives a message on failure (cleared first); may be null
/// @param layout sizes and field positions of the records
/// @return false when the layout does not fit, the image is not that layout's
///     bank, is out of range, fails to unpack, has another description or
///     holds a malformed account
bool bank_read_image(
    Bank* bank,
    const uint8_t* image,
    uint32_t size,
    const char* description,
    const char* only_account,
    BankError* error,
    const BankLayout& layout
);

// Platform file boundary.
struct FileSink {
    void* context{};
    bool (*write_file)(void* context, const char* path, const uint8_t* data, std::size_t size) =
        nullptr;
};

struct FileSource {
    void* context{};
    bool (*read_file)(void* context, const char* path, ByteImage* out) = nullptr;
};

/// Returns a file sink that writes whole files on the disk.
///
/// A file that is there keeps its contents until the new ones are complete
/// (replace_save), so a write that fails loses nothing.
///
/// The sink reads its paths as UTF-8 and opens each by its wide spelling on
/// Windows, so that a name outside the system's code page, such as a save
/// named in Chinese or a user folder under such a name, is written whatever
/// the code page. A path that is not UTF-8 opens nothing.
///
/// @return the sink; it needs no context
FileSink stdio_file_sink();

/// Returns a file source that reads whole files (up to bank_image_byte_limit) through C stdio.
///
/// The source reads its paths as UTF-8, as stdio_file_sink does.
///
/// @return the source; it needs no context
FileSource stdio_file_source();

/// Writes a bank to a file in the caller's record layout.
///
/// With `audit`, the audit listing is written first beside it (same name with
/// its extension replaced by .cpa, however long the path); a failed audit
/// write is ignored.
///
/// @param bank bank to write; must hold at least one account
/// @param path file path
/// @param description description stored in the file
/// @param pack_accounts true to LZ77-pack account payloads
/// @param audit true to write the .cpa listing too
/// @param files file boundary
/// @param layout sizes and field positions of the records
/// @return false when the bank is empty, an argument is null, the layout does
///     not fit, or the image cannot be built or written
bool bank_write_file(
    const Bank* bank,
    const char* path,
    const char* description,
    bool pack_accounts,
    bool audit,
    const FileSink* files,
    const BankLayout& layout
);

/// Replaces a bank with the accounts of a bank file.
///
/// @param[in,out] bank bank to replace
/// @param path file path
/// @param description required description (see bank_read_image); null accepts any
/// @param only_account when not null, the only account read
/// @param files file boundary
/// @param[out] error receives a message on failure; may be null
/// @param layout sizes and field positions of the records
/// @return false when the file cannot be read or bank_read_image fails
bool bank_read_file(
    Bank* bank,
    const char* path,
    const char* description,
    const char* only_account,
    const FileSource* files,
    BankError* error,
    const BankLayout& layout
);

} // namespace oa::data::save_bank
