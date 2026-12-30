// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/mod_profile/files.hpp"

#include "oa/base/text.hpp"
#include "oa/platform/files.hpp"

#include <fstream>

namespace oa::data::mod_profile {

namespace fs = std::filesystem;

std::optional<fs::path> find_profile_file(const fs::path& folder, std::string_view name) {
    std::error_code error;
    for (fs::directory_iterator entry{folder, error}, end; !error && entry != end;
         entry.increment(error))
        if (base::text::iequals(platform::path_to_utf8(entry->path().filename()), name))
            return entry->path();
    return std::nullopt;
}

ProfileRead read_profile_bytes(const fs::path& file, std::vector<uint8_t>& bytes) {
    std::ifstream input{file, std::ios::binary};
    if (!input)
        return ProfileRead::open_failed;
    bytes.clear();
    char byte{};
    while (bytes.size() <= formats::oamod::max_input_bytes && input.get(byte))
        bytes.push_back(static_cast<uint8_t>(byte));
    if (input.bad() || (input.fail() && !input.eof()))
        return ProfileRead::read_failed;
    return ProfileRead::complete;
}

std::optional<Diagnostic> installation_archive_error(
    const fs::path& file, std::span<const std::string> names, const DiscoveredArchive& archive
) {
    if (archive.mounted || archive.already_mounted || archive.hiding || archive.left_out)
        return std::nullopt;
    const auto name = platform::path_to_utf8(archive.path.filename());
    for (const auto& wanted : names)
        if (same_archive_file_name(name, wanted))
            return Diagnostic{
                platform::path_to_utf8(file), {}, "layout.installation-archives", archive.error
            };
    return std::nullopt;
}

} // namespace oa::data::mod_profile
