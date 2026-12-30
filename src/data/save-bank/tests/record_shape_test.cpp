// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The bank codec takes the record shape as a parameter. This shape is not
// either game's: a wider header, the magic away from the start, and field
// entries whose values do not sit where a Total Annihilation entry puts them.
#include "oa/data/save_bank/bank.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace {

using oa::data::save_bank::Bank;
using oa::data::save_bank::BankError;
using oa::data::save_bank::BankLayout;
using oa::data::save_bank::ByteImage;
using oa::data::save_bank::bank_blob_ids;
using oa::data::save_bank::bank_blob_read;
using oa::data::save_bank::bank_blob_write;
using oa::data::save_bank::bank_destroy;
using oa::data::save_bank::bank_get_int;
using oa::data::save_bank::bank_get_real;
using oa::data::save_bank::bank_get_text;
using oa::data::save_bank::bank_init;
using oa::data::save_bank::bank_open_account;
using oa::data::save_bank::bank_open_blob_id;
using oa::data::save_bank::bank_open_blob_name;
using oa::data::save_bank::bank_read_image;
using oa::data::save_bank::bank_reset;
using oa::data::save_bank::bank_set_int;
using oa::data::save_bank::bank_set_real;
using oa::data::save_bank::bank_set_text;
using oa::data::save_bank::bank_write_image;
using oa::data::save_bank::byte_image_free;

uint32_t load_le32(const uint8_t* bytes) {
    return static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) |
           (static_cast<uint32_t>(bytes[2]) << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
}

BankLayout made_up_layout() {
    BankLayout layout{};
    layout.header_bytes = 0x30;
    layout.format_version = 7;
    const char magic[] = {'T', 'E', 'S', 'T', 'B', 'A', 'N', 'K'};
    for (std::size_t i = 0; i < sizeof(magic); ++i)
        layout.magic[i] = magic[i];
    layout.magic_bytes = 8;
    layout.magic_at = 4;
    layout.description_at = 0x14;
    layout.pool_offset_at = 0x20;
    layout.first_account_at = 0x24;
    layout.version_at = 0x1c;
    layout.pool_packed_at = 0x28;
    layout.account_header_bytes = 0x28;
    layout.account_size_at = 0x4;
    layout.account_name_at = 0x8;
    layout.account_int_count_at = 0x0c;
    layout.account_real_count_at = 0x10;
    layout.account_text_count_at = 0x14;
    layout.account_blob_count_at = 0x18;
    layout.account_packed_at = 0x1c;
    layout.packed_flag = 3;
    layout.int_stride = 12;
    layout.int_name_at = 4;
    layout.int_value_at = 0;
    layout.real_stride = 16;
    layout.real_name_at = 8;
    layout.real_bits_at = 0;
    layout.text_stride = 12;
    layout.text_name_at = 4;
    layout.text_value_at = 0;
    layout.blob_stride = 20;
    layout.blob_name_at = 4;
    layout.blob_id_at = 8;
    layout.blob_data_at = 12;
    layout.blob_size_at = 0;
    layout.blob_id_marker = -2;
    layout.carry_real_name_into_blob_id = true;
    layout.blob_id_initial = 0;
    return layout;
}

void fill(Bank* bank) {
    OA_CHECK(bank_reset(bank));
    OA_CHECK(!bank_open_account(bank, "Hold"));
    OA_CHECK(bank_set_int(bank, "n", 42));
    OA_CHECK(bank_set_real(bank, "r", 1.5));
    OA_CHECK(bank_set_text(bank, "t", "hi"));
    OA_CHECK(!bank_open_blob_name(bank, "blob"));
    OA_CHECK(bank_blob_write(bank, "\x01\x02\x03", 3) == 3);
    OA_CHECK(!bank_open_blob_id(bank, 9));
    OA_CHECK(bank_blob_write(bank, "\x7e", 1) == 1);
}

