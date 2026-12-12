// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builds a version 5 cabinet and reads it back, then breaks each field.

#include "oa/formats/installshield.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/sha256.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <zlib.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using oa::base::bytes::DecodeCode;
using oa::base::bytes::store_le16;
using oa::base::bytes::store_le32;
using oa::formats::installshield::File;
using oa::formats::installshield::file_absent;
using oa::formats::installshield::file_compressed;
using oa::formats::installshield::file_obfuscated;
using oa::formats::installshield::file_split;
using oa::formats::installshield::file_table;
using oa::formats::installshield::max_file_bytes;
using oa::formats::installshield::max_header_bytes;
using oa::formats::installshield::max_name_bytes;
using oa::formats::installshield::read_file;

constexpr uint32_t k_signature = 0x28635349U;
constexpr uint32_t k_version = 0x01005201U;
constexpr std::size_t k_common_bytes = 20;
constexpr std::size_t k_prefix_bytes = 60;
constexpr std::size_t k_descriptor_bytes = 0x30;
constexpr std::size_t k_record_bytes = 0x3a;
constexpr std::size_t k_table_offset = 0x0c;
constexpr std::size_t k_table_high = 0x10;
constexpr std::size_t k_table_size = 0x14;
constexpr std::size_t k_table_size_again = 0x18;
constexpr std::size_t k_directory_count = 0x1c;
constexpr std::size_t k_directory_index_offset = 0x20;
constexpr std::size_t k_file_index_offset = 0x24;
constexpr std::size_t k_file_count = 0x28;
constexpr std::size_t k_file_index_offset_again = 0x2c;
constexpr std::size_t k_name = 0x00;
constexpr std::size_t k_directory = 0x04;
constexpr std::size_t k_mark = 0x08;
constexpr std::size_t k_expanded = 0x0a;
constexpr std::size_t k_stored = 0x0e;
constexpr std::size_t k_data = 0x26;
constexpr std::size_t k_digest = 0x2a;

struct Chunk {
    uint32_t at{};
    uint16_t length{};
};

struct Expected {
    File file{};
    std::vector<uint8_t> expanded{};
    std::vector<Chunk> chunks{};
};

struct Built {
    bool ok{true};
    std::vector<uint8_t> header{};
    std::vector<uint8_t> cabinet{};
    std::size_t descriptor{k_common_bytes};
    std::size_t table{};
    std::size_t table_size{};
    std::vector<std::size_t> record_at{};
    std::vector<std::size_t> name_at{};
    std::vector<std::size_t> directory_at{};
    std::vector<Expected> readable{};
};

struct Source {
    std::string directory{};
    std::string name{};
    std::vector<uint8_t> expanded{};
    std::vector<std::vector<uint8_t>> chunks{};
    bool compressed{};
    bool obfuscated{};
    bool absent{};
    std::array<uint8_t, 16> digest{};
};

[[nodiscard]] std::vector<uint8_t> bytes_of(std::string_view text) {
    return {text.begin(), text.end()};
}

[[nodiscard]] std::array<uint8_t, 16> digest_hex(const char* hex) {
    std::array<uint8_t, 16> out{};
    auto nibble = [](char c) {
        if (c >= '0' && c <= '9')
            return c - '0';
        return c - 'a' + 10;
    };
    for (std::size_t index = 0; index < out.size(); ++index) {
        out[index] =
            static_cast<uint8_t>((nibble(hex[index * 2]) << 4) | nibble(hex[index * 2 + 1]));
    }
    return out;
}

void obfuscate(std::span<uint8_t> bytes) {
    uint32_t seed = 0;
    for (uint8_t& byte : bytes) {
        const uint8_t added = static_cast<uint8_t>(byte + static_cast<uint8_t>(seed % 0x47));
        const uint8_t turned = static_cast<uint8_t>((added << 2U) | (added >> 6U));
        byte = static_cast<uint8_t>(turned ^ 0xd5);
        ++seed;
    }
}

[[nodiscard]] std::vector<uint8_t> deflate_raw(std::span<const uint8_t> plain) {
    z_stream stream{};
    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) !=
        Z_OK)
        return {};
    const uLong bound = deflateBound(&stream, static_cast<uLong>(plain.size()));
    std::vector<uint8_t> out(bound);
    stream.next_in = plain.empty() ? nullptr : const_cast<Bytef*>(plain.data());
    stream.avail_in = static_cast<uInt>(plain.size());
    stream.next_out = out.empty() ? nullptr : out.data();
    stream.avail_out = static_cast<uInt>(out.size());
    const int status = deflate(&stream, Z_FINISH);
    const auto produced = stream.total_out;
    deflateEnd(&stream);
    if (status != Z_STREAM_END)
        return {};
    out.resize(produced);
    return out;
}

void poke32(std::vector<uint8_t>& bytes, std::size_t at, uint32_t value) {
    if (at + 4 > bytes.size()) {
        OA_CHECK(false);
        return;
    }
    store_le32(bytes.data() + at, value);
}

void poke16(std::vector<uint8_t>& bytes, std::size_t at, uint16_t value) {
    if (at + 2 > bytes.size()) {
        OA_CHECK(false);
        return;
    }
    store_le16(bytes.data() + at, value);
}

