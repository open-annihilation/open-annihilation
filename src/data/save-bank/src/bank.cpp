// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/save_bank/bank.hpp"
#include "oa/base/text.hpp"

#include "bank_append.hpp"
#include "detail.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace oa::data::save_bank {
namespace {

BankAccount* open_account(const Bank* bank) {
    if (bank == nullptr || bank->accounts == nullptr)
        return nullptr;
    BankAccounts* accounts = bank->accounts;
    if (accounts->open < 0 || accounts->open >= accounts->count)
        return nullptr;
    return &accounts->items[accounts->open];
}

BankBlob* open_blob(const Bank* bank) {
    BankAccount* account = open_account(bank);
    if (account == nullptr || account->open_blob < 0 || account->open_blob >= account->blob_count)
        return nullptr;
    return &account->blobs[account->open_blob];
}

// Makes room for one more item. An array holds room for its count rounded up
// to a power of two, so it is reallocated only when the count reaches one.
template <class T>
T* grow_array(T* items, int32_t count) {
    const auto held = static_cast<std::size_t>(count);
    if (held != 0 && !std::has_single_bit(held))
        return items;
    return static_cast<T*>(std::realloc(items, std::bit_ceil(held + 1) * sizeof(T)));
}

// Field slot for a setter: frees any previous string value.
BankField* prepare_field(Bank* bank, const char* name) {
    BankAccount* account = open_account(bank);
    if (account == nullptr)
        return nullptr;
    const int32_t index = bank_find_field(bank, name, true);
    if (index < 0)
        return nullptr;
    BankField* field = &account->fields[index];
    detail::release_text(field);
    return field;
}

const BankField* typed_field(Bank* bank, const char* name, BankFieldType type) {
    BankAccount* account = open_account(bank);
    if (account == nullptr)
        return nullptr;
    const int32_t index = bank_find_field(bank, name, false);
    if (index < 0 || account->fields[index].type != type)
        return nullptr;
    return &account->fields[index];
}

} // namespace

int32_t detail::append_account(BankAccounts* accounts, const char* name) {
    char* copy = duplicate(name);
    BankAccount* items = copy != nullptr ? grow_array(accounts->items, accounts->count) : nullptr;
    if (items == nullptr) {
        std::free(copy);
        return -1;
    }
    accounts->items = items;
    const int32_t index = accounts->count++;
    std::memset(static_cast<void*>(&items[index]), 0, sizeof(BankAccount));
    items[index].name = copy;
    items[index].open_blob = -1;
    return index;
}

int32_t detail::append_field(BankAccount* account, const char* name) {
    char* copy = duplicate(name);
    BankField* fields =
        copy != nullptr ? grow_array(account->fields, account->field_count) : nullptr;
    if (fields == nullptr) {
        std::free(copy);
        return -1;
    }
    account->fields = fields;
    const int32_t index = account->field_count++;
    std::memset(static_cast<void*>(&fields[index]), 0, sizeof(BankField));
    fields[index].name = copy;
    return index;
}

int32_t detail::append_blob(BankAccount* account, int32_t id, const char* name) {
    char* copy = name != nullptr ? duplicate(name) : nullptr;
    if (name != nullptr && copy == nullptr)
        return -1;
    BankBlob* blobs = grow_array(account->blobs, account->blob_count);
    if (blobs == nullptr) {
        std::free(copy);
        return -1;
    }
    account->blobs = blobs;
    const int32_t index = account->blob_count++;
    std::memset(static_cast<void*>(&blobs[index]), 0, sizeof(BankBlob));
    blobs[index].id = id;
    blobs[index].name = copy;
    blobs[index].named = name != nullptr ? 1 : 0;
    return index;
}

void detail::release_text(BankField* field) {
    if (field->type != BankFieldType::text)
        return;
    std::free(field->text);
    field->text = nullptr;
}

void bank_init(Bank* bank) {
    bank->accounts = nullptr;
}