void odd_offsets() {
    const BankLayout layout = made_up_layout();
    Bank bank{};
    bank_init(&bank);
    fill(&bank);
    ByteImage image{};
    OA_CHECK(bank_write_image(&bank, "Made Up", false, &image, layout));
    const uint8_t* bytes = image.data;
    OA_CHECK(bytes[0] == 0 && bytes[1] == 0 && bytes[2] == 0 && bytes[3] == 0);
    OA_CHECK(std::memcmp(bytes + layout.magic_at, "TESTBANK", 8) == 0);
    OA_CHECK(load_le32(bytes + layout.version_at) == 7);
    OA_CHECK(load_le32(bytes + layout.description_at) == 0);
    OA_CHECK(load_le32(bytes + layout.first_account_at) == layout.header_bytes);
    OA_CHECK(bytes[layout.pool_packed_at] == 0);
    for (uint32_t i = layout.pool_packed_at + 1; i < layout.header_bytes; ++i)
        OA_CHECK(bytes[i] == 0);

    const uint32_t account = layout.header_bytes;
    const uint32_t entries = account + layout.account_header_bytes;
    // "Made Up", "Hold", "n", "r", "t", "hi", "blob", each with its terminator.
    const uint32_t hold = 8;
    const uint32_t n = 13;
    const uint32_t r = 15;
    const uint32_t t = 17;
    const uint32_t hi = 19;
    const uint32_t blob = 22;
    OA_CHECK(load_le32(bytes + account + layout.account_name_at) == hold);
    OA_CHECK(load_le32(bytes + account + layout.account_int_count_at) == 1);
    OA_CHECK(load_le32(bytes + account + layout.account_real_count_at) == 1);
    OA_CHECK(load_le32(bytes + account + layout.account_text_count_at) == 1);
    OA_CHECK(load_le32(bytes + account + layout.account_blob_count_at) == 2);
    OA_CHECK(load_le32(bytes + account + layout.account_packed_at) == 0);

    OA_CHECK(load_le32(bytes + entries + layout.int_value_at) == 42);
    OA_CHECK(load_le32(bytes + entries + layout.int_name_at) == n);
    const uint32_t real = entries + layout.int_stride;
    OA_CHECK(load_le32(bytes + real + layout.real_name_at) == r);
    uint64_t bits = 0;
    const double one_and_a_half = 1.5;
    std::memcpy(&bits, &one_and_a_half, sizeof(bits));
    OA_CHECK(load_le32(bytes + real + layout.real_bits_at) == static_cast<uint32_t>(bits));
    OA_CHECK(
        load_le32(bytes + real + layout.real_bits_at + 4) == static_cast<uint32_t>(bits >> 32)
    );
    const uint32_t text = real + layout.real_stride;
    OA_CHECK(load_le32(bytes + text + layout.text_value_at) == hi);
    OA_CHECK(load_le32(bytes + text + layout.text_name_at) == t);
    const uint32_t named = text + layout.text_stride;
    OA_CHECK(load_le32(bytes + named + layout.blob_size_at) == 3);
    OA_CHECK(load_le32(bytes + named + layout.blob_name_at) == blob);
    OA_CHECK(load_le32(bytes + named + layout.blob_id_at) == r);
    const uint32_t identified = named + layout.blob_stride;
    OA_CHECK(load_le32(bytes + identified + layout.blob_size_at) == 1);
    OA_CHECK(load_le32(bytes + identified + layout.blob_name_at) == 0xfffffffeu);
    OA_CHECK(load_le32(bytes + identified + layout.blob_id_at) == 9);
    const uint32_t data = identified + layout.blob_stride;
    OA_CHECK(load_le32(bytes + named + layout.blob_data_at) == data);
    OA_CHECK(load_le32(bytes + identified + layout.blob_data_at) == data + 3);
    OA_CHECK(
        bytes[data] == 1 && bytes[data + 1] == 2 && bytes[data + 2] == 3 && bytes[data + 3] == 0x7e
    );
    OA_CHECK(load_le32(bytes + layout.pool_offset_at) == data + 4);
    OA_CHECK(std::memcmp(bytes + data + 4, "Made Up", 8) == 0);

    Bank back{};
    bank_init(&back);
    BankError error{};
    OA_CHECK(bank_read_image(&back, bytes, image.size, "made up", nullptr, &error, layout));
    OA_CHECK(bank_open_account(&back, "HOLD"));
    OA_CHECK(bank_get_int(&back, "N", -1) == 42);
    OA_CHECK(bank_get_real(&back, "R", 0) == 1.5);
    OA_CHECK(std::strcmp(bank_get_text(&back, "T", ""), "hi") == 0);
    OA_CHECK(bank_open_blob_name(&back, "Blob"));
    uint8_t got[4]{};
    OA_CHECK(bank_blob_read(&back, got, 3) == 3);
    OA_CHECK(got[0] == 1 && got[1] == 2 && got[2] == 3);
    OA_CHECK(bank_open_blob_id(&back, 9));
    OA_CHECK(bank_blob_read(&back, got, 1) == 1);
    OA_CHECK(got[0] == 0x7e);

    BankLayout other = layout;
    other.magic[0] = 'X';
    OA_CHECK(!bank_read_image(&back, bytes, image.size, "Made Up", nullptr, &error, other));

    bank_destroy(&back);
    bank_destroy(&bank);
    byte_image_free(&image);
}