// Wraps a finished file table in a header and a one-volume cabinet.
void wrap(
    Built& built,
    const std::vector<uint8_t>& table,
    uint32_t directories,
    uint32_t files,
    const std::vector<uint8_t>& payload,
    uint32_t gap
) {
    built.descriptor = k_common_bytes;
    built.table = k_common_bytes + k_descriptor_bytes;
    built.table_size = table.size();
    built.header.assign(built.table + table.size(), 0);
    poke32(built.header, 0, k_signature);
    poke32(built.header, 4, k_version);
    poke32(built.header, 12, static_cast<uint32_t>(built.descriptor));
    poke32(built.header, 16, static_cast<uint32_t>(k_descriptor_bytes));
    std::memset(built.header.data() + built.descriptor, 0xA5, k_table_offset);
    const std::size_t descriptor = built.descriptor;
    poke32(built.header, descriptor + k_table_offset, static_cast<uint32_t>(k_descriptor_bytes));
    poke32(built.header, descriptor + k_table_size, static_cast<uint32_t>(table.size()));
    poke32(built.header, descriptor + k_table_size_again, static_cast<uint32_t>(table.size()));
    const uint32_t file_index_at = directories * 4U;
    poke32(built.header, descriptor + k_directory_count, directories);
    poke32(built.header, descriptor + k_file_index_offset, file_index_at);
    poke32(built.header, descriptor + k_file_count, files);
    poke32(built.header, descriptor + k_file_index_offset_again, file_index_at);
    if (!table.empty())
        std::memcpy(built.header.data() + built.table, table.data(), table.size());

    built.cabinet.assign(k_prefix_bytes + gap + payload.size(), 0);
    poke32(built.cabinet, 0, k_signature);
    poke32(built.cabinet, 4, k_version);
    poke32(built.cabinet, 12, static_cast<uint32_t>(k_prefix_bytes));
    poke32(built.cabinet, 20, static_cast<uint32_t>(k_prefix_bytes));
    poke32(built.cabinet, 32, files == 0 ? 0 : files - 1U);
    if (gap > 0)
        std::memset(built.cabinet.data() + k_prefix_bytes, 0x11, gap);
    if (!payload.empty())
        std::memcpy(built.cabinet.data() + k_prefix_bytes + gap, payload.data(), payload.size());
}

void write_record(
    std::vector<uint8_t>& table,
    std::size_t at,
    uint32_t name_at,
    uint32_t directory,
    uint16_t mark,
    uint32_t expanded,
    uint32_t stored,
    uint32_t data_at,
    const std::array<uint8_t, 16>& digest
) {
    std::memset(table.data() + at + 0x12, 0x5A, 0x14);
    store_le32(table.data() + at + k_name, name_at);
    store_le32(table.data() + at + k_directory, directory);
    store_le16(table.data() + at + k_mark, mark);
    store_le32(table.data() + at + k_expanded, expanded);
    store_le32(table.data() + at + k_stored, stored);
    store_le32(table.data() + at + k_data, data_at);
    std::memcpy(table.data() + at + k_digest, digest.data(), digest.size());
}

[[nodiscard]] int
directory_index(const std::vector<std::string>& directories, const std::string& name) {
    for (std::size_t index = 0; index < directories.size(); ++index) {
        if (directories[index] == name)
            return static_cast<int>(index);
    }
    return -1;
}

