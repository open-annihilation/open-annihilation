// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Demo installers as base games. Each installer is recognised by its
// size and SHA-256, whatever its name. Its game archive and .oa-content
// record go in Games/<folder> of the player's folder. The installer is
// only read. Nothing in it runs.
#pragma once

#include "oa/app/game_files/content_copy.hpp"
#include "oa/base/sha256.hpp"
#include "oa/platform/preferences/identity.hpp"
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

namespace fs = std::filesystem;

/// Identifies a demo by its installer and the archive it carries.
struct DemoRelease {
    /// The installer's size, in bytes.
    uint64_t installer_size{};
    base::sha256::Digest installer_sha256{};
    /// The installer's resource that holds the game data archive: its type
    /// name, id and language.
    std::string_view archive_resource_type;
    uint32_t archive_resource_id{};
    uint32_t archive_resource_language{};
    /// The archive's size, in bytes.
    uint64_t archive_size{};
    base::sha256::Digest archive_sha256{};
    /// The folder under Games/ in the player's folder that holds the archive.
    std::string_view folder_name;
    /// The unpacked archive's file name.
    std::string_view archive_name;
    /// A zip containing an InstallShield cabinet instead of a program resource.
    bool zipped_cabinet{};
};

/// The release of the Total Annihilation demo (1997) this engine recognises.
///
/// The installer is a program file whose resource of type ADD, id 130 and
/// language 1033 (English, United States) holds the game data archive, which
/// its own setup installs as TADemo.hpi.
inline constexpr DemoRelease demo_1997{
    oa::platform::total_annihilation().demo_installer.size_bytes,
    base::sha256::parse_hex(oa::platform::total_annihilation().demo_installer.sha256_hex).value(),
    "ADD",
    130,
    1033,
    oa::platform::total_annihilation().demo_archive.size_bytes,
    base::sha256::parse_hex(oa::platform::total_annihilation().demo_archive.sha256_hex).value(),
    oa::platform::total_annihilation().demo_bundle_id,
    oa::platform::total_annihilation().demo_archive.file_name,
};

/// The Kingdoms demo carries its archive inside a cabinet in a self-extracting zip.
inline constexpr DemoRelease kingdoms_demo{
    .installer_size = oa::platform::kingdoms().demo_installer.size_bytes,
    .installer_sha256 =
        base::sha256::parse_hex(oa::platform::kingdoms().demo_installer.sha256_hex).value(),
    .archive_resource_type = {},
    .archive_size = oa::platform::kingdoms().demo_archive.size_bytes,
    .archive_sha256 =
        base::sha256::parse_hex(oa::platform::kingdoms().demo_archive.sha256_hex).value(),
    .folder_name = oa::platform::kingdoms().demo_bundle_id,
    .archive_name = oa::platform::kingdoms().demo_archive.file_name,
    .zipped_cabinet = true,
};

/// The folder a release's archive is unpacked into.
///
/// That is `player_folder`/Games/`release.folder_name`, the same place a
/// managed copy of that base game is stored.
///
/// @param player_folder the player's folder; empty stays empty
/// @param release the release
/// @return the folder, which may not exist yet
[[nodiscard]] inline fs::path
demo_bundle_directory(const fs::path& player_folder, const DemoRelease& release = demo_1997) {
    if (player_folder.empty())
        return {};
    return player_folder / std::string(managed_games_folder) /
           fs::path(std::string(release.folder_name));
}

/// What set_up_demo() found in a folder, and what came of it.
enum class DemoOutcome : uint8_t {
    not_searched,  ///< the folder was not searched for the installer
    no_installer,  ///< no file in the folder can be taken for the installer
    unrecognised,  ///< files that look meant for it are not the release recognised
    ready,         ///< the archive is unpacked and checked
    unpack_failed, ///< the installer was recognised, but its archive could not be unpacked
    disk_full,     ///< the installer was recognised, but the disk has no room for its archive
};

/// What set_up_demo() found in a folder, and what came of it.
struct DemoSetup {
    DemoOutcome outcome{};
    /// The recognised installer.
    fs::path installer;
    /// Files that look meant for the installer but are not the release
    /// recognised: Windows programs (.exe) and files of the installer's size.
    std::vector<fs::path> rejected;
    /// The folder that holds, or was to hold, the unpacked archive.
    fs::path folder;
    /// The unpacked archive.
    fs::path archive;
    /// True when this call unpacked the archive; false when it reused one
    /// unpacked before.
    bool unpacked = false;
    /// Why the archive could not be unpacked, in words.
    std::string problem;
};