void bank_destroy(Bank* bank) {
    BankAccounts* accounts = bank->accounts;
    if (accounts == nullptr)
        return;
    for (int32_t i = 0; i < accounts->count; ++i) {
        BankAccount& account = accounts->items[i];
        std::free(account.name);
        for (int32_t f = 0; f < account.field_count; ++f) {
            std::free(account.fields[f].name);
            if (account.fields[f].type == BankFieldType::text)
                std::free(account.fields[f].text);
        }
        std::free(account.fields);
        for (int32_t b = 0; b < account.blob_count; ++b) {
            std::free(account.blobs[b].name);
            std::free(account.blobs[b].data);
        }
        std::free(account.blobs);
    }
    std::free(accounts->items);
    std::free(accounts);
    bank->accounts = nullptr;
}

bool bank_reset(Bank* bank) {
    bank_destroy(bank);
    auto* accounts = static_cast<BankAccounts*>(std::calloc(1, sizeof(BankAccounts)));
    if (accounts == nullptr)
        return false;
    accounts->open = -1;
    bank->accounts = accounts;
    return true;
}

bool bank_open_account(Bank* bank, const char* name) {
    if (bank == nullptr || bank->accounts == nullptr || name == nullptr)
        return false;
    BankAccounts* accounts = bank->accounts;
    for (int32_t i = 0; i < accounts->count; ++i) {
        if (base::text::iequals(accounts->items[i].name, name)) {
            accounts->open = i;
            accounts->items[i].open_blob = -1;
            return true;
        }
    }
    accounts->open = detail::append_account(accounts, name);
    return false;
}

int32_t bank_find_field(Bank* bank, const char* name, bool create) {
    BankAccount* account = open_account(bank);
    if (account == nullptr || name == nullptr)
        return -1;
    for (int32_t i = 0; i < account->field_count; ++i)
        if (base::text::iequals(account->fields[i].name, name))
            return i;
    return create ? detail::append_field(account, name) : -1;
}

bool bank_has_field(Bank* bank, const char* name) {
    return bank_find_field(bank, name, false) >= 0;
}

bool bank_set_int(Bank* bank, const char* name, int32_t value) {
    BankField* field = prepare_field(bank, name);
    if (field == nullptr)
        return false;
    field->integer = value;
    field->type = BankFieldType::integer;
    return true;
}

bool bank_set_real(Bank* bank, const char* name, double value) {
    BankField* field = prepare_field(bank, name);
    if (field == nullptr)
        return false;
    field->real = value;
    field->type = BankFieldType::real;
    return true;
}

bool bank_set_text(Bank* bank, const char* name, const char* value) {
    if (value == nullptr)
        return false;
    char* copy = detail::duplicate(value);
    if (copy == nullptr)
        return false;
    BankField* field = prepare_field(bank, name);
    if (field == nullptr) {
        std::free(copy);
        return false;
    }
    field->text = copy;
    field->type = BankFieldType::text;
    return true;
}

int32_t bank_get_int(Bank* bank, const char* name, int32_t fallback) {
    const BankField* field = typed_field(bank, name, BankFieldType::integer);
    return field != nullptr ? field->integer : fallback;
}

double bank_get_real(Bank* bank, const char* name, double fallback) {
    const BankField* field = typed_field(bank, name, BankFieldType::real);
    return field != nullptr ? field->real : fallback;
}

const char* bank_get_text(Bank* bank, const char* name, const char* fallback) {
    const BankField* field = typed_field(bank, name, BankFieldType::text);
    return field != nullptr ? field->text : fallback;
}

int32_t bank_find_blob_id(Bank* bank, int32_t id, bool create) {
    BankAccount* account = open_account(bank);
    if (account == nullptr)
        return -1;
    for (int32_t i = 0; i < account->blob_count; ++i)
        if (account->blobs[i].named == 0 && account->blobs[i].id == id)
            return i;
    return create ? detail::append_blob(account, id, nullptr) : -1;
}

int32_t bank_find_blob_name(Bank* bank, const char* name, bool create) {
    BankAccount* account = open_account(bank);
    if (account == nullptr || name == nullptr)
        return -1;
    for (int32_t i = 0; i < account->blob_count; ++i)
        if (account->blobs[i].named != 0 && base::text::iequals(account->blobs[i].name, name))
            return i;
    return create ? detail::append_blob(account, 0, name) : -1;
}

