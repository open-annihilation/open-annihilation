// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The index pass names a game folder only when a start would find a different
// one. A player's folder with the game under Games/ and an expansion under
// Expansions/ is left unnamed, and the pass is told the expansions a start
// plays, including one switched off. A folder outside that copy is named.

#include "oa/app/replay_index/pass.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/engine_settings.hpp"

#include <cstddef>
#include <filesystem>
#include <span>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace bundles = oa::data::content_bundles;
using oa::app::IndexPassRequest;
using oa::platform::preferences::Values;

/// The bytes of one tiny archive.
[[nodiscard]] std::vector<uint8_t> archive_bytes() {
    const std::vector<uint8_t> text{'o', 'k'};
    const oa::HpiWriteFile file{"readme.txt", text};
    return oa::write_hpi(std::span<const oa::HpiWriteFile>(&file, 1));
}

/// Writes bytes to a file, creating its folder.
void write_bytes(const fs::path& path, const std::vector<uint8_t>& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    OA_CHECK(static_cast<bool>(out));
}

/// True when a copy name is an archive.
[[nodiscard]] bool archive_name(std::string_view name) {
    const auto dot = name.rfind('.');
    if (dot == std::string_view::npos)
        return false;
    const std::string_view extension = name.substr(dot);
    return extension == ".hpi" || extension == ".ufo" || extension == ".ccx" ||
           extension == ".gp3" || extension == ".HPI";
}

/// Writes one bundle's files and a content record that lists every file.
void place_bundle(const fs::path& folder, const bundles::Bundle& bundle) {
    const std::vector<uint8_t> archive = archive_bytes();
    fs::create_directories(folder);
    std::ofstream record(folder / std::string(bundles::content_record_name));
    const std::string hash(64, '0');
    record << "oa-content 1\n";
    record << "bundle " << bundle.id << '\n';
    record << "source G05\n";
    for (const bundles::ContentFile& file : bundle.files) {
        record << "file " << file.copy_name << '\n';
        record << "size 1\n";
        record << "modified 1\n";
        record << "sha256 " << hash << '\n';
        const fs::path placed = folder / oa::platform::path_from_utf8(file.copy_name);
        if (archive_name(file.copy_name))
            write_bytes(placed, archive);
        else
            write_bytes(placed, std::vector<uint8_t>{'x'});
    }
    OA_CHECK(static_cast<bool>(record));
}

/// A player folder whose copy is the base game and Core Contingency.
struct PlayerCopy {
    fs::path user;
    fs::path game;
    fs::path preferences;
};

/// Writes the copy under `root`.
[[nodiscard]] PlayerCopy make_copy(const fs::path& root) {
    const bundles::Bundle* base = bundles::find_bundle("totala");
    const bundles::Bundle* campaign = bundles::find_bundle("campaign");
    const bundles::Bundle* expansion = bundles::find_bundle("core-contingency");
    OA_CHECK(base != nullptr && campaign != nullptr && expansion != nullptr);
    PlayerCopy copy;
    copy.user = root / "player";
    copy.game = copy.user / std::string(bundles::managed_games_folder) / "totala";
    copy.preferences = root / "preferences.txt";
    place_bundle(copy.game, *base);
    const fs::path expansions =
        copy.user / std::string(bundles::managed_expansions_folder) / "totala";
    place_bundle(expansions / "campaign", *campaign);
    place_bundle(expansions / "core-contingency", *expansion);
    return copy;
}

/// A request that plays `copy`'s game folder.
[[nodiscard]] IndexPassRequest request_for(const PlayerCopy& copy) {
    IndexPassRequest request;
    request.user_folder = copy.user;
    request.game_dir = copy.game;
    request.preferences_file = copy.preferences;
    request.recording = copy.user / "Recordings" / "game.tad";
    request.scratch = copy.user / ".index-pass";
    return request;
}

} // namespace

int main() {
    const fs::path scratch = oa::test::make_scratch_directory("replay-index-pass");
    const PlayerCopy copy = make_copy(scratch);
    oa::platform::preferences::save(copy.preferences, Values{});

    // The same folder a start finds, written with a ".." the words of the path
    // do not hide. The pass leaves it unnamed and plays the copied expansion.
    {
        IndexPassRequest request = request_for(copy);
        request.game_dir = copy.user / std::string(bundles::managed_games_folder) / ".." /
                           std::string(bundles::managed_games_folder) / "totala";
        const oa::app::IndexPassCommand command = oa::app::index_pass_command(request);
        OA_CHECK(!command.name_game_dir);
        OA_CHECK(command.content == "totala:campaign,core-contingency");
    }

    // An expansion switched off stays off. The base game is still not named.
    {
        Values values;
        oa::data::content_bundles::ContentChoice choice;
        choice.base_game = "totala";
        oa::app::remember_content_choice(values, choice);
        oa::platform::preferences::save(copy.preferences, values);
        const oa::app::IndexPassCommand command = oa::app::index_pass_command(request_for(copy));
        OA_CHECK(!command.name_game_dir);
        OA_CHECK(command.content == "totala");
    }

    // A folder the player chose outside the copy is named, with no content.
    {
        const fs::path chosen = scratch / "chosen";
        fs::create_directories(chosen);
        IndexPassRequest request = request_for(copy);
        request.game_dir = chosen;
        const oa::app::IndexPassCommand command = oa::app::index_pass_command(request);
        OA_CHECK(command.name_game_dir);
        OA_CHECK(command.content.empty());
    }

    // A second copy in the player's folder, not the one a start finds, is named.
    {
        const fs::path second = copy.user / "second-copy";
        fs::create_directories(second);
        IndexPassRequest request = request_for(copy);
        request.game_dir = second;
        const oa::app::IndexPassCommand command = oa::app::index_pass_command(request);
        OA_CHECK(command.name_game_dir);
        OA_CHECK(command.content.empty());
    }

    // `--content` this run was given is what the pass plays.
    {
        oa::platform::preferences::save(copy.preferences, Values{});
        IndexPassRequest request = request_for(copy);
        request.content = "totala";
        const oa::app::IndexPassCommand command = oa::app::index_pass_command(request);
        OA_CHECK(!command.name_game_dir);
        OA_CHECK(command.content == "totala");
    }

    std::error_code removed;
    fs::remove_all(scratch, removed);
    return oa::test::check_exit_status();
}
