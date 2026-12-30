// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choose a GOG offline installer, then copy through Game files.
// With --data, check the published installer against the reference install.
#include "oa/app/game_files/content_copy.hpp"
#include "oa/app/game_files/kingdoms_screen.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/system.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/pe_image.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <optional>
#include <span>
#include <unordered_map>
#include <zlib.h>

namespace {

using namespace oa::app;
using namespace oa::app::game_files;
namespace view = oa::ui::game_files;
namespace sha256 = oa::base::sha256;
using Bytes = std::vector<uint8_t>;

constexpr std::string_view archive{"HAPI\0\0\2\0", 8};
constexpr std::string_view archive_version_one{"HAPI\0\0\1\0", 8};
constexpr oa::platform::HashedFile small_module{
    "", 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
};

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

void append_u32(Bytes& out, uint32_t value) {
    uint8_t bytes[4];
    store_u32(bytes, value);
    out.insert(out.end(), bytes, bytes + 4);
}

void append_u64(Bytes& out, uint64_t value) {
    for (int shift = 0; shift < 8; ++shift)
        out.push_back(static_cast<uint8_t>(value >> (shift * 8)));
}

void append_zeros(Bytes& out, size_t count) {
    out.insert(out.end(), count, 0);
}

void append_blob(Bytes& out, std::span<const uint8_t> raw) {
    append_u32(out, static_cast<uint32_t>(raw.size()));
    out.insert(out.end(), raw.begin(), raw.end());
}

void append_utf16(Bytes& out, std::string_view text) {
    Bytes raw;
    raw.reserve(text.size() * 2);
    for (unsigned char byte : text) {
        raw.push_back(byte);
        raw.push_back(0);
    }
    append_blob(out, raw);
}

void append_sha(Bytes& out, std::string_view hex) {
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

Bytes frame_stored(const Bytes& payload) {
    Bytes blob;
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
    Bytes framed;
    append_u32(framed, checksum(head, 5));
    framed.insert(framed.end(), head, head + 5);
    framed.insert(framed.end(), blob.begin(), blob.end());
    return framed;
}

void append_chunk(Bytes& out, std::span<const uint8_t> payload) {
    const uint8_t magic[4] = {'z', 'l', 'b', 0x1a};
    out.insert(out.end(), magic, magic + 4);
    out.insert(out.end(), payload.begin(), payload.end());
}

void append_file(Bytes& out, std::string_view destination, uint32_t location) {
    append_u32(out, 0);
    append_utf16(out, destination);
    for (int blank = 0; blank < 8; ++blank)
        append_u32(out, 0);
    append_zeros(out, 20);
    append_u32(out, location);
    append_u32(out, 0);
    append_u64(out, 0);
    out.push_back(0);
    out.push_back(0);
    append_zeros(out, 4);
    out.push_back(0);
}

void append_data(Bytes& out, uint32_t start, uint64_t size, std::string_view sha) {
    append_u32(out, 0);
    append_u32(out, 0);
    append_u32(out, start);
    append_u64(out, 0);
    append_u64(out, size);
    append_u64(out, size);
    append_sha(out, sha);
    append_u64(out, 0);
    append_u32(out, 0);
    append_u32(out, 0);
    out.push_back(0);
    out.push_back(0);
}

Bytes wrap_body(const Bytes& body, uint64_t ident) {
    oa::test::pe_image::Resource resource;
    resource.type_id = 10;
    resource.id = 11111;
    resource.language = 0;
    resource.data.assign(44, 0);
    oa::test::pe_image::Image image = oa::test::pe_image::build({resource});
    const uint64_t data_offset = image.bytes.size();
    image.bytes.insert(image.bytes.end(), body.begin(), body.end());
    const uint64_t header = data_offset + ident;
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

/// A 5.5.0 installer with the files Game files keeps, plus a library, a module
/// and a temporary file. `module_text` is the module's bytes. `data_bytes` is
/// the archive named data.hpi. `plague_bytes` is both Iron Plague archives.
Bytes setup_exe(
    std::string_view module_text,
    std::string_view data_bytes = archive,
    std::string_view data_sha = "c259045df59f0cafdabb6ae4f20d3b7047b9a397",
    std::string_view plague_bytes = archive,
    std::string_view plague_sha = "c259045df59f0cafdabb6ae4f20d3b7047b9a397",
    std::string_view module_path = "{app}\\module.icd"
) {
    struct Piece {
        std::string_view destination;
        std::string_view bytes;
        std::string_view sha;
    };

    const Piece pieces[] = {
        {"{app}\\data.hpi", archive, "c259045df59f0cafdabb6ae4f20d3b7047b9a397"},
        {"{app}\\maps.hpi", archive, "c259045df59f0cafdabb6ae4f20d3b7047b9a397"},
        {"{app}\\IPData.hpi", archive, "c259045df59f0cafdabb6ae4f20d3b7047b9a397"},
        {"{app}\\IPMissions.hpi", archive, "c259045df59f0cafdabb6ae4f20d3b7047b9a397"},
        {"{app}\\Movies\\intro.bik", "movie", "94b19a105fce9aa5d2e3270cc428e808538ef548"},
        {module_path, module_text, ""},
        {"{app}\\launch.dll", "zz", "d7dacae2c968388960bf8970080a980ed5c5dcb7"},
    };
    const std::string_view module_sha = module_text == "abc"
                                            ? "a9993e364706816aba3e25717850c26c9cd0d89d"
                                            : "cb4cc28df0fdbe0ecf9d9662e294b118092a5735";
    const auto bytes_of = [&](size_t index) -> std::string_view {
        const std::string_view destination = pieces[index].destination;
        if (index == 5)
            return module_text;
        if (index == 0)
            return data_bytes;
        if (destination == "{app}\\IPData.hpi" || destination == "{app}\\IPMissions.hpi")
            return plague_bytes;
        return pieces[index].bytes;
    };
    const auto sha_of = [&](size_t index) -> std::string_view {
        const std::string_view destination = pieces[index].destination;
        if (index == 5)
            return module_sha;
        if (index == 0)
            return data_sha;
        if (destination == "{app}\\IPData.hpi" || destination == "{app}\\IPMissions.hpi")
            return plague_sha;
        return pieces[index].sha;
    };
    Bytes chunks;
    uint32_t starts[7]{};
    for (size_t index = 0; index < 7; ++index) {
        starts[index] = static_cast<uint32_t>(chunks.size());
        const std::string_view bytes = bytes_of(index);
        append_chunk(
            chunks,
            std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size())
        );
    }
    Bytes primary;
    for (int blank = 0; blank < 31; ++blank)
        append_u32(primary, 0);
    const uint32_t counts[16] = {0, 0, 0, 0, 0, 0, 0, 8, 7, 0, 0, 0, 0, 0, 0, 0};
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
    for (size_t index = 0; index < 7; ++index)
        append_file(primary, pieces[index].destination, static_cast<uint32_t>(index));
    append_file(primary, "{tmp}\\note.txt", 0xffffffffu);
    Bytes entries;
    for (size_t index = 0; index < 7; ++index)
        append_data(entries, starts[index], bytes_of(index).size(), sha_of(index));
    const auto ident_at = chunks.size();
    const char version[] = "Inno Setup Setup Data (5.5.0) (u)";
    Bytes body = std::move(chunks);
    body.insert(body.end(), version, version + sizeof(version) - 1);
    append_zeros(body, 64 - (sizeof(version) - 1));
    const auto header = frame_stored(primary);
    const auto table = frame_stored(entries);
    body.insert(body.end(), header.begin(), header.end());
    body.insert(body.end(), table.begin(), table.end());
    return wrap_body(body, ident_at);
}

/// One stored file, long enough that reading it takes more than one write.
Bytes one_stored(std::string_view destination, const Bytes& payload, std::string_view sha) {
    Bytes chunks;
    append_chunk(chunks, payload);
    Bytes primary;
    for (int blank = 0; blank < 31; ++blank)
        append_u32(primary, 0);
    const uint32_t counts[16] = {0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0};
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
    append_file(primary, destination, 0);
    Bytes entries;
    append_data(entries, 0, payload.size(), sha);
    const auto ident_at = chunks.size();
    const char version[] = "Inno Setup Setup Data (5.5.0) (u)";
    Bytes body = std::move(chunks);
    body.insert(body.end(), version, version + sizeof(version) - 1);
    append_zeros(body, 64 - (sizeof(version) - 1));
    const auto header = frame_stored(primary);
    const auto table = frame_stored(entries);
    body.insert(body.end(), header.begin(), header.end());
    body.insert(body.end(), table.begin(), table.end());
    return wrap_body(body, ident_at);
}

void write_bytes(const fs::path& path, std::span<const uint8_t> bytes) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    OA_CHECK(file.good());
    file.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
}

void copy_screen(
    const fs::path& source,
    const fs::path& player,
    const oa::platform::HashedFile& module,
    bool movies
) {
    const auto destination = kingdoms_copy_folder(player);
    view::Model model;
    LocatedInstall selected;
    KingdomsScreen screen(model, &selected, destination, {}, kingdoms_demo, module);
    OA_CHECK(screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(
        screen.picked(FolderPick::chosen, source, {}, PickKind::demo_installer).command ==
        view::Command::none
    );
    // The Windows installer is opened on this thread, and the screen keeps that file.
    OA_CHECK(!screen.busy());
    OA_CHECK(!model.demo && model.source_checked && screen.held() == 1);
    OA_CHECK(model.step == view::Step::ready_to_copy && model.parts.size() == 7);
    if (model.parts.size() != 7) {
        std::fprintf(stderr, "open: %s\n", model.detail.c_str());
        return;
    }
    if (module.size_bytes == small_module.size_bytes) {
        OA_CHECK(model.parts[0].bytes == 16 && model.parts[0].count == 2);
        OA_CHECK(model.parts[1].bytes == 16 && model.parts[3].bytes == 5);
        OA_CHECK(model.copy_bytes == 37);
    }
    model.parts[3].on = movies;
    OA_CHECK(screen.handle({view::Command::start_copy}).command == view::Command::none);
    OA_CHECK(screen.busy() && model.step == view::Step::copying);
    if (!screen.busy() || model.step != view::Step::copying)
        return;
    const auto limit = std::chrono::steady_clock::now() + std::chrono::minutes(25);
    while (screen.busy() && !screen.poll() && std::chrono::steady_clock::now() < limit)
        oa::base::threads::sleep_ms(1);
    if (model.step != view::Step::ready_to_play)
        std::fprintf(stderr, "copy: %s\n", model.detail.c_str());
    OA_CHECK(model.step == view::Step::ready_to_play && screen.held() == 0);
    OA_CHECK(selected.folder == destination && selected.game_id == "kingdoms");
}

std::string folded(std::string_view text) {
    std::string out(text);
    for (char& byte : out) {
        if (byte >= 'A' && byte <= 'Z')
            byte = static_cast<char>(byte - 'A' + 'a');
    }
    return out;
}

sha256::Digest hash_path(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    OA_CHECK(input.good());
    sha256::Hasher hasher;
    std::array<uint8_t, 64 * 1024> buffer{};
    while (input) {
        input.read(
            reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size())
        );
        const auto got = input.gcount();
        if (got > 0) {
            sha256::update(
                hasher, std::span<const uint8_t>(buffer.data(), static_cast<size_t>(got))
            );
        }
    }
    return sha256::finish(hasher);
}

void published(const fs::path& installer, const fs::path& root) {
    const auto game = oa::platform::environment_value("OA_KINGDOMS_GAME_DIR");
    if (!game || game->empty())
        oa::test::skip_test("the Kingdoms reference", "OA_KINGDOMS_GAME_DIR is not set");
    const fs::path reference = path_from_utf8(*game);
    copy_screen(installer, root / "published", kingdoms_mac_module, true);
    const auto destination = kingdoms_copy_folder(root / "published");
    OA_CHECK(oa::inspect_kingdoms_install(destination).present);
    OA_CHECK(oa::inspect_kingdoms_install(destination).iron_plague);
    std::unordered_map<std::string, fs::path> by_name;
    for (const auto& entry : fs::recursive_directory_iterator(reference)) {
        if (!entry.is_regular_file())
            continue;
        const auto relative = path_to_generic_utf8(entry.path().lexically_relative(reference));
        const auto key = folded(relative);
        by_name.emplace(key, entry.path());
        const auto slash = key.rfind('/');
        const auto name_at = slash == std::string::npos ? 0 : slash + 1;
        if (name_at < key.size() && key[name_at] == ' ') {
            std::string alias = key;
            alias.erase(name_at, 1);
            by_name.emplace(alias, entry.path());
        }
    }
    constexpr std::array<std::string_view, 13> required{
        "data.hpi",
        "maps.hpi",
        "terrain.hpi",
        "english.hpi",
        "missions.hpi",
        "sections.hpi",
        "ipdata.hpi",
        "ipenglish.hpi",
        "ipmissions.hpi",
        "ipsections.hpi",
        "movies/credits.bik",
        "movies/intro.bik",
        "movies/victory.bik",
    };
    std::array<bool, required.size()> saw{};
    int compared = 0;
    for (const auto& entry : fs::recursive_directory_iterator(destination)) {
        if (!entry.is_regular_file())
            continue;
        const auto relative = path_to_generic_utf8(entry.path().lexically_relative(destination));
        const auto key = folded(relative);
        const auto found = by_name.find(key);
        if (found == by_name.end())
            continue;
        const auto copied = hash_path(entry.path());
        const auto original = hash_path(found->second);
        if (copied != original)
            std::fprintf(stderr, "differs: %s\n", relative.c_str());
        OA_CHECK(copied == original);
        ++compared;
        for (size_t index = 0; index < required.size(); ++index) {
            if (key == required[index])
                saw[index] = true;
        }
    }
    for (bool present : saw)
        OA_CHECK(present);
    OA_CHECK(compared >= static_cast<int>(required.size()));
    std::printf("Kingdoms installer matched %d reference files\n", compared);
}

void synthetic(const fs::path& root) {
    const auto exe = root / "setup.exe";
    write_bytes(exe, setup_exe("abc"));
    KingdomsReport report;
    std::string error;
    auto opened = open_kingdoms_windows_source(exe, small_module, report, error);
    OA_CHECK(opened && report.runtime_accepts && report.module_in_folder);
    OA_CHECK(report.parts[0].present && report.parts[1].present && report.parts[3].present);
    OA_CHECK(opened && opened->disk_root().empty());
    opened.reset();
    // The setup names it an installer from its list, before its module is read.
    KingdomsReport named;
    OA_CHECK(describe_kingdoms_place(exe, named) == KingdomsPlace::installer);
    OA_CHECK(named.parts[0].present && named.parts[1].present && named.parts[3].present);
    OA_CHECK(!open_kingdoms_place(exe, KingdomsPlace::installer, error));
    OA_CHECK(error == "This is not the recognised GOG release of Kingdoms.");
    OA_CHECK(open_kingdoms_place(exe, KingdomsPlace::installer, error, small_module) != nullptr);
    copy_screen(exe, root / "copied", small_module, true);
    const auto destination = kingdoms_copy_folder(root / "copied");
    OA_CHECK(oa::inspect_kingdoms_install(destination).present);
    OA_CHECK(oa::inspect_kingdoms_install(destination).iron_plague);
    OA_CHECK(!kingdoms_presence(destination).module_in_folder);
    OA_CHECK(!fs::exists(destination / "launch.dll"));
    OA_CHECK(!fs::exists(destination / "note.txt"));
    OA_CHECK(!fs::exists(destination / "module.icd"));
    std::string movie;
    std::ifstream(destination / "Movies" / "intro.bik") >> movie;
    OA_CHECK(movie == "movie");
    copy_screen(exe, root / "quiet", small_module, false);
    OA_CHECK(!fs::exists(kingdoms_copy_folder(root / "quiet") / "Movies"));

    write_bytes(exe, setup_exe("abd"));
    opened = open_kingdoms_windows_source(exe, small_module, report, error);
    OA_CHECK(!opened);
    OA_CHECK(error == "This is not the recognised GOG release of Kingdoms.");

    write_bytes(
        exe,
        setup_exe(
            "abc",
            archive,
            "c259045df59f0cafdabb6ae4f20d3b7047b9a397",
            archive,
            "c259045df59f0cafdabb6ae4f20d3b7047b9a397",
            "{app}\\Sub\\module.icd"
        )
    );
    opened = open_kingdoms_windows_source(exe, small_module, report, error);
    OA_CHECK(!opened);
    OA_CHECK(error == "This is not the recognised GOG release of Kingdoms.");

    const auto bad = root / "bad.exe";
    write_bytes(bad, Bytes{'n', 'o', 't', 'a'});
    view::Model model;
    LocatedInstall selected;
    KingdomsScreen screen(model, &selected, root / "refused", {}, kingdoms_demo, small_module);
    OA_CHECK(screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(
        screen.picked(FolderPick::chosen, bad, {}, PickKind::demo_installer).command ==
        view::Command::none
    );
    OA_CHECK(model.step == view::Step::problem);
    OA_CHECK(model.problem == view::Problem::not_demo_installer);

    write_bytes(exe, setup_exe("abc"));
    WindowsInstallerSource listed(
        exe, oa::data::content_bundles::bundles(), InstallerCheck{.known_hash = false}
    );
    std::array<uint8_t, 8> prefix{};
    std::string prefix_error;
    OA_CHECK(!listed.read_prefix("missing.txt", prefix, &prefix_error));
    OA_CHECK(prefix_error == "the file could not be found");

    Bytes wide(65537, static_cast<uint8_t>('q'));
    const auto wide_path = root / "wide.exe";
    write_bytes(
        wide_path, one_stored("{app}\\wide.bin", wide, "5193641e46047a171fbbf12f6c0ef1ef015ef6f2")
    );
    WindowsInstallerSource wide_source(
        wide_path, oa::data::content_bundles::bundles(), InstallerCheck{.known_hash = false}
    );
    Bytes filled(wide.size());
    prefix_error.clear();
    OA_CHECK(wide_source.read_prefix("wide.bin", std::span<uint8_t>(filled), &prefix_error));
    OA_CHECK(prefix_error.empty());
    OA_CHECK(filled == wide);

    write_bytes(
        exe, setup_exe("abc", archive_version_one, "0ec5783884d84899a0b4f22d761288fe60500450")
    );
    opened = open_kingdoms_windows_source(exe, small_module, report, error);
    OA_CHECK(!opened);
    OA_CHECK(error == "Kingdoms needs a readable data.hpi.");

    write_bytes(
        exe,
        setup_exe(
            "abc",
            archive,
            "c259045df59f0cafdabb6ae4f20d3b7047b9a397",
            archive_version_one,
            "0ec5783884d84899a0b4f22d761288fe60500450"
        )
    );
    opened = open_kingdoms_windows_source(exe, small_module, report, error);
    OA_CHECK(opened && error.empty());
    OA_CHECK(report.runtime_accepts);
    OA_CHECK(!report.parts[static_cast<std::size_t>(KingdomsPart::iron_plague)].present);

    const auto played = root / "played";
    fs::create_directories(played);
    write_bytes(
        played / "data.hpi",
        std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(archive.data()), archive.size())
    );
    view::Model folder_model;
    LocatedInstall folder_selected;
    KingdomsScreen folder_screen(
        folder_model, &folder_selected, root / "played-copy", {}, kingdoms_demo, small_module
    );
    OA_CHECK(folder_screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(
        folder_screen.picked(FolderPick::chosen, played, {}, PickKind::game_folder).command ==
        view::Command::play
    );
    OA_CHECK(folder_selected.game_id == "kingdoms");

    const auto demo_file = root / "demo.exe";
    write_bytes(demo_file, Bytes{0});
    fs::resize_file(demo_file, static_cast<uintmax_t>(kingdoms_demo.installer_size));
    view::Model demo_model;
    LocatedInstall demo_selected;
    KingdomsScreen demo_screen(
        demo_model, &demo_selected, root / "demo-copy", {}, kingdoms_demo, small_module
    );
    OA_CHECK(demo_screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(
        demo_screen.picked(FolderPick::chosen, demo_file, {}, PickKind::demo_installer).command ==
        view::Command::none
    );
    OA_CHECK(demo_model.demo);
    OA_CHECK(demo_model.step == view::Step::ready_to_copy);

    view::Model plain_model;
    LocatedInstall plain_selected;
    KingdomsScreen plain_screen(
        plain_model, &plain_selected, root / "plain-copy", {}, kingdoms_demo, small_module
    );
    OA_CHECK(plain_screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(
        plain_screen.picked(FolderPick::chosen, demo_file, {}, PickKind::game_folder).command ==
        view::Command::none
    );
    OA_CHECK(!plain_model.demo);
    OA_CHECK(plain_model.step == view::Step::problem);
    OA_CHECK(plain_model.problem == view::Problem::cannot_play);

    const auto unknown = root / "unknown.exe";
    write_bytes(unknown, Bytes{'n', 'o'});
    WindowsInstallerSource rejected(unknown, oa::data::content_bundles::bundles());
    std::string recognised;
    OA_CHECK(!rejected.open(&recognised));
    OA_CHECK(recognised == "This installer is not recognised.");

    uint64_t windows_size = 0;
    for (const auto& installer : oa::data::content_bundles::installers()) {
        if (installer.kind == oa::data::content_bundles::InstallerKind::windows)
            windows_size = installer.size;
    }
    OA_CHECK(windows_size > 0);
    const auto sized = root / "sized.exe";
    write_bytes(sized, Bytes{0});
    fs::resize_file(sized, static_cast<uintmax_t>(windows_size));
    WindowsInstallerSource mismatch(sized, oa::data::content_bundles::bundles());
    recognised.clear();
    OA_CHECK(!mismatch.open(&recognised));
    OA_CHECK(recognised == "This installer is not recognised.");
}

std::optional<std::string> offline_package() {
    if (const auto set = oa::platform::environment_value("OA_KINGDOMS_INSTALLER");
        set && !set->empty())
        return *set;
    // Without OA_KINGDOMS_INSTALLER the data run skips.
    return std::nullopt;
}

} // namespace

int main(int argc, char** argv) {
    const auto installer = offline_package();
    const bool data = oa::test::game_data_requested(argc, argv);
    if (data && !installer)
        oa::test::skip_test("the Kingdoms offline installer", "OA_KINGDOMS_INSTALLER is not set");
    OA_CHECK(kingdoms_source_accepted(KingdomsSourceKind::offline_installer));
    OA_CHECK(
        kingdoms_mac_module.sha256_hex ==
        "1144a394889811ae6d113f8fe470dac5de0b0a7aae3c9ee063f74b8d20b730db"
    );
    const auto root = oa::test::make_scratch_directory("kingdoms-installer");
    if (data)
        published(path_from_utf8(*installer), root);
    else
        synthetic(root);
    fs::remove_all(root);
    return oa::test::check_exit_status();
}
