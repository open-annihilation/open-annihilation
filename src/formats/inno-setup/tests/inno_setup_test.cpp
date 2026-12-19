// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A small Inno Setup 5.5.7 installer, built around tests/data/setup-body.bin,
// is read back: a stored piece, an LZMA2 piece joined onto it, and files that
// are truncated or are not this version. The body is made by
// tests/make_fixture.py. This test does not run that script, and the body
// holds no game data.

#include "oa/formats/inno_setup/installer.hpp"
#include "oa/test/check.hpp"
#include "oa/test/pe_image.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <atomic>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <zlib.h>

namespace {

namespace fs = std::filesystem;
using oa::formats::inno_setup::File;
using oa::formats::inno_setup::ReadRequest;
using oa::formats::inno_setup::ReadResult;
using oa::formats::inno_setup::Reader;

struct Collected {
    std::string bytes;
};

bool collect(void* context, std::span<const uint8_t> bytes) {
    auto* collected = static_cast<Collected*>(context);
    collected->bytes.append(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return true;
}

void store_u32(uint8_t* bytes, uint32_t value) {
    for (size_t index = 0; index < 4; ++index)
        bytes[index] = static_cast<uint8_t>(value >> (index * 8));
}

uint32_t checksum(const uint8_t* bytes, size_t size) {
    const uLong start = crc32(0L, Z_NULL, 0);
    if (size == 0)
        return static_cast<uint32_t>(start);
    return static_cast<uint32_t>(crc32(start, bytes, static_cast<uInt>(size)));
}

/// A directory removed when the test ends.
struct Scratch {
    fs::path path;

    Scratch() : path(oa::test::make_scratch_directory("oa-g18-inno")) {}

    ~Scratch() {
        std::error_code error;
        fs::remove_all(path, error);
    }
};

std::vector<uint8_t> read_bytes(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    OA_CHECK(file.good());
    return std::vector<uint8_t>(
        std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()
    );
}

/// Wraps a setup body in a program file and writes the offset table.
/// `ident` is the body's offset of the 64-byte version text.
std::vector<uint8_t> wrap_body(const std::vector<uint8_t>& body, uint64_t ident) {
    OA_CHECK(ident < body.size());
    oa::test::pe_image::Resource resource;
    resource.type_id = 10;
    resource.id = 11111;
    resource.language = 0;
    resource.data.assign(44, 0);
    oa::test::pe_image::Image image = oa::test::pe_image::build({resource});
    OA_CHECK(image.data + 44 <= image.bytes.size());
    const uint64_t data_offset = image.bytes.size();
    image.bytes.insert(image.bytes.end(), body.begin(), body.end());
    const uint64_t header = data_offset + ident;
    OA_CHECK(image.bytes.size() <= 0xffffffffu);
    OA_CHECK(header <= 0xffffffffu);

    uint8_t* table = image.bytes.data() + image.data;
    const uint8_t magic[12] = {'r', 'D', 'l', 'P', 't', 'S', 0xcd, 0xe6, 0xd7, 0x7b, 0x0b, '*'};
    std::copy(std::begin(magic), std::end(magic), table);
    const auto file_size = static_cast<uint32_t>(image.bytes.size());
    store_u32(table + 12, 1);
    store_u32(table + 16, file_size);
    store_u32(table + 20, file_size);
    store_u32(table + 24, 0);
    store_u32(table + 28, 0);
    store_u32(table + 32, static_cast<uint32_t>(header));
    store_u32(table + 36, static_cast<uint32_t>(data_offset));
    store_u32(table + 40, checksum(table, 40));
    return image.bytes;
}

/// Wraps the fixture body in a program file and writes the offset table.
std::vector<uint8_t> assemble() {
    const fs::path data(OA_INNO_TEST_DATA);
    const std::vector<uint8_t> body = read_bytes(data / "setup-body.bin");
    std::ifstream layout(data / "layout.txt");
    std::string line;
    OA_CHECK(static_cast<bool>(std::getline(layout, line)));
    uint64_t ident = 0;
    const auto parsed = std::from_chars(line.data(), line.data() + line.size(), ident);
    OA_CHECK(parsed.ec == std::errc{});
    return wrap_body(body, ident);
}

void write_bytes(const fs::path& path, std::span<const uint8_t> bytes) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    OA_CHECK(file.good());
    if (!bytes.empty())
        file.write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    OA_CHECK(file.good());
}

const File* find_file(const std::vector<File>& files, std::string_view name) {
    for (const File& file : files) {
        if (file.path == name)
            return &file;
    }
    return nullptr;
}

void expect_one(Reader& reader, std::string_view name, std::string_view text, uint64_t skip) {
    Collected collected;
    ReadRequest request;
    request.name = name;
    request.skip = skip;
    request.write = collect;
    request.context = &collected;
    ReadResult result;
    std::string error;
    OA_CHECK(reader.read(request, result, &error));
    OA_CHECK(error.empty());
    OA_CHECK(!result.stopped);
    OA_CHECK(result.produced == text.size());
    OA_CHECK(collected.bytes == text);
}

void expect_good(const fs::path& path) {
    Reader closed;
    std::vector<File> none;
    std::string closed_error;
    OA_CHECK(!closed.list(none, &closed_error));
    OA_CHECK(!closed_error.empty());

    Reader reader;
    std::string error;
    OA_CHECK(reader.open(path, &error));
    OA_CHECK(error.empty());
    std::vector<File> files;
    OA_CHECK(reader.list(files, &error));
    OA_CHECK(files.size() == 2);
    const File* readme = find_file(files, "docs/readme.txt");
    const File* notes = find_file(files, "notes.txt");
    OA_CHECK(readme != nullptr && notes != nullptr);
    if (readme != nullptr) {
        OA_CHECK(readme->size == 6);
        OA_CHECK(readme->modified == 1600000000);
    }
    if (notes != nullptr) {
        OA_CHECK(notes->size == 4);
        OA_CHECK(notes->modified == 0);
    }
    OA_CHECK(find_file(files, "support/ridge.dll") == nullptr);

    expect_one(reader, "docs/readme.txt", "ridge\n", 0);
    expect_one(reader, "notes.txt", "abcd", 0);
    expect_one(reader, "notes.txt", "cd", 2);

    Collected collected;
    ReadRequest missing;
    missing.name = "missing.txt";
    missing.write = collect;
    missing.context = &collected;
    ReadResult result;
    OA_CHECK(!reader.read(missing, result, &error));

    std::atomic<bool> stop{true};
    ReadRequest halted;
    halted.name = "notes.txt";
    halted.stop = &stop;
    halted.write = collect;
    halted.context = &collected;
    collected.bytes.clear();
    OA_CHECK(reader.read(halted, result, &error));
    OA_CHECK(result.stopped);
    OA_CHECK(result.produced == 0);
    OA_CHECK(collected.bytes.empty());
}

void expect_rejected(const fs::path& path) {
    Reader reader;
    std::string error;
    OA_CHECK(!reader.open(path, &error));
    OA_CHECK(!error.empty());
    std::vector<File> files;
    OA_CHECK(!reader.list(files, &error));
}

void expect_bad(const Scratch& scratch, const std::vector<uint8_t>& good) {
    const fs::path empty = scratch.path / "empty.bin";
    write_bytes(empty, {});
    expect_rejected(empty);

    std::vector<uint8_t> zeros(static_cast<size_t>(2) << 20, 0);
    const fs::path blank = scratch.path / "zeros.bin";
    write_bytes(blank, zeros);
    expect_rejected(blank);

    const fs::path cut = scratch.path / "cut.bin";
    const size_t half = std::max<size_t>(good.size() / 2, 1);
    write_bytes(cut, std::span<const uint8_t>(good.data(), half));
    expect_rejected(cut);

    std::string layout;
    {
        std::ifstream file(fs::path(OA_INNO_TEST_DATA) / "layout.txt");
        OA_CHECK(static_cast<bool>(std::getline(file, layout)));
    }
    uint64_t ident = 0;
    const auto parsed = std::from_chars(layout.data(), layout.data() + layout.size(), ident);
    OA_CHECK(parsed.ec == std::errc{});
    std::error_code failure;
    const auto body_size = fs::file_size(fs::path(OA_INNO_TEST_DATA) / "setup-body.bin", failure);
    OA_CHECK(!failure);
    OA_CHECK(body_size <= good.size());
    OA_CHECK(ident < body_size);
    const uint64_t header = good.size() - static_cast<uint64_t>(body_size) + ident;

    std::vector<uint8_t> wrong_version = good;
    OA_CHECK(header < wrong_version.size());
    wrong_version[static_cast<size_t>(header)] =
        static_cast<uint8_t>(wrong_version[static_cast<size_t>(header)] ^ 0xff);
    const fs::path version = scratch.path / "version.bin";
    write_bytes(version, wrong_version);
    Reader reader;
    std::string error;
    OA_CHECK(!reader.open(version, &error));
    OA_CHECK(error == "this setup data is not the version this reader opens");

    std::vector<uint8_t> wrong_block = good;
    const uint64_t block = header + 64;
    OA_CHECK(block < wrong_block.size());
    wrong_block[static_cast<size_t>(block)] =
        static_cast<uint8_t>(wrong_block[static_cast<size_t>(block)] ^ 0xff);
    const fs::path damaged = scratch.path / "block.bin";
    write_bytes(damaged, wrong_block);
    OA_CHECK(!reader.open(damaged, &error));
    OA_CHECK(error == "the setup header could not be read");
}

void append_u32(std::vector<uint8_t>& out, uint32_t value) {
    uint8_t bytes[4];
    store_u32(bytes, value);
    out.insert(out.end(), bytes, bytes + 4);
}

void append_u64(std::vector<uint8_t>& out, uint64_t value) {
    for (int shift = 0; shift < 8; ++shift)
        out.push_back(static_cast<uint8_t>(value >> (shift * 8)));
}

void append_zeros(std::vector<uint8_t>& out, size_t count) {
    out.insert(out.end(), count, 0);
}

void append_sha(std::vector<uint8_t>& out, std::string_view hex) {
    OA_CHECK(hex.size() == 40);
    for (size_t index = 0; index < 20; ++index) {
        const auto nibble = [](char digit) {
            return digit <= '9' ? digit - '0' : digit - 'a' + 10;
        };
        const int high = nibble(hex[index * 2]);
        const int low = nibble(hex[index * 2 + 1]);
        out.push_back(static_cast<uint8_t>((high << 4) | low));
    }
}

void append_blob(std::vector<uint8_t>& out, std::span<const uint8_t> raw) {
    append_u32(out, static_cast<uint32_t>(raw.size()));
    out.insert(out.end(), raw.begin(), raw.end());
}

void append_utf16(std::vector<uint8_t>& out, std::string_view text) {
    std::vector<uint8_t> raw;
    raw.reserve(text.size() * 2);
    for (unsigned char byte : text) {
        raw.push_back(byte);
        raw.push_back(0);
    }
    append_blob(out, raw);
}

void append_chunk(std::vector<uint8_t>& out, std::span<const uint8_t> payload) {
    const uint8_t magic[4] = {'z', 'l', 'b', 0x1a};
    out.insert(out.end(), magic, magic + 4);
    out.insert(out.end(), payload.begin(), payload.end());
}

std::vector<uint8_t> frame_stored(const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> blob;
    size_t position = 0;
    do {
        const size_t take = std::min(size_t{4096}, payload.size() - position);
        append_u32(blob, checksum(payload.data() + position, take));
        blob.insert(
            blob.end(),
            payload.begin() + static_cast<std::ptrdiff_t>(position),
            payload.begin() + static_cast<std::ptrdiff_t>(position + take)
        );
        position += take;
    } while (position < payload.size());
    uint8_t head[5];
    store_u32(head, static_cast<uint32_t>(blob.size()));
    head[4] = 0;
    std::vector<uint8_t> framed;
    append_u32(framed, checksum(head, 5));
    framed.insert(framed.end(), head, head + 5);
    framed.insert(framed.end(), blob.begin(), blob.end());
    return framed;
}

void append_file(
    std::vector<uint8_t>& out,
    std::string_view destination,
    uint32_t location,
    std::string_view after = {},
    std::string_view before = {}
) {
    append_u32(out, 0);
    append_utf16(out, destination);
    for (int blank = 0; blank < 6; ++blank)
        append_u32(out, 0);
    append_utf16(out, after);
    append_utf16(out, before);
    append_zeros(out, 20);
    append_u32(out, location);
    append_u32(out, 0);
    append_u64(out, 0);
    out.push_back(0);
    out.push_back(0);
    append_zeros(out, 4);
    out.push_back(0);
}

void append_entry(
    std::vector<uint8_t>& out,
    uint32_t first,
    uint32_t last,
    uint32_t start,
    uint64_t suboffset,
    uint64_t size,
    uint64_t compressed,
    std::string_view sha,
    uint16_t flags
) {
    append_u32(out, first);
    append_u32(out, last);
    append_u32(out, start);
    append_u64(out, suboffset);
    append_u64(out, size);
    append_u64(out, compressed);
    append_sha(out, sha);
    append_u64(out, 0);
    append_u32(out, 0);
    append_u32(out, 0);
    out.push_back(static_cast<uint8_t>(flags));
    out.push_back(static_cast<uint8_t>(flags >> 8));
}

void append_data(
    std::vector<uint8_t>& out,
    uint32_t slice,
    uint32_t start,
    uint64_t size,
    uint64_t compressed,
    std::string_view sha,
    uint16_t flags
) {
    append_entry(out, slice, slice, start, 0, size, compressed, sha, flags);
}

/// A 5.5.0 installer: three files in the program, one in a companion slice,
/// and a temporary file that is not installed. `plain_flags` and the two
/// corrupt switches build the malformed cases.
struct Built550 {
    std::vector<uint8_t> exe;
    std::vector<uint8_t> companion;
};

Built550 build_550(
    uint16_t plain_flags,
    bool corrupt_plain,
    bool corrupt_jump,
    bool bad_path,
    bool later = false,
    bool slice16 = false
) {
    const uint8_t hello[] = {'h', 'e', 'l', 'l', 'o', '\n'};
    const uint8_t jump_stored[] = {0xe8, 0x15, 0x00, 0x00, 0x00, 0xaa};
    const uint8_t go_lzma[] = {0x00, 0x01, 0x00, 0x02, 0x67, 0x6f, 0x0a, 0x00};
    const uint8_t side[] = {'b', 'i', 'n', '\n'};
    const uint8_t bye[] = {'b', 'y', 'e', '\n'};
    std::vector<uint8_t> chunks;
    const auto plain_at = static_cast<uint32_t>(chunks.size());
    append_chunk(chunks, hello);
    if (corrupt_plain)
        chunks[plain_at + 4] = static_cast<uint8_t>(chunks[plain_at + 4] ^ 0xff);
    const auto jump_at = static_cast<uint32_t>(chunks.size());
    append_chunk(chunks, jump_stored);
    if (corrupt_jump)
        chunks[jump_at + 5] = static_cast<uint8_t>(chunks[jump_at + 5] ^ 0xff);
    const auto go_at = static_cast<uint32_t>(chunks.size());
    append_chunk(chunks, go_lzma);
    const auto bye_at = static_cast<uint32_t>(chunks.size());
    if (later)
        append_chunk(chunks, bye);

    std::vector<uint8_t> companion;
    const uint8_t slice_magic[8] = {
        'i',
        'd',
        's',
        'k',
        'a',
        static_cast<uint8_t>(slice16 ? '1' : '3'),
        static_cast<uint8_t>(slice16 ? '6' : '2'),
        0x1a
    };
    companion.insert(companion.end(), slice_magic, slice_magic + 8);
    append_u32(companion, 0);
    OA_CHECK(companion.size() == 12);
    append_chunk(companion, side);
    store_u32(companion.data() + 8, static_cast<uint32_t>(companion.size()));

    std::vector<uint8_t> primary;
    for (int blank = 0; blank < 31; ++blank)
        append_u32(primary, 0);
    uint32_t file_count = 5;
    if (bad_path)
        ++file_count;
    if (later)
        ++file_count;
    const uint32_t data_count = later ? 5 : 4;
    const uint32_t counts[16] = {0, 0, 0, 0, 0, 0, 0, file_count, data_count, 0, 0, 0, 0, 0, 0, 0};
    for (uint32_t count : counts)
        append_u32(primary, count);
    append_zeros(primary, 32);
    append_zeros(primary, 28);
    append_u64(primary, 0);
    append_u32(primary, 1);
    append_zeros(primary, 5);
    primary.push_back(4);
    append_zeros(primary, 4);
    append_u64(primary, 0);
    append_zeros(primary, 6);
    append_file(primary, "{app}\\plain.txt", 0, "ParseLog");
    append_file(primary, "{app}\\jump.bin", 1);
    append_file(primary, "{app}\\go.txt", 2);
    append_file(primary, "{app}\\side.txt", 3);
    append_file(primary, "{tmp}\\note.txt", 0xffffffffu);
    if (bad_path)
        append_file(primary, "{app}\\..\\secret.txt", 0);
    if (later)
        append_file(primary, "{app}\\plain.txt", 4);

    std::vector<uint8_t> entries;
    append_data(
        entries, 0, plain_at, 6, 6, "f572d396fae9206628714fb2ce00f72e94f2258f", plain_flags
    );
    append_data(entries, 0, jump_at, 6, 6, "9bb1f46491e437423c0f157ac7d5ac0bbef24767", 0x0010);
    append_data(entries, 0, go_at, 3, 8, "830bbf89b37ec3bac9bd30f10845cab0257ef715", 0x0080);
    append_data(entries, 1, 12, 4, 4, "2072a695613e5103d9ac03c2885c5e2656cb5ff0", 0);
    if (later) {
        append_data(entries, 0, bye_at, 4, 4, "ee9e51458f4642f48efe956962058245ee7127b1", 0);
    }

    const auto ident_at = chunks.size();
    const char version[] = "Inno Setup Setup Data (5.5.0) (u)";
    std::vector<uint8_t> body = chunks;
    body.insert(body.end(), version, version + sizeof(version) - 1);
    append_zeros(body, 64 - (sizeof(version) - 1));
    const auto header = frame_stored(primary);
    const auto table = frame_stored(entries);
    body.insert(body.end(), header.begin(), header.end());
    body.insert(body.end(), table.begin(), table.end());

    Built550 built;
    built.exe = wrap_body(body, ident_at);
    built.companion = std::move(companion);
    return built;
}

void expect_read(Reader& reader, std::string_view name, std::string_view text) {
    expect_one(reader, name, text, 0);
}

void expect_550(const Scratch& scratch) {
    const Built550 good = build_550(0, false, false, false);
    const fs::path exe = scratch.path / "setup550.exe";
    const fs::path companion = scratch.path / "setup550-1.bin";
    write_bytes(exe, good.exe);
    write_bytes(companion, good.companion);

    Reader reader;
    std::string error;
    OA_CHECK(reader.open(exe, &error));
    OA_CHECK(error.empty());
    std::vector<File> files;
    OA_CHECK(reader.list(files, &error));
    OA_CHECK(files.size() == 4);
    OA_CHECK(find_file(files, "plain.txt") != nullptr);
    OA_CHECK(find_file(files, "jump.bin") != nullptr);
    OA_CHECK(find_file(files, "go.txt") != nullptr);
    OA_CHECK(find_file(files, "side.txt") != nullptr);
    OA_CHECK(find_file(files, "note.txt") == nullptr);
    OA_CHECK(find_file(files, "tmp/note.txt") == nullptr);
    const uint8_t jump_plain[] = {0xe8, 0x10, 0x00, 0x00, 0x00, 0xaa};
    expect_read(reader, "plain.txt", "hello\n");
    expect_read(reader, "jump.bin", std::string_view(reinterpret_cast<const char*>(jump_plain), 6));
    expect_read(reader, "go.txt", "go\n");
    expect_read(reader, "side.txt", "bin\n");

    fs::remove(companion);
    Collected collected;
    ReadRequest missing;
    missing.name = "side.txt";
    missing.write = collect;
    missing.context = &collected;
    ReadResult result;
    OA_CHECK(!reader.read(missing, result, &error));
    OA_CHECK(error == "the installer is missing a part");
    write_bytes(companion, good.companion);

    const Built550 encrypted = build_550(0x0040, false, false, false);
    const fs::path locked = scratch.path / "locked.exe";
    write_bytes(locked, encrypted.exe);
    Reader locked_reader;
    OA_CHECK(locked_reader.open(locked, &error));
    missing.name = "plain.txt";
    OA_CHECK(!locked_reader.read(missing, result, &error));
    OA_CHECK(error == "this part is encrypted");

    const Built550 damaged = build_550(0, true, false, false);
    const fs::path damaged_path = scratch.path / "damaged550.exe";
    write_bytes(damaged_path, damaged.exe);
    Reader damaged_reader;
    OA_CHECK(damaged_reader.open(damaged_path, &error));
    missing.name = "plain.txt";
    OA_CHECK(!damaged_reader.read(missing, result, &error));
    OA_CHECK(error == "the file's checksum does not match");

    const Built550 jumped = build_550(0, false, true, false);
    const fs::path jumped_path = scratch.path / "jumped.exe";
    write_bytes(jumped_path, jumped.exe);
    Reader jumped_reader;
    OA_CHECK(jumped_reader.open(jumped_path, &error));
    missing.name = "jump.bin";
    OA_CHECK(!jumped_reader.read(missing, result, &error));
    OA_CHECK(error == "the file's checksum does not match");

    const Built550 traversed = build_550(0, false, false, true);
    const fs::path traversed_path = scratch.path / "traversed.exe";
    write_bytes(traversed_path, traversed.exe);
    Reader traversed_reader;
    OA_CHECK(!traversed_reader.open(traversed_path, &error));
    OA_CHECK(error == "a file's parts do not line up");

    const Built550 replaced = build_550(0, false, false, false, true);
    const fs::path replaced_path = scratch.path / "replaced.exe";
    write_bytes(replaced_path, replaced.exe);
    write_bytes(companion, replaced.companion);
    Reader replaced_reader;
    OA_CHECK(replaced_reader.open(replaced_path, &error));
    OA_CHECK(replaced_reader.list(files, &error));
    OA_CHECK(files.size() == 4);
    expect_read(replaced_reader, "plain.txt", "bye\n");

    const Built550 narrow = build_550(0, false, false, false, false, true);
    const fs::path narrow_exe = scratch.path / "setup16.exe";
    const fs::path narrow_bin = scratch.path / "setup16-1.bin";
    write_bytes(narrow_exe, narrow.exe);
    write_bytes(narrow_bin, narrow.companion);
    Reader narrow_reader;
    error.clear();
    OA_CHECK(narrow_reader.open(narrow_exe, &error));
    OA_CHECK(error.empty());
    expect_read(narrow_reader, "side.txt", "bin\n");

    Built550 bogus = build_550(0, false, false, false);
    for (int index = 0; index < 8; ++index)
        bogus.companion[static_cast<size_t>(index)] = 'x';
    const fs::path bogus_exe = scratch.path / "bogus.exe";
    const fs::path bogus_bin = scratch.path / "bogus-1.bin";
    write_bytes(bogus_exe, bogus.exe);
    write_bytes(bogus_bin, bogus.companion);
    Reader bogus_reader;
    error.clear();
    OA_CHECK(bogus_reader.open(bogus_exe, &error));
    Collected bogus_got;
    ReadRequest bogus_read;
    bogus_read.name = "side.txt";
    bogus_read.write = collect;
    bogus_read.context = &bogus_got;
    ReadResult bogus_result;
    OA_CHECK(!bogus_reader.read(bogus_read, bogus_result, &error));
    OA_CHECK(error == "the file could not be read");
}

struct PinnedFile {
    std::string destination;
    std::vector<uint8_t> stored;
    std::vector<uint8_t> plain;
    std::string sha;
    uint16_t flags{};
    uint32_t first{};
    uint32_t last{};
    uint64_t suboffset{};
    uint64_t original{};
    int location{-1};
    std::string after;
    std::string before;
};

std::vector<uint8_t> bytes_of(const uint8_t* data, size_t size) {
    return std::vector<uint8_t>(data, data + size);
}

std::vector<uint8_t> pinned_exe(const std::vector<PinnedFile>& files) {
    std::vector<uint8_t> chunks;
    std::vector<uint32_t> starts;
    for (const PinnedFile& file : files) {
        starts.push_back(static_cast<uint32_t>(chunks.size()));
        append_chunk(chunks, file.stored);
    }
    std::vector<uint8_t> primary;
    for (int blank = 0; blank < 31; ++blank)
        append_u32(primary, 0);
    const auto count = static_cast<uint32_t>(files.size());
    const uint32_t counts[16] = {0, 0, 0, 0, 0, 0, 0, count, count, 0, 0, 0, 0, 0, 0, 0};
    for (uint32_t item : counts)
        append_u32(primary, item);
    append_zeros(primary, 32);
    append_zeros(primary, 28);
    append_u64(primary, 0);
    append_u32(primary, 1);
    append_zeros(primary, 5);
    primary.push_back(4);
    append_zeros(primary, 4);
    append_u64(primary, 0);
    append_zeros(primary, 6);
    for (size_t index = 0; index < files.size(); ++index) {
        const uint32_t location = files[index].location < 0
                                      ? static_cast<uint32_t>(index)
                                      : static_cast<uint32_t>(files[index].location);
        append_file(
            primary, files[index].destination, location, files[index].after, files[index].before
        );
    }
    std::vector<uint8_t> entries;
    for (size_t index = 0; index < files.size(); ++index) {
        const PinnedFile& file = files[index];
        const uint64_t size = file.original == 0 ? file.stored.size() : file.original;
        append_entry(
            entries,
            file.first,
            file.last,
            starts[index],
            file.suboffset,
            size,
            file.stored.size(),
            file.sha,
            file.flags
        );
    }
    const auto ident_at = chunks.size();
    const char version[] = "Inno Setup Setup Data (5.5.0) (u)";
    std::vector<uint8_t> body = std::move(chunks);
    body.insert(body.end(), version, version + sizeof(version) - 1);
    append_zeros(body, 64 - (sizeof(version) - 1));
    const auto header = frame_stored(primary);
    const auto table = frame_stored(entries);
    body.insert(body.end(), header.begin(), header.end());
    body.insert(body.end(), table.begin(), table.end());
    return wrap_body(body, ident_at);
}

PinnedFile
pin(std::string destination,
    std::vector<uint8_t> stored,
    std::vector<uint8_t> plain,
    std::string sha,
    uint16_t flags) {
    PinnedFile file;
    file.destination = std::move(destination);
    file.stored = std::move(stored);
    file.plain = std::move(plain);
    file.sha = std::move(sha);
    file.flags = flags;
    return file;
}

void expect_lines_up(const Scratch& scratch, const char* name, PinnedFile file) {
    const fs::path path = scratch.path / name;
    write_bytes(path, pinned_exe({std::move(file)}));
    Reader reader;
    std::string error;
    OA_CHECK(!reader.open(path, &error));
    OA_CHECK(error == "a file's parts do not line up");
}

void expect_pinned(const Scratch& scratch) {
    const uint8_t hello[] = {'h', 'e', 'l', 'l', 'o', '\n'};
    const uint8_t jmp_stored[] = {0xe9, 0x15, 0x00, 0x00, 0x00, 0xbb};
    const uint8_t jmp_plain[] = {0xe9, 0x10, 0x00, 0x00, 0x00, 0xbb};
    const uint8_t exact_stored[] = {0xe8, 0x15, 0x00, 0x00, 0x00};
    const uint8_t exact_plain[] = {0xe8, 0x10, 0x00, 0x00, 0x00};
    const uint8_t raw[] = {0xe8, 0x15, 0x00, 0x00, 0x00, 0xcc};
    const uint8_t wide_stored[] = {0xe8, 0x05, 0x01, 0x00, 0x00};
    const uint8_t wide_plain[] = {0xe8, 0x00, 0x01, 0x00, 0x00};
    const uint8_t sign_stored[] = {0xe8, 0x00, 0x00, 0x00, 0xff};
    const uint8_t sign_plain[] = {0xe8, 0xfb, 0xff, 0xff, 0x00};
    const uint8_t one[] = {'A'};
    const std::string hello_sha = "f572d396fae9206628714fb2ce00f72e94f2258f";
    std::vector<uint8_t> boundary(65540, 0);
    boundary[65532] = 0xe8;
    boundary[65533] = 0x15;

    std::vector<PinnedFile> files = {
        pin("{bpp}\\nope.txt", bytes_of(hello, sizeof hello), {}, hello_sha, 0),
        pin("{APP}\\cased.txt",
            bytes_of(hello, sizeof hello),
            bytes_of(hello, sizeof hello),
            hello_sha,
            0),
        pin("{app}\\jmp.bin",
            bytes_of(jmp_stored, sizeof jmp_stored),
            bytes_of(jmp_plain, sizeof jmp_plain),
            "0a2eee6cb9a8175605520d21d4c7e788efeeb475",
            0x0010),
        pin("{app}\\exact.bin",
            bytes_of(exact_stored, sizeof exact_stored),
            bytes_of(exact_plain, sizeof exact_plain),
            "3ecfd6a00dd6fb5d91ab1d0c5adbc8b9994a5074",
            0x0010),
        pin("{app}\\raw.bin",
            bytes_of(raw, sizeof raw),
            bytes_of(raw, sizeof raw),
            "7c82ce43c2d999914c7f44e2207f772b4a29e108",
            0),
        pin("{app}\\edge.bin",
            boundary,
            boundary,
            "53b42350fcfb778ec7784e8f949a9753b9d78041",
            0x0010),
        pin("{app}\\wide.bin",
            bytes_of(wide_stored, sizeof wide_stored),
            bytes_of(wide_plain, sizeof wide_plain),
            "7a811c5ed367686c96e52e734a216df454b4ab78",
            0x0010),
        pin("{app}\\one.bin",
            bytes_of(one, sizeof one),
            bytes_of(one, sizeof one),
            "6dcd4ce23d88e2ee9568ba546c007c63d9131c1b",
            0),
        pin("{app}\\sign.bin",
            bytes_of(sign_stored, sizeof sign_stored),
            bytes_of(sign_plain, sizeof sign_plain),
            "ceb125550c3785203929a40f47056bf3187373af",
            0x0010),
    };
    PinnedFile cap = pin("{app}\\cap.txt", bytes_of(hello, sizeof hello), {}, hello_sha, 0);
    cap.original = uint64_t{256} << 20;
    files.push_back(std::move(cap));
    const fs::path path = scratch.path / "pinned.exe";
    write_bytes(path, pinned_exe(files));
    Reader reader;
    std::string error;
    OA_CHECK(reader.open(path, &error));
    OA_CHECK(error.empty());
    std::vector<File> listed;
    OA_CHECK(reader.list(listed, &error));
    OA_CHECK(find_file(listed, "cased.txt") != nullptr);
    OA_CHECK(find_file(listed, "nope.txt") == nullptr);
    OA_CHECK(find_file(listed, "cap.txt") != nullptr);
    for (const PinnedFile& file : files) {
        const auto slash = file.destination.rfind('\\');
        const std::string_view name = std::string_view(file.destination).substr(slash + 1);
        if (name == "nope.txt" || name == "cap.txt")
            continue;
        expect_one(
            reader,
            name,
            std::string_view(reinterpret_cast<const char*>(file.plain.data()), file.plain.size()),
            0
        );
    }

    PinnedFile split = pin("{app}\\split.txt", bytes_of(hello, sizeof hello), {}, hello_sha, 0);
    split.last = 1;
    expect_lines_up(scratch, "split.exe", std::move(split));

    PinnedFile overflow = pin("{app}\\wide.txt", bytes_of(hello, sizeof hello), {}, hello_sha, 0);
    overflow.suboffset = 100;
    overflow.original = uint64_t{256} << 20;
    expect_lines_up(scratch, "overflow.exe", std::move(overflow));

    PinnedFile past = pin("{app}\\past.txt", bytes_of(hello, sizeof hello), {}, hello_sha, 0);
    past.location = 1;
    expect_lines_up(scratch, "past.exe", std::move(past));

    const uint8_t zlib_hi[] = {0x78, 0x9c, 0xcb, 0xc8, 0xe4, 0x02, 0x00, 0x02, 0x17, 0x00, 0xdc};
    PinnedFile wrapped =
        pin("{app}\\wrapped.txt",
            bytes_of(zlib_hi, sizeof zlib_hi),
            {},
            "b779ee76a9ffdfb02bfefae78061f789376c32d9",
            0);
    wrapped.before = "before_install('00000000000000000000000000000000', 'wrapped.txt', 1)";
    wrapped.after = "after_install('00000000000000000000000000000000', 11, 4)";
    const fs::path wrapped_path = scratch.path / "wrapped.exe";
    write_bytes(wrapped_path, pinned_exe({wrapped}));
    Reader wrapped_reader;
    error.clear();
    OA_CHECK(wrapped_reader.open(wrapped_path, &error));
    OA_CHECK(error.empty());
    Collected wrapped_got;
    ReadRequest wrapped_read;
    wrapped_read.name = "wrapped.txt";
    wrapped_read.write = collect;
    wrapped_read.context = &wrapped_got;
    ReadResult wrapped_result;
    OA_CHECK(!wrapped_reader.read(wrapped_read, wrapped_result, &error));
    OA_CHECK(error == "the file could not be read");
    OA_CHECK(wrapped_got.bytes.empty());
}

} // namespace

int main() {
    const Scratch scratch;
    const std::vector<uint8_t> good = assemble();
    const fs::path path = scratch.path / "setup.bin";
    write_bytes(path, good);
    expect_good(path);
    expect_bad(scratch, good);
    expect_550(scratch);
    expect_pinned(scratch);
    return oa::test::check_exit_status();
}
