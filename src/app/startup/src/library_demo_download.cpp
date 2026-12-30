// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/library_demo_download.hpp"

#include "oa/app/shell/start_options.hpp"
#include "oa/app/content/demo_download.hpp"
#include "oa/app/content/settings.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/library/text.hpp"

#if defined(OA_LIBRARY_DEMO_FIXTURE)
#include "demo_registry.hpp"
#endif

#include <array>
#include <exception>
#include <optional>
#include <utility>

namespace oa::app {
namespace {

using Slot = ui::library::GameSlot;
namespace words = ui::library::words;
namespace preferences = platform::preferences;
using data::languages::interface_text;

/// Gives the short reason that fits beneath the title.
std::string_view problem(content::DownloadFailure reason) {
    using Failure = content::DownloadFailure;
    switch (reason) {
    case Failure::unreachable:
        return words::game_unavailable;
    case Failure::not_offered:
        return words::game_demo_unavailable;
    case Failure::install_id_off:
        return words::game_downloads_off;
    case Failure::no_space:
        return words::game_no_space;
    case Failure::hash_mismatch:
    case Failure::server_file_differs:
        return words::game_verification_failed;
    case Failure::challenge_expired:
        return words::game_verification_expired;
    case Failure::install_failed:
    case Failure::disk_error:
        return words::game_save_failed;
    default:
        return words::game_download_failed;
    }
}

#if defined(OA_LIBRARY_DEMO_FIXTURE)
/// Serves the same signed catalogue and cabinet as Game files, one step at a time.
/// All preferences, caches and installs belong to this check's temporary folder.
struct DemoSite {
    Demo ta{demo_1997, nullptr};
    Demo kingdoms{kingdoms_demo, nullptr, 2 * content::download_step_bytes};
    Registry site{ta, kingdoms};
    content::DemoSource source{
        site.options.builtin_folder, "ridge", now, {ta.release, kingdoms.release}
    };
};
#endif

} // namespace

struct LibraryDemoDownload::State {
    const StartOptions& options;
    const content::DemoSource* local{};
#if defined(OA_LIBRARY_DEMO_FIXTURE)
    std::unique_ptr<DemoSite> example{};
    bool asked{}; ///< the example's registry has asked for its check
#endif
    std::array<fs::path, 4> folders{};
    std::array<std::string_view, 4> errors{};
    std::array<std::optional<ui::library::GameCheck>, 4> checks{}; ///< each row's check
    Slot slot{};
    bool changed{};
    bool started{};
    /// The player took Install back before the catalogue answered. Nothing is
    /// downloaded, and the row still says why when the demo is not offered.
    bool withdrawn{};
    std::unique_ptr<content::Service> service{};
    std::unique_ptr<content::DemoDownload> demo{};

    /// Keeps the shell's choices for both rows.
    State(const StartOptions& launch, const content::DemoSource* source)
        : options(launch), local(source) {}

    /// Releases the queue before its catalogue, and remembers the outcome.
    void finish(std::string_view error = {}) {
        errors[static_cast<std::size_t>(slot)] = error;
        demo.reset();
        service.reset();
        started = false;
        withdrawn = false;
        changed = true;
    }

    /// Requests only the chosen demo's registry and only on a player's press.
    void begin() {
        content::ServiceOptions catalogues;
        fs::path profile;
#if defined(OA_LIBRARY_DEMO_FIXTURE)
        // "check" has the registry ask for the check that the player is a
        // person, in a run of either game, and "check-expires" has the first
        // such check run out. "check-slowly" answers with its list after a
        // while and then asks, too. "not-offered" lists other files than the
        // published installers, after a while. "1" sends the file slowly.
        const auto fixture = platform::environment_value("OA_LIBRARY_DEMO_FIXTURE").value_or("");
        const bool asks =
            fixture == "check" || fixture == "check-slowly" || fixture == "check-expires";
        const bool refuses = fixture == "not-offered";
        if (!local && (asks || refuses || (options.check_library && fixture == "1"))) {
            example = std::make_unique<DemoSite>();
            if (refuses)
                example->source.releases = content::DemoSource{}.releases;
            local = &example->source;
        }
        if (example) {
            const Demo& chosen = slot == ui::library::slot_of(oa::platform::GameId::totala, true)
                                     ? example->ta
                                     : example->kingdoms;
            if (refuses) {
                example->site.list_slowly();
            } else if (asks) {
                if (fixture == "check-slowly")
                    example->site.list_slowly();
                example->site.issue(chosen);
                const bool first = !std::exchange(asked, true);
                example->site.ask_for_check(
                    first && fixture == "check-expires" ? "expired" : "solved"
                );
            } else {
                example->site.issue_slow(chosen);
            }
            catalogues = example->site.options;
            profile = example->site.preferences;
        } else
#endif
        {
            if (!local && (options.check_library || options.headless_check || options.unattended ||
                           options.remote_controlled || !options.input_events.empty() ||
                           unattended_environment(
                               platform::environment_value("CI").value_or(""),
                               platform::environment_value("SDL_VIDEO_DRIVER").value_or("")
                           )))
                return finish(words::game_downloads_off);
            profile = preference_file(options.preferences_file);
            std::string note;
            catalogues.player_folder = own_user_folder(
                options.user_folder,
                options.preferences_file,
                profile,
                preferences::load(profile),
                note
            );
            catalogues.data_folder =
                options.data_dir ? *options.data_dir : preferences::data_directory();
        }

        const auto source = local ? *local : content::DemoSource::shipped();
        const auto& release = source.release(ui::library::game_of(slot));
        if (content::read_install_id(preferences::load(profile), source.registry).state ==
            content::InstallIdState::off)
            return finish(words::game_downloads_off);
        if (catalogues.player_folder.empty() || catalogues.data_folder.empty())
            return finish(words::game_save_failed);
        if (source.builtin_folder.empty())
            return finish(words::game_unavailable);

        // Each demo has its own game id. The running game's catalogue omits it.
        catalogues.game_id = release.folder_name;
        catalogues.builtin_folder = source.builtin_folder;
        catalogues.clock = source.clock;
        catalogues.automatic = false;
        service = std::make_unique<content::Service>(catalogues);
        service->start();
        service->refresh(content::RefreshReason::check_now, source.registry);
        content::DownloadsOptions downloads;
        downloads.data_folder = catalogues.data_folder;
        downloads.clock = source.clock;
        demo = std::make_unique<content::DemoDownload>(
            *service, downloads, catalogues.player_folder, profile, release, source.registry
        );
    }

