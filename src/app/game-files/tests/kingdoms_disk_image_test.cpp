// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choose a GOG application or a disk image built here, then copy through Game files.
// With --data, check the published image and the game folder it supplies.
#include "oa/app/game_files/kingdoms_screen.hpp"
#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/json.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <span>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>

#if !defined(_WIN32)
#include <unistd.h>
#endif

namespace {

using namespace oa::app;
using namespace oa::app::game_files;
namespace view = oa::ui::game_files;
using Bytes = std::vector<uint8_t>;
constexpr std::string_view archive{"HAPI\0\0\2\0", 8};
constexpr oa::platform::HashedFile small_module{
    "", 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
};
constexpr auto application = "Total Annihilation Kingdoms.app";
constexpr auto game = "Total Annihilation Kingdoms";

void put(Bytes& bytes, size_t offset, uint64_t value, size_t width = 4) {
    while (width) {
        bytes.at(offset + --width) = static_cast<uint8_t>(value);
        value >>= 8;
    }
}

// A single HFS+ catalogue leaf, with one allocation block per data fork.
struct Volume {
    static constexpr uint32_t block = 512;
    static constexpr uint32_t blocks = 64;
    static constexpr uint32_t node = 8192;
    static constexpr uint32_t catalog = 4 * block;
    static constexpr uint32_t leaf = catalog + node;
    Bytes disk = Bytes(blocks * block);
    uint32_t next_block = (leaf + node) / block;
    size_t cursor = leaf + 14;
    size_t offsets = leaf + node;
    uint32_t count{};

    void fork_at(size_t at, size_t length, uint32_t first, uint32_t size) {
        put(disk, at, length, 8);
        put(disk, at + 12, size);
        put(disk, at + 16, first);
        put(disk, at + 20, size);
    }

    void entry(
        uint32_t id,
        uint32_t parent,
        std::string_view name,
        std::string_view contents = {},
        bool link = false
    ) {
        offsets -= 2;
        put(disk, offsets, cursor - leaf, 2);
        ++count;
        put(disk, cursor, 6 + name.size() * 2, 2);
        put(disk, cursor + 2, parent);
        put(disk, cursor + 6, name.size(), 2);
        cursor += 8;
        for (char c : name) {
            put(disk, cursor, static_cast<uint8_t>(c), 2);
            cursor += 2;
        }
        put(disk, cursor + 8, id);
        if (contents.empty()) {
            put(disk, cursor, 1, 2);
            cursor += 88;
        } else {
            put(disk, cursor, 2, 2);
            if (link)
                put(disk, cursor + 42, 0120000, 2);
            fork_at(cursor + 88, contents.size(), next_block, 1);
            std::copy(contents.begin(), contents.end(), disk.begin() + block * next_block);
            ++next_block;
            cursor += 248;
        }
    }

