// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/content/demo_download.hpp"

#include "oa/app/content/settings.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/system.hpp"

#include <exception>
#include <utility>

namespace oa::app::content {
namespace prefs = oa::platform::preferences;
using data::languages::interface_text;

DemoSource DemoSource::shipped() {
    DemoSource source;
    const auto program = platform::program_directory();
    if (!program.empty())
        source.builtin_folder =
            platform::path_from_utf8(program) / std::string(builtin_registries_folder_name);
    return source;
}

DemoDownload::DemoDownload(
    Service& service,
    DownloadsOptions options,
    fs::path player,
    fs::path preferences,
    DemoRelease release,
    std::string registry
)
    : service_(service), options_(std::move(options)), player_(std::move(player)),
      preferences_(std::move(preferences)), release_(release), registry_(std::move(registry)) {
    // A demo resumes from its part on request. The Library may already have
    // another queue, including a language pack requested during setup.
    options_.persistent = false;
    options_.handoff_context = this;
    options_.handoff = [](void* context, uint64_t, const fs::path& file, const InstallOrigin&) {
        const auto& demo = *static_cast<DemoDownload*>(context);
        return set_up_demo(file, demo.player_, demo.release_).outcome == DemoOutcome::ready;
    };
}

void DemoDownload::start(std::string_view language) {
    if (!offered())
        return;
    transfer_ = {};
    try {
        auto values = prefs::load(preferences_);
        bool changed = false;
        auto id = ensure_install_id(values, registry_, changed);
        if (!id) {
            target_.reset();
            start_failed_ = true;
            status_ = interface_text("Demo downloads are off.");
            return;
        }
        if (changed)
            prefs::save(preferences_, values, prefs::SyncFolder::no);
        if (!queue_) {
            queue_ = std::make_unique<Downloads>(options_);
            queue_->start(*service_.snapshot());
        }
        queue_->set_install_id(registry_, std::move(id));
        queue_->set_language(std::string(language));
        item_ = queue_->queue(*target_, DownloadReason::install, nullptr);
        if (item_)
            return;
    } catch (const std::exception&) {
        // An unreadable profile must never cause a new ID to be sent.
    }
    start_failed_ = true;
    status_ = interface_text("The demo download could not start.");
}

void DemoDownload::cancel() {
    if (item_)
        queue_->cancel(*item_);
}

bool DemoDownload::poll() {
    if (std::exchange(start_failed_, false))
        return true;
    if (item_) {
        const auto generation = queue_->generation();
        if (generation == progress_)
            return false;
        progress_ = generation;
        auto items = queue_->view();
        transfer_ = std::move(items.back());
        const auto& current = transfer_;
        if (current.state == DownloadState::done) {
            refreshing_ = false;
            installed_ = demo_bundle_directory(player_, release_);
            target_.reset();
            item_.reset();
            status_.clear();
        } else if (current.state == DownloadState::failed) {
            status_ = failure_message(current, interface_text);
            item_.reset();
        } else if (current.state == DownloadState::cancelled) {
            status_.clear();
            item_.reset();
        } else if (current.challenge) {
            status_ = interface_text("Enter this code on the verification page.");
            status_ += " " + current.challenge->address + " · " + current.challenge->code;
        } else if (current.state == DownloadState::handing_over) {
            status_ = interface_text("Unpacking the demo…");
        } else {
            status_ = ui::game_files::size_text(current.done) + " / " +
                      ui::game_files::size_text(current.target.size);
        }
        return true;
    }

    const auto snapshot = service_.snapshot();
    if (snapshot->generation == generation_ || !installed_.empty())
        return false;
    generation_ = snapshot->generation;
    refreshing_ = false;
    status_.clear();
    target_.reset();
    try {
        if (read_install_id(prefs::load(preferences_), registry_).state == InstallIdState::off)
            return true;
    } catch (const std::exception&) {
        return true;
    }
    for (const auto& view : snapshot->registries) {
        const auto& registry = view.registry;
        if (registry.descriptor.id != registry_ ||
            registry.origin != data::registry::Origin::built_in)
            continue;
        refreshing_ = view.refreshing;
        if (view.status == RegistryStatus::failed)
            status_ = interface_text(
                "Core Prime could not be reached. Choose a folder or installer, or try again later."
            );
        auto target = download_target(*snapshot, registry_, release_.folder_name, nullptr);
        if (target && target->kind == data::catalogue::Kind::installer &&
            target->mode == data::registry::DownloadMode::tokens && target->api &&
            target->install_id == data::registry::InstallIdUse::required &&
            target->size == release_.installer_size &&
            target->sha256 == release_.installer_sha256) {
            target->prompt = true;
            // Only the API may issue an installer address, even after a failed key request.
            target->files.clear();
            target_ = std::move(target);
        }
        break;
    }
    return true;
}

bool DemoDownload::update(ui::game_files::Model& model) {
    if (!poll())
        return false;
    model.offers_demo_download = offered();
    model.downloading_demo = downloading();
    model.demo_download_status = status_;
    if (!installed_.empty()) {
        model.demo = true;
        model.uses_bytes = release_.archive_size;
        model.ready_summary = interface_text(
            model.kingdoms ? oa::platform::kingdoms().demo_name
                           : oa::platform::total_annihilation().demo_name
        );
    }
    return true;
}

} // namespace oa::app::content
