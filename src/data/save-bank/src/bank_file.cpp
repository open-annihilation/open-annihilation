// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/save_bank/bank.hpp"
#include "oa/base/text.hpp"
#include "oa/data/save_bank/replace.hpp"
#include "oa/data/save_bank/squash.hpp"

#include "bank_append.hpp"
#include "detail.hpp"
#include "oa/platform/files.hpp"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <map>
#include <new>
#include <string>

namespace oa::data::save_bank {
namespace {

using detail::load_le32;
using detail::store_le32;

constexpr uint32_t max_image_bytes = bank_image_byte_limit;
constexpr char audit_extension[] = ".cpa";

bool reserve(ByteImage* image, uint32_t bytes) {
    if (bytes <= image->capacity)
        return true;
    if (bytes > max_image_bytes)
        return false;
    uint32_t capacity = image->capacity < 256 ? 256 : image->capacity;
    while (capacity < bytes)
        capacity = capacity > max_image_bytes / 2 ? max_image_bytes : capacity * 2;
    auto* grown = static_cast<uint8_t*>(std::realloc(image->data, capacity));
    if (grown == nullptr)
        return false;
    image->data = grown;
    image->capacity = capacity;
    return true;
}

// Positioned writes over the image of a file.
struct Stream {
    ByteImage* image{};
    uint32_t position{};
    bool failed{};
};

void stream_write(Stream& s, const void* data, uint32_t bytes) {
    if (s.failed)
        return;
    const uint64_t end = static_cast<uint64_t>(s.position) + bytes;
    if (end > max_image_bytes || !reserve(s.image, static_cast<uint32_t>(end))) {
        s.failed = true;
        return;
    }
    if (s.position > s.image->size)
        std::memset(s.image->data + s.image->size, 0, s.position - s.image->size);
    if (bytes != 0)
        std::memcpy(s.image->data + s.position, data, bytes);
    s.position = static_cast<uint32_t>(end);
    if (s.position > s.image->size)
        s.image->size = s.position;
}

void set_error(BankError* error, const char* format, const char* detail) {
    if (error != nullptr)
        std::snprintf(
            error->message, sizeof(error->message), format, detail != nullptr ? detail : ""
        );
}

bool field_fits(uint32_t record, uint32_t at, uint32_t width) {
    return width <= record && at <= record - width;
}

bool entry_fits(uint32_t stride) {
    return stride != 0 && stride <= layout_entry_limit;
}

// A layout the codec can read and write into its fixed records.
bool layout_in_bounds(const BankLayout& layout) {
    if (layout.header_bytes == 0 || layout.header_bytes > layout_record_limit)
        return false;
    if (layout.account_header_bytes == 0 || layout.account_header_bytes > layout_record_limit)
        return false;
    if (layout.magic_bytes == 0 || layout.magic_bytes > sizeof(layout.magic))
        return false;
    if (!field_fits(layout.header_bytes, layout.magic_at, layout.magic_bytes) ||
        !field_fits(layout.header_bytes, layout.description_at, 4) ||
        !field_fits(layout.header_bytes, layout.pool_offset_at, 4) ||
        !field_fits(layout.header_bytes, layout.first_account_at, 4) ||
        !field_fits(layout.header_bytes, layout.version_at, 4) ||
        !field_fits(layout.header_bytes, layout.pool_packed_at, 1))
        return false;
    if (!field_fits(layout.account_header_bytes, layout.account_size_at, 4) ||
        !field_fits(layout.account_header_bytes, layout.account_name_at, 4) ||
        !field_fits(layout.account_header_bytes, layout.account_int_count_at, 4) ||
        !field_fits(layout.account_header_bytes, layout.account_real_count_at, 4) ||
        !field_fits(layout.account_header_bytes, layout.account_text_count_at, 4) ||
        !field_fits(layout.account_header_bytes, layout.account_blob_count_at, 4) ||
        !field_fits(layout.account_header_bytes, layout.account_packed_at, 4))
        return false;
    if (!entry_fits(layout.int_stride) || !entry_fits(layout.real_stride) ||
        !entry_fits(layout.text_stride) || !entry_fits(layout.blob_stride))
        return false;
    return field_fits(layout.int_stride, layout.int_name_at, 4) &&
           field_fits(layout.int_stride, layout.int_value_at, 4) &&
           field_fits(layout.real_stride, layout.real_name_at, 4) &&
           field_fits(layout.real_stride, layout.real_bits_at, 8) &&
           field_fits(layout.text_stride, layout.text_name_at, 4) &&
           field_fits(layout.text_stride, layout.text_value_at, 4) &&
           field_fits(layout.blob_stride, layout.blob_name_at, 4) &&
           field_fits(layout.blob_stride, layout.blob_id_at, 4) &&
           field_fits(layout.blob_stride, layout.blob_data_at, 4) &&
           field_fits(layout.blob_stride, layout.blob_size_at, 4);
}

void put_u32(uint8_t* bytes, uint32_t at, uint32_t value) {
    store_le32(bytes + at, value);
}

// The string pool of an image being read.
struct PoolReader {
    const ByteImage* pool{};
    uint64_t read_bytes{}; // strings read so far, with their terminators
};

// A NUL-terminated string inside the pool, or nullptr. A writer stores each
// string it names once, so a read takes no more string bytes than the largest
// pool holds; entries that name the same long strings over and over stop there.
const char* pool_string(PoolReader& reader, uint32_t offset) {
    const ByteImage& pool = *reader.pool;
    if (offset >= pool.size)
        return nullptr;
    const uint64_t left = max_image_bytes - reader.read_bytes;
    const uint32_t rest = pool.size - offset;
    const auto* text = reinterpret_cast<const char*>(pool.data + offset);
    const void* end = std::memchr(text, '\0', rest < left ? rest : static_cast<uint32_t>(left));
    if (end == nullptr)
        return nullptr;
    reader.read_bytes += static_cast<uint64_t>(static_cast<const char*>(end) - text) + 1;
    return text;
}

enum class ItemKind : int32_t { account, field, id_blob, named_blob };

// What a bank finds an item by.
struct ItemKey {
    ItemKind kind{};
    int32_t account{};  // index of the account that holds it; 0 for an account
    int32_t id{};       // of an id-addressed blob, else 0
    const char* name{}; // in the string pool; null for an id-addressed blob
};

// Orders keys so that those a bank's own lookups take for the same item, names
// apart only in ASCII case among them, are equal.
struct ItemOrder {
    bool operator()(const ItemKey& a, const ItemKey& b) const {
        if (a.kind != b.kind)
            return a.kind < b.kind;
        if (a.account != b.account)
            return a.account < b.account;
        if (a.id != b.id)
            return a.id < b.id;
        if (a.name == b.name)
            return false;
        const char* x = a.name;
        const char* y = b.name;
        while (*x != '\0' && detail::lower_ascii(*x) == detail::lower_ascii(*y)) {
            ++x;
            ++y;
        }
        return detail::lower_ascii(*x) < detail::lower_ascii(*y);
    }
};

// Where each item of the bank being read is, so that finding one does not
// search the items before it. Every item a read adds goes through here.
using ItemIndex = std::map<ItemKey, int32_t, ItemOrder>;

/// Finds an item, or notes it as the next one of its table.
///
/// @param[in,out] items items read so far
/// @param key the item
/// @param next index a new item gets
/// @return the item's index, `next` when it is new; -1 when memory runs out
int32_t place_item(ItemIndex& items, const ItemKey& key, int32_t next) {
    try {
        return items.try_emplace(key, next).first->second;
    } catch (const std::bad_alloc&) {
        return -1;
    }
}

/// Opens an account of the bank being read, as bank_open_account does.
///
/// @param[in,out] bank bank being read
/// @param[in,out] items items read so far
/// @param name account name, in the string pool
/// @return the account; null when memory runs out
BankAccount* read_into_account(Bank* bank, ItemIndex& items, const char* name) {
    BankAccounts* accounts = bank->accounts;
    int32_t index = place_item(items, {ItemKind::account, 0, 0, name}, accounts->count);
    if (index == accounts->count)
        index = detail::append_account(accounts, name);
    accounts->open = index;
    if (index < 0)
        return nullptr;
    accounts->items[index].open_blob = -1;
    return &accounts->items[index];
}

/// Finds or appends a field of the open account and frees the text it held.
///
/// @param[in,out] bank bank being read, with an open account
/// @param[in,out] items items read so far
/// @param name field name, in the string pool
/// @return the field, for the caller to set; null when memory runs out
BankField* read_into_field(Bank* bank, ItemIndex& items, const char* name) {
    const int32_t open = bank->accounts->open;
    BankAccount& account = bank->accounts->items[open];
    int32_t index = place_item(items, {ItemKind::field, open, 0, name}, account.field_count);
    if (index == account.field_count)
        index = detail::append_field(&account, name);
    if (index < 0)
        return nullptr;
    detail::release_text(&account.fields[index]);
    return &account.fields[index];
}

/// Finds or appends a blob of the open account and opens it.
///
/// @param[in,out] bank bank being read, with an open account
/// @param[in,out] items items read so far
/// @param id blob id; 0 for a blob addressed by name
/// @param name blob name, in the string pool; null for a blob addressed by id
/// @return false when memory runs out
bool read_into_blob(Bank* bank, ItemIndex& items, int32_t id, const char* name) {
    const int32_t open = bank->accounts->open;
    BankAccount& account = bank->accounts->items[open];
    const ItemKind kind = name != nullptr ? ItemKind::named_blob : ItemKind::id_blob;
    int32_t index = place_item(items, {kind, open, id, name}, account.blob_count);
    if (index == account.blob_count)
        index = detail::append_blob(&account, id, name);
    account.open_blob = index;
    return index >= 0;
}

bool appendf(ByteImage* out, const char* format, ...) {
    char line[512];
    va_list args;
    va_start(args, format);
    const int length = std::vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (length < 0)
        return false;
    const auto count =
        static_cast<uint32_t>(length < static_cast<int>(sizeof(line)) ? length : sizeof(line) - 1);
    Stream s{out, out->size, false};
    for (uint32_t i = 0; i < count; ++i) {
        if (line[i] == '\n')
            stream_write(s, "\r", 1);
        stream_write(s, &line[i], 1);
    }
    return !s.failed;
}

/// Parses one account record into the bank.
///
/// The payload is unpacked when the record is marked packed; the account is
/// then opened (created) and its integer, double, string and blob entries
/// stored. A record for another account than `only_account` is skipped.
///
/// @param[in,out] bank bank that receives the account
/// @param image file image
/// @param size end of the account area (the pool offset)
/// @param[in,out] position offset of the record; advanced past it on success
/// @param[in,out] pool unpacked string pool, and how much of it was read
/// @param[in,out] items where the items read so far are
/// @param only_account when not null, the only account read
/// @param[in,out] blob_bytes blob bytes the read has copied so far
/// @param[out] error receives a message on failure; may be null
/// @param layout sizes and field positions of the records
/// @return false when the record is truncated, out of range, fails to unpack
///     or has a malformed entry table, its blobs among them: together they
///     may hold no more than the record's data, and a read's blobs and its
///     strings each no more than max_image_bytes
bool read_account(
    Bank* bank,
    const uint8_t* image,
    uint32_t size,
    uint32_t& position,
    PoolReader& pool,
    ItemIndex& items,
    const char* only_account,
    uint64_t& blob_bytes,
    BankError* error,
    const BankLayout& layout
) {
    const uint32_t start = position;
    if (size - start < layout.account_header_bytes) {
        set_error(error, "bank account header is cut short%s", nullptr);
        return false;
    }
    const uint8_t* header = image + start;
    const uint32_t record_bytes = load_le32(header + layout.account_size_at);
    const char* name = pool_string(pool, load_le32(header + layout.account_name_at));
    if (name == nullptr || record_bytes > size - start) {
        set_error(error, "bank account record runs past the end of the file%s", nullptr);
        return false;
    }
    if (only_account != nullptr && !base::text::iequals(only_account, name)) {
        if (record_bytes <= layout.account_header_bytes) {
            set_error(error, "bank account record has no size%s", nullptr);
            return false;
        }
        position = start + record_bytes;
        return true;
    }
    position = start + layout.account_header_bytes;
    if (record_bytes <= layout.account_header_bytes)
        return true;
    const uint32_t stored = record_bytes - layout.account_header_bytes;
    const uint8_t* stored_bytes = image + start + layout.account_header_bytes;
    uint8_t* payload = nullptr;
    uint32_t payload_bytes = 0;
    if (load_le32(header + layout.account_packed_at) == layout.packed_flag) {
        const uint32_t unpacked = squash_unpacked_size(stored_bytes, stored);
        auto* block = static_cast<uint8_t*>(std::malloc(stored));
        payload = unpacked <= max_image_bytes ? static_cast<uint8_t*>(std::malloc(unpacked + 1u))
                                              : nullptr;
        SquashStatus status = SquashStatus::bad_params;
        if (block != nullptr && payload != nullptr) {
            std::memcpy(block, stored_bytes, stored);
            status = squash_unpack(payload, unpacked, block, stored);
        }
        std::free(block);
        if (status != SquashStatus::ok) {
            std::free(payload);
            set_error(error, "bank account data failed to unpack: %s", squash_status_name(status));
            return false;
        }
        payload_bytes = unpacked;
    } else {
        payload = static_cast<uint8_t*>(std::malloc(stored));
        if (payload == nullptr) {
            set_error(error, "not enough memory for a bank account%s", nullptr);
            return false;
        }
        std::memcpy(payload, stored_bytes, stored);
        payload_bytes = stored;
    }

    bool ok = read_into_account(bank, items, name) != nullptr;
    const auto int_count = static_cast<int32_t>(load_le32(header + layout.account_int_count_at));
    const auto real_count = static_cast<int32_t>(load_le32(header + layout.account_real_count_at));
    const auto text_count = static_cast<int32_t>(load_le32(header + layout.account_text_count_at));
    const auto blob_count = static_cast<int32_t>(load_le32(header + layout.account_blob_count_at));
    const uint64_t table_bytes =
        static_cast<uint64_t>(int_count > 0 ? int_count : 0) * layout.int_stride +
        static_cast<uint64_t>(real_count > 0 ? real_count : 0) * layout.real_stride +
        static_cast<uint64_t>(text_count > 0 ? text_count : 0) * layout.text_stride +
        static_cast<uint64_t>(blob_count > 0 ? blob_count : 0) * layout.blob_stride;
    ok = ok && table_bytes <= payload_bytes;
    const uint8_t* entry = payload;
    for (int32_t i = 0; ok && i < int_count; ++i, entry += layout.int_stride) {
        const char* field_name = pool_string(pool, load_le32(entry + layout.int_name_at));
        BankField* field =
            field_name != nullptr ? read_into_field(bank, items, field_name) : nullptr;
        ok = field != nullptr;
        if (ok) {
            field->integer = static_cast<int32_t>(load_le32(entry + layout.int_value_at));
            field->type = BankFieldType::integer;
        }
    }
    for (int32_t i = 0; ok && i < real_count; ++i, entry += layout.real_stride) {
        const char* field_name = pool_string(pool, load_le32(entry + layout.real_name_at));
        double value = 0;
        const uint64_t bits =
            load_le32(entry + layout.real_bits_at) |
            (static_cast<uint64_t>(load_le32(entry + layout.real_bits_at + 4)) << 32);
        std::memcpy(&value, &bits, sizeof(value));
        BankField* field =
            field_name != nullptr ? read_into_field(bank, items, field_name) : nullptr;
        ok = field != nullptr;
        if (ok) {
            field->real = value;
            field->type = BankFieldType::real;
        }
    }
    for (int32_t i = 0; ok && i < text_count; ++i, entry += layout.text_stride) {
        const char* field_name = pool_string(pool, load_le32(entry + layout.text_name_at));
        const char* value = pool_string(pool, load_le32(entry + layout.text_value_at));
        BankField* field = field_name != nullptr && value != nullptr
                               ? read_into_field(bank, items, field_name)
                               : nullptr;
        ok = field != nullptr;
        if (ok) {
            field->text = detail::duplicate(value);
            ok = field->text != nullptr;
            field->type = ok ? BankFieldType::text : BankFieldType::unset;
        }
    }
    // A writer stores each blob's bytes once, so an account's blobs hold no
    // more than its data; blobs named over the same bytes again stop there.
    uint64_t account_blob_bytes = 0;
    for (int32_t i = 0; ok && i < blob_count; ++i, entry += layout.blob_stride) {
        const auto name_offset = static_cast<int32_t>(load_le32(entry + layout.blob_name_at));
        const uint32_t data_offset = load_le32(entry + layout.blob_data_at);
        const uint32_t data_bytes = load_le32(entry + layout.blob_size_at);
        account_blob_bytes += data_bytes;
        blob_bytes += data_bytes;
        if (name_offset < 0) {
            ok = read_into_blob(
                bank, items, static_cast<int32_t>(load_le32(entry + layout.blob_id_at)), nullptr
            );
        } else {
            // The id slot of a named blob is not a name. A reader ignores it.
            const char* blob = pool_string(pool, static_cast<uint32_t>(name_offset));
            ok = blob != nullptr && read_into_blob(bank, items, 0, blob);
        }
        // Blob offsets are file positions of the unpacked record.
        const uint64_t relative =
            static_cast<uint64_t>(data_offset) - start - layout.account_header_bytes;
        ok = ok && data_offset >= start + layout.account_header_bytes &&
             relative + data_bytes <= payload_bytes && account_blob_bytes <= payload_bytes &&
             blob_bytes <= max_image_bytes &&
             bank_blob_write(bank, payload + relative, data_bytes) == data_bytes;
        bank_blob_seek(bank, 0);
    }
    std::free(payload);
    if (!ok) {
        set_error(error, "bank account \"%s\" has a malformed entry table", name);
        return false;
    }
    position = start + record_bytes;
    return true;
}

} // namespace

void byte_image_free(ByteImage* image) {
    std::free(image->data);
    *image = ByteImage{};
}

bool byte_image_assign(ByteImage* image, const uint8_t* data, uint32_t size) {
    image->size = 0;
    if (!reserve(image, size))
        return false;
    if (size != 0)
        std::memcpy(image->data, data, size);
    image->size = size;
    return true;
}

int32_t bank_pool_append(ByteImage* pool, const char* text) {
    const auto offset = static_cast<int32_t>(pool->size);
    Stream s{pool, pool->size, false};
    stream_write(s, text, static_cast<uint32_t>(std::strlen(text) + 1));
    return s.failed ? -1 : offset;
}

bool bank_write_account(
    const Bank* bank,
    int32_t index,
    ByteImage* file,
    ByteImage* pool,
    bool pack,
    const BankLayout& layout
) {
    if (!layout_in_bounds(layout))
        return false;
    const BankAccount& account = bank->accounts->items[index];
    if (account.field_count <= 0 && account.blob_count <= 0)
        return true;
    const uint32_t start = file->size;
    Stream s{file, start, false};
    uint8_t header[layout_record_limit]{};
    stream_write(s, header, layout.account_header_bytes);
    put_u32(
        header, layout.account_name_at, static_cast<uint32_t>(bank_pool_append(pool, account.name))
    );

    uint32_t ints = 0, reals = 0, texts = 0, blobs = 0;
    for (int32_t i = 0; i < account.field_count; ++i) {
        const BankField& field = account.fields[i];
        if (field.type != BankFieldType::integer)
            continue;
        uint8_t entry[layout_entry_limit]{};
        put_u32(
            entry, layout.int_name_at, static_cast<uint32_t>(bank_pool_append(pool, field.name))
        );
        put_u32(entry, layout.int_value_at, static_cast<uint32_t>(field.integer));
        stream_write(s, entry, layout.int_stride);
        ++ints;
    }
    // A named blob's id slot starts at blob_id_initial. A double's name offset
    // replaces it only when the layout asks. An id-addressed blob always
    // stores its id there for a named blob that follows. A reader ignores the
    // slot of a named blob.
    uint32_t carried = layout.blob_id_initial;
    for (int32_t i = 0; i < account.field_count; ++i) {
        const BankField& field = account.fields[i];
        if (field.type != BankFieldType::real)
            continue;
        const auto name = static_cast<uint32_t>(bank_pool_append(pool, field.name));
        if (layout.carry_real_name_into_blob_id)
            carried = name;
        uint64_t bits = 0;
        std::memcpy(&bits, &field.real, sizeof(bits));
        uint8_t entry[layout_entry_limit]{};
        put_u32(entry, layout.real_name_at, name);
        put_u32(entry, layout.real_bits_at, static_cast<uint32_t>(bits));
        put_u32(entry, layout.real_bits_at + 4, static_cast<uint32_t>(bits >> 32));
        stream_write(s, entry, layout.real_stride);
        ++reals;
    }
    for (int32_t i = 0; i < account.field_count; ++i) {
        const BankField& field = account.fields[i];
        if (field.type != BankFieldType::text)
            continue;
        const auto name = static_cast<uint32_t>(bank_pool_append(pool, field.name));
        const auto value = static_cast<uint32_t>(bank_pool_append(pool, field.text));
        uint8_t entry[layout_entry_limit]{};
        put_u32(entry, layout.text_name_at, name);
        put_u32(entry, layout.text_value_at, value);
        stream_write(s, entry, layout.text_stride);
        ++texts;
    }
    for (int32_t i = 0; i < account.blob_count; ++i)
        if (account.blobs[i].size > 0)
            ++blobs;
    uint32_t data_offset = s.position + blobs * layout.blob_stride;
    for (int32_t i = 0; i < account.blob_count; ++i) {
        const BankBlob& blob = account.blobs[i];
        if (blob.size <= 0)
            continue;
        uint32_t name = 0;
        if (blob.named == 0) {
            name = static_cast<uint32_t>(layout.blob_id_marker);
            carried = static_cast<uint32_t>(blob.id);
        } else {
            name = static_cast<uint32_t>(bank_pool_append(pool, blob.name));
        }
        uint8_t entry[layout_entry_limit]{};
        put_u32(entry, layout.blob_name_at, name);
        put_u32(entry, layout.blob_id_at, carried);
        put_u32(entry, layout.blob_data_at, data_offset);
        put_u32(entry, layout.blob_size_at, static_cast<uint32_t>(blob.size));
        stream_write(s, entry, layout.blob_stride);
        data_offset += static_cast<uint32_t>(blob.size);
    }
    for (int32_t i = 0; i < account.blob_count; ++i)
        if (account.blobs[i].size > 0)
            stream_write(s, account.blobs[i].data, static_cast<uint32_t>(account.blobs[i].size));
    if (s.failed)
        return false;

    uint32_t record_bytes = s.position - start;
    if (pack) {
        const uint32_t raw = record_bytes - layout.account_header_bytes;
        uint32_t capacity = squash_bound(static_cast<int32_t>(raw), SquashType::lz77);
        auto* packed = static_cast<uint8_t*>(std::malloc(capacity != 0 ? capacity : 1));
        if (packed != nullptr &&
            squash_pack(
                packed,
                &capacity,
                file->data + start + layout.account_header_bytes,
                raw,
                SquashType::lz77,
                false
            ) == SquashStatus::ok &&
            static_cast<int32_t>(capacity) < static_cast<int32_t>(raw)) {
            s.position = start + layout.account_header_bytes;
            stream_write(s, packed, capacity);
            record_bytes = capacity + layout.account_header_bytes;
            put_u32(header, layout.account_packed_at, layout.packed_flag);
            file->size = s.position;
        }
        std::free(packed);
    }
    put_u32(header, layout.account_size_at, record_bytes);
    put_u32(header, layout.account_int_count_at, ints);
    put_u32(header, layout.account_real_count_at, reals);
    put_u32(header, layout.account_text_count_at, texts);
    put_u32(header, layout.account_blob_count_at, blobs);
    std::memcpy(file->data + start, header, layout.account_header_bytes);
    return !s.failed;
}

bool bank_write_image(
    const Bank* bank,
    const char* description,
    bool pack_accounts,
    ByteImage* out,
    const BankLayout& layout
) {
    if (bank == nullptr || bank->accounts == nullptr || bank->accounts->count == 0)
        return false;
    if (!layout_in_bounds(layout))
        return false;
    out->size = 0;
    ByteImage pool{};
    uint8_t header[layout_record_limit]{};
    std::memcpy(header + layout.magic_at, layout.magic, layout.magic_bytes);
    store_le32(header + layout.version_at, layout.format_version);
    store_le32(
        header + layout.description_at,
        static_cast<uint32_t>(bank_pool_append(&pool, description != nullptr ? description : ""))
    );
    store_le32(header + layout.first_account_at, layout.header_bytes);
    Stream s{out, 0, false};
    stream_write(s, header, layout.header_bytes);
    bool ok = !s.failed;
    for (int32_t i = 0; ok && i < bank->accounts->count; ++i)
        ok = bank_write_account(bank, i, out, &pool, pack_accounts, layout);
    if (!ok) {
        byte_image_free(&pool);
        return false;
    }
    const uint32_t pool_offset = out->size;
    s.position = pool_offset;
    // The pool budget uses the zlib percentage although LZ77 packs it.
    uint32_t capacity = squash_bound(static_cast<int32_t>(pool.size), SquashType::zlib);
    auto* packed = static_cast<uint8_t*>(std::malloc(capacity != 0 ? capacity : 1));
    if (packed == nullptr ||
        squash_pack(packed, &capacity, pool.data, pool.size, SquashType::lz77, false) !=
            SquashStatus::ok ||
        static_cast<int32_t>(pool.size) <= static_cast<int32_t>(capacity)) {
        stream_write(s, pool.data, pool.size);
    } else {
        stream_write(s, packed, capacity);
        header[layout.pool_packed_at] = static_cast<uint8_t>(layout.packed_flag);
    }
    std::free(packed);
    byte_image_free(&pool);
    store_le32(header + layout.pool_offset_at, pool_offset);
    if (s.failed)
        return false;
    std::memcpy(out->data, header, layout.header_bytes);
    return true;
}

bool bank_format_audit(const Bank* bank, ByteImage* out) {
    out->size = 0;
    if (bank == nullptr || bank->accounts == nullptr)
        return false;
    const BankAccounts& accounts = *bank->accounts;
    bool ok = appendf(out, "Saved-game bank contents\n\n");
    ok = ok && appendf(out, "Accounts in this bank: %i\n\n", accounts.count);
    for (int32_t a = 0; ok && a < accounts.count; ++a) {
        const BankAccount& account = accounts.items[a];
        ok = appendf(out, "Bank account \"%s\"\n{\n", account.name);
        for (int32_t i = 0; ok && i < account.field_count; ++i) {
            const BankField& field = account.fields[i];
            switch (field.type) {
            case BankFieldType::integer:
                ok = appendf(
                    out,
                    "   \"%s\" is a whole number: %i (0x%08x)\n",
                    field.name,
                    field.integer,
                    static_cast<unsigned>(field.integer)
                );
                break;
            case BankFieldType::real:
                ok = appendf(out, "   \"%s\" is a real number: %f\n", field.name, field.real);
                break;
            case BankFieldType::text:
                ok = appendf(out, "   \"%s\" is text: \"%s\"\n", field.name, field.text);
                break;
            default:
                ok = appendf(out, "   \"%s\" has no value or an unknown type\n", field.name);
                break;
            }
        }
        ok = ok && appendf(out, "\n");
        for (int32_t i = 0; ok && i < account.blob_count; ++i) {
            const BankBlob& blob = account.blobs[i];
            ok = blob.named == 0
                     ? appendf(out, "   Data block #%i holds %i bytes\n", blob.id, blob.size)
                     : appendf(out, "   Data block \"%s\" holds %i bytes\n", blob.name, blob.size);
        }
        ok = ok && appendf(out, "}\n\n");
    }
    return ok && appendf(out, "(end of listing)\n");
}

bool bank_read_image(
    Bank* bank,
    const uint8_t* image,
    uint32_t size,
    const char* description,
    const char* only_account,
    BankError* error,
    const BankLayout& layout
) {
    if (error != nullptr)
        error->message[0] = '\0';
    if (!layout_in_bounds(layout) || image == nullptr || size < layout.header_bytes ||
        std::memcmp(image + layout.magic_at, layout.magic, layout.magic_bytes) != 0 ||
        load_le32(image + layout.version_at) != layout.format_version) {
        set_error(error, "not a saved-game bank%s", nullptr);
        return false;
    }
    const uint32_t pool_offset = load_le32(image + layout.pool_offset_at);
    uint32_t position = load_le32(image + layout.first_account_at);
    if (pool_offset > size || position < layout.header_bytes || position > pool_offset) {
        set_error(error, "bank layout runs past the end of the file%s", nullptr);
        return false;
    }
    ByteImage pool{};
    const uint32_t stored = size - pool_offset;
    if (image[layout.pool_packed_at] == 0) {
        if (!byte_image_assign(&pool, image + pool_offset, stored)) {
            set_error(error, "not enough memory for the bank's names%s", nullptr);
            return false;
        }
    } else {
        const uint32_t unpacked = squash_unpacked_size(image + pool_offset, stored);
        ByteImage block{};
        SquashStatus status = SquashStatus::bad_params;
        if (unpacked <= max_image_bytes && byte_image_assign(&block, image + pool_offset, stored) &&
            reserve(&pool, unpacked + 1u)) {
            status = squash_unpack(pool.data, unpacked, block.data, stored);
            pool.size = unpacked;
        }
        byte_image_free(&block);
        if (status != SquashStatus::ok) {
            byte_image_free(&pool);
            set_error(error, "the bank's names failed to unpack: %s", squash_status_name(status));
            return false;
        }
    }
    PoolReader reader{&pool};
    const char* stored_description = pool_string(reader, load_le32(image + layout.description_at));
    if (stored_description == nullptr ||
        (description != nullptr && !base::text::iequals(stored_description, description))) {
        byte_image_free(&pool);
        set_error(error, "the bank's description does not match%s", nullptr);
        return false;
    }
    bool ok = bank_reset(bank);
    uint64_t blob_bytes = 0;
    ItemIndex items;
    while (ok && position < pool_offset)
        ok = read_account(
            bank,
            image,
            pool_offset,
            position,
            reader,
            items,
            only_account,
            blob_bytes,
            error,
            layout
        );
    byte_image_free(&pool);
    return ok;
}

namespace {

/// Returns the path a UTF-8 text names.
///
/// @param path the path, UTF-8
/// @return the path
/// @throws std::exception when the text is not UTF-8 the system can spell
std::filesystem::path utf8_path(const char* path) {
    const std::string_view text(path);
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

/// Opens a file to read by its UTF-8 path, as fopen does.
///
/// @param path the path, UTF-8
/// @return the stream; null when the file cannot be opened, or the path is
///         not UTF-8 the system can spell
std::FILE* open_utf8(const char* path) noexcept {
    try {
        return oa::platform::open_file(utf8_path(path), "rb");
    } catch (const std::exception&) {
        return nullptr;
    }
}

} // namespace

FileSink stdio_file_sink() {
    return FileSink{nullptr, [](void*, const char* path, const uint8_t* data, std::size_t size) {
                        try {
                            return replace_save(utf8_path(path), {data, size});
                        } catch (const std::exception&) {
                            return false;
                        }
                    }};
}

FileSource stdio_file_source() {
    return FileSource{nullptr, [](void*, const char* path, ByteImage* out) {
                          std::FILE* file = open_utf8(path);
                          if (file == nullptr)
                              return false;
                          bool ok = std::fseek(file, 0, SEEK_END) == 0;
                          const long length = ok ? std::ftell(file) : -1;
                          ok = ok && length >= 0 &&
                               static_cast<unsigned long>(length) <= max_image_bytes &&
                               std::fseek(file, 0, SEEK_SET) == 0 &&
                               reserve(out, static_cast<uint32_t>(length));
                          if (ok) {
                              out->size = static_cast<uint32_t>(length);
                              ok = length == 0 ||
                                   std::fread(out->data, 1, out->size, file) == out->size;
                          }
                          std::fclose(file);
                          return ok;
                      }};
}

namespace {

/// Writes the bank's audit listing beside `path`, under its name with the
/// extension replaced by .cpa, however long the path is; a listing that
/// cannot be built, named or written is left out.
///
/// @param bank bank to list
/// @param path the bank's file path
/// @param files file boundary
void write_audit(const Bank* bank, const char* path, const FileSink* files) {
    std::string audit_path;
    try {
        audit_path = path;
        const auto dot = audit_path.rfind('.');
        if (dot != std::string::npos && audit_path.find_first_of("\\/", dot) == std::string::npos)
            audit_path.erase(dot);
        audit_path += audit_extension;
    } catch (const std::bad_alloc&) {
        return;
    }
    ByteImage text{};
    if (bank_format_audit(bank, &text))
        files->write_file(files->context, audit_path.c_str(), text.data, text.size);
    byte_image_free(&text);
}

} // namespace

bool bank_write_file(
    const Bank* bank,
    const char* path,
    const char* description,
    bool pack_accounts,
    bool audit,
    const FileSink* files,
    const BankLayout& layout
) {
    if (bank == nullptr || bank->accounts == nullptr || bank->accounts->count == 0 ||
        path == nullptr || files == nullptr)
        return false;
    if (audit)
        write_audit(bank, path, files);
    ByteImage image{};
    const bool ok = bank_write_image(bank, description, pack_accounts, &image, layout) &&
                    files->write_file(files->context, path, image.data, image.size);
    byte_image_free(&image);
    return ok;
}

bool bank_read_file(
    Bank* bank,
    const char* path,
    const char* description,
    const char* only_account,
    const FileSource* files,
    BankError* error,
    const BankLayout& layout
) {
    ByteImage image{};
    if (path == nullptr || files == nullptr || !files->read_file(files->context, path, &image)) {
        byte_image_free(&image);
        set_error(error, "cannot read %s", path);
        return false;
    }
    const bool ok =
        bank_read_image(bank, image.data, image.size, description, only_account, error, layout);
    byte_image_free(&image);
    return ok;
}

} // namespace oa::data::save_bank
