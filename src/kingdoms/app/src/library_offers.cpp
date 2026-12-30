// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "library_offers.hpp"

#include "oa/app/content/demo_download.hpp"
#include "oa/app/content/offers.hpp"
#include "oa/app/content/settings.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <algorithm>
#include <exception>
#include <iostream>
#include <string_view>
#include <utility>

namespace oa::kingdoms::app {

namespace content = oa::app::content;
namespace prefs = oa::platform::preferences;

void LibraryOffers::start(
    const std::filesystem::path& user_folder,
    const std::optional<std::filesystem::path>& data_folder,
    const prefs::Values& values,
    bool developer_mode,
    bool attended
) {
    if (session_)
        return;
    content::SessionOptions options;
    try {
        options.service.data_folder = data_folder ? *data_folder : prefs::data_directory();
    } catch (const std::exception& error) {
        // The lists and the queue then last for this run alone.
        std::cerr << "open-annihilation: content: " << error.what() << '\n';
    }
    options.service.player_folder = user_folder;
    options.service.builtin_folder = content::DemoSource::shipped().builtin_folder;
    options.service.developer_mode = developer_mode;
    options.service.automatic = attended;
    options.service.check = content::read_check_for_updates(values);
    options.service.log = [](void*, std::string_view line) {
        std::cerr << "open-annihilation: content: " << line << '\n';
    };
    options.service.game_id = oa::platform::kingdoms().id;
    options.language = std::string(oa::data::languages::interface_language().tag);
    session_ = std::make_unique<content::Session>(std::move(options), values);
}

std::filesystem::path LibraryOffers::downloads_folder() const {
    const auto kept = session_->service().content_folder();
    return kept.empty() ? std::filesystem::path{} : content::downloads_folder(kept.parent_path());
}

void LibraryOffers::add_to(
    oa::ui::library::Inputs& inputs,
    const std::filesystem::path& user_folder,
    const prefs::Values& values
) {
    lists_seen_ = session_->service().generation();
    downloads_seen_ = session_->downloads().generation();
    inputs.installed_generation = ++readings_;
    inputs.registries_notice = registries_notice;
    // Settings changes both choices in the same file.
    session_->service().set_check_for_updates(content::read_check_for_updates(values));
    session_->pass_install_ids(values);
    // A built-in registry that names the logo the game ships shows it.
    const auto picture = [](oa::ui::library::Registry& row, const content::RegistryView& view) {
        if (!row.built_in || !view.registry.descriptor.shipped_logo)
            return;
        row.shipped_logo = true;
        if (const oa::ui::library::Badge* logo = oa::ui::oa_layer::shipped_logo())
            row.icon = *logo;
    };
    content::offer_library_packages(
        inputs, *session_, user_folder, values, finished_scans_, picture
    );
}

bool LibraryOffers::tick(bool developer_mode, bool match_running) {
    session_->tick(
        {.developer_mode = developer_mode,
         .match_running = match_running,
         .language = oa::data::languages::interface_language().tag}
    );
    return session_->service().generation() != lists_seen_ ||
           session_->downloads().generation() != downloads_seen_;
}

bool LibraryOffers::busy() const {
    const auto lists = session_->service().snapshot();
    return session_->downloads().busy() ||
           std::ranges::any_of(lists->registries, &content::RegistryView::refreshing);
}

std::optional<content::DownloadView> LibraryOffers::challenged() const {
    for (auto& queued : session_->downloads().view())
        if (queued.state == content::DownloadState::challenge && queued.challenge)
            return std::move(queued);
    return std::nullopt;
}

} // namespace oa::kingdoms::app
