// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's packages and Watch for the Library's shared replay feed.

#include "library_host.hpp"
#include "oa_layer.hpp"

#include "oa/app/shell/user_folder.hpp"

namespace oa::app {

/// Identifies the installed content used when checking a replay's needs.
std::string index_pass_content_stamp(Runtime& runtime);

content::ReplayAccess Runtime::LibraryHost::replay_access(Runtime& runtime) {
    content::ReplayAccess source;
    source.game = data::replays::ReplayGame::totala;
    source.origin = runtime.options_.core_prime_api;
    source.recordings = runtime.user_folder_ / std::string(recordings_folder_name);
    source.language = runtime.shown_language().tag;
    source.open = runtime.oa_layer().find(library_screen_name) != nullptr;
    source.snapshot = [&runtime] { return runtime.content_service().snapshot(); };
    source.install = [&runtime](std::string_view id) { return runtime.content_install_id(id); };
    source.scan = [this, &runtime] { scan_replays(runtime); };
    source.stamp = [&runtime] { return index_pass_content_stamp(runtime); };
    source.gaps = [this, &runtime](const data::replays::Replay& replay) {
        return replay_gaps(runtime, replay);
    };
    source.watch = [this, &runtime](
                       const std::string& relative,
                       const std::filesystem::path& file,
                       const data::replays::Replay& replay
                   ) {
        if (queue_replay_get(runtime, relative, file, replay, std::nullopt) == ReplayFetch::watch)
            (void)start_replay_watch(runtime, relative, std::nullopt);
    };
    return source;
}

void Runtime::LibraryHost::pump_core_prime(Runtime& runtime) {
    pump_core_share(runtime);
    if (!replays_held)
        replay_feed.pump(replay_access(runtime));
}

void Runtime::LibraryHost::open_core_replay(Runtime& runtime, const std::string& id) {
    replay_feed.open(replay_access(runtime), id);
}

} // namespace oa::app