    /// Starts once the catalogue answers, then polls through the archive check.
    void poll() {
        if (!demo || !demo->poll())
            return;
        changed = true;
        auto& check = checks[static_cast<std::size_t>(slot)];
        const auto& item = demo->transfer();
        if (item.challenge)
            check = {
                item.target.registry_name, item.challenge->code, item.challenge->verify_url, false
            };
        // The window keeps the code of a check that ran out, and offers another.
        if (check)
            check->expired = item.state == content::DownloadState::failed &&
                             item.failure == content::DownloadFailure::challenge_expired;
        if (check && !item.challenge && !check->expired)
            check.reset();
        if (demo->busy())
            return;
        const auto index = static_cast<std::size_t>(slot);
        if (!started) {
            if (!demo->offered())
                return finish(
                    demo->status().empty() ? words::game_demo_unavailable : words::game_unavailable
                );
            if (withdrawn)
                return finish();
            demo->start(data::languages::interface_language().tag);
            started = demo->downloading();
            if (!started)
                finish(words::game_download_failed);
            return;
        }
        if (!demo->installed().empty())
            folders[index] = demo->installed();
        finish(demo->status().empty() ? std::string_view{} : problem(demo->transfer().failure));
    }
};

LibraryDemoDownload::LibraryDemoDownload(
    const StartOptions& options, const content::DemoSource* local
)
    : state_(std::make_unique<State>(options, local)) {
}

LibraryDemoDownload::~LibraryDemoDownload() = default;

void LibraryDemoDownload::press(Slot slot) {
    if (slot != ui::library::slot_of(oa::platform::GameId::totala, true) &&
        slot != ui::library::slot_of(oa::platform::GameId::kingdoms, true))
        return;
    auto& state = *state_;
    if (state.demo && state.slot == slot) {
        if (state.started) {
            state.demo->cancel();
        } else {
            state.withdrawn = !state.withdrawn;
            state.changed = true;
        }
        return;
    }
    if (state.demo) {
        if (!state.withdrawn)
            return;
        state.finish();
    }
    const auto index = static_cast<std::size_t>(slot);
    if (!state.folders[index].empty())
        return;
    state.slot = slot;
    state.errors[index] = {};
    state.checks[index].reset();
    state.changed = true;
    try {
        state.begin();
    } catch (const std::exception&) {
        state.finish(words::game_download_failed);
    }
}

bool LibraryDemoDownload::update(ui::library::Games& games) {
    auto& state = *state_;
    state.poll();
    for (const auto slot :
         {ui::library::slot_of(oa::platform::GameId::totala, true),
          ui::library::slot_of(oa::platform::GameId::kingdoms, true)}) {
        const auto index = static_cast<std::size_t>(slot);
        auto& row = games.rows[index];
        if (!state.folders[index].empty())
            row.installed = true;
        row.error =
            state.errors[index].empty() ? std::string_view{} : interface_text(state.errors[index]);
        row.installing = state.demo && state.slot == slot && !state.withdrawn;
        row.percent = -1;
        row.status.clear();
        row.verification.clear();
        row.check = state.checks[index];
        if (!row.installing)
            continue;
        const auto& item = state.demo->transfer();
        if (item.challenge) {
            row.status = interface_text("Enter this code on the verification page.");
            row.verification = item.challenge->address + " · " + item.challenge->code;
        } else if (item.state == content::DownloadState::handing_over)
            row.status = interface_text(words::game_unpacking);
        else if (item.target.size)
            row.percent = static_cast<int>(item.done * 100 / item.target.size);
    }
    return std::exchange(state.changed, false);
}

const fs::path& LibraryDemoDownload::installed(Slot slot) const {
    return state_->folders[static_cast<std::size_t>(slot)];
}

} // namespace oa::app