[[nodiscard]] Built build(
    const std::vector<std::string>& directories, const std::vector<Source>& sources, uint32_t gap
) {
    Built built;
    const std::size_t index_bytes = (directories.size() + sources.size()) * 4U;
    std::size_t cursor = index_bytes;
    std::vector<std::size_t> directory_at;
    std::vector<std::size_t> name_at(sources.size(), 0);
    std::vector<std::size_t> record_at;
    directory_at.reserve(directories.size());
    for (const std::string& directory : directories) {
        directory_at.push_back(cursor);
        cursor += directory.size() + 1U;
    }
    for (std::size_t index = 0; index < sources.size(); ++index) {
        if (sources[index].absent)
            continue;
        name_at[index] = cursor;
        cursor += sources[index].name.size() + 1U;
    }
    record_at.reserve(sources.size());
    for (std::size_t index = 0; index < sources.size(); ++index) {
        record_at.push_back(cursor);
        cursor += k_record_bytes;
    }

    std::vector<uint8_t> table(cursor, 0);
    for (std::size_t index = 0; index < directories.size(); ++index) {
        store_le32(table.data() + index * 4U, static_cast<uint32_t>(directory_at[index]));
        std::memcpy(
            table.data() + directory_at[index], directories[index].data(), directories[index].size()
        );
    }
    std::vector<uint8_t> payload;
    uint32_t placed = static_cast<uint32_t>(k_prefix_bytes + gap);
    for (std::size_t index = 0; index < sources.size(); ++index) {
        const Source& source = sources[index];
        store_le32(
            table.data() + (directories.size() + index) * 4U,
            static_cast<uint32_t>(record_at[index])
        );
        if (source.absent) {
            const auto empty = digest_hex("d41d8cd98f00b204e9800998ecf8427e");
            write_record(
                table,
                record_at[index],
                0,
                0,
                static_cast<uint16_t>(file_absent | file_compressed),
                0,
                0,
                0,
                empty
            );
            continue;
        }
        const int directory = directory_index(directories, source.directory);
        if (directory < 0) {
            std::fprintf(
                stderr, "build: directory \"%s\" is not listed\n", source.directory.c_str()
            );
            built.ok = false;
            return built;
        }
        std::memcpy(table.data() + name_at[index], source.name.data(), source.name.size());
        std::vector<std::vector<uint8_t>> parts = source.chunks;
        if (source.compressed && parts.empty())
            parts.push_back(source.expanded);
        std::vector<uint8_t> stored;
        std::vector<Chunk> chunks;
        if (!source.compressed) {
            stored = source.expanded;
        } else {
            for (const std::vector<uint8_t>& part : parts) {
                const std::vector<uint8_t> deflated = deflate_raw(part);
                if (deflated.empty() || deflated.size() > 0xffffU) {
                    std::fprintf(stderr, "build: deflate failed for %s\n", source.name.c_str());
                    built.ok = false;
                    return built;
                }
                chunks.push_back(
                    Chunk{
                        placed + static_cast<uint32_t>(stored.size()),
                        static_cast<uint16_t>(deflated.size())
                    }
                );
                const uint16_t length = static_cast<uint16_t>(deflated.size());
                stored.push_back(static_cast<uint8_t>(length));
                stored.push_back(static_cast<uint8_t>(length >> 8U));
                stored.insert(stored.end(), deflated.begin(), deflated.end());
            }
        }
        if (source.obfuscated)
            obfuscate(stored);
        uint16_t mark = 0;
        if (source.compressed)
            mark = static_cast<uint16_t>(mark | file_compressed);
        if (source.obfuscated)
            mark = static_cast<uint16_t>(mark | file_obfuscated);
        write_record(
            table,
            record_at[index],
            static_cast<uint32_t>(name_at[index]),
            static_cast<uint32_t>(directory),
            mark,
            static_cast<uint32_t>(source.expanded.size()),
            static_cast<uint32_t>(stored.size()),
            placed,
            source.digest
        );
        Expected expected;
        expected.file.path =
            source.directory.empty() ? source.name : source.directory + "/" + source.name;
        expected.file.bytes = static_cast<uint32_t>(source.expanded.size());
        expected.file.stored_bytes = static_cast<uint32_t>(stored.size());
        expected.file.cabinet_offset = placed;
        expected.file.compressed = source.compressed;
        expected.file.obfuscated = source.obfuscated;
        expected.file.digest = source.digest;
        expected.expanded = source.expanded;
        expected.chunks = std::move(chunks);
        built.readable.push_back(std::move(expected));
        payload.insert(payload.end(), stored.begin(), stored.end());
        placed += static_cast<uint32_t>(stored.size());
    }

    wrap(
        built,
        table,
        static_cast<uint32_t>(directories.size()),
        static_cast<uint32_t>(sources.size()),
        payload,
        gap
    );
    for (std::size_t at : record_at)
        built.record_at.push_back(built.table + at);
    built.name_at.assign(sources.size(), 0);
    for (std::size_t index = 0; index < sources.size(); ++index) {
        if (!sources[index].absent)
            built.name_at[index] = built.table + name_at[index];
    }
    for (std::size_t at : directory_at)
        built.directory_at.push_back(built.table + at);
    return built;
}

[[nodiscard]] Built standard_cabinet() {
    Source hello;
    hello.name = "hello.txt";
    hello.expanded = bytes_of("hello");
    hello.digest = digest_hex("5d41402abc4b2a76b9719d911017c592");
    Source note;
    note.directory = "docs";
    note.name = "note.txt";
    note.compressed = true;
    note.chunks = {bytes_of("hello"), bytes_of(" world")};
    note.expanded = bytes_of("hello world");
    note.digest = digest_hex("5eb63bbbe01eeed093cb22bb8f5acdc3");
    Source secret;
    secret.name = "secret.txt";
    secret.obfuscated = true;
    secret.expanded = bytes_of("abc");
    secret.digest = digest_hex("900150983cd24fb0d6963f7d28e17f72");
    Source packed;
    packed.name = "packed.txt";
    packed.compressed = true;
    packed.obfuscated = true;
    packed.expanded = bytes_of("packed");
    packed.digest = digest_hex("f59dcd306ec32930f1e78a1d82280b48");
    Source absent;
    absent.absent = true;
    return build({"", "docs"}, {hello, note, secret, packed, absent}, 0);
}

[[nodiscard]] Built file_name_not_terminated() {
    const std::string name = "hello.txt";
    const auto payload = bytes_of("hello");
    const auto digest = digest_hex("5d41402abc4b2a76b9719d911017c592");
    const std::size_t dir_off = 8;
    const std::size_t rec_off = dir_off + 1;
    const std::size_t name_off = rec_off + k_record_bytes;
    std::vector<uint8_t> table(name_off + name.size(), 0);
    store_le32(table.data(), static_cast<uint32_t>(dir_off));
    store_le32(table.data() + 4, static_cast<uint32_t>(rec_off));
    write_record(
        table,
        rec_off,
        static_cast<uint32_t>(name_off),
        0,
        0,
        5,
        5,
        static_cast<uint32_t>(k_prefix_bytes),
        digest
    );
    std::memcpy(table.data() + name_off, name.data(), name.size());
    Built built;
    wrap(built, table, 1, 1, payload, 0);
    built.name_at.push_back(built.table + name_off);
    return built;
}