bool bank_open_blob_id(Bank* bank, int32_t id) {
    BankAccount* account = open_account(bank);
    if (account == nullptr)
        return false;
    account->open_blob = bank_find_blob_id(bank, id, true);
    const BankBlob* blob = open_blob(bank);
    return blob != nullptr && blob->data != nullptr;
}

bool bank_open_blob_name(Bank* bank, const char* name) {
    BankAccount* account = open_account(bank);
    if (account == nullptr)
        return false;
    account->open_blob = bank_find_blob_name(bank, name, true);
    const BankBlob* blob = open_blob(bank);
    return blob != nullptr && blob->data != nullptr;
}

int32_t bank_blob_ids(const Bank* bank, int32_t count, int32_t** ids) {
    *ids = nullptr;
    const BankAccount* account = open_account(bank);
    if (count <= 0 || account == nullptr || account->blob_count <= 0)
        return 0;
    auto* found = static_cast<int32_t*>(
        std::malloc(static_cast<std::size_t>(account->blob_count) * sizeof(int32_t))
    );
    if (found == nullptr)
        return 0;
    int32_t stored = 0;
    for (int32_t i = 0; i < account->blob_count; ++i) {
        const BankBlob& blob = account->blobs[i];
        if (blob.named == 0 && blob.id >= 0 && blob.id < count)
            found[stored++] = blob.id;
    }
    std::sort(found, found + stored);
    stored = static_cast<int32_t>(std::unique(found, found + stored) - found);
    if (stored == 0) {
        std::free(found);
        return 0;
    }
    *ids = found;
    return stored;
}

int32_t bank_blob_size(const Bank* bank) {
    const BankBlob* blob = open_blob(bank);
    return blob != nullptr ? blob->size : 0;
}

void bank_blob_seek(Bank* bank, int32_t position) {
    BankBlob* blob = open_blob(bank);
    if (blob == nullptr)
        return;
    if (position < 0)
        position = 0;
    if (position > blob->size)
        position = blob->size;
    blob->position = position;
}

uint32_t bank_blob_read(Bank* bank, void* out, uint32_t bytes) {
    BankBlob* blob = open_blob(bank);
    if (blob == nullptr)
        return 0;
    const int32_t available = blob->size - blob->position;
    if (available < 1)
        return 0;
    if (available < static_cast<int32_t>(bytes))
        bytes = static_cast<uint32_t>(available);
    std::memmove(out, blob->data + blob->position, bytes);
    blob->position += static_cast<int32_t>(bytes);
    return bytes;
}

uint32_t bank_blob_write(Bank* bank, const void* data, uint32_t bytes) {
    BankBlob* blob = open_blob(bank);
    if (blob == nullptr)
        return 0;
    const int64_t end = static_cast<int64_t>(blob->position) + bytes;
    if (end > INT32_MAX)
        return 0;
    if (blob->size < end) {
        auto* grown =
            static_cast<uint8_t*>(std::realloc(blob->data, static_cast<std::size_t>(end)));
        if (grown == nullptr)
            return 0;
        blob->data = grown;
        blob->size = static_cast<int32_t>(end);
    }
    if (bytes != 0)
        std::memmove(blob->data + blob->position, data, bytes);
    blob->position += static_cast<int32_t>(bytes);
    return bytes;
}

void save_write_image_rows(const ImageRows* image, Bank* bank, uint32_t pixel_bytes) {
    bank_blob_seek(bank, 0);
    uint8_t header[8];
    detail::store_le32(header, image->width);
    detail::store_le32(header + 4, image->height);
    bank_blob_write(bank, header, sizeof(header));
    for (int32_t row = 0; row < static_cast<int32_t>(image->height); ++row)
        bank_blob_write(
            bank,
            image->pixels + static_cast<std::ptrdiff_t>(static_cast<int32_t>(image->stride)) * row,
            image->width * pixel_bytes
        );
}

} // namespace oa::data::save_bank