void packed_round_trip() {
    const BankLayout layout = made_up_layout();
    Bank bank{};
    bank_init(&bank);
    fill(&bank);
    uint8_t block[256];
    std::memset(block, 0xab, sizeof(block));
    OA_CHECK(!bank_open_blob_name(&bank, "wide"));
    OA_CHECK(bank_blob_write(&bank, block, sizeof(block)) == sizeof(block));
    ByteImage image{};
    OA_CHECK(bank_write_image(&bank, "Made Up", true, &image, layout));
    const uint32_t account = load_le32(image.data + layout.first_account_at);
    OA_CHECK(load_le32(image.data + account + layout.account_packed_at) == layout.packed_flag);

    Bank back{};
    bank_init(&back);
    BankError error{};
    OA_CHECK(bank_read_image(&back, image.data, image.size, "Made Up", nullptr, &error, layout));
    OA_CHECK(bank_open_account(&back, "Hold"));
    OA_CHECK(bank_get_int(&back, "n", -1) == 42);
    OA_CHECK(bank_get_real(&back, "r", 0) == 1.5);
    OA_CHECK(bank_open_blob_name(&back, "wide"));
    uint8_t got[256]{};
    OA_CHECK(bank_blob_read(&back, got, sizeof(got)) == sizeof(got));
    OA_CHECK(std::memcmp(got, block, sizeof(block)) == 0);

    bank_destroy(&back);
    bank_destroy(&bank);
    byte_image_free(&image);
}