[[nodiscard]] Built directory_name_not_terminated() {
    const std::string name = "note.txt";
    const std::string directory = "docs";
    const auto payload = bytes_of("hello");
    const auto digest = digest_hex("5d41402abc4b2a76b9719d911017c592");
    const std::size_t rec_off = 8;
    const std::size_t name_off = rec_off + k_record_bytes;
    const std::size_t dir_off = name_off + name.size() + 1;
    std::vector<uint8_t> table(dir_off + directory.size(), 0);
    store_le32(table.data(), static_cast<uint32_t>(dir_off));
    store_le32(table.data() + 4, static_cast<uint32_t>(rec_off));
    write_record(
        table,
        rec_off,
        static_cast<uint32_t>(name_off),
        0,
        0,
        5,
        5,
        static_cast<uint32_t>(k_prefix_bytes),
        digest
    );
    std::memcpy(table.data() + name_off, name.data(), name.size());
    std::memcpy(table.data() + dir_off, directory.data(), directory.size());
    Built built;
    wrap(built, table, 1, 1, payload, 0);
    built.directory_at.push_back(built.table + dir_off);
    return built;
}

void expect_table(
    std::span<const uint8_t> header,
    std::span<const uint8_t> cabinet,
    DecodeCode code,
    uint64_t offset,
    const char* message
) {
    const auto decoded = file_table(header, cabinet);
    const bool failed = !decoded.ok();
    const bool code_ok = failed && decoded.error.code == code;
    const bool offset_ok = failed && decoded.error.offset == offset;
    const bool message_ok = failed && decoded.error.message != nullptr &&
                            std::strcmp(decoded.error.message, message) == 0;
    if (!code_ok || !offset_ok || !message_ok) {
        std::fprintf(
            stderr,
            "expected %s (%d) at %llu\n",
            message,
            static_cast<int>(code),
            static_cast<unsigned long long>(offset)
        );
        if (!failed) {
            std::fprintf(stderr, "  got a table of %zu\n", decoded.value->size());
        } else {
            std::fprintf(
                stderr,
                "  got %s (%d) at %llu\n",
                decoded.error.message != nullptr ? decoded.error.message : "(null)",
                static_cast<int>(decoded.error.code),
                static_cast<unsigned long long>(decoded.error.offset)
            );
        }
    }
    OA_CHECK(code_ok);
    OA_CHECK(offset_ok);
    OA_CHECK(message_ok);
}

void expect_read(
    std::span<const uint8_t> cabinet,
    const File& file,
    DecodeCode code,
    uint64_t offset,
    const char* message
) {
    const auto decoded = read_file(cabinet, file);
    const bool failed = !decoded.ok();
    const bool code_ok = failed && decoded.error.code == code;
    const bool offset_ok = failed && decoded.error.offset == offset;
    const bool message_ok = failed && decoded.error.message != nullptr &&
                            std::strcmp(decoded.error.message, message) == 0;
    if (!code_ok || !offset_ok || !message_ok) {
        std::fprintf(
            stderr,
            "expected read %s (%d) at %llu\n",
            message,
            static_cast<int>(code),
            static_cast<unsigned long long>(offset)
        );
        if (!failed) {
            std::fprintf(stderr, "  got %zu bytes\n", decoded.value->size());
        } else {
            std::fprintf(
                stderr,
                "  got %s (%d) at %llu\n",
                decoded.error.message != nullptr ? decoded.error.message : "(null)",
                static_cast<int>(decoded.error.code),
                static_cast<unsigned long long>(decoded.error.offset)
            );
        }
    }
    OA_CHECK(code_ok);
    OA_CHECK(offset_ok);
    OA_CHECK(message_ok);
}

void check_round_trip(const Built& built) {
    OA_CHECK(built.ok);
    if (!built.ok)
        return;
    const auto decoded = file_table(built.header, built.cabinet);
    if (!decoded.ok()) {
        std::fprintf(
            stderr,
            "round trip: %s at %llu\n",
            decoded.error.message,
            static_cast<unsigned long long>(decoded.error.offset)
        );
        OA_CHECK(false);
        return;
    }
    OA_CHECK(decoded.value->size() == built.readable.size());
    if (decoded.value->size() != built.readable.size())
        return;
    for (std::size_t index = 0; index < built.readable.size(); ++index) {
        const File& got = (*decoded.value)[index];
        const Expected& want = built.readable[index];
        OA_CHECK(got.path == want.file.path);
        OA_CHECK(got.bytes == want.file.bytes);
        OA_CHECK(got.stored_bytes == want.file.stored_bytes);
        OA_CHECK(got.cabinet_offset == want.file.cabinet_offset);
        OA_CHECK(got.compressed == want.file.compressed);
        OA_CHECK(got.obfuscated == want.file.obfuscated);
        OA_CHECK(got.digest == want.file.digest);
        const auto bytes = read_file(built.cabinet, got);
        if (!bytes.ok()) {
            std::fprintf(
                stderr,
                "round trip %s: %s at %llu\n",
                got.path.c_str(),
                bytes.error.message,
                static_cast<unsigned long long>(bytes.error.offset)
            );
            OA_CHECK(false);
            continue;
        }
        OA_CHECK(*bytes.value == want.expanded);
    }
}

