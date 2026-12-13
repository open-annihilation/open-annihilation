// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "command.hpp"
#include "files.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/platform/files.hpp"
#include "oa/ui/decoded.hpp"

#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace oa::tool {

namespace {

/// Folds an archive path so a match ignores ASCII case.
///
/// @param path the path
/// @return the path with backslashes as slashes and A-Z as a-z
std::string folded_archive_path(std::string_view path) {
    std::string folded;
    folded.reserve(path.size());
    for (const unsigned char character : path) {
        if (character == '\\')
            folded.push_back('/');
        else if (character >= 'A' && character <= 'Z')
            folded.push_back(static_cast<char>(character - 'A' + 'a'));
        else
            folded.push_back(static_cast<char>(character));
    }
    return folded;
}

} // namespace

int run_list(std::span<const std::string> arguments, Output& output) {
    const auto archive = oa::ui::decoded::require(oa::open_hpi_file(arguments[0]), arguments[0]);
    for (const auto& entry : archive.entries())
        output.out << entry.path << '\t' << entry.size << '\n';
    return exit_done;
}

int run_extract(std::span<const std::string> arguments, Output&) {
    const auto archive = oa::ui::decoded::require(oa::open_hpi_file(arguments[0]), arguments[0]);
    const auto data = oa::ui::decoded::require(archive.read(arguments[1]), arguments[1]);
    write_file(arguments[2], data);
    return exit_done;
}

int run_hpi_omit(std::span<const std::string> arguments, Output& output) {
    const auto archive = oa::ui::decoded::require(oa::open_hpi_file(arguments[0]), arguments[0]);
    const std::vector<oa::ArchiveEntry> entries = archive.entries();
    std::vector<std::string> wanted;
    wanted.reserve(arguments.size() - 2);
    for (std::size_t index = 2; index < arguments.size(); ++index)
        wanted.push_back(folded_archive_path(arguments[index]));
    std::vector<bool> found(wanted.size(), false);
    std::vector<oa::HpiWriteFile> kept;
    kept.reserve(entries.size());
    int omitted = 0;
    for (const oa::ArchiveEntry& entry : entries) {
        const std::string key = folded_archive_path(entry.path);
        bool skip = false;
        for (std::size_t index = 0; index < wanted.size(); ++index) {
            if (wanted[index] == key) {
                found[index] = true;
                skip = true;
            }
        }
        if (skip) {
            ++omitted;
            continue;
        }
        std::vector<uint8_t> bytes = oa::ui::decoded::require(archive.read(entry.path), entry.path);
        kept.push_back(oa::HpiWriteFile{entry.path, std::move(bytes)});
    }
    for (std::size_t index = 0; index < wanted.size(); ++index) {
        if (!found[index])
            throw Failure("not in the archive: " + arguments[index + 2]);
    }
    const std::vector<uint8_t> written = oa::write_hpi(kept);
    write_file(arguments[1], written);
    output.out << "omitted " << omitted << '\n';
    return exit_done;
}

int run_asset_extract(std::span<const std::string> arguments, Output& output) {
    oa::AssetStore store(arguments[0]);
    for (std::size_t index = 3; index < arguments.size(); ++index)
        store.mount(arguments[index]);
    const auto asset = store.read(arguments[1]);
    write_file(arguments[2], asset.bytes);
    output.out << (asset.archived ? "archive: " : "loose: ")
               << oa::platform::path_to_utf8(asset.source) << " (" << asset.bytes.size()
               << " bytes)\n";
    return exit_done;
}

int run_preview(std::span<const std::string> arguments, Output& output) {
    const auto archive = oa::ui::decoded::require(oa::open_hpi_file(arguments[0]), arguments[0]);
    const auto data = oa::ui::decoded::require(archive.read(arguments[1]), arguments[1]);
    write_image(arguments[2], oa::ui::decoded::require(oa::decode_pcx(data), arguments[1]), output);
    return exit_done;
}

int run_decode_pcx(std::span<const std::string> arguments, Output& output) {
    write_image(
        arguments[1],
        oa::ui::decoded::require(oa::decode_pcx(read_file(arguments[0])), arguments[0]),
        output
    );
    return exit_done;
}

} // namespace oa::tool