void named_blob_slot_without_carry() {
    BankLayout layout = made_up_layout();
    layout.carry_real_name_into_blob_id = false;
    layout.blob_id_initial = 77;
    Bank bank{};
    bank_init(&bank);
    OA_CHECK(bank_reset(&bank));
    OA_CHECK(!bank_open_account(&bank, "Hold"));
    OA_CHECK(bank_set_real(&bank, "r", 1.5));
    OA_CHECK(!bank_open_blob_name(&bank, "before"));
    OA_CHECK(bank_blob_write(&bank, "\x01", 1) == 1);
    OA_CHECK(!bank_open_blob_id(&bank, 9));
    OA_CHECK(bank_blob_write(&bank, "\x7e", 1) == 1);
    OA_CHECK(!bank_open_blob_name(&bank, "after"));
    OA_CHECK(bank_blob_write(&bank, "\x02", 1) == 1);
    ByteImage image{};
    OA_CHECK(bank_write_image(&bank, "Made Up", false, &image, layout));
    const uint8_t* bytes = image.data;
    const uint32_t entries = layout.header_bytes + layout.account_header_bytes;
    const uint32_t before = entries + layout.real_stride;
    const uint32_t identified = before + layout.blob_stride;
    const uint32_t after = identified + layout.blob_stride;
    OA_CHECK(load_le32(bytes + before + layout.blob_id_at) == 77);
    OA_CHECK(load_le32(bytes + identified + layout.blob_id_at) == 9);
    OA_CHECK(load_le32(bytes + after + layout.blob_id_at) == 9);

    Bank back{};
    bank_init(&back);
    BankError error{};
    OA_CHECK(bank_read_image(&back, bytes, image.size, "Made Up", nullptr, &error, layout));
    OA_CHECK(bank_open_account(&back, "Hold"));
    OA_CHECK(bank_get_real(&back, "r", 0) == 1.5);
    OA_CHECK(bank_open_blob_name(&back, "before"));
    uint8_t got = 0;
    OA_CHECK(bank_blob_read(&back, &got, 1) == 1);
    OA_CHECK(got == 1);
    OA_CHECK(bank_open_blob_id(&back, 9));
    OA_CHECK(bank_blob_read(&back, &got, 1) == 1);
    OA_CHECK(got == 0x7e);
    OA_CHECK(bank_open_blob_name(&back, "after"));
    OA_CHECK(bank_blob_read(&back, &got, 1) == 1);
    OA_CHECK(got == 2);

    bank_destroy(&back);
    bank_destroy(&bank);
    byte_image_free(&image);
}

void oversized_layout_is_rejected() {
    BankLayout layout = made_up_layout();
    layout.int_stride = 80;
    Bank bank{};
    bank_init(&bank);
    OA_CHECK(bank_reset(&bank));
    OA_CHECK(!bank_open_account(&bank, "Hold"));
    OA_CHECK(bank_set_int(&bank, "n", 1));
    ByteImage image{};
    OA_CHECK(!bank_write_image(&bank, "Made Up", false, &image, layout));
    BankError error{};
    OA_CHECK(!bank_read_image(&bank, image.data, image.size, nullptr, nullptr, &error, layout));
    bank_destroy(&bank);
    byte_image_free(&image);
}

/// Lists the stored numbers below the count once each, whatever the count claims.
void stored_blob_ids() {
    Bank bank{};
    bank_init(&bank);
    int32_t* ids = nullptr;
    OA_CHECK(bank_reset(&bank));
    OA_CHECK(bank_blob_ids(&bank, 5, &ids) == 0 && ids == nullptr);
    bank_open_account(&bank, "Hold");
    OA_CHECK(bank_blob_ids(&bank, 5, &ids) == 0 && ids == nullptr);
    for (const int32_t id : {6, 2, -1, 0})
        bank_open_blob_id(&bank, id);
    bank_open_blob_name(&bank, "named");
    OA_CHECK(bank_blob_ids(&bank, 0, &ids) == 0 && ids == nullptr);
    OA_CHECK(bank_blob_ids(&bank, -3, &ids) == 0 && ids == nullptr);
    OA_CHECK(bank_blob_ids(&bank, 6, &ids) == 2);
    OA_CHECK(ids != nullptr && ids[0] == 0 && ids[1] == 2);
    std::free(ids);
    OA_CHECK(bank_blob_ids(&bank, INT32_MAX, &ids) == 3);
    OA_CHECK(ids != nullptr && ids[2] == 6);
    std::free(ids);
    OA_CHECK(bank.accounts->items[0].blob_count == 5);
    bank_destroy(&bank);
}

} // namespace

int main() {
    stored_blob_ids();
    odd_offsets();
    packed_round_trip();
    named_blob_slot_without_carry();
    oversized_layout_is_rejected();
    return oa::test::check_exit_status();
}