void check_standard(const Built& built) {
    check_round_trip(built);
    if (!built.ok)
        return;
    OA_CHECK(built.readable.size() == 4);
    if (built.readable.size() == 4) {
        OA_CHECK(built.readable[0].file.path == "hello.txt");
        OA_CHECK(!built.readable[0].file.compressed);
        OA_CHECK(built.readable[1].file.path == "docs/note.txt");
        OA_CHECK(built.readable[1].chunks.size() == 2);
        OA_CHECK(built.readable[2].file.obfuscated);
        OA_CHECK(built.readable[3].file.compressed && built.readable[3].file.obfuscated);
    }
    OA_CHECK(built.record_at.size() == 5);
    if (!built.record_at.empty())
        OA_CHECK(built.header[built.record_at[0] + 0x12] == 0x5A);
    OA_CHECK(built.header[built.descriptor] == 0xA5);
}

void check_header_fields(const Built& built) {
    for (std::size_t length :
         {std::size_t{0}, std::size_t{4}, std::size_t{8}, std::size_t{12}, std::size_t{16}}) {
        const std::vector<uint8_t> cut(
            built.header.begin(), built.header.begin() + static_cast<std::ptrdiff_t>(length)
        );
        expect_table(cut, built.cabinet, DecodeCode::truncated, length, "header is truncated");
    }
    auto header = built.header;
    header[0] ^= 0xff;
    expect_table(
        header, built.cabinet, DecodeCode::bad_signature, 0, "header signature is not a cabinet"
    );

    header = built.header;
    poke32(header, 4, 0x01004201U);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::unsupported_version,
        4,
        "header version is not a version 5 cabinet"
    );

    header = built.header;
    poke32(header, 8, 1);
    expect_table(header, built.cabinet, DecodeCode::malformed, 8, "header volume info is not zero");

    header = built.header;
    poke32(header, 12, 16);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        12,
        "header descriptor overlaps the common header"
    );

    header = built.header;
    poke32(header, 12, 0x00ffffffU);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        12,
        "header descriptor lies past the header"
    );

    header = built.header;
    poke32(header, 16, 0x2f);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        16,
        "header descriptor is shorter than the file table fields"
    );

    header = built.header;
    poke32(header, 16, 0xffffffffU);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        16,
        "header descriptor runs past the header"
    );
}

void check_descriptor_fields(const Built& built) {
    const std::size_t descriptor = built.descriptor;
    auto header = built.header;
    poke32(header, descriptor + k_table_high, 1);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        descriptor + k_table_high,
        "header file table offset is wider than 32 bits"
    );

    header = built.header;
    poke32(header, descriptor + k_table_size_again, static_cast<uint32_t>(built.table_size + 1));
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        descriptor + k_table_size_again,
        "header file table sizes differ"
    );

    header = built.header;
    poke32(header, descriptor + k_directory_index_offset, 1);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        descriptor + k_directory_index_offset,
        "header directory index does not start the file table"
    );

    header = built.header;
    poke32(header, descriptor + k_file_index_offset, 0);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        descriptor + k_file_index_offset,
        "header file index does not follow the directories"
    );

    header = built.header;
    poke32(header, descriptor + k_file_index_offset_again, 0);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        descriptor + k_file_index_offset_again,
        "header file index is not repeated"
    );

    header = built.header;
    poke32(header, descriptor + k_directory_count, 65536);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::limit_exceeded,
        descriptor + k_directory_count,
        "header names more directories than the reader accepts"
    );

    header = built.header;
    poke32(header, descriptor + k_file_count, 65536);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::limit_exceeded,
        descriptor + k_file_count,
        "header names more files than the reader accepts"
    );

    header = built.header;
    poke32(header, descriptor + k_table_offset, 0x00ffffffU);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        descriptor + k_table_offset,
        "header file table lies past the header"
    );

    header = built.header;
    poke32(header, descriptor + k_table_size, 0x00ffffffU);
    poke32(header, descriptor + k_table_size_again, 0x00ffffffU);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        descriptor + k_table_size,
        "header file table runs past the header"
    );

    header = built.header;
    poke32(header, descriptor + k_table_size, 4);
    poke32(header, descriptor + k_table_size_again, 4);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        descriptor + k_table_size,
        "header file table is smaller than its index"
    );
}

void overwrite_name(std::vector<uint8_t>& header, std::size_t at, std::string_view text) {
    OA_CHECK(at + text.size() < header.size());
    if (at + text.size() >= header.size())
        return;
    std::memcpy(header.data() + at, text.data(), text.size());
    header[at + text.size()] = 0;
}

