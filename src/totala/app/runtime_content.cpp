// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The content service and the download queue the runtime owns from start to quit.
#include "oa/app/runtime.hpp"

#include "map_packs.hpp"

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/service.hpp"
#include "oa/app/content/session.hpp"
#include "oa/app/content/settings.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/platform/preferences.hpp"

#include <SDL3/SDL.h>

#include <cctype>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

namespace oa::app {
namespace {

/// Writes one content line to the error stream.
///
/// @param line the line, without a line end
void content_log(void*, std::string_view line) {
    std::cerr << "open-annihilation: content: " << line << '\n';
}

/// Tells whether two texts are the same, ignoring ASCII case.
///
/// @param left one text
/// @param right the other
/// @return true when they match
bool same_ascii(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        const auto left_byte = static_cast<unsigned char>(left[index]);
        const auto right_byte = static_cast<unsigned char>(right[index]);
        if (std::tolower(left_byte) != std::tolower(right_byte))
            return false;
    }
    return true;
}

/// The built-in registries folder beside the program, or empty.
///
/// @return the folder; empty when the program's directory is not known
std::filesystem::path builtin_registries_folder() {
    // SDL caches this string for the process. The caller does not free it.
    const char* const base = SDL_GetBasePath();
    if (base == nullptr)
        return {};
    return path_from_utf8(base) / path_from_utf8(content::builtin_registries_folder_name);
}

} // namespace

struct Runtime::ContentState {
    content::Session session;

    /// Makes the session from options already filled in.
    ///
    /// @param options the session's options
    /// @param values the preference values
    ContentState(content::SessionOptions options, const oa::platform::preferences::Values& values)
        : session(std::move(options), values) {}
};

void Runtime::destroy_content_state(ContentState* state) noexcept {
    delete state;
}

void Runtime::start_content() {
    if (content_)
        return;
    content::SessionOptions options;
    if (options_.data_dir) {
        options.service.data_folder = *options_.data_dir;
    } else {
        try {
            options.service.data_folder = oa::platform::preferences::data_directory();
        } catch (const std::exception& error) {
            std::cerr << "open-annihilation: content: " << error.what() << '\n';
        }
    }
    options.service.player_folder = user_folder();
    options.service.builtin_folder = builtin_registries_folder();
    options.service.developer_mode = developer_mode();
    options.service.automatic = !options_.headless_check && !options_.unattended;
    options.service.check = content::read_check_for_updates(preference_values_);
    options.service.log = content_log;
    options.language = std::string(shown_language().tag);
    content_.reset(new ContentState(std::move(options), preference_values_));
    note_pack_catalogue();
}

void Runtime::tick_content() {
    if (!content_)
        return;
    content_->session.tick(
        {.developer_mode = developer_mode(),
         .match_running = match_ != nullptr,
         .language = shown_language().tag}
    );
    note_pack_catalogue();
}

std::optional<uint64_t> Runtime::content_catalogue_generation() const {
    if (content_ == nullptr)
        return std::nullopt;
    const std::shared_ptr<const content::Snapshot> snapshot =
        content_->session.service().snapshot();
    if (snapshot == nullptr)
        return std::nullopt;
    return snapshot->generation;
}

Runtime::CatalogueMapTable Runtime::catalogue_map_table(const PackMap& map) const {
    CatalogueMapTable table;
    table.unlisted = true;
    if (content_ == nullptr)
        return table;
    const std::shared_ptr<const content::Snapshot> snapshot =
        content_->session.service().snapshot();
    if (snapshot == nullptr)
        return table;
    const oa::data::catalogue::Package* package = nullptr;
    for (const content::Entry& entry : snapshot->entries) {
        if (entry.package == nullptr || entry.package->kind != oa::data::catalogue::Kind::oamap)
            continue;
        if (!same_ascii(entry.registry, map.registry) || !same_ascii(entry.package->id, map.id) ||
            entry.package->release != map.release)
            continue;
        package = entry.package;
        break;
    }
    if (package == nullptr)
        return table;
    table.unlisted = false;
    const oa::data::catalogue::MapEntry* found = nullptr;
    for (const oa::data::catalogue::MapEntry& listed : package->maps) {
        if (listed.map == map.name) {
            found = &listed;
            break;
        }
        if (found == nullptr && listed.stem == map.stem)
            found = &listed;
    }
    if (found == nullptr)
        return table;
    table.named = true;
    table.rows = found->compatible;
    return table;
}

Runtime::CatalogueMapFit
Runtime::catalogue_map_fits(const PackMap& map, std::string_view key) const {
    const CatalogueMapTable table = catalogue_map_table(map);
    if (table.unlisted)
        return CatalogueMapFit::unlisted;
    // The release names its maps. One it does not name is left out, whatever
    // the key: the catalogue has said which maps this release holds.
    if (!table.named)
        return CatalogueMapFit::unfit;
    // An empty key, or a key this map's table never recorded, was not
    // checked when the pack was published. The files decide.
    if (key.empty())
        return CatalogueMapFit::unchecked;
    for (const auto& [game, fitting] : table.rows)
        if (game == key)
            return fitting ? CatalogueMapFit::fits : CatalogueMapFit::unfit;
    return CatalogueMapFit::unchecked;
}

content::Service& Runtime::content_service() {
    return content_session().service();
}

std::optional<std::string> Runtime::content_install_id(std::string_view registry) {
    bool changed = false;
    std::optional<std::string> id =
        content::ensure_install_id(preference_values_, registry, changed);
    if (changed) {
        preferences_dirty_ = true;
        flush_preferences();
    }
    return id;
}

std::optional<uint64_t> Runtime::queue_download(
    std::string_view registry,
    std::string_view key,
    content::DownloadReason reason,
    std::string* why
) {
    return content_session().queue(
        registry,
        key,
        reason,
        [this](std::string_view asked) { return content_install_id(asked); },
        why
    );
}

content::Session& Runtime::content_session() {
    if (!content_)
        start_content();
    return content_->session;
}

content::Downloads& Runtime::content_downloads() {
    return content_session().downloads();
}

void Runtime::pause_content_for_match() {
    content_downloads().set_match_running(true);
}

void Runtime::content_install_ids_changed() {
    content_session().pass_install_ids(preference_values_);
}

std::filesystem::path Runtime::content_downloads_folder() const {
    std::filesystem::path data;
    if (options_.data_dir) {
        data = *options_.data_dir;
    } else {
        try {
            data = oa::platform::preferences::data_directory();
        } catch (const std::exception&) {
            return {};
        }
    }
    if (data.empty())
        return {};
    return content::downloads_folder(data);
}

content::EmptyResult Runtime::empty_content_downloads() {
    const std::filesystem::path folder = content_downloads_folder();
    std::vector<std::filesystem::path> in_use;
    if (content_)
        in_use = content_->session.downloads().files_in_use();
    if (folder.empty())
        return {};
    return content::empty_downloads(folder, in_use);
}

} // namespace oa::app