    void write(const fs::path& file) {
        OA_CHECK(cursor < offsets - 2);
        put(disk, offsets - 2, cursor - leaf, 2);
        put(disk, leaf + 8, 0xff, 1);
        put(disk, leaf + 10, count, 2);
        put(disk, catalog + 8, 1, 1);
        put(disk, catalog + 14, 1, 2);
        put(disk, catalog + 16, 1);
        put(disk, catalog + 20, count);
        put(disk, catalog + 24, 1);
        put(disk, catalog + 28, 1);
        put(disk, catalog + 32, node, 2);
        put(disk, catalog + 36, 2);
        put(disk, catalog + 52, 6);
        constexpr size_t header = 1024;
        put(disk, header, 0x482b, 2);
        put(disk, header + 2, 4, 2);
        put(disk, header + 40, block);
        put(disk, header + 44, blocks);
        fork_at(header + 272, node * 2, catalog / block, node * 2 / block);

        // One raw UDIF run covering the whole disk.
        Bytes table(204 + 40);
        put(table, 0, 0x6d697368);
        put(table, 4, 1);
        put(table, 16, blocks, 8);
        put(table, 200, 1);
        put(table, 204, 1);
        put(table, 220, blocks, 8);
        put(table, 236, disk.size(), 8);
        const auto xml = "<plist><dict><key>blkx</key><array><dict><key>Data</key><data>" +
                         oa::formats::json::base64_text(table) +
                         "</data></dict></array></dict></plist>";
        Bytes trailer(block);
        put(trailer, 0, 0x6b6f6c79);
        put(trailer, 4, 4);
        put(trailer, 8, block);
        put(trailer, 56, 1);
        put(trailer, 60, 1);
        put(trailer, 216, disk.size(), 8);
        put(trailer, 224, xml.size(), 8);
        put(trailer, 492, blocks, 8);
        std::ofstream output(file, std::ios::binary);
        output.write(reinterpret_cast<const char*>(disk.data()), disk.size());
        output << xml;
        output.write(reinterpret_cast<const char*>(trailer.data()), trailer.size());
        OA_CHECK(output.good());
    }
};

void image(
    const fs::path& path,
    std::string_view drive = "drive_c",
    std::string_view data = archive,
    std::string_view module = "abc",
    bool expansion_missions = true,
    std::string_view stray_name = {},
    std::string_view stray_bytes = {}
) {
    Volume v;
    v.entry(2, 1, "Volume");
    v.entry(16, 2, application);
    v.entry(17, 2, "data.hpi", archive);
    v.entry(18, 2, "outside.txt", "ignored");
    v.entry(19, 16, "Contents");
    v.entry(20, 19, "Resources");
    v.entry(21, 20, "game");
    v.entry(22, 21, application);
    v.entry(23, 22, "Contents");
    v.entry(24, 23, "Resources");
    v.entry(25, 24, drive);
    v.entry(26, 25, "Program Files");
    v.entry(27, 26, "GOG.com");
    v.entry(28, 27, game);
    v.entry(29, 28, "data.hpi", data);
    v.entry(30, 28, "maps.hpi", archive);
    v.entry(31, 28, "module.icd", module);
    v.entry(32, 28, "other.icd", "xyz");
    v.entry(33, 28, "Movies");
    v.entry(34, 28, "IPData.hpi", archive);
    if (expansion_missions)
        v.entry(35, 28, "IPMissions.hpi", archive);
    v.entry(36, 28, "launch.exe", "unused");
    v.entry(37, 28, "SavedGames", "elsewhere", true);
    v.entry(38, 28, "../escaped", "ignored");
    v.entry(39, 33, "intro.bik", "movie");
    if (!stray_name.empty())
        v.entry(40, 28, stray_name, stray_bytes);
    v.write(path);
}

fs::path wrapper(const fs::path& app) {
    const auto resources = app / "Contents/Resources";
    const auto folder = resources / "game" / application /
                        "Contents/Resources/drive_c/Program Files/GOG.com" / game;
    fs::create_directories(folder / "Movies");
    std::ofstream(resources / ".goggame-1207658912.info") << R"({"gameId":"1207658912"})";
    for (auto name : {"data.hpi", "maps.hpi", "IPData.hpi", "IPMissions.hpi"})
        std::ofstream(folder / name, std::ios::binary) << archive;
    std::ofstream(folder / "module.icd") << "abc";
    std::ofstream(folder / "Movies/intro.bik") << "movie";
    return folder;
}

void wait_screen(KingdomsScreen& screen) {
    const auto limit = std::chrono::steady_clock::now() + std::chrono::minutes(25);
    while (screen.busy() && std::chrono::steady_clock::now() < limit) {
        if (screen.poll())
            return;
        oa::base::threads::sleep_ms(1);
    }
}

std::string hex_of(std::span<const uint8_t> bytes) {
    const auto hex = oa::base::sha256::to_hex(oa::base::sha256::digest_of(bytes));
    return {hex.begin(), hex.end()};
}

/// Writes `size` bytes of `fill` and returns their SHA-256. `size` is the published length of a
/// release file; the opener still takes that length from the release record.
std::string write_filled(const fs::path& path, std::size_t size, uint8_t fill) {
    const std::vector<uint8_t> bytes(size, fill);
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    OA_CHECK(out.good());
    return hex_of(bytes);
}

/// Tells whether the screen draws a line of text.
bool shows(const view::Model& model, std::string_view line) {
    const auto laid = view::lay_out(model, {1440, 1000}, {});
    return std::ranges::any_of(laid.list.items, [&](const auto& item) {
        return std::ranges::find(item.lines, line) != item.lines.end();
    });
}

void copy(const fs::path& source, const fs::path& player, bool real, bool movies) {
    const auto destination = kingdoms_copy_folder(player);
    view::Model model;
    LocatedInstall selected;
    KingdomsScreen screen(
        model, &selected, destination, {}, kingdoms_demo, real ? kingdoms_mac_module : small_module
    );
    OA_CHECK(screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(
        screen.picked(FolderPick::chosen, source, {}, PickKind::demo_installer).command ==
        view::Command::none
    );
    OA_CHECK(model.step == view::Step::looking && screen.busy());
    // The name is published when the package is picked. The copy offer sets it again later.
    OA_CHECK(model.location == oa::platform::path_to_utf8(source.filename()));
    // A disk image or an application is not called a folder.
    OA_CHECK(shows(model, "Looking at the file") && !shows(model, "Looking at the folder"));
    wait_screen(screen);
    OA_CHECK(!screen.busy());
    if (screen.busy())
        return;
    OA_CHECK(!model.demo && model.source_checked && screen.held() == 1);
    OA_CHECK(model.step == view::Step::ready_to_copy && model.parts.size() == 7);
    if (model.parts.size() != 7) {
        std::fprintf(stderr, "open: %s\n", model.detail.c_str());
        return;
    }
    OA_CHECK(model.parts[1].on && model.parts[3].has_switch);
    if (!real) {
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
    OA_CHECK(!screen.busy());
    OA_CHECK(selected.folder == destination && selected.game_id == "kingdoms");
    OA_CHECK(selected.where == (real ? "GOG macOS" : ""));
    const auto install = oa::inspect_kingdoms_install(destination);
    OA_CHECK(install.present && install.iron_plague);
    OA_CHECK(kingdoms_presence(destination).runtime_accepts);
    OA_CHECK(fs::exists(destination / "maps.hpi"));
    OA_CHECK(fs::exists(destination / "Movies") == movies);
    OA_CHECK(!kingdoms_presence(destination).module_in_folder);
    for (auto name : {"outside.txt", "launch.exe", "SavedGames", "Contents", "../escaped"})
        OA_CHECK(!fs::exists(destination / name));
    if (real && install.present) {
        std::printf(
            "Kingdoms folder accepted, source module SHA-256 %s\n",
            std::string(kingdoms_mac_module.sha256_hex).c_str()
        );
        OA_CHECK(fs::file_size(destination / "data.hpi") == 51735874);
        OA_CHECK(fs::file_size(destination / "maps.hpi") == 3329064);
    } else if (!real) {
        OA_CHECK(model.uses_bytes == (movies ? 37 : 32));
        if (movies) {
            std::string text;
            std::ifstream(destination / "Movies/intro.bik") >> text;
            OA_CHECK(text == "movie");
        }
    }
}

void refused(const fs::path& source, const oa::platform::HashedFile& module) {
    view::Model model;
    LocatedInstall selected;
    KingdomsScreen screen(
        model, &selected, source.parent_path() / "refused", {}, kingdoms_demo, module
    );
    OA_CHECK(screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(
        screen.picked(FolderPick::chosen, source, {}, PickKind::demo_installer).command ==
        view::Command::none
    );
    wait_screen(screen);
    OA_CHECK(model.step == view::Step::problem && model.problem == view::Problem::cannot_play);
    OA_CHECK(!model.detail.empty() && !screen.held() && selected.folder.empty());
    OA_CHECK(screen.handle({view::Command::retry}).command == view::Command::pick_installer);
}

void change_source(const fs::path& root, const fs::path& disk, const fs::path& folder) {
    view::Model model;
    LocatedInstall selected;
    const auto destination = kingdoms_copy_folder(root / "changed");
    KingdomsScreen screen(model, &selected, destination, {}, kingdoms_demo, small_module);
    OA_CHECK(screen.open([] { return std::vector<LocatedInstall>{}; }));
    const auto first = view::lay_out(model, {1440, 1000}, {});
    OA_CHECK(std::any_of(first.list.items.begin(), first.list.items.end(), [](const auto& item) {
        return std::find(item.lines.begin(), item.lines.end(), "Choose an installer") !=
               item.lines.end();
    }));
    OA_CHECK(screen.picked(FolderPick::chosen, disk, {}).command == view::Command::none);
    wait_screen(screen);
    OA_CHECK(model.step == view::Step::ready_to_copy);
    OA_CHECK(screen.handle({view::Command::back}).command == view::Command::none);
    OA_CHECK(!screen.held());
    OA_CHECK(screen.picked(FolderPick::chosen, folder, {}).command == view::Command::play);
    OA_CHECK(selected.folder == folder && selected.game_id == "kingdoms");
    // The folder no longer has the map archive. A copy that still reads the disk image would
    // bring that archive back.
    fs::remove(folder / "maps.hpi");
    model.offers_copy_yourself = true;
    OA_CHECK(screen.picked(FolderPick::chosen, folder, {}).command == view::Command::none);
    OA_CHECK(model.step == view::Step::ready_to_copy && screen.held() == 1);
    OA_CHECK(screen.handle({view::Command::start_copy}).command == view::Command::none);
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (screen.busy() && !screen.poll() && std::chrono::steady_clock::now() < limit)
        oa::base::threads::sleep_ms(1);
    OA_CHECK(model.step == view::Step::ready_to_play && selected.folder == destination);
    OA_CHECK(!screen.busy());
    OA_CHECK(!fs::exists(destination / "maps.hpi"));
    OA_CHECK(oa::inspect_kingdoms_install(destination).iron_plague);
    std::ofstream(folder / "maps.hpi", std::ios::binary) << archive;
}

/// Choosing a folder while a package check is still open must drop that check.
void abandon_package(const fs::path& root, const fs::path& disk, const fs::path& folder) {
    view::Model model;
    LocatedInstall selected;
    KingdomsScreen screen(model, &selected, root / "abandoned", {}, kingdoms_demo, small_module);
    OA_CHECK(screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(
        screen.picked(FolderPick::chosen, disk, {}, PickKind::demo_installer).command ==
        view::Command::none
    );
    OA_CHECK(model.step == view::Step::looking && screen.busy());
    const auto played = screen.picked(FolderPick::chosen, folder, {});
    OA_CHECK(played.command == view::Command::play);
    OA_CHECK(!screen.busy());
    OA_CHECK(!screen.poll());
    OA_CHECK(selected.folder == folder && selected.game_id == "kingdoms");
    OA_CHECK(model.step == view::Step::looking);
}

/// Keeps an opened image on the worker until the next pick has been offered.
///
/// @param second the next pick: another package, or first.dmg again
void replace_held_image(const fs::path& root, const fs::path& second) {
    static std::atomic<bool> opened{}, resume{}, returned{};
    opened = resume = returned = false;
    decltype(open_kingdoms_mac_source)* held_open = [](const fs::path& path,
                                                       const oa::platform::HashedFile& module,
                                                       KingdomsReport& report,
                                                       std::string& error,
                                                       const KingdomsReleaseMarks& marks) {
        auto source = open_kingdoms_mac_source(path, module, report, error, marks);
        opened = source != nullptr;
        // A joining Cancel must fail the check instead of hanging the test.
        const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        while (!resume && std::chrono::steady_clock::now() < limit)
            oa::base::threads::sleep_ms(1);
        returned = true;
        return source;
    };
    const auto disk = root / "first.dmg";
    const bool again = second == disk; // This image has no Iron Plague.
    const auto location = path_to_utf8(second.filename());
    image(disk, "drive_c", archive, "abc", false);
    std::vector<std::string> released;
    GameFilesHooks hooks;
    hooks.context = &released;
    hooks.release_source = [](void* context, const char* path) {
        static_cast<std::vector<std::string>*>(context)->emplace_back(path);
    };
    view::Model model;
    LocatedInstall selected;
    KingdomsScreen screen(model, &selected, root / "second", hooks, kingdoms_demo, small_module);
    OA_CHECK(screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(
        screen.picked(FolderPick::chosen, disk, {}, PickKind::demo_installer, *held_open).command ==
        view::Command::none
    );
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!opened && std::chrono::steady_clock::now() < limit)
        oa::base::threads::sleep_ms(1);
    OA_CHECK(opened && screen.busy());
    OA_CHECK(screen.handle({view::Command::cancel_scan}).command == view::Command::none);
    OA_CHECK(!returned && !screen.busy() && screen.needs_poll());
    OA_CHECK(model.step == view::Step::first_run && released.empty());
    OA_CHECK(screen.picked(FolderPick::chosen, second, {}).command == view::Command::none);
    OA_CHECK(screen.busy() && model.step == view::Step::looking);
    wait_screen(screen);
    OA_CHECK(!returned && released.empty() && screen.held() == 2);
    OA_CHECK(model.step == view::Step::ready_to_copy && model.source_checked);
    OA_CHECK(model.location == location);
    OA_CHECK(model.parts.size() == 7 && model.parts.at(1).on == !again);
    resume = true;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (screen.needs_poll() && std::chrono::steady_clock::now() < deadline) {
        OA_CHECK(!screen.poll());
        oa::base::threads::sleep_ms(1);
    }
    OA_CHECK(returned && !screen.needs_poll() && screen.held() == 1);
    // The same file chosen again shares one access, which the second pick still needs.
    OA_CHECK(released.empty() == again);
    OA_CHECK(model.step == view::Step::ready_to_copy && model.location == location);
    OA_CHECK(model.parts.size() == 7 && model.parts.at(1).on == !again);
    if (again)
        OA_CHECK(screen.handle({view::Command::back}).command == view::Command::none);
    OA_CHECK(released == std::vector<std::string>{path_to_utf8(disk)});
#if defined(__linux__)
    // Linux permits unlinking an open file. Check its descriptors too.
    for (const auto& fd : fs::directory_iterator("/proc/self/fd")) {
        std::error_code error;
        OA_CHECK(!fs::equivalent(fd.path(), disk, error));
    }
#endif
    OA_CHECK(fs::remove(disk));
}

/// The setup lists a package from its names, and copies it only once its
/// module is the release's.
void setup_place(const fs::path& path, KingdomsPlace expected, const fs::path& player) {
    KingdomsReport report;
    OA_CHECK(describe_kingdoms_place(path, report) == expected);
    OA_CHECK(report.parts[0].files == 2 && report.parts[1].present && report.parts[3].bytes == 5);
    std::string error;
    OA_CHECK(!open_kingdoms_place(path, expected, error));
    OA_CHECK(error == "This is not the recognised GOG release of Kingdoms.");
    error.clear();
    const auto source = open_kingdoms_place(path, expected, error, small_module);
    OA_CHECK(source != nullptr);
    if (!source)
        return;
    oa::app::CopyRequest request;
    request.user_folder = player;
    std::vector<KingdomsCopiedFile> copied;
    OA_CHECK(
        copy_kingdoms_to_player(*source, request, copied).status == oa::app::CopyStatus::finished
    );
    const auto folder = kingdoms_copy_folder(player);
    OA_CHECK(copied.size() == 5 && oa::inspect_kingdoms_install(folder).iron_plague);
    std::string film;
    std::ifstream(folder / "Movies/intro.bik") >> film;
    OA_CHECK(film == "movie" && !fs::exists(folder / "module.icd"));
}

/// GOG's disk image through the setup: all seven parts, every file of them known.
void published_setup_copy(const fs::path& image, const fs::path& player) {
    KingdomsReport report;
    OA_CHECK(describe_kingdoms_place(image, report) == KingdomsPlace::disk_image);
    std::string error;
    const auto source = open_kingdoms_place(image, KingdomsPlace::disk_image, error);
    OA_CHECK(source != nullptr);
    if (!source)
        return;
    oa::app::CopyRequest request;
    request.user_folder = player;
    std::vector<KingdomsCopiedFile> copied;
    OA_CHECK(
        copy_kingdoms_to_player(*source, request, copied).status == oa::app::CopyStatus::finished
    );
    const auto check = check_kingdoms_copy(kingdoms_copy_folder(player), copied);
    OA_CHECK(check.bundles.size() == kingdoms_part_count);
    for (const auto& part : check.bundles)
        OA_CHECK(part.files_differ == 0);
}

void synthetic(const fs::path& root) {
    const auto disk = root / "game.DMG";
    image(disk);
    refused(disk, kingdoms_mac_module);
    KingdomsReport report;
    std::string error;
    auto checked = open_kingdoms_mac_source(disk, small_module, report, error);
    OA_CHECK(checked && report.gog && report.runtime_accepts && report.module_in_folder);
    OA_CHECK(report.build == KingdomsBuild::none);
    OA_CHECK(report.parts[0].present && report.parts[1].present && report.parts[3].present);
    OA_CHECK(checked && checked->disk_root().empty());
    checked.reset();
    copy(disk, root / "disk", false, true);
    setup_place(disk, KingdomsPlace::disk_image, root / "setup-disk");
    copy(disk, root / "quiet", false, false);
    image(disk, "drive_d");
    refused(disk, small_module);
    image(disk, "drive_c", std::string_view("HAPI\0\0\1\0", 8));
    refused(disk, small_module);
    image(disk, "drive_c", std::string_view("XXXX\0\0\2\0", 8));
    refused(disk, small_module);
    image(disk, "drive_c", archive, "abd");
    refused(disk, small_module);
    image(disk, "drive_c", archive, "abc", false);
    checked = open_kingdoms_mac_source(disk, small_module, report, error);
    OA_CHECK(checked && report.runtime_accepts && !report.parts[1].present);
    checked.reset();
    const auto app = root / application;
    const auto folder = wrapper(app);
    setup_place(app, KingdomsPlace::application, root / "setup-application");
    replace_held_image(root, app);
    replace_held_image(root, root / "first.dmg");
    abandon_package(root, disk, folder);
    change_source(root, disk, folder);
    fs::resize_file(disk, 128);
    refused(disk, small_module);
    copy(app, root / "application", false, true);
    {
        std::vector<char> zeros(static_cast<std::size_t>(kingdoms_mac_goggame.size_bytes));
        std::ofstream gog(folder / "goggame.dll", std::ios::binary);
        gog.write(zeros.data(), static_cast<std::streamsize>(zeros.size()));
        OA_CHECK(gog.good());
    }
    refused(app, small_module);
    fs::remove(folder / "goggame.dll");
    std::ofstream(folder / "gfw_high.ico", std::ios::binary) << "no";
    refused(app, small_module);
    fs::remove(folder / "gfw_high.ico");
    {
        // Windows goggame.dll at its published size. The digest is a marker; the icon is absent,
        // which still names the Windows build.
        const std::string digest = write_filled(folder / "goggame.dll", 281920, uint8_t{'W'});
        KingdomsReleaseMarks marks;
        marks.windows_goggame.sha256_hex = std::string_view{digest};
        error.clear();
        checked = open_kingdoms_mac_source(app, small_module, report, error, marks);
        if (!checked)
            std::fprintf(stderr, "windows build: %s\n", error.c_str());
        OA_CHECK(static_cast<bool>(checked) && report.build == KingdomsBuild::windows_offline);
        checked.reset();
        {
            view::Model windows_model;
            LocatedInstall windows_selected;
            KingdomsScreen windows(
                windows_model,
                &windows_selected,
                root / "windows",
                {},
                kingdoms_demo,
                small_module,
                marks
            );
            OA_CHECK(windows.open([] { return std::vector<LocatedInstall>{}; }));
            OA_CHECK(
                windows.picked(FolderPick::chosen, app, {}, PickKind::demo_installer).command ==
                view::Command::none
            );
            OA_CHECK(windows_model.step == view::Step::looking && windows.busy());
            wait_screen(windows);
            if (windows_model.step != view::Step::ready_to_copy)
                std::fprintf(stderr, "windows screen: %s\n", windows_model.detail.c_str());
            OA_CHECK(windows_model.step == view::Step::ready_to_copy);
            OA_CHECK(windows_selected.where == "GOG Windows" && windows_model.source_checked);
            OA_CHECK(
                windows.picked(FolderPick::chosen, app, {}, PickKind::demo_installer).command ==
                view::Command::none
            );
            OA_CHECK(windows_model.step == view::Step::looking);
            OA_CHECK(windows_selected.where.empty() && !windows_model.source_checked);
            wait_screen(windows);
            OA_CHECK(windows_selected.where == "GOG Windows" && windows_model.source_checked);
            // The package was the Windows build. A folder chosen next is not that package.
            windows_model.offers_copy_yourself = true;
            OA_CHECK(windows.picked(FolderPick::chosen, folder, {}).command == view::Command::none);
            OA_CHECK(windows.handle({view::Command::start_copy}).command == view::Command::none);
            OA_CHECK(windows.busy() && windows_model.step == view::Step::copying);
            if (!windows.busy() || windows_model.step != view::Step::copying)
                return;
            const auto copy_limit = std::chrono::steady_clock::now() + std::chrono::minutes(2);
            while (windows.busy() && !windows.poll() &&
                   std::chrono::steady_clock::now() < copy_limit)
                oa::base::threads::sleep_ms(1);
            OA_CHECK(windows_model.step == view::Step::ready_to_play);
            OA_CHECK(windows_selected.where.empty());
        }
        const std::string icon = write_filled(folder / "gfw_high.ico", 129019, uint8_t{'I'});
        marks.windows_icon.sha256_hex = std::string_view{icon};
        error.clear();
        checked = open_kingdoms_mac_source(app, small_module, report, error, marks);
        if (!checked)
            std::fprintf(stderr, "windows icon: %s\n", error.c_str());
        OA_CHECK(static_cast<bool>(checked) && report.build == KingdomsBuild::windows_offline);
        checked.reset();
        {
            std::vector<uint8_t> changed(281920, uint8_t{'W'});
            changed[0] = static_cast<uint8_t>(changed[0] ^ 0x01u);
            std::ofstream gog(folder / "goggame.dll", std::ios::binary);
            gog.write(
                reinterpret_cast<const char*>(changed.data()),
                static_cast<std::streamsize>(changed.size())
            );
            OA_CHECK(gog.good());
        }
        error.clear();
        OA_CHECK(!open_kingdoms_mac_source(app, small_module, report, error, marks));
        OA_CHECK(error == "This is not the recognised GOG release of Kingdoms.");
        fs::remove(folder / "goggame.dll");
        fs::remove(folder / "gfw_high.ico");

        const std::string mac_dll = write_filled(folder / "goggame.dll", 271872, uint8_t{'M'});
        const std::string mac_icon = write_filled(folder / "gfw_high.ico", 136511, uint8_t{'C'});
        KingdomsReleaseMarks mac_marks;
        mac_marks.mac_goggame.sha256_hex = std::string_view{mac_dll};
        mac_marks.mac_icon.sha256_hex = std::string_view{mac_icon};
        error.clear();
        checked = open_kingdoms_mac_source(app, small_module, report, error, mac_marks);
        if (!checked)
            std::fprintf(stderr, "mac build: %s\n", error.c_str());
        OA_CHECK(static_cast<bool>(checked) && report.build == KingdomsBuild::mac_package);
        checked.reset();
        fs::remove(folder / "goggame.dll");
        fs::remove(folder / "gfw_high.ico");
    }
    image(disk, "drive_c", archive, "abc", true, "goggame.dll", "no");
    refused(disk, small_module);
    image(disk, "drive_c", archive, "abc", true, "gfw_high.ico", "no");
    refused(disk, small_module);
    const auto resources = app / "Contents/Resources";
    const auto record = resources / ".goggame-1207658912.info";
    fs::remove(record);
    std::ofstream(resources / ".goggame-123.info") << R"({"gameId":"123"})";
    refused(app, small_module);
    std::ofstream(record) << R"({"gameId":"1207658912"})";
    std::ofstream(folder / "module.icd") << "abcd";
    refused(app, small_module);
    std::ofstream(folder / "module.icd") << "abd";
    fs::create_directories(folder / "other");
    std::ofstream(folder / "other/module.icd") << "abc";
    std::ofstream(folder / "other.bin") << "abc";
    refused(app, small_module);
    std::ofstream(folder / "module.icd") << "abc";
    fs::remove(folder / "maps.hpi");
    refused(app, small_module);
    refused(root / "missing.dmg", small_module);
    const auto sized = root / "sized.dmg";
    {
        std::ofstream(sized, std::ios::binary) << "x";
    }
    // The published container's length. A different record no longer matches this file.
    constexpr uint64_t published_package_bytes = 1073110324;
    fs::resize_file(sized, published_package_bytes);
    error.clear();
    OA_CHECK(!open_kingdoms_mac_source(sized, small_module, report, error));
    OA_CHECK(error == "This is not the recognised GOG release of Kingdoms.");
#if !defined(_WIN32) // Windows can only bar writing this way, never reading.
    // The administrator reads every file, so the refusal cannot be seen.
    if (::geteuid() == 0)
        return;
    const auto locked = root / "locked.dmg";
    std::ofstream(locked, std::ios::binary) << "x";
    fs::resize_file(locked, published_package_bytes);
    fs::permissions(locked, fs::perms::none);
    error.clear();
    OA_CHECK(!open_kingdoms_mac_source(locked, small_module, report, error));
    OA_CHECK(error == "The file could not be read.");
    fs::permissions(locked, fs::perms::owner_read | fs::perms::owner_write);
#endif
}
} // namespace

int main(int argc, char** argv) {
    const auto image_path = oa::platform::environment_value("OA_KINGDOMS_DISK_IMAGE");
    const bool data = oa::test::game_data_requested(argc, argv);
    if (data && (!image_path || image_path->empty()))
        oa::test::skip_test("the Kingdoms disk image", "OA_KINGDOMS_DISK_IMAGE is not set");
    const auto root = oa::test::make_scratch_directory("kingdoms-image");
    if (data) {
        copy(path_from_utf8(*image_path), root / "published", true, true);
        published_setup_copy(path_from_utf8(*image_path), root / "setup");
    } else
        synthetic(root);
    fs::remove_all(root);
    return oa::test::check_exit_status();
}