void check_names(const Built& built) {
    const std::size_t hello = built.name_at[0];
    const std::size_t docs = built.directory_at[1];
    auto header = built.header;
    header[hello] = 0;
    expect_table(header, built.cabinet, DecodeCode::malformed, hello, "header file name is empty");

    header = built.header;
    overwrite_name(header, hello, ".");
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        hello,
        "header file name is not a single component"
    );

    header = built.header;
    overwrite_name(header, hello, "..");
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        hello,
        "header file name is not a single component"
    );

    header = built.header;
    overwrite_name(header, hello, "a/b");
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        hello,
        "header file name is not a single component"
    );

    header = built.header;
    overwrite_name(header, hello, "a\\b");
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        hello,
        "header file name is not a single component"
    );

    header = built.header;
    overwrite_name(header, docs, ".");
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        docs,
        "header directory name is not a single component"
    );

    header = built.header;
    overwrite_name(header, docs, "..");
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        docs,
        "header directory name is not a single component"
    );

    header = built.header;
    overwrite_name(header, docs, "a/b");
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        docs,
        "header directory name is not a single component"
    );

    header = built.header;
    overwrite_name(header, docs, "a\\b");
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        docs,
        "header directory name is not a single component"
    );

    const Built cut_file = file_name_not_terminated();
    expect_table(
        cut_file.header,
        cut_file.cabinet,
        DecodeCode::truncated,
        cut_file.name_at[0],
        "header file name is not terminated"
    );
    const Built cut_directory = directory_name_not_terminated();
    expect_table(
        cut_directory.header,
        cut_directory.cabinet,
        DecodeCode::truncated,
        cut_directory.directory_at[0],
        "header directory name is not terminated"
    );

    Source long_file;
    long_file.name = std::string(max_name_bytes + 1, 'a');
    long_file.expanded = bytes_of("Z");
    const Built long_name = build({""}, {long_file}, 0);
    expect_table(
        long_name.header,
        long_name.cabinet,
        DecodeCode::limit_exceeded,
        long_name.name_at[0],
        "header file name is too long"
    );

    const std::string long_directory(max_name_bytes + 1, 'd');
    Source inside;
    inside.directory = long_directory;
    inside.name = "a";
    inside.expanded = bytes_of("Z");
    const Built long_dir = build({long_directory}, {inside}, 0);
    expect_table(
        long_dir.header,
        long_dir.cabinet,
        DecodeCode::limit_exceeded,
        long_dir.directory_at[0],
        "header directory name is too long"
    );
}

void check_records(const Built& built) {
    const std::size_t hello = built.record_at[0];
    const std::size_t note = built.record_at[1];
    const std::size_t absent = built.record_at[4];
    auto header = built.header;
    poke16(header, hello + k_directory, 9);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        hello + k_directory,
        "header file names a directory that is not listed"
    );

    // The directory index is four bytes: a high half of 1 is not directory 0.
    header = built.header;
    poke32(header, hello + k_directory, 0x00010000U);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        hello + k_directory,
        "header file names a directory that is not listed"
    );

    header = built.header;
    poke16(header, hello + k_mark, 0x0010);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        hello + k_mark,
        "header file has an unknown flag"
    );

    header = built.header;
    poke16(header, absent + k_mark, static_cast<uint16_t>(file_absent | 0x0010));
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        absent + k_mark,
        "header file has an unknown flag"
    );

    header = built.header;
    poke16(header, hello + k_mark, file_split);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        hello + k_mark,
        "header file is split across volumes"
    );

    header = built.header;
    poke16(header, absent + k_mark, static_cast<uint16_t>(file_split | file_absent));
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        absent + k_mark,
        "header file is split across volumes"
    );

    header = built.header;
    poke32(header, hello + k_expanded, max_file_bytes + 1U);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::limit_exceeded,
        hello + k_expanded,
        "header file is larger than the reader accepts"
    );

    header = built.header;
    poke32(header, hello + k_stored, max_file_bytes + 1U);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::limit_exceeded,
        hello + k_stored,
        "header file is larger than the reader accepts"
    );

    header = built.header;
    poke32(header, hello + k_stored, 4);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::malformed,
        hello + k_stored,
        "header file stores a different length than it expands to"
    );

    header = built.header;
    const uint32_t hello_name = static_cast<uint32_t>(built.name_at[0] - built.table);
    poke32(header, note + k_name, hello_name);
    poke16(header, note + k_directory, 0);
    expect_table(header, built.cabinet, DecodeCode::malformed, note, "header names one path twice");

    header = built.header;
    poke32(header, hello + k_data, 10);
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        hello + k_data,
        "header file starts before the cabinet data"
    );

    header = built.header;
    poke32(header, hello + k_data, static_cast<uint32_t>(built.cabinet.size() - 1));
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        hello + k_data,
        "header file runs past the cabinet"
    );

    header = built.header;
    // Two directory slots, then the first file's record slot.
    const std::size_t first_file_slot = built.table + 2U * 4U;
    poke32(header, first_file_slot, static_cast<uint32_t>(built.table_size));
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        first_file_slot,
        "header file record lies outside the file table"
    );

    header = built.header;
    poke32(header, built.table, static_cast<uint32_t>(built.table_size));
    expect_table(
        header,
        built.cabinet,
        DecodeCode::out_of_range,
        built.table,
        "header directory offset lies outside the file table"
    );
}

