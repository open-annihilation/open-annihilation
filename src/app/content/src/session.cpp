// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/content/session.hpp"

#include "oa/app/content/settings.hpp"
#include "oa/app/content/updates.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/package_install/origin.hpp"
#include "oa/app/package_install/replay_release.hpp"

#include <algorithm>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app::content {
namespace {

/// The form the installer's outcomes use for a path.
///
/// Absolute, then canonical as far as the path exists, then lexically normal,
/// so the file handed over and the outcome name the same path.
///
/// @param file the path
/// @return its form
std::filesystem::path compared_path(const std::filesystem::path& file) {
    std::error_code error;
    std::filesystem::path form = std::filesystem::absolute(file, error);
    if (error)
        form = file;
    std::filesystem::path canonical = std::filesystem::weakly_canonical(form, error);
    if (!error)
        form = std::move(canonical);
    return form.lexically_normal();
}

/// The install outcome that matches what the installer reported.
///
/// @param result what became of the package
/// @return the queue's outcome
InstallOutcome install_outcome(package_install::OutcomeResult result) {
    switch (result) {
    case package_install::OutcomeResult::installed:
        return InstallOutcome::installed;
    case package_install::OutcomeResult::refused:
        return InstallOutcome::refused;
    case package_install::OutcomeResult::failed:
        return InstallOutcome::failed;
    case package_install::OutcomeResult::set_aside:
        return InstallOutcome::set_aside;
    }
    return InstallOutcome::failed;
}

/// Tells whether a queued download has ended: installed, failed or cancelled.
///
/// @param state the queue's state
/// @return true once it has
bool ended(DownloadState state) noexcept {
    return state == DownloadState::done || state == DownloadState::failed ||
           state == DownloadState::cancelled;
}

} // namespace

struct Session::Impl {
    Service service;
    /// The player's own folder, where a replay's release is kept beside Mods.
    std::filesystem::path player_folder;
    bool developer_mode{};
    std::string language;
    LogSink log{};
    void* log_context{};
    std::mutex handed_mutex;
    /// A file handed to the installer, and the queue item it belongs to.
    std::vector<std::pair<std::filesystem::path, uint64_t>> handed;
    /// Failed items whose missing release has already refreshed the catalogues.
    std::vector<uint64_t> offered_refreshed;
    /// Last, so its worker, which hands files over, stops before the rest goes.
    std::unique_ptr<Downloads> downloads;

    explicit Impl(ServiceOptions options)
        : service(options), player_folder(options.player_folder),
          developer_mode(options.developer_mode), log(options.log),
          log_context(options.log_context) {}

    /// Gives a finished download to the installer and remembers which item it was.
    ///
    /// Called on the download worker. It does not call back into the queue.
    ///
    /// @param context the session's state
    /// @param item the queue item
    /// @param file the package file
    /// @param origin where it came from, and why the player asked
    /// @return true when the installer took the file
    static bool hand_over(
        void* context, uint64_t item, const std::filesystem::path& file, const InstallOrigin& origin
    ) {
        auto* state = static_cast<Impl*>(context);
        package_install::Origin record;
        record.kind = package_install::OriginKind::catalogue;
        record.registry = origin.registry;
        record.catalogue_id = origin.key;
        record.release = origin.release;
        record.sha256 = origin.sha256;
        if (origin.kind == data::catalogue::Kind::oamut)
            record.supported_games = catalogue_mutator_games(
                state->service.snapshot().get(), origin.registry, origin.key
            );
        if (origin.beside) {
            // Beside the release in use. The ordinary installer would ask to
            // replace that folder, or would list the copy as an update.
            std::string reason;
            const std::optional<std::filesystem::path> kept =
                package_install::install_replay_release(
                    state->player_folder, file, record, &reason
                );
            if (!kept && state->log != nullptr)
                state->log(state->log_context, reason);
            return kept.has_value();
        }
        {
            // Before the installer can see the file, so its outcome finds the item.
            const std::lock_guard<std::mutex> guard(state->handed_mutex);
            state->handed.emplace_back(compared_path(file), item);
        }
        package_install::post_package_file(file, record);
        return true;
    }

    /// Takes the item a file was handed over for.
    ///
    /// @param file the file an outcome names
    /// @return the item; nothing for a file the queue did not hand over
    std::optional<uint64_t> take_handed(const std::filesystem::path& file) {
        const std::filesystem::path form = compared_path(file);
        const std::lock_guard<std::mutex> guard(handed_mutex);
        const auto found = std::find_if(handed.begin(), handed.end(), [&](const auto& each) {
            return each.first == form;
        });
        if (found == handed.end())
            return std::nullopt;
        const uint64_t item = found->second;
        handed.erase(found);
        return item;
    }