/// Recognises a demo installer and prepares its archive.
///
/// The archive goes to `player_folder`/Games/release.folder_name/release.archive_name.
/// When that folder name is a base game, the folder also gains its
/// .oa-content record. An archive already there with the archive's size and
/// SHA-256 is reused. Only the 1997 folder search then accepts a file of the
/// right size without reading it. Otherwise the first file of the right size
/// and SHA-256 in name order is used, whatever its name. Its archive is
/// written to a temporary file beside the
/// archive, whose size and SHA-256 are checked before it is renamed into
/// place, and a failed attempt leaves no temporary file. Temporary files an
/// unpacking that stopped part way left there, unwritten for a minute or
/// more, are removed first. Nothing in `folder` changes. When the archive's
/// folder or the archive's name in it is a link, nothing is read, removed or
/// written through it, and the unpacking fails.
///
/// @param folder the game folder or single installer the player chose
/// @param player_folder the player's folder, which holds Games/; empty when
///     none is known, which fails the unpacking
/// @param release the release to recognise
/// @return what was found and done
[[nodiscard]] DemoSetup set_up_demo(
    const fs::path& folder, const fs::path& player_folder, const DemoRelease& release = demo_1997
);

/// Copies an earlier unpack of the demo into the managed base game, once.
///
/// Before the demo lived in `player_folder`/Games/release.folder_name, it was
/// unpacked to `data_folder`/demo-1997/release.archive_name. When the managed
/// folder has no matching archive and that earlier file has the archive's
/// size and SHA-256, this copies it (sharing disk blocks where the volume
/// can, otherwise byte by byte) and writes the .oa-content record. The
/// earlier folder is left in place. A managed archive that already matches
/// is kept, and gains its record when that is missing. A release whose
/// folder name is not a base game is copied the same way and has no record.
///
/// @param data_folder the per-user data folder that may hold demo-1997
/// @param player_folder the player's folder, which holds Games/
/// @param release the release whose archive the earlier file must be
/// @return true when the managed archive matches afterwards
[[nodiscard]] bool adopt_legacy_demo(
    const fs::path& data_folder,
    const fs::path& player_folder,
    const DemoRelease& release = demo_1997
);

/// The demo's installer as a source a managed copy can read.
///
/// `open` recognises the installer by its size and SHA-256, in a file or in
/// the first matching file of a folder. `list` names the archive the
/// installer carries, and `stream_file` writes that archive. The installer
/// is only read. A source that is not a file on disk leaves `locate` false.
class DemoInstallerSource final : public ContentSource {
  public:

    /// Takes the installer, or a folder that holds it, and the release to
    /// recognise. The release has to outlive the source.
    ///
    /// @param installer_or_folder the file, or the folder to search
    /// @param release the release to recognise
    DemoInstallerSource(fs::path installer_or_folder, const DemoRelease& release = demo_1997);

    /// The installer the player named, or the folder that was searched.
    [[nodiscard]] std::string origin() const override;
    /// Recognises the installer by its size and SHA-256.
    [[nodiscard]] bool open(std::string* error) override;
    /// Lists the archive the installer carries, under the release's name.
    [[nodiscard]] bool list(std::vector<ContentSourceFile>& files, std::string* error) override;
    /// Writes that archive to `request.destination`, checking its SHA-256.
    [[nodiscard]] bool
    stream_file(const StreamRequest& request, StreamResult& result, std::string* error) override;

  private:

    fs::path place_;
    const DemoRelease* release_;
    fs::path installer_;
    std::vector<uint8_t> bytes_;
    bool opened_{};
};

/// Tests whether a file is a release's archive, by its size and SHA-256.
///
/// @param archive the file
/// @param release the release whose archive it should be
/// @return true when the file can be read and matches
[[nodiscard]] bool archive_matches(const fs::path& archive, const DemoRelease& release = demo_1997);

/// Describes a prepared archive in one line, for the player.
///
/// @param setup a set_up_demo() result whose outcome is ready
/// @return which archive is mounted, where it came from and whether it was
///     unpacked now or checked
[[nodiscard]] std::string describe_ready(const DemoSetup& setup);

} // namespace oa::app