void check_cabinet_fields(const Built& built) {
    for (std::size_t length = 0; length < k_prefix_bytes; length += 4) {
        const std::vector<uint8_t> cut(
            built.cabinet.begin(), built.cabinet.begin() + static_cast<std::ptrdiff_t>(length)
        );
        expect_table(built.header, cut, DecodeCode::truncated, length, "cabinet is truncated");
    }
    auto cabinet = built.cabinet;
    cabinet[0] ^= 0xff;
    expect_table(
        built.header, cabinet, DecodeCode::bad_signature, 0, "cabinet signature is not a cabinet"
    );

    cabinet = built.cabinet;
    poke32(cabinet, 4, k_version + 1U);
    expect_table(
        built.header,
        cabinet,
        DecodeCode::unsupported_version,
        4,
        "cabinet version does not match the header"
    );

    cabinet = built.cabinet;
    poke32(cabinet, 8, 1);
    expect_table(
        built.header, cabinet, DecodeCode::malformed, 8, "cabinet volume info is not zero"
    );

    cabinet = built.cabinet;
    poke32(cabinet, 16, 1);
    expect_table(
        built.header, cabinet, DecodeCode::malformed, 16, "cabinet descriptor is not empty"
    );

    cabinet = built.cabinet;
    poke32(cabinet, 20, 59);
    expect_table(
        built.header,
        cabinet,
        DecodeCode::out_of_range,
        20,
        "cabinet data offset lies inside the volume header"
    );

    cabinet = built.cabinet;
    poke32(cabinet, 20, static_cast<uint32_t>(built.cabinet.size() + 1));
    expect_table(
        built.header,
        cabinet,
        DecodeCode::out_of_range,
        20,
        "cabinet data offset lies past the cabinet"
    );

    cabinet = built.cabinet;
    poke32(cabinet, 12, 80);
    expect_table(
        built.header,
        cabinet,
        DecodeCode::malformed,
        12,
        "cabinet descriptor offset does not match the data offset"
    );

    cabinet = built.cabinet;
    poke32(cabinet, 24, 1);
    expect_table(
        built.header, cabinet, DecodeCode::malformed, 24, "cabinet reserved word is not zero"
    );

    cabinet = built.cabinet;
    poke32(cabinet, 28, 1);
    expect_table(
        built.header, cabinet, DecodeCode::malformed, 28, "cabinet first file index is not zero"
    );

    cabinet = built.cabinet;
    poke32(cabinet, 32, 3);
    expect_table(
        built.header,
        cabinet,
        DecodeCode::malformed,
        32,
        "cabinet last file index does not name the last file"
    );

    for (unsigned word = 0; word < 6; ++word) {
        cabinet = built.cabinet;
        const std::size_t at = 36 + static_cast<std::size_t>(word) * 4U;
        poke32(cabinet, at, 1);
        expect_table(
            built.header, cabinet, DecodeCode::malformed, at, "cabinet splits a file across volumes"
        );
    }

    const Built empty = build({}, {}, 0);
    check_round_trip(empty);
    cabinet = empty.cabinet;
    poke32(cabinet, 28, 1);
    expect_table(
        empty.header, cabinet, DecodeCode::malformed, 28, "cabinet first file index is not zero"
    );
    cabinet = empty.cabinet;
    poke32(cabinet, 32, 1);
    expect_table(
        empty.header,
        cabinet,
        DecodeCode::malformed,
        32,
        "cabinet last file index does not name the last file"
    );
}

void check_chunks(const Built& built) {
    const auto decoded = file_table(built.header, built.cabinet);
    OA_CHECK(decoded.ok());
    if (!decoded.ok() || decoded.value->size() < 2)
        return;
    const File& note = (*decoded.value)[1];
    const std::vector<Chunk>& chunks = built.readable[1].chunks;
    OA_CHECK(chunks.size() == 2);
    if (chunks.size() != 2)
        return;

    auto cabinet = built.cabinet;
    store_le16(cabinet.data() + chunks[0].at, 0);
    expect_read(cabinet, note, DecodeCode::malformed, chunks[0].at, "cabinet chunk length is zero");

    cabinet = built.cabinet;
    store_le16(cabinet.data() + chunks[0].at, 0xffff);
    expect_read(
        cabinet,
        note,
        DecodeCode::out_of_range,
        chunks[0].at,
        "cabinet chunk runs past the stored bytes"
    );

    cabinet = built.cabinet;
    cabinet[chunks[1].at + 2 + chunks[1].length - 1] ^= 0xff;
    expect_read(
        cabinet, note, DecodeCode::malformed, chunks[1].at, "cabinet chunk does not inflate"
    );

    File shortened = note;
    shortened.stored_bytes = chunks[1].at - note.cabinet_offset + 1U;
    expect_read(
        built.cabinet,
        shortened,
        DecodeCode::truncated,
        chunks[1].at,
        "cabinet chunk length is truncated"
    );

    File grown = note;
    grown.bytes += 10;
    expect_read(
        built.cabinet,
        grown,
        DecodeCode::malformed,
        note.cabinet_offset,
        "cabinet file expands to a different size"
    );

    File shrunk = note;
    shrunk.bytes = 1;
    expect_read(
        built.cabinet,
        shrunk,
        DecodeCode::malformed,
        chunks[0].at,
        "cabinet file expands to a different size"
    );

    File bad_digest = note;
    bad_digest.digest[0] ^= 0xff;
    expect_read(
        built.cabinet,
        bad_digest,
        DecodeCode::malformed,
        note.cabinet_offset,
        "cabinet file digest does not match"
    );

    File huge{};
    huge.bytes = max_file_bytes + 1U;
    expect_read(
        built.cabinet,
        huge,
        DecodeCode::limit_exceeded,
        0,
        "cabinet file is larger than the reader accepts"
    );

    File stored_huge{};
    stored_huge.stored_bytes = max_file_bytes + 1U;
    stored_huge.compressed = true;
    expect_read(
        built.cabinet,
        stored_huge,
        DecodeCode::limit_exceeded,
        0,
        "cabinet file is larger than the reader accepts"
    );

    File mismatched = (*decoded.value)[0];
    mismatched.stored_bytes = mismatched.bytes - 1U;
    expect_read(
        built.cabinet,
        mismatched,
        DecodeCode::malformed,
        mismatched.cabinet_offset,
        "cabinet file stores a different length than it expands to"
    );

    File past = (*decoded.value)[0];
    past.cabinet_offset = static_cast<uint32_t>(built.cabinet.size());
    expect_read(
        built.cabinet,
        past,
        DecodeCode::out_of_range,
        past.cabinet_offset,
        "cabinet file runs past the cabinet"
    );
}