    /// Finds a package's newest download that has ended, or has not.
    ///
    /// @param registry the registry id
    /// @param key the package key
    /// @param wanted tells whether a state is the one looked for
    /// @return the item; nothing when none is
    std::optional<uint64_t>
    newest(std::string_view registry, std::string_view key, bool (*wanted)(DownloadState)) const {
        std::optional<uint64_t> item;
        for (const DownloadView& queued : downloads->view())
            if (queued.target.registry == registry && queued.target.key == key &&
                wanted(queued.state))
                item = queued.item;
        return item;
    }
};

Session::Session(SessionOptions options, const platform::preferences::Values& values)
    : impl_(std::make_unique<Impl>(options.service)) {
    impl_->service.start();
    DownloadsOptions queue_options;
    queue_options.data_folder = std::move(options.service.data_folder);
    queue_options.language = options.language;
    queue_options.handoff = Impl::hand_over;
    queue_options.handoff_context = impl_.get();
    queue_options.log = options.service.log;
    queue_options.log_context = options.service.log_context;
    impl_->language = std::move(options.language);
    impl_->downloads = std::make_unique<Downloads>(std::move(queue_options));
    pass_install_ids(values);
    if (const std::shared_ptr<const Snapshot> snapshot = impl_->service.snapshot())
        impl_->downloads->start(*snapshot);
}

Session::~Session() = default;

Service& Session::service() noexcept {
    return impl_->service;
}

Downloads& Session::downloads() noexcept {
    return *impl_->downloads;
}

void Session::tick(const SessionFrame& frame) {
    if (frame.developer_mode != impl_->developer_mode) {
        impl_->developer_mode = frame.developer_mode;
        impl_->service.set_developer_mode(frame.developer_mode);
    }
    impl_->downloads->set_match_running(frame.match_running);
    if (frame.language != impl_->language) {
        impl_->language = std::string(frame.language);
        impl_->downloads->set_language(impl_->language);
    }
    for (const package_install::PackageOutcome& outcome : package_install::take_package_outcomes())
        if (const std::optional<uint64_t> item = impl_->take_handed(outcome.file))
            impl_->downloads->report_install(
                *item, install_outcome(outcome.result), outcome.reason
            );
    std::vector<uint64_t> still_offered;
    for (const DownloadView& item : impl_->downloads->view()) {
        if (item.state != DownloadState::failed || item.failure != DownloadFailure::not_offered)
            continue;
        const bool seen =
            std::find(
                impl_->offered_refreshed.begin(), impl_->offered_refreshed.end(), item.item
            ) != impl_->offered_refreshed.end();
        if (!seen)
            impl_->service.refresh(RefreshReason::check_now);
        still_offered.push_back(item.item);
    }
    impl_->offered_refreshed = std::move(still_offered);
}

std::optional<uint64_t> queue_package(
    const Service& service,
    Downloads& downloads,
    std::string_view registry,
    std::string_view key,
    DownloadReason reason,
    const InstallIdSource& install_id,
    std::string* why
) {
    const std::shared_ptr<const Snapshot> snapshot = service.snapshot();
    if (!snapshot) {
        if (why != nullptr)
            *why = "the catalogue has no such package";
        return std::nullopt;
    }
    std::optional<DownloadTarget> target = download_target(*snapshot, registry, key, why);
    if (!target)
        return std::nullopt;
    if (target->install_id == data::registry::InstallIdUse::required) {
        const std::optional<std::string> id = install_id(registry);
        if (!id) {
            if (why != nullptr)
                *why = failure_text(DownloadFailure::install_id_off);
            return std::nullopt;
        }
        downloads.set_install_id(registry, id);
    }
    return downloads.queue(std::move(*target), reason, why);
}

void pass_install_ids(
    const Service& service, Downloads& downloads, const platform::preferences::Values& values
) {
    const std::shared_ptr<const Snapshot> snapshot = service.snapshot();
    if (!snapshot)
        return;
    for (const RegistryView& view : snapshot->registries) {
        const InstallId id = read_install_id(values, view.registry.descriptor.id);
        std::optional<std::string> held;
        if (id.state == InstallIdState::on)
            held = id.text;
        downloads.set_install_id(view.registry.descriptor.id, std::move(held));
    }
}

std::optional<uint64_t> Session::queue(
    std::string_view registry,
    std::string_view key,
    DownloadReason reason,
    const InstallIdSource& install_id,
    std::string* why
) {
    return queue_package(impl_->service, *impl_->downloads, registry, key, reason, install_id, why);
}

void Session::cancel(std::string_view registry, std::string_view key) {
    if (const auto item = impl_->newest(registry, key, [](DownloadState at) { return !ended(at); }))
        impl_->downloads->cancel(*item);
}

void Session::retry(std::string_view registry, std::string_view key) {
    const auto stopped = [](DownloadState at) {
        return at == DownloadState::failed || at == DownloadState::cancelled;
    };
    if (const auto item = impl_->newest(registry, key, stopped))
        impl_->downloads->retry(*item);
}

void Session::pass_install_ids(const platform::preferences::Values& values) {
    content::pass_install_ids(impl_->service, *impl_->downloads, values);
}

} // namespace oa::app::content
