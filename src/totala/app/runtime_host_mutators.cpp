// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a guest can fetch of the host's mutator list, and the one press that
// queues those releases. Nothing here is drawn: the battle room's screen
// reads host_mutators_fetch and calls fetch_host_mutators.

#include "oa/app/runtime.hpp"

#include "oa/app/content/service.hpp"

#include "oa/app/content/room_packages.hpp"
#include "oa/data/catalogue/catalogue.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/netgame/presence.hpp"
#include "oa/ui/frontend_multiplayer/host_mutators.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app {

namespace mp = oa::ui::frontend_multiplayer;
namespace room_downloads = oa::app::content::room;
using room_downloads::TrackedFetch;

struct Runtime::HostMutatorFetchState {
    std::vector<TrackedFetch> tracks{}; ///< one followed download per mutator of the list
    /// The Mutators folder's last write when the listing was last read again;
    /// nothing before that, or while the folder cannot be read.
    std::optional<std::filesystem::file_time_type> listing_stamp{};
    /// The rows of this tick. Empty means the read ran and found nothing.
    /// Nothing means this tick has not read yet.
    std::optional<std::vector<Runtime::HostMutatorFetch>> shown{};
    std::size_t tick_reads = 0;   ///< reads since this tick began
    bool tick_pressed = false;    ///< fetch_host_mutators ran this tick
    std::size_t window_reads = 0; ///< reads since the last count was logged
    std::size_t window_ticks = 0; ///< ticks since the last count was logged
    std::size_t window_most = 0;  ///< the most reads of one tick without a press
    std::chrono::steady_clock::time_point window_start{}; ///< when the count began
};

void Runtime::destroy_host_mutator_fetch_state(HostMutatorFetchState* state) noexcept {
    delete state;
}

Runtime::HostMutatorFetchState& Runtime::ensure_host_mutator_fetches() {
    if (host_mutator_fetch_state_ == nullptr) {
        std::unique_ptr<HostMutatorFetchState, void (*)(HostMutatorFetchState*) noexcept> made{
            new HostMutatorFetchState, destroy_host_mutator_fetch_state
        };
        host_mutator_fetch_state_ = std::move(made);
    }
    return *host_mutator_fetch_state_;
}

void Runtime::drop_host_mutator_fetch_cache() {
    if (host_mutator_fetch_state_ == nullptr)
        return;
    HostMutatorFetchState& held = *host_mutator_fetch_state_;
    held.shown.reset();
    // The tick that ended joins the count. A press reads again by design,
    // so its tick does not set the most.
    held.window_reads += held.tick_reads;
    if (!held.tick_pressed)
        held.window_most = std::max(held.window_most, held.tick_reads);
    ++held.window_ticks;
    held.tick_reads = 0;
    held.tick_pressed = false;
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    if (held.window_reads == 0) {
        held.window_ticks = 0;
        held.window_start = now;
        return;
    }
    // One line a second while the rows are read, not one a tick.
    if (now - held.window_start < std::chrono::seconds(1))
        return;
    std::cerr << "open-annihilation: host mutators: read "
              << std::to_string(held.window_reads) + " times in " +
                     std::to_string(held.window_ticks) + " ticks, at most " +
                     std::to_string(held.window_most) + " in a tick\n";
    held.window_reads = 0;
    held.window_ticks = 0;
    held.window_most = 0;
    held.window_start = now;
}

std::vector<Runtime::HostMutatorFetch> Runtime::host_mutators_fetch() {
    HostMutatorFetchState& held = ensure_host_mutator_fetches();
    if (held.shown)
        return *held.shown;

    std::vector<HostMutatorFetch> rows;
    netgame::PresenceLoadoutAssembly assembly;
    ++held.tick_reads;
    if (!mp::multiplayer_room_mutators(&assembly) || !netgame::presence_assembly_whole(assembly)) {
        held.shown = rows;
        return *held.shown;
    }

    // The battle room asks every frame. The installer reads the listing
    // again after each mutator it installs; a folder changed by hand is read
    // again when its last write moves, not on every call.
    std::error_code stamp_error;
    const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(
        user_folder_ / std::string(oa::data::mutator_library::mutators_folder_name), stamp_error
    );
    if (stamp_error || !held.listing_stamp || *held.listing_stamp != stamp) {
        reload_installed_mutators();
        if (stamp_error)
            held.listing_stamp.reset();
        else
            held.listing_stamp = stamp;
    }
    const oa::data::mutator_library::Listing& listing = installed_mutators();
    held.shown = room_downloads::mutator_rows(
        assembly.mutators,
        listing,
        content_service(),
        preference_values_,
        content_downloads().view(),
        held.tracks
    );
    return *held.shown;
}

void Runtime::fetch_host_mutators() {
    HostMutatorFetchState& held = ensure_host_mutator_fetches();
    held.shown.reset();
    held.tick_pressed = true;
    for (TrackedFetch& track : held.tracks) {
        if (track.item == 0)
            track.failure.clear();
    }

    room_downloads::fetch_mutators(
        host_mutators_fetch(),
        content_service(),
        preference_values_,
        held.tracks,
        [this](auto registry, auto key, auto& why) {
            return queue_download(registry, key, content::DownloadReason::offered_in_lobby, &why);
        }
    );
    held.shown.reset();
}

mp::MutatorOffer Runtime::mutator_offer(const mp::HostMutator& mutator) {
    return room_downloads::mutator_offer(content_service(), preference_values_, mutator);
}

} // namespace oa::app
