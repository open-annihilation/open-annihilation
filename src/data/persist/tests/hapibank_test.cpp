// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "check.hpp"
#include "oa/base/bytes.hpp"

#include "oa/data/persist/hapibank.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

using namespace oa::data::persist;
using oa::base::bytes::load_le32;
using oa::base::bytes::store_le32;

namespace {

struct ScopedBank {
    Bank bank{};

    ScopedBank() {
        bank_init(&bank);
        bank_reset(&bank);
    }

    ~ScopedBank() { bank_destroy(&bank); }

    Bank* operator->() { return &bank; }

    Bank* get() { return &bank; }
};

struct ScopedImage {
    ByteImage image{};

    ~ScopedImage() { byte_image_free(&image); }

    std::vector<uint8_t> bytes() const { return {image.data, image.data + image.size}; }
};

void fields() {
    ScopedBank b;
    CHECK(!bank_set_int(b.get(), "x", 1)); // no open account
    CHECK(bank_get_int(b.get(), "x", 9) == 9);
    CHECK(!bank_open_account(b.get(), "Summary"));
    CHECK(bank_open_account(b.get(), "SUMMARY"));
    CHECK(b->accounts->count == 1);
    CHECK(bank_set_int(b.get(), "Game Time", 1234));
    CHECK(bank_set_real(b.get(), "Ratio", 0.25));
    CHECK(bank_set_text(b.get(), "Mission", "cormis1"));
    CHECK(!bank_set_text(b.get(), "Null", nullptr));
    CHECK(bank_get_int(b.get(), "game time", 0) == 1234);
    CHECK(bank_get_real(b.get(), "RATIO", 0) == 0.25);
    CHECK(std::strcmp(bank_get_text(b.get(), "mission", ""), "cormis1") == 0);
    CHECK(bank_get_int(b.get(), "Mission", -5) == -5); // type mismatch
    CHECK(bank_get_text(b.get(), "Game Time", nullptr) == nullptr);
    CHECK(bank_has_field(b.get(), "Ratio"));
    CHECK(!bank_has_field(b.get(), "Absent"));
    CHECK(bank_set_int(b.get(), "Mission", 7)); // replaces the string
    CHECK(bank_get_int(b.get(), "Mission", 0) == 7);
    CHECK(bank_find_field(b.get(), "Mission", false) == 2);
    CHECK(b->accounts->items[0].field_count == 3);
    bank_open_account(b.get(), "Other");
    CHECK(bank_get_int(b.get(), "Game Time", -1) == -1);
}

void blobs() {
    ScopedBank b;
    CHECK(!bank_open_blob_id(b.get(), 1)); // no account
    bank_open_account(b.get(), "Units");
    CHECK(!bank_open_blob_id(b.get(), 3));
    CHECK(bank_blob_size(b.get()) == 0);
    const char data[] = "abcdef";
    CHECK(bank_blob_write(b.get(), data, 6) == 6);
    CHECK(bank_blob_size(b.get()) == 6);
    CHECK(bank_open_blob_id(b.get(), 3));
    bank_blob_seek(b.get(), 4);
    char out[8] = {};
    CHECK(bank_blob_read(b.get(), out, 8) == 2);
    CHECK(out[0] == 'e' && out[1] == 'f');
    CHECK(bank_blob_read(b.get(), out, 8) == 0);
    bank_blob_seek(b.get(), -3);
    CHECK(bank_blob_read(b.get(), out, 1) == 1 && out[0] == 'a');
    bank_blob_seek(b.get(), 100);
    CHECK(bank_blob_write(b.get(), "gh", 2) == 2);
    CHECK(bank_blob_size(b.get()) == 8);
    CHECK(!bank_open_blob_name(b.get(), "Plotmap"));
    bank_blob_write(b.get(), "zz", 2);
    CHECK(bank_find_blob_name(b.get(), "PLOTMAP", false) == 1);
    CHECK(bank_find_blob_id(b.get(), 3, false) == 0);
    CHECK(bank_find_blob_id(b.get(), 4, false) == -1);
    // Reopening an account clears its open blob.
    bank_open_account(b.get(), "Units");
    CHECK(b->accounts->items[0].open_blob == -1);
    CHECK(bank_blob_size(b.get()) == 0);
    CHECK(bank_blob_write(b.get(), "q", 1) == 0);
}

// Byte layout of a small unpacked bank.
void image_layout() {
    ScopedBank b;
    bank_open_account(b.get(), "A");
    bank_set_int(b.get(), "x", 5);
    bank_open_blob_id(b.get(), 3);
    bank_blob_write(b.get(), "\x11\x22", 2);
    ScopedImage image;
    CHECK(bank_write_image(b.get(), savegame_description, false, &image.image));
    const auto bytes = image.bytes();
    const uint32_t account = bank_header_bytes;
    const uint32_t record = account_header_bytes + int_entry_bytes + blob_entry_bytes + 2;
    CHECK(std::memcmp(bytes.data(), "HAPIBANK", 8) == 0);
    CHECK(load_le32(bytes.data() + bank_header::description) == 0);
    CHECK(load_le32(bytes.data() + bank_header::pool_offset) == account + record);
    CHECK(load_le32(bytes.data() + bank_header::first_account) == bank_header_bytes);
    CHECK(load_le32(bytes.data() + bank_header::version) == 1);
    CHECK(bytes[bank_header::pool_packed] == 0);
    for (std::size_t i = bank_header::pool_packed + 1; i < bank_header_bytes; ++i)
        CHECK(bytes[i] == 0);
    CHECK(load_le32(bytes.data() + account + account_header::size) == record);
    CHECK(load_le32(bytes.data() + account + account_header::name) == 23);
    CHECK(load_le32(bytes.data() + account + account_header::int_count) == 1);
    CHECK(load_le32(bytes.data() + account + account_header::real_count) == 0);
    CHECK(load_le32(bytes.data() + account + account_header::text_count) == 0);
    CHECK(load_le32(bytes.data() + account + account_header::blob_count) == 1);
    CHECK(load_le32(bytes.data() + account + account_header::packed) == 0);
    CHECK(load_le32(bytes.data() + account + 0x1c) == 0);
    const uint32_t entries = account + account_header_bytes;
    CHECK(load_le32(bytes.data() + entries) == 25);
    CHECK(load_le32(bytes.data() + entries + 4) == 5);
    CHECK(load_le32(bytes.data() + entries + 8) == 0xffffffffu);
    CHECK(load_le32(bytes.data() + entries + 12) == 3);
    CHECK(load_le32(bytes.data() + entries + 16) == entries + 24);
    CHECK(load_le32(bytes.data() + entries + 20) == 2);
    CHECK(bytes[entries + 24] == 0x11 && bytes[entries + 25] == 0x22);
    const std::string pool(
        reinterpret_cast<const char*>(bytes.data()) + account + record,
        bytes.size() - account - record
    );
    CHECK(pool == std::string("Total Annihilation 3.0\0A\0x\0", 27));
}

void empty_accounts_are_skipped() {
    ScopedBank b;
    ScopedImage image;
    CHECK(!bank_write_image(b.get(), "d", false, &image.image)); // no accounts at all
    bank_open_account(b.get(), "Empty");
    bank_open_account(b.get(), "Full");
    bank_set_int(b.get(), "v", 1);
    CHECK(bank_write_image(b.get(), "d", false, &image.image));
    ScopedBank back;
    BankError error{};
    CHECK(bank_read_image(back.get(), image.image.data, image.image.size, "D", nullptr, &error));
    CHECK(back->accounts->count == 1);
    CHECK(std::strcmp(back->accounts->items[0].name, "Full") == 0);
}

// The id slot of a named blob entry repeats the last double name offset.
void named_blob_carries_scratch_slot() {
    ScopedBank b;
    bank_open_account(b.get(), "Acc");
    bank_set_real(b.get(), "r", 1.5);
    bank_open_blob_name(b.get(), "Blob");
    bank_blob_write(b.get(), "x", 1);
    ScopedImage image;
    CHECK(bank_write_image(b.get(), "d", false, &image.image));
    const auto bytes = image.bytes();
    const uint32_t entries = bank_header_bytes + account_header_bytes;
    const uint32_t real_name = load_le32(bytes.data() + entries);
    CHECK(real_name == 6); // "d\0Acc\0r"
    const uint32_t blob = entries + real_entry_bytes;
    CHECK(load_le32(bytes.data() + blob) == 8); // "Blob"
    CHECK(load_le32(bytes.data() + blob + 4) == real_name);
    double value = 0;
    std::memcpy(&value, bytes.data() + entries + 4, 8);
    CHECK(value == 1.5);
}

void fill_rich(Bank* bank) {
    bank_open_account(bank, "Summary");
    bank_set_int(bank, "Game ID", 0x29a);
    bank_set_text(bank, "Mission", "Core Prime");
    bank_set_real(bank, "Scale", -2.5);
    bank_open_blob_name(bank, "Radar Image");
    std::vector<uint8_t> image(4000);
    for (std::size_t i = 0; i < image.size(); ++i)
        image[i] = static_cast<uint8_t>((i / 13) & 0x7);
    bank_blob_write(bank, image.data(), static_cast<uint32_t>(image.size()));
    bank_open_account(bank, "Units");
    for (int id = 0; id < 5; ++id) {
        bank_open_blob_id(bank, id);
        std::vector<uint8_t> record(0xb8, static_cast<uint8_t>(id));
        bank_blob_write(bank, record.data(), static_cast<uint32_t>(record.size()));
    }
    bank_set_int(bank, "Number of Units", 5);
    bank_set_int(bank, "Version", 0x11);
    bank_open_account(bank, "Camera");
    bank_set_int(bank, "X Position", 640);
    bank_set_int(bank, "Z Position", -32);
}

bool same_banks(const Bank* a, const Bank* b) {
    if (a->accounts->count != b->accounts->count)
        return false;
    for (int i = 0; i < a->accounts->count; ++i) {
        const BankAccount& x = a->accounts->items[i];
        const BankAccount& y = b->accounts->items[i];
        if (std::strcmp(x.name, y.name) != 0 || x.blob_count != y.blob_count)
            return false;
        int fields_x = 0, fields_y = 0;
        for (int f = 0; f < x.field_count; ++f)
            fields_x += x.fields[f].type != BankFieldType::unset;
        for (int f = 0; f < y.field_count; ++f)
            fields_y += y.fields[f].type != BankFieldType::unset;
        if (fields_x != fields_y)
            return false;
        for (int k = 0; k < x.blob_count; ++k) {
            const BankBlob& p = x.blobs[k];
            const BankBlob& q = y.blobs[k];
            if (p.named != q.named || p.size != q.size || std::memcmp(p.data, q.data, p.size) != 0)
                return false;
            if (p.named ? std::strcmp(p.name, q.name) != 0 : p.id != q.id)
                return false;
        }
    }
    return true;
}

void round_trip(bool pack) {
    ScopedBank b;
    fill_rich(b.get());
    ScopedImage first;
    CHECK(bank_write_image(b.get(), savegame_description, pack, &first.image));
    if (pack) {
        // The compressible accounts are LZ77-packed.
        CHECK(load_le32(first.bytes().data() + bank_header_bytes + account_header::packed) == 1);
    }
    ScopedBank back;
    BankError error{};
    CHECK(bank_read_image(
        back.get(), first.image.data, first.image.size, savegame_description, nullptr, &error
    ));
    CHECK(same_banks(b.get(), back.get()));
    bank_open_account(back.get(), "Summary");
    CHECK(bank_get_int(back.get(), "Game ID", 0) == 0x29a);
    CHECK(bank_get_real(back.get(), "Scale", 0) == -2.5);
    CHECK(std::strcmp(bank_get_text(back.get(), "Mission", ""), "Core Prime") == 0);
    bank_open_account(back.get(), "Camera");
    CHECK(bank_get_int(back.get(), "Z Position", 0) == -32);
    ScopedImage second;
    CHECK(bank_write_image(back.get(), savegame_description, pack, &second.image));
    CHECK(first.bytes() == second.bytes());
}

// Two blob entries that each lie inside their account but name its bytes
// twice over hold more than the account: the read fails.
void overlapping_blobs_are_refused() {
    ScopedBank b;
    bank_open_account(b.get(), "A");
    bank_set_int(b.get(), "x", 5);
    bank_open_blob_id(b.get(), 3);
    bank_blob_write(b.get(), "\x11\x22", 2);
    bank_open_blob_id(b.get(), 4);
    bank_blob_write(b.get(), "\x33\x44", 2);
    ScopedImage image;
    CHECK(bank_write_image(b.get(), savegame_description, false, &image.image));
    auto bytes = image.bytes();
    BankError error{};
    ScopedBank whole;
    CHECK(bank_read_image(
        whole.get(), bytes.data(), static_cast<uint32_t>(bytes.size()), nullptr, nullptr, &error
    ));
    const uint32_t entries = bank_header_bytes + account_header_bytes;
    const uint32_t data_bytes =
        load_le32(bytes.data() + bank_header_bytes + account_header::size) - account_header_bytes;
    for (uint32_t blob = 0; blob < 2; ++blob) {
        const uint32_t at = entries + int_entry_bytes + blob * blob_entry_bytes;
        oa::base::bytes::store_le32(bytes.data() + at + 8, entries);
        oa::base::bytes::store_le32(bytes.data() + at + 12, data_bytes);
    }
    ScopedBank overlapping;
    CHECK(!bank_read_image(
        overlapping.get(),
        bytes.data(),
        static_cast<uint32_t>(bytes.size()),
        nullptr,
        nullptr,
        &error
    ));
    CHECK(std::strstr(error.message, "malformed entry table") != nullptr);
}

void append_u32(std::vector<uint8_t>& out, uint32_t value) {
    uint8_t bytes[4];
    store_le32(bytes, value);
    out.insert(out.end(), bytes, bytes + sizeof(bytes));
}

// An unpacked bank image written entry by entry, so that it can name one item
// twice. Its description is the empty string at pool offset 0.
struct ForgedImage {
    std::vector<uint8_t> records{};
    std::string pool = std::string(1, '\0');

