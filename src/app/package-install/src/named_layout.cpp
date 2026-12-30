// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opens the key layout `--keys` names (named_layout.hpp).

#include "oa/app/package_install/named_layout.hpp"

#include "files.hpp"
#include "package_file.hpp"

#include "oa/app/package_install/oakeys.hpp"
#include "oa/app/package_install/prompts.hpp"
#include "oa/formats/oamod.hpp"
#include "oa/formats/zip/stream.hpp"
#include "oa/platform/files.hpp"

#include <cstdint>
#include <fstream>
#include <ios>
#include <iterator>
#include <string_view>
#include <system_error>

namespace oa::app::package_install::oakeys {

namespace {

namespace fs = std::filesystem;
namespace files = oa::formats::oakeys;
namespace zip = oa::formats::zip;

/// Tells whether a name ends in `.oakeys`, in any case.
///
/// @param value the option's value
/// @return true when the folded name ends in `.oakeys`
bool ends_oakeys(const std::string& value) {
    const std::string name = detail::folded(value);
    constexpr std::string_view extension = ".oakeys";
    return name.size() >= extension.size() &&
           name.compare(name.size() - extension.size(), extension.size(), extension) == 0;
}

/// Tells whether `--keys` names a path rather than an installed id.
///
/// A separator, an absolute path, a name that is already there, or a name
/// that ends in oakeys.yaml or `.oakeys` is a path. A missing `.oakeys`
/// file is still a path, so it fails as unreadable rather than as an id.
///
/// @param value the option's value
/// @return true when it is a path
bool names_a_path(const std::string& value) {
    if (value.find('/') != std::string::npos || value.find('\\') != std::string::npos)
        return true;
    const fs::path path = oa::platform::path_from_utf8(value);
    if (path.is_absolute())
        return true;
    const std::string name = detail::folded(value);
    constexpr std::string_view manifest = "oakeys.yaml";
    if (name.size() >= manifest.size() &&
        name.compare(name.size() - manifest.size(), manifest.size(), manifest) == 0)
        return true;
    if (ends_oakeys(value))
        return true;
    std::error_code exists_error;
    return fs::exists(path, exists_error) && !exists_error;
}

/// Reads a package's manifest entry into a manifest.
///
/// The kind's check already ran in open_package. This reads the same entry
/// again, in memory, so `--keys` can use the layout without installing it.
///
/// @param package the opened package
/// @param[out] manifest the manifest
/// @param[out] lines why it could not be read
/// @return true when the manifest was read
bool read_opened_manifest(
    const Package& package, files::Manifest& manifest, std::vector<std::string>& lines
) {
    if (package.manifest_entry >= package.directory.entries.size()) {
        lines.push_back(detail::utf8_of(package.file) + ": it cannot be read");
        return false;
    }
    detail::PackageFile archive;
    if (!archive.open(package.file)) {
        lines.push_back(detail::utf8_of(package.file) + ": it cannot be read");
        return false;
    }
    std::vector<uint8_t> bytes;
    zip::ZipError error{};
    const bool read = zip::read_stream_entry(
        archive.source(),
        archive.bytes,
        package.directory.entries[package.manifest_entry],
        oa::formats::oamod::max_input_bytes,
        bytes,
        error
    );
    if (!read) {
        lines.push_back(detail::utf8_of(package.file) + ": it cannot be read");
        return false;
    }
    std::vector<files::Problem> problems;
    if (!files::read_manifest(bytes, manifest, problems)) {
        if (problems.empty())
            lines.push_back(detail::utf8_of(package.file) + ": it cannot be read");
        for (const files::Problem& problem : problems)
            lines.push_back(files::describe(problem));
        return false;
    }
    return true;
}

/// Reads a file up to one byte past a bound.
///
/// @param file the file
/// @param most the most bytes that still count as read
/// @param[out] bytes the file, when it fits
/// @return true when the file was read and fits
bool read_bounded(const fs::path& file, std::size_t most, std::vector<uint8_t>& bytes) {
    std::error_code size_error;
    const uintmax_t size = fs::file_size(file, size_error);
    if (size_error || size > most)
        return false;
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return false;
    bytes.clear();
    for (std::istreambuf_iterator<char> at{in}, end; at != end && bytes.size() <= most; ++at)
        bytes.push_back(static_cast<uint8_t>(*at));
    if (!in && !in.eof())
        return false;
    return bytes.size() <= most;
}

} // namespace

LayoutFile read_layout_file(const fs::path& path) {
    LayoutFile read;
    std::error_code status_error;
    const fs::file_status status = fs::symlink_status(path, status_error);
    fs::path file = path;
    if (!status_error && fs::is_directory(status))
        file = path / std::string(files::manifest_file);
    std::vector<uint8_t> bytes;
    if (!read_bounded(file, oa::formats::oamod::max_input_bytes, bytes)) {
        read.lines.push_back(detail::utf8_of(file) + ": it cannot be read");
        return read;
    }
    std::vector<files::Problem> problems;
    if (!files::read_manifest(bytes, read.manifest, problems)) {
        if (problems.empty())
            read.lines.push_back(detail::utf8_of(file) + ": it cannot be read");
        for (const files::Problem& problem : problems)
            read.lines.push_back(files::describe(problem));
        return read;
    }
    read.ok = true;
    return read;
}

NamedLayout open_named_layout(const std::string& named) {
    NamedLayout made;
    if (named.empty() || !names_a_path(named))
        return made;
    const auto refuse = [&](std::vector<std::string> lines, const std::string& why) {
        made.lines = std::move(lines);
        made.refusal = "--keys: " + named + ": " + why;
        return made;
    };
    constexpr const char* unreadable = "the layout cannot be read";
    if (!ends_oakeys(named)) {
        LayoutFile read = read_layout_file(oa::platform::path_from_utf8(named));
        if (!read.ok)
            return refuse(std::move(read.lines), unreadable);
        made.manifest = std::move(read.manifest);
        return made;
    }
    const PackageResult opened = open_package(oa::platform::path_from_utf8(named));
    if (!opened.package)
        return refuse(opened.problem.lines, refusal_text(*find_kind("oakeys"), opened.problem));
    std::vector<std::string> lines;
    files::Manifest manifest;
    if (!read_opened_manifest(*opened.package, manifest, lines))
        return refuse(std::move(lines), unreadable);
    made.manifest = std::move(manifest);
    return made;
}

} // namespace oa::app::package_install::oakeys
