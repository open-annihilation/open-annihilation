// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The demo picker, checked copy and managed source. Pass the published
// installer as the first argument to exercise it as well as the small cabinet.
#include "oa/app/kingdoms_screen.hpp"
#include "oa/base/bytes.hpp"
#include "oa/formats/zip.hpp"
#include "oa/test/check.hpp"
#include "oa/test/pe_image.hpp"
#include "oa/test/scratch_directory.hpp"

#include <chrono>
#include <cstring>
#include <fstream>

namespace {
using namespace oa::app;
using namespace oa::app::game_files;
namespace view = oa::ui::game_files;
namespace sha256 = oa::base::sha256;
namespace zip = oa::formats::zip;
using view::Command;
using view::Step;
using Bytes = std::vector<uint8_t>;

/// One root directory and one uncompressed file, demo.hpi, containing "abc".
struct Cabinet {
    Bytes header = Bytes(144);
    Bytes volume = Bytes(63);

    Cabinet() {
        using oa::base::bytes::store_le32;
        for (auto* member : {header.data(), volume.data()}) {
            store_le32(member, 0x28635349U);
            store_le32(member + 4, 0x01005201U);
        }
        store_le32(header.data() + 12, 20);
        store_le32(header.data() + 16, 48);
        auto* descriptor = header.data() + 20;
        store_le32(descriptor + 12, 48);
        store_le32(descriptor + 20, 76);
        store_le32(descriptor + 24, 76);
        store_le32(descriptor + 28, 1);
        store_le32(descriptor + 36, 4);
        store_le32(descriptor + 40, 1);
        store_le32(descriptor + 44, 4);
        auto* table = descriptor + 48;
        store_le32(table, 66);
        store_le32(table + 4, 8);
        auto* file = table + 8;
        store_le32(file, 67);
        store_le32(file + 10, 3);
        store_le32(file + 14, 3);
        store_le32(file + 38, 60);
        constexpr uint8_t md5[] = {
            0x90,
            0x01,
            0x50,
            0x98,
            0x3c,
            0xd2,
            0x4f,
            0xb0,
            0xd6,
            0x96,
            0x3f,
            0x7d,
            0x28,
            0xe1,
            0x7f,
            0x72
        };
        std::memcpy(file + 42, md5, sizeof md5);
        std::memcpy(table + 67, "demo.hpi", 9);
        store_le32(volume.data() + 12, 60);
        store_le32(volume.data() + 20, 60);
        std::memcpy(volume.data() + 60, "abc", 3);
    }

