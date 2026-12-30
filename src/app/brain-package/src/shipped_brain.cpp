// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads the brain that travels beside the game, and puts it in place of an
// installed copy whose files are not this build's.

#include "oa/app/brain_package/shipped_brain.hpp"

#include "oa/formats/zip.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"

#include <algorithm>
#include <iostream>
#include <optional>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace oabrain = oa::formats::oabrain;

/// Reads a packed brain.
///
/// @param path the archive
/// @param unreadable the sentence when the file cannot be read
/// @param[out] error a sentence when nothing is returned
/// @return the brain, or nothing
std::optional<InstalledBrain>
read_archive(const fs::path& path, std::string_view unreadable, std::string& error) {
    std::vector<uint8_t> archive;
    if (!read_exact(path, unreadable, archive, error))
        return std::nullopt;
    if (archive.size() > oa::formats::zip::max_archive_bytes) {
        error = oa::formats::zip::zip_status_message(oa::formats::zip::ZipStatus::too_large);
        return std::nullopt;
    }
    oa::formats::zip::CentralDirectory directory;
    oa::formats::zip::ZipError zip_error;
    if (!oa::formats::zip::read_directory(archive, directory, zip_error)) {
        error = oa::formats::zip::zip_status_message(zip_error.status);
        return std::nullopt;
    }
    InstalledBrain installed;
    installed.folder = path;
    installed.files.reserve(directory.entries.size());
    for (const oa::formats::zip::Entry& entry : directory.entries) {
        if (entry.directory)
            continue;
        std::vector<uint8_t> bytes;
        if (!oa::formats::zip::read_entry(archive, entry, bytes, zip_error)) {
            error = oa::formats::zip::zip_status_message(zip_error.status);
            return std::nullopt;
        }
        installed.files.emplace_back(entry.name, std::move(bytes));
    }
    const auto manifest_at =
        std::find_if(installed.files.begin(), installed.files.end(), [](const auto& held) {
            return held.first == oabrain::manifest_file;
        });
    if (manifest_at == installed.files.end()) {
        error = "oabrain.yaml is missing";
        return std::nullopt;
    }
    if (!read_package_manifest(manifest_at->second, installed.manifest, error))
        return std::nullopt;
    return installed;
}

/// The path a player sees in an archive sentence. A path that cannot be
/// named is the words "the shipped ID brain".
std::string archive_named(const fs::path& path, std::string_view id) {
    std::string named = oa::platform::path_to_utf8(path);
    if (named.empty())
        named = "the shipped " + std::string(id) + " brain";
    return named;
}

/// One sentence: the archive is missing, or it could not be read for
/// `cause`. The installed copy plays the seat.
std::string
archive_unread(const fs::path& path, std::string_view id, bool missing, std::string_view cause) {
    const std::string named = archive_named(path, id);
    if (missing)
        return named + " is missing; the installed copy plays this seat";
    std::string sentence = named;
    sentence += " could not be read (";
    sentence += cause.empty() ? std::string_view("the archive could not be read") : cause;
    sentence += "); the installed copy plays this seat";
    return sentence;
}

} // namespace

fs::path shipped_brain_archive(std::string_view id) {
    const std::string directory = oa::platform::program_directory();
    if (directory.empty())
        return {};
    return oa::platform::path_from_utf8(directory) / "brains" /
           oa::platform::path_from_utf8(std::string(id) + ".oabrain");
}

std::optional<InstalledBrain>
read_shipped_brain(const ShippedBrain& shipped, const fs::path& archive, std::string& error) {
    return read_archive(archive, shipped.unreadable, error);
}

SeatPackage package_for_seat(
    InstalledBrain installed,
    bool named_by_folder,
    const ShippedBrain& shipped,
    const fs::path& archive
) {
    SeatPackage out;
    if (named_by_folder || installed.manifest.id != shipped.id ||
        shipped.is_this_builds(installed)) {
        out.brain = std::move(installed);
        return out;
    }
    std::error_code present;
    if (!fs::is_regular_file(archive, present)) {
        out.brain = std::move(installed);
        out.archive_note = archive_unread(archive, shipped.id, true, {});
        return out;
    }
    std::string error;
    std::optional<InstalledBrain> held = read_shipped_brain(shipped, archive, error);
    if (!held || held->manifest.id != shipped.id || !shipped.is_this_builds(*held)) {
        out.brain = std::move(installed);
        if (!held)
            out.archive_note = archive_unread(archive, shipped.id, false, error);
        else
            out.archive_note = archive_named(archive, shipped.id) + " is not this build's " +
                               std::string(shipped.name) + "; the installed copy plays this seat";
        return out;
    }
    out.brain = std::move(*held);
    out.swapped = true;
    return out;
}

void log_shipped_brain(
    uint8_t player, const ShippedBrain& shipped, bool swapped, std::string_view archive_note
) {
    if (swapped) {
        std::cerr << "open-annihilation: brains: player " << static_cast<int>(player) << ": "
                  << shipped.id << ": the installed copy is not this build's " << shipped.name
                  << "; the " << shipped.name << " that comes with the game plays this seat\n";
        return;
    }
    if (archive_note.empty())
        return;
    std::cerr << "open-annihilation: brains: player " << static_cast<int>(player) << ": "
              << shipped.id << ": " << archive_note << '\n';
}

} // namespace oa::app
