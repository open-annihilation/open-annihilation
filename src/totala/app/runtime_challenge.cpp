// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The download check on the OA layer. Once a frame, tell_challenges hands
// the download queue and the Library's demos to the layer's ChallengeWatch
// (oa/ui/oa_layer/challenge_screen.hpp), which shows one window over the menu
// that is open for the item that is waiting on a check. A check that arrives
// during a game waits until the next menu. --check-challenge replaces the
// queue with the probe below.

#include "library_host.hpp"
#include "oa_layer.hpp"

#include "oa/app/runtime.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/oa_layer/challenge_screen.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace content = oa::app::content;

/// The queue --check-challenge installs in place of the download queue.
struct ChallengeProbe {
    uint64_t (*generation)(void* context) = nullptr;
    std::vector<content::DownloadView> (*items)(void* context) = nullptr;
    void (*cancel_item)(void* context, uint64_t item) = nullptr;
    void (*retry_item)(void* context, uint64_t item) = nullptr;
    void* context = nullptr;
    bool installed = false; ///< true while the check's queue stands in
};

ChallengeProbe probe;
oa::ui::oa_layer::ChallengeWatch watch;

} // namespace

void Runtime::set_challenge_probe(
    uint64_t (*generation)(void* context),
    std::vector<content::DownloadView> (*items)(void* context),
    void (*cancel_item)(void* context, uint64_t item),
    void (*retry_item)(void* context, uint64_t item),
    void* context
) {
    probe.generation = generation;
    probe.items = items;
    probe.cancel_item = cancel_item;
    probe.retry_item = retry_item;
    probe.context = context;
    probe.installed = generation != nullptr && items != nullptr;
}

void Runtime::tell_challenges() {
    oa::ui::oa_layer::ChallengeQueue queue;
    if (probe.installed) {
        queue.generation = [] { return probe.generation(probe.context); };
        queue.items = [] { return probe.items(probe.context); };
        queue.cancel = [](uint64_t item) {
            if (probe.cancel_item != nullptr)
                probe.cancel_item(probe.context, item);
        };
        queue.retry = [](uint64_t item) {
            if (probe.retry_item != nullptr)
                probe.retry_item(probe.context, item);
        };
    } else if (content_) {
        queue.generation = [this] { return content_downloads().generation(); };
        queue.items = [this] { return content_downloads().view(); };
        queue.cancel = [this](uint64_t item) { content_downloads().cancel(item); };
        queue.retry = [this](uint64_t item) { content_downloads().retry(item); };
    }
    queue.press_demo = [this](oa::ui::library::GameSlot demo) {
        auto& games = library_host().model.inputs.games;
        (void)oa::ui::game_switch::press_game(demo, false, games);
        games = oa::ui::game_switch::current_games();
    };
    queue.open = [this](const std::string& page) { open_web_link(page); };
    queue.can_open = web_address_available();
    // Closing it for a match cancels nothing: the same check opens again on
    // the next menu.
    const bool playing = screen_ == Screen::match || screen_ == Screen::loading;
    (void)watch.follow(oa_layer(), std::move(queue), library_host().model.inputs.games, playing);
}

} // namespace oa::app