    Bytes installer(std::string_view hdr = "data1.hdr", std::string_view cab = "data1.cab") const {
        const zip::NewEntry entries[] = {{hdr, header}, {cab, volume}};
        Bytes bytes;
        zip::ZipError error;
        OA_CHECK(zip::write_archive(entries, bytes, error));
        bytes.resize(bytes.size() + 54);
        return bytes;
    }
};

DemoRelease write(const fs::path& file, const Bytes& bytes) {
    std::ofstream(file, std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    DemoRelease release = kingdoms_demo;
    release.installer_size = bytes.size();
    release.installer_sha256 = sha256::digest_of(bytes);
    release.archive_size = 3;
    release.archive_sha256 =
        sha256::parse_hex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
            .value();
    return release;
}

void copy(KingdomsScreen& screen) {
    OA_CHECK(screen.handle({Command::start_copy}).command == Command::none);
    for (int attempt = 0; attempt < 30000 && !screen.poll(); ++attempt)
        oa::base::threads::sleep_ms(1);
    OA_CHECK(!screen.busy() && screen.held() == 0);
}

fs::path choice;

FolderPick choose_file(
    const fs::path&, std::string_view title, fs::path* chosen, std::string*, SDL_Window*, bool file
) {
    OA_CHECK(file && title == "Choose a Kingdoms disk image, application or demo installer");
    *chosen = choice;
    return FolderPick::chosen;
}

FolderPick cancel_folder(
    const fs::path&, std::string_view title, fs::path*, std::string*, SDL_Window*, bool file
) {
    OA_CHECK(!file && title == "Choose your Total Annihilation or TA: Kingdoms folder");
    return FolderPick::cancelled;
}

void import_demo(const fs::path& file, const fs::path& player, const DemoRelease& release) {
    view::Model model;
    LocatedInstall selected;
    KingdomsScreen screen(model, &selected, player / "Kingdoms", {}, release);
    OA_CHECK(screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(model.offers_pick_files);
    OA_CHECK(
        screen.pick_on_desktop(PickKind::game_folder, nullptr, cancel_folder).command ==
        Command::none
    );
    OA_CHECK(model.step == Step::first_run);
    model.source_checked = true;
    choice = file;
    OA_CHECK(
        screen.pick_on_desktop(PickKind::demo_installer, nullptr, choose_file).command ==
        Command::none
    );
    OA_CHECK(model.demo && model.step == Step::ready_to_copy && screen.held() == 1);
    OA_CHECK(!model.source_checked);
    OA_CHECK(
        !model.parts.empty() && model.parts.front().kind == view::PartKind::demo &&
        model.parts.front().count == 1
    );
    OA_CHECK(model.location == path_to_utf8(file.filename()));
    OA_CHECK(model.copy_bytes == release.archive_size && model.parts.size() == 1);
    if (model.step != Step::ready_to_copy)
        return;
    copy(screen);
    OA_CHECK(model.step == Step::ready_to_play);
    const auto folder = player / "Games" / "kingdoms-demo";
    OA_CHECK(selected.game_id == "kingdoms" && selected.folder == folder);
    OA_CHECK(model.uses_bytes == release.archive_size);
    OA_CHECK(model.ready_summary == "Total Annihilation: Kingdoms demo");
    OA_CHECK(archive_matches(folder / "demo.hpi", release));
    OA_CHECK(!fs::exists(player / "Kingdoms"));
    const auto record = read_content_record(folder / ".oa-content", nullptr);
    OA_CHECK(record.source == path_to_utf8(file));
    OA_CHECK(record.bundle_id == "kingdoms-demo" && record.files.size() == 1);
    if (record.files.size() == 1) {
        OA_CHECK(record.files.front().copy_name == "demo.hpi");
        OA_CHECK(record.files.front().digest == release.archive_sha256);
    }
    DemoInstallerSource source(file, release);
    std::vector<ContentSourceFile> files;
    std::string error;
    OA_CHECK(source.list(files, &error));
    OA_CHECK(files.size() == 1 && files.front().name == "demo.hpi");
    StreamResult saved;
    OA_CHECK(source.stream_file({"demo.hpi", player / "streamed"}, saved, &error));
    OA_CHECK(saved.bytes == release.archive_size && saved.digest == release.archive_sha256);
    OA_CHECK(archive_matches(player / "streamed", release));
}

void rejected(const fs::path& file, const fs::path& player, const DemoRelease& release) {
    view::Model model;
    LocatedInstall selected;
    KingdomsScreen screen(model, &selected, player / "Kingdoms", {}, release);
    OA_CHECK(screen.open([] { return std::vector<LocatedInstall>{}; }));
    OA_CHECK(
        screen.picked(FolderPick::chosen, file, {}, PickKind::demo_installer).command ==
        Command::none
    );
    OA_CHECK(
        (model.step == Step::ready_to_copy) == (fs::file_size(file) == release.installer_size)
    );
    if (model.step == Step::ready_to_copy)
        copy(screen);
    OA_CHECK(model.step == Step::problem && model.problem == view::Problem::not_demo_installer);
    OA_CHECK(screen.held() == 0 && selected.folder.empty());
    OA_CHECK(screen.handle({Command::retry}).command == Command::pick_installer);
    OA_CHECK(screen.handle({Command::back}).command == Command::none);
    OA_CHECK(!model.demo && model.step == Step::first_run);
}

void damaged(const fs::path& file, const fs::path& player) {
    const auto check = [&](const DemoRelease& release, std::string_view message = {}) {
        const auto setup = set_up_demo(file, player, release);
        OA_CHECK(setup.outcome == DemoOutcome::unpack_failed && !setup.problem.empty());
        OA_CHECK(setup.problem.starts_with(message));
        OA_CHECK(!fs::exists(player / "Games" / "kingdoms-demo" / "demo.hpi"));
    };
    Cabinet cabinet;
    check(write(file, Bytes(53)), "the demo installer is incomplete");
    check(write(file, Bytes(54)), "no end-of-central-directory record");
    check(write(file, cabinet.installer("other.hdr")));
    check(write(file, cabinet.installer("data1.hdr", "other.cab")));
    auto bytes = cabinet.installer();
    bytes.at(39) ^= 1;
    check(write(file, bytes));
    bytes = cabinet.installer();
    bytes.at(39 + 144 + 39) ^= 1;
    check(write(file, bytes));
    auto release = write(file, cabinet.installer());
    release.archive_size = 4;
    check(release);
    release.archive_size = 3;
    release.archive_sha256 = {};
    check(release);
    cabinet.volume.back() ^= 1;
    check(write(file, cabinet.installer()));
    cabinet.volume.back() ^= 1;
    cabinet.header.at(135) = 'x';
    check(write(file, cabinet.installer()));
    cabinet.header.front() = 0;
    check(write(file, cabinet.installer()));
}

// The resource-based release still accepts a cached archive during folder
// discovery. Choosing a single file always checks that file.
void resource(const fs::path& root) {
    const auto file = root / "demo.exe";
    const auto player = root / "other";
    const auto image = oa::test::pe_image::build({{"ADD", 130, 1033, {'a', 'b', 'c'}}}).bytes;
    auto release = demo_1997;
    const auto hashes = write(file, image);
    release.installer_size = hashes.installer_size;
    release.installer_sha256 = hashes.installer_sha256;
    release.archive_size = hashes.archive_size;
    release.archive_sha256 = hashes.archive_sha256;
    const auto setup = set_up_demo(file, player, release);
    OA_CHECK(setup.outcome == DemoOutcome::ready && setup.unpacked && setup.installer == file);
    OA_CHECK(archive_matches(player / "Games" / "totala-demo" / "TADemo.hpi", release));
    const auto bad = root / "bad.exe";
    std::ofstream(bad) << "wrong";
    write(file, Bytes(image.size()));
    const auto cached = set_up_demo(root, player, release);
    OA_CHECK(cached.outcome == DemoOutcome::ready && cached.installer == file && !cached.unpacked);
    OA_CHECK(cached.rejected == std::vector<fs::path>{bad});
    const auto refused = set_up_demo(file, player, release);
    OA_CHECK(
        refused.outcome == DemoOutcome::unrecognised &&
        refused.rejected == std::vector<fs::path>{file}
    );
    fs::remove(file);
    fs::remove(bad);
}

void linked_folder(const fs::path& file, const fs::path& player, const DemoRelease& release) {
    const auto elsewhere = player / "elsewhere";
    fs::create_directories(elsewhere);
    std::error_code error;
    fs::create_directory_symlink(elsewhere, player / "Games", error);
    if (error)
        return; // Some systems require privileges to make links.
#ifdef _WIN32
    // Wine can report success without creating the directory link.
    if (!fs::is_symlink(player / "Games", error))
        return;
#endif
    const auto folder = elsewhere / "kingdoms-demo";
    fs::create_directory(folder);
    const auto old = folder / "demo.hpi.unpacking-1";
    std::ofstream(old) << "other";
    fs::last_write_time(old, fs::file_time_type::clock::now() - std::chrono::hours(2));
    OA_CHECK(set_up_demo(file, player, release).outcome == DemoOutcome::unpack_failed);
    OA_CHECK(fs::exists(old) && !fs::exists(folder / "demo.hpi"));
}
} // namespace

int main(int argc, char** argv) {
    OA_CHECK(kingdoms_demo.installer_size == 45315072);
    OA_CHECK(
        kingdoms_demo.installer_sha256 ==
        sha256::parse_hex("45dbab72cc9c8d11e4159782218082ef4cb0212b68c9a00a0c9579ca583b1ec2")
    );
    OA_CHECK(kingdoms_demo.archive_size == 30058928);
    OA_CHECK(
        kingdoms_demo.archive_sha256 ==
        sha256::parse_hex("8359b445eaa32bc4565a5885be7f458bbee7c3b6ead3a425d72b91d9d2bf2766")
    );
    const auto root = oa::test::make_scratch_directory("kingdoms-demo");
    resource(root);
    const auto file = root / "renamed";
    const auto player = root / "player";
    auto bytes = Cabinet{}.installer();
    const auto release = write(file, bytes);
    import_demo(file, player, release);
    linked_folder(file, root / "linked", release);
    DemoInstallerSource folder_source(root, release);
    StreamResult saved;
    OA_CHECK(folder_source.stream_file({"demo.hpi", root / "from-folder"}, saved, nullptr));
    const auto reused = set_up_demo(root, player, release);
    OA_CHECK(reused.outcome == DemoOutcome::ready && !reused.unpacked);
    std::ofstream(reused.archive) << "bad";
    OA_CHECK(set_up_demo(file, player, release).unpacked);
    bytes.front() ^= 1;
    write(file, bytes);
    rejected(file, player, release);
    OA_CHECK(set_up_demo(root, player, release).outcome == DemoOutcome::unrecognised);
    OA_CHECK(archive_matches(reused.archive, release));
    bytes.pop_back();
    write(file, bytes);
    rejected(file, player, release);
    damaged(file, root / "broken");
    if (argc == 2)
        import_demo(path_from_utf8(argv[1]), root / "published", kingdoms_demo);
    fs::remove_all(root);
    return oa::test::check_exit_status();
}