void check_limits(const Built& built) {
    std::vector<uint8_t> huge(max_header_bytes + 1);
    expect_table(
        huge, built.cabinet, DecodeCode::limit_exceeded, 0, "header is larger than 16 MiB"
    );

    Source hello;
    hello.name = "hello.txt";
    hello.expanded = bytes_of("hello");
    hello.digest = digest_hex("5d41402abc4b2a76b9719d911017c592");
    const Built gapped = build({""}, {hello}, 4);
    check_round_trip(gapped);
    if (!gapped.readable.empty())
        OA_CHECK(gapped.readable[0].file.cabinet_offset == k_prefix_bytes + 4);
}

[[nodiscard]] std::vector<uint8_t> slurp(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return {};
    in.seekg(0, std::ios::end);
    const auto end = in.tellg();
    if (end < 0)
        return {};
    in.seekg(0);
    std::vector<uint8_t> bytes(static_cast<std::size_t>(end));
    if (!bytes.empty())
        in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!in)
        return {};
    return bytes;
}

void expect_named(const std::vector<File>& files, const char* name) {
    bool found = false;
    for (const File& file : files)
        found = found || file.path == name;
    if (!found)
        std::fprintf(stderr, "missing cabinet path %s\n", name);
    OA_CHECK(found);
}

void read_installer(
    const std::filesystem::path& directory,
    const char* tag,
    std::size_t count,
    const std::vector<const char*>& required
) {
    const auto header = slurp(directory / (std::string(tag) + ".hdr"));
    const auto cabinet = slurp(directory / (std::string(tag) + ".cab"));
    if (header.empty() || cabinet.empty()) {
        std::fprintf(stderr, "missing %s cabinet under %s\n", tag, directory.string().c_str());
        OA_CHECK(false);
        return;
    }
    const auto table = file_table(header, cabinet);
    if (!table.ok()) {
        std::fprintf(
            stderr,
            "%s: %s at %llu\n",
            tag,
            table.error.message,
            static_cast<unsigned long long>(table.error.offset)
        );
        OA_CHECK(false);
        return;
    }
    if (table.value->size() != count) {
        std::fprintf(stderr, "%s lists %zu files\n", tag, table.value->size());
        for (const File& file : *table.value)
            std::fprintf(stderr, "  %s\n", file.path.c_str());
    }
    OA_CHECK(table.value->size() == count);
    for (const char* name : required)
        expect_named(*table.value, name);
    for (const File& file : *table.value) {
        const auto bytes = read_file(cabinet, file);
        if (!bytes.ok()) {
            std::fprintf(
                stderr,
                "%s %s: %s at %llu\n",
                tag,
                file.path.c_str(),
                bytes.error.message,
                static_cast<unsigned long long>(bytes.error.offset)
            );
            OA_CHECK(false);
            continue;
        }
        OA_CHECK(bytes.value->size() == file.bytes);
        if (std::strcmp(tag, "data1") == 0 && file.path == "demo.hpi") {
            constexpr uint32_t demo_bytes = 30058928U;
            const auto expected = oa::base::sha256::parse_hex(
                "8359b445eaa32bc4565a5885be7f458bbee7c3b6ead3a425d72b91d9d2bf2766"
            );
            const auto digest = oa::base::sha256::digest_of(*bytes.value);
            OA_CHECK(file.bytes == demo_bytes);
            OA_CHECK(expected.has_value());
            if (expected && digest != *expected) {
                std::fprintf(stderr, "demo.hpi sha256 mismatch\n");
                OA_CHECK(false);
            }
            OA_CHECK(expected && digest == *expected);
        }
    }
}

void check_demo_installer() {
    const auto root = oa::platform::environment_value("OA_KINGDOMS_DEMO_DIR");
    if (!root || root->empty()) {
        oa::test::skip_test(
            "the demo cabinets",
            "OA_KINGDOMS_DEMO_DIR is not set; set it to the Kingdoms demo folder"
        );
    }
    const std::filesystem::path installer = std::filesystem::path(*root) / "installer";
    std::error_code error;
    if (!std::filesystem::is_directory(installer, error)) {
        std::fprintf(stderr, "OA_KINGDOMS_DEMO_DIR names no installer folder: %s\n", root->c_str());
        OA_CHECK(false);
        return;
    }
    read_installer(
        installer, "data1", 13, {"demo.hpi", "Movies/logo.bik", "Readme.txt", "Demo.key"}
    );
    read_installer(installer, "_user1", 3, {"license.txt", "KingdomsBG8bit.BMP", "value.shl"});
    read_installer(installer, "_sys1", 4, {"Corecomp.ini", "Ctl3d32.dll", "_isres.dll"});
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        check_demo_installer();
        return oa::test::check_exit_status();
    }
    const Built built = standard_cabinet();
    check_standard(built);
    check_header_fields(built);
    check_descriptor_fields(built);
    check_names(built);
    check_records(built);
    check_cabinet_fields(built);
    check_chunks(built);
    check_limits(built);
    return oa::test::check_exit_status();
}
