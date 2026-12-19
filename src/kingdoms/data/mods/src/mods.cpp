// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads the profiles a player placed under their Mods folder. The engine
// holds no list of mods of its own.

#include "oa/kingdoms/data/mods.hpp"

#include "oa/data/mod_profile.hpp"
#include "oa/data/mod_profile/games.hpp"
#include "oa/formats/oamod.hpp"
#include "oa/platform/files.hpp"

#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace oa::kingdoms::data::mods {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kNoneName = "No Mod";
constexpr std::string_view kNoneDetail = "The game's own rules, as 4.0BB plays them.";
constexpr std::string_view kProfileFile = "oamod.yaml";

std::string lower_ascii(std::string_view text) {
    std::string result(text);
    for (char& character : result) {
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }
    return result;
}

std::string folder_text(const fs::path& folder) {
    std::error_code error;
    const fs::path absolute = fs::absolute(folder, error);
    if (error)
        return oa::platform::path_to_utf8(folder.lexically_normal());
    return oa::platform::path_to_utf8(absolute.lexically_normal());
}

/// The folder's oamod.yaml, whatever the case of the name.
std::optional<fs::path> profile_file(const fs::path& folder) {
    std::error_code error;
    const std::string wanted = lower_ascii(kProfileFile);
    fs::directory_iterator entry{folder, error};
    const fs::directory_iterator end;
    while (entry != end) {
        if (error)
            break;
        const fs::path path = entry->path();
        const bool found = lower_ascii(oa::platform::path_to_utf8(path.filename())) == wanted;
        // Advance before returning. A directory holds the profile beside other files, and the
        // match is not always the first name the listing returns.
        entry.increment(error);
        if (found)
            return path;
    }
    return std::nullopt;
}

bool read_profile(const fs::path& file, std::vector<uint8_t>& bytes) {
    std::ifstream input{file, std::ios::binary};
    if (!input)
        return false;
    bytes.clear();
    for (std::istreambuf_iterator<char> at{input}, end;
         at != end && bytes.size() <= oa::formats::oamod::max_input_bytes;
         ++at)
        bytes.push_back(static_cast<uint8_t>(*at));
    return static_cast<bool>(input) || input.eof();
}

struct Store {
    std::vector<std::string> ids{};
    std::vector<std::string> names{};
    std::vector<std::string> details{};
    std::vector<std::string> folders{};
    std::vector<std::string_view> id_view{};
    std::vector<std::string_view> name_view{};
    std::vector<std::string_view> detail_view{};
    std::vector<std::string_view> folder_view{};
};

Store& store() {
    static Store held;
    return held;
}

void view_of(const std::vector<std::string>& source, std::vector<std::string_view>& dest) {
    dest.clear();
    for (const std::string& item : source)
        dest.emplace_back(item);
}

} // namespace

InstalledMods publish_installed(std::span<const fs::path> folders) {
    Store built;
    built.ids.emplace_back(none_id);
    built.names.emplace_back(kNoneName);
    built.details.emplace_back(kNoneDetail);
    built.folders.emplace_back();
    oa::data::mod_profile::ResolveOptions options;
    options.game = oa::data::mod_profile::kingdoms_base_game_id;
    std::vector<uint8_t> bytes;
    for (const fs::path& folder : folders) {
        const std::optional<fs::path> file = profile_file(folder);
        if (!file)
            continue;
        if (!read_profile(*file, bytes))
            continue;
        const oa::data::mod_profile::ResolveResult result = oa::data::mod_profile::resolve_profile(
            bytes, oa::platform::path_to_utf8(*file), options
        );
        // A resolved profile has no errors. Its id is already kebab-case.
        if (!result.resolution)
            continue;
        const oa::data::mod_profile::ModProfile& profile = result.resolution->profile;
        if (profile.id == none_id)
            continue;
        bool repeated = false;
        for (const std::string& id : built.ids) {
            if (id == profile.id)
                repeated = true;
        }
        if (repeated)
            continue;
        built.ids.push_back(profile.id);
        built.names.push_back(profile.name);
        built.details.push_back(
            profile.description.empty() ? std::string{"Files in this folder layer over the game."}
                                        : profile.description
        );
        built.folders.push_back(folder_text(folder));
    }
    Store& held = store();
    held.ids = std::move(built.ids);
    held.names = std::move(built.names);
    held.details = std::move(built.details);
    held.folders = std::move(built.folders);
    view_of(held.ids, held.id_view);
    view_of(held.names, held.name_view);
    view_of(held.details, held.detail_view);
    view_of(held.folders, held.folder_view);
    return {held.id_view, held.name_view, held.detail_view, held.folder_view};
}

} // namespace oa::kingdoms::data::mods