    uint32_t text(std::string_view value) {
        const auto offset = static_cast<uint32_t>(pool.size());
        pool.append(value);
        pool.push_back('\0');
        return offset;
    }

    // Adds an account record; `counts` are its integer, double, string and
    // blob entries.
    void account(
        uint32_t name, std::initializer_list<uint32_t> counts, const std::vector<uint8_t>& payload
    ) {
        append_u32(records, account_header_bytes + static_cast<uint32_t>(payload.size()));
        append_u32(records, name);
        for (const uint32_t count : counts)
            append_u32(records, count);
        append_u32(records, 0); // not packed
        append_u32(records, 0);
        records.insert(records.end(), payload.begin(), payload.end());
    }

    std::vector<uint8_t> bytes() const {
        std::vector<uint8_t> out(bank_header_bytes);
        std::memcpy(out.data(), bank_magic, sizeof(bank_magic));
        store_le32(out.data() + bank_header::version, bank_format_version);
        store_le32(out.data() + bank_header::first_account, bank_header_bytes);
        store_le32(
            out.data() + bank_header::pool_offset,
            bank_header_bytes + static_cast<uint32_t>(records.size())
        );
        out.insert(out.end(), records.begin(), records.end());
        out.insert(out.end(), pool.begin(), pool.end());
        return out;
    }
};

bool read_forged(Bank* bank, const ForgedImage& forged) {
    const auto bytes = forged.bytes();
    return bank_read_image(
        bank, bytes.data(), static_cast<uint32_t>(bytes.size()), nullptr, nullptr, nullptr
    );
}

// A read of many fields leaves the bank the setters would: a name met again,
// in another case, with another type or in a second record of its account,
// replaces the value of the first and keeps its place and spelling.
void many_fields_and_repeated_names() {
    constexpr int32_t field_count = 5000;
    constexpr uint32_t blob_count = 4;
    constexpr double repeated_real = 2.5;
    ForgedImage forged;
    ScopedBank expected;
    bank_open_account(expected.get(), "Many");
    std::vector<uint8_t> payload;
    const auto add_int = [&](const std::string& name, int32_t value) {
        append_u32(payload, forged.text(name));
        append_u32(payload, static_cast<uint32_t>(value));
        bank_set_int(expected.get(), name.c_str(), value);
    };
    const auto add_text = [&](const char* name, const char* value) {
        append_u32(payload, forged.text(name));
        append_u32(payload, forged.text(value));
        bank_set_text(expected.get(), name, value);
    };
    for (int32_t i = 0; i < field_count; ++i)
        add_int("Field " + std::to_string(i), i);
    add_int("FIELD 7", -7);
    uint64_t bits = 0;
    std::memcpy(&bits, &repeated_real, sizeof(bits));
    append_u32(payload, forged.text("field 8"));
    append_u32(payload, static_cast<uint32_t>(bits));
    append_u32(payload, static_cast<uint32_t>(bits >> 32));
    bank_set_real(expected.get(), "field 8", repeated_real);
    add_text("fIELD 9", "first");
    add_text("Field 9", "second");
    // Blob 0 twice and a named blob twice, each longer the first time.
    const uint32_t data = bank_header_bytes + account_header_bytes +
                          static_cast<uint32_t>(payload.size()) + blob_count * blob_entry_bytes;
    const std::string_view blob_bytes = "abcdefghij";
    const auto add_blob = [&](const char* name, uint32_t at, uint32_t size) {
        append_u32(payload, name != nullptr ? forged.text(name) : 0xffffffffu);
        append_u32(payload, 0);
        append_u32(payload, data + at);
        append_u32(payload, size);
        if (name != nullptr)
            bank_open_blob_name(expected.get(), name);
        else
            bank_open_blob_id(expected.get(), 0);
        bank_blob_write(expected.get(), blob_bytes.data() + at, size);
        bank_blob_seek(expected.get(), 0);
    };
    add_blob(nullptr, 0, 3);
    add_blob("Map", 3, 4);
    add_blob(nullptr, 7, 1);
    add_blob("MAP", 8, 2);
    payload.insert(payload.end(), blob_bytes.begin(), blob_bytes.end());
    forged.account(forged.text("Many"), {field_count + 1, 1, 2, blob_count}, payload);
    // The account again after another one.
    payload.clear();
    bank_open_account(expected.get(), "Other");
    add_int("Field 7", 70);
    forged.account(forged.text("Other"), {1, 0, 0, 0}, payload);
    payload.clear();
    bank_open_account(expected.get(), "MANY");
    add_int("Field 9", 90);
    add_int("Last", 1);
    forged.account(forged.text("MANY"), {2, 0, 0, 0}, payload);

    ScopedBank read;
    CHECK(read_forged(read.get(), forged));
    CHECK(read->accounts->count == 2);
    CHECK(same_banks(expected.get(), read.get()));
    const BankAccount& many = read->accounts->items[0];
    CHECK(many.field_count == field_count + 1);
    CHECK(many.blob_count == 2);
    CHECK(std::strcmp(many.fields[7].name, "Field 7") == 0 && many.fields[7].integer == -7);
    CHECK(std::strcmp(many.fields[8].name, "Field 8") == 0);
    CHECK(many.fields[8].type == BankFieldType::real && many.fields[8].real == repeated_real);
    CHECK(many.fields[9].type == BankFieldType::integer && many.fields[9].integer == 90);
    CHECK(std::strcmp(many.fields[field_count].name, "Last") == 0);
    // Both banks write the same file, before and after gaining a field.
    for (const char* added : {"Field 7", "Added"}) {
        bank_open_account(expected.get(), "Many");
        bank_open_account(read.get(), "Many");
        CHECK(bank_set_int(expected.get(), added, 11));
        CHECK(bank_set_int(read.get(), added, 11));
        ScopedImage first;
        ScopedImage second;
        CHECK(bank_write_image(expected.get(), "d", false, &first.image));
        CHECK(bank_write_image(read.get(), "d", false, &second.image));
        CHECK(first.bytes() == second.bytes());
    }
}

// Fields that all name one long string read as one field, until together they
// name more string bytes than any pool holds.
void long_names_named_over_and_over() {
    constexpr uint32_t name_bytes = 16u << 20; // with the terminator
    constexpr uint32_t refused_count = bank_image_byte_limit / name_bytes;
    for (const uint32_t count : {refused_count - 1, refused_count}) {
        ForgedImage forged;
        const uint32_t name = forged.text("A");
        const uint32_t field = forged.text(std::string(name_bytes - 1, 'f'));
        std::vector<uint8_t> payload;
        for (uint32_t i = 0; i < count; ++i) {
            append_u32(payload, field);
            append_u32(payload, i);
        }
        forged.account(name, {count, 0, 0, 0}, payload);
        ScopedBank read;
        CHECK(read_forged(read.get(), forged) == (count < refused_count));
        CHECK(read->accounts->items[0].field_count == 1);
    }
}

void read_filters_and_errors() {
    ScopedBank b;
    fill_rich(b.get());
    ScopedImage image;
    bank_write_image(b.get(), savegame_description, true, &image.image);
    BankError error{};
    ScopedBank only;
    CHECK(
        bank_read_image(only.get(), image.image.data, image.image.size, nullptr, "summary", &error)
    );
    CHECK(only->accounts->count == 1);
    ScopedBank other;
    CHECK(!bank_read_image(
        other.get(), image.image.data, image.image.size, "Something else", nullptr, &error
    ));
    auto bytes = image.bytes();
    bytes[0] = 'h';
    CHECK(!bank_read_image(
        other.get(), bytes.data(), static_cast<uint32_t>(bytes.size()), nullptr, nullptr, &error
    ));
    bytes = image.bytes();
    for (uint32_t cut = 0; cut < bytes.size(); cut += 97) {
        ScopedBank partial;
        bank_read_image(
            partial.get(), bytes.data(), cut, nullptr, nullptr, &error
        ); // must not crash
    }
    // Corrupt the packed account payload: reported as a decompression error.
    bytes = image.bytes();
    bytes[bank_header_bytes + account_header_bytes + 0x20] ^= 0x5a;
    CHECK(!bank_read_image(
        other.get(), bytes.data(), static_cast<uint32_t>(bytes.size()), nullptr, nullptr, &error
    ));
    CHECK(std::strstr(error.message, "account data failed to unpack") != nullptr);
}

void audit_text() {
    ScopedBank b;
    bank_open_account(b.get(), "Acc");
    bank_set_int(b.get(), "i", -1);
    bank_set_real(b.get(), "d", 0.5);
    bank_set_text(b.get(), "s", "t");
    bank_find_field(b.get(), "u", true);
    bank_open_blob_id(b.get(), 2);
    bank_blob_write(b.get(), "abc", 3);
    bank_open_blob_name(b.get(), "N");
    ScopedImage text;
    CHECK(bank_format_audit(b.get(), &text.image));
    const std::string got(reinterpret_cast<const char*>(text.image.data), text.image.size);
    const std::string expected =
        "Saved-game bank contents\r\n\r\nAccounts in this bank: 1\r\n\r\n"
        "Bank account \"Acc\"\r\n{\r\n"
        "   \"i\" is a whole number: -1 (0xffffffff)\r\n   \"d\" is a real number: 0.500000\r\n"
        "   \"s\" is text: \"t\"\r\n   \"u\" has no value or an unknown type\r\n\r\n"
        "   Data block #2 holds 3 bytes\r\n   Data block \"N\" holds 0 bytes\r\n"
        "}\r\n\r\n(end of listing)\r\n";
    CHECK(got == expected);
}

void file_round_trip() {
    const auto dir = oa::test::make_scratch_directory("oa-persist-test");
    std::filesystem::create_directories(dir);
    const auto path = (dir / "game.sav").string();
    ScopedBank b;
    fill_rich(b.get());
    const FileSink sink = stdio_file_sink();
    CHECK(bank_write_file(b.get(), path.c_str(), savegame_description, true, true, &sink));
    CHECK(std::filesystem::exists(dir / "game.cpa"));
    // A path longer than any of the game's own path fields keeps its audit
    // listing beside it, under the whole name, where the system makes a
    // folder that deep (Windows does once long paths are on).
    auto deep = dir;
    while (deep.native().size() < 300)
        deep /= std::string(60, 'd');
    std::error_code made;
    std::filesystem::create_directories(deep, made);
    if (!made) {
        const auto deep_path = (deep / "deep.sav").string();
        CHECK(bank_write_file(b.get(), deep_path.c_str(), savegame_description, true, true, &sink));
        CHECK(std::filesystem::exists(deep / "deep.cpa"));
    }
    ScopedBank back;
    const FileSource source = stdio_file_source();
    BankError error{};
    CHECK(bank_read_file(back.get(), path.c_str(), savegame_description, nullptr, &source, &error));
    CHECK(same_banks(b.get(), back.get()));
    CHECK(!bank_read_file(
        back.get(), (dir / "missing.sav").string().c_str(), nullptr, nullptr, &source, &error
    ));
    // A save named in Chinese, its path given in UTF-8: written, found under
    // that name and read back whatever the system's code page.
    const std::string_view hanzi = "\xE5\xAD\x98\xE6\xA1\xA3"; // U+5B58 U+6863
    const auto utf8 = [](std::string_view text) {
        return std::filesystem::path(std::u8string(text.begin(), text.end()));
    };
    const auto folder = dir.u8string();
    const std::string named =
        std::string(folder.begin(), folder.end()) + "/" + std::string(hanzi) + ".sav";
    CHECK(bank_write_file(b.get(), named.c_str(), savegame_description, true, true, &sink));
    CHECK(std::filesystem::exists(utf8(named)));
    CHECK(std::filesystem::exists(dir / utf8(std::string(hanzi) + ".cpa")));
    ScopedBank named_back;
    CHECK(bank_read_file(
        named_back.get(), named.c_str(), savegame_description, nullptr, &source, &error
    ));
    CHECK(same_banks(b.get(), named_back.get()));
    // Bytes that are not UTF-8 name no file.
    CHECK(!bank_read_file(back.get(), "\xFF\xFE.sav", nullptr, nullptr, &source, &error));
    std::filesystem::remove_all(dir);
}

} // namespace

int main() {
    fields();
    blobs();
    image_layout();
    empty_accounts_are_skipped();
    named_blob_carries_scratch_slot();
    round_trip(false);
    round_trip(true);
    read_filters_and_errors();
    overlapping_blobs_are_refused();
    many_fields_and_repeated_names();
    long_names_named_over_and_over();
    audit_text();
    file_round_trip();
    return oa::data::persist::test::finish("persist-hapibank");
}
