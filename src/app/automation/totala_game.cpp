// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation as the endpoint serves it (totala_game.hpp).
#include "totala_game.hpp"

#include "controls.hpp"
#include "endpoint_events.hpp"
#include "events.hpp"
#include "reports.hpp"
#include "status.hpp"

#include "oa/app/app.hpp"
#include "oa/app/automation/screen.hpp"

#include "oa/app/automation/view.hpp"
#include "oa/core/game_state.h"

#include "oa/ui/frontend_multiplayer/lobby.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace oa::app::automation {
namespace {

namespace mp = oa::ui::frontend_multiplayer;

/// Reads what the game holds now.
///
/// @param check the check host
/// @param host the automation host
/// @param dialogs also read the dialogs over the screen
/// @param read_focus also read which control is focused
/// @return the moment
Observed
observe_game(const CheckHost& check, const AutomationHost& host, bool dialogs, bool read_focus) {
    Observed now;
    fill_observed(check, host, now, dialogs, read_focus);
    return now;
}

/// Returns the game an entry of its table is bound to.
///
/// @param context ServedGameHooks::context
/// @return the game
TotalaGame& bound(void* context) {
    return *static_cast<TotalaGame*>(context);
}

/// Returns the running match's Game block.
///
/// @param game the game
/// @return the block; null while no match runs
const oa::Game* match_block(const TotalaGame& game) {
    const AutomationHost& host = game.automation;
    return host.match_game != nullptr ? host.match_game(host.context) : nullptr;
}

/// Answers match: the running match, as write_match writes it; with
/// "state_hash": true, its saved-state digest too.
void answer_match(void* context, Endpoint& /*endpoint*/, const Request& request, Answer& answer) {
    const Json* asked = request.fields.find("state_hash");
    if (asked != nullptr && asked->type() != JsonType::null && !asked->boolean()) {
        answer.refuse("bad_request", "state_hash is true or false", "state_hash");
        return;
    }
    const AutomationHost& host = bound(context).automation;
    const oa::World* match = host.match_world(host.context);
    std::optional<uint64_t> digest;
    if (match != nullptr && asked != nullptr && asked->boolean().value_or(false))
        digest = host.match_digest(host.context);
    write_match(answer.json, match, digest);
}

/// Answers room: the battle room, as write_room writes it.
void answer_room(
    void* context, Endpoint& /*endpoint*/, const Request& /*request*/, Answer& answer
) {
    const CheckHost& host = bound(context).check;
    write_room(
        answer.json, &mp::multiplayer_lobby(), host.screen(host.context) == mp::kScreenBattleroom
    );
}

/// Returns the process's event watch, which the endpoint's work fills.
///
/// @return the one watch
EventWatch& event_watch() noexcept {
    static EventWatch watch;
    return watch;
}

/// Sends the events of one frame: what changed since the last one.
void send_events(void* context, Endpoint& endpoint) {
    const TotalaGame& game = bound(context);
    const std::string shown = screen_name(game.check.screen(game.check.context));
    EventWatch& watch = event_watch();
    // The dialogs are read from the screen's controls, only for the frame
    // whose screen event names them. The status stream may name the screen
    // on a frame the endpoint does not.
    const bool dialogs =
        screen_event_due(watch, shown) || (status_following() && status_screen_due(shown));
    // The focus is read only while this client asked for it. The status
    // stream, fed the same moment below, refuses the focus kind.
    const bool read_focus = endpoint.subscribed(event_kind::focus);
    const Observed now = observe_game(game.check, game.automation, dialogs, read_focus);
    watch_events(watch, now, endpoint_hooks(endpoint));
    if (status_following())
        status_on_observed(now);
}

/// Moves a multiplayer list a whole page when its bar's arrow is pressed.
///
/// The arrows are reported so a program can reach a row that starts off the
/// page. One step of the knob does not bring a new row on. A player's own
/// click never comes through an input request, and still steps once.
bool take_press(void* /*context*/, int32_t x, int32_t y, bool down) {
    if (!mp::multiplayer_list_page_arrow(x, y))
        return false;
    if (down)
        (void)mp::multiplayer_scroll_list_page(x, y);
    return true;
}

} // namespace

TotalaGame::TotalaGame(Runtime& runtime)
    : check(oa::app::check_host(runtime)), automation(oa::app::automation_host(runtime)),
      fixed_clock(runtime_options(runtime).fixed_clock) {
}

ServedGameHooks TotalaGame::hooks() {
    ServedGameHooks hooks;
    hooks.game = "totala";
    hooks.context = this;
    hooks.window = [](void* context) {
        const CheckHost& host = bound(context).check;
        return host.window_id(host.context);
    };
    hooks.screen = [](void* context) {
        const CheckHost& host = bound(context).check;
        return screen_name(host.screen(host.context));
    };
    hooks.frontend_state = [](void* context) -> int32_t {
        const CheckHost& host = bound(context).check;
        return host.frontend_state(host.context);
    };
    hooks.pointer = [](void* context, int32_t* x, int32_t* y) {
        const CheckHost& host = bound(context).check;
        host.cursor(host.context, x, y);
    };
    hooks.camera = [](void* context, int32_t* x, int32_t* y) {
        const TotalaGame& game = bound(context);
        const oa::Game* match = game.check.screen(game.check.context) == screen_id(Screen::match)
                                    ? match_block(game)
                                    : nullptr;
        if (match == nullptr)
            return false;
        *x = match->camera_x;
        *y = match->camera_y;
        return true;
    };
    hooks.controls = [](void* context, std::vector<AutomationControl>& controls) {
        const TotalaGame& game = bound(context);
        collect_controls(game.check, game.automation, controls);
    };
    hooks.hovered = [](void* context) -> const char* {
        const AutomationHost& host = bound(context).automation;
        return host.hovered != nullptr ? host.hovered(host.context) : nullptr;
    };
    hooks.preferences = [](void* context) {
        const AutomationHost& host = bound(context).automation;
        return host.preferences(host.context);
    };
    hooks.preferences_file = [](void* context) {
        const AutomationHost& host = bound(context).automation;
        return host.preferences_file(host.context);
    };
    hooks.tick = [](void* context) -> uint32_t {
        const oa::Game* match = match_block(bound(context));
        return match != nullptr ? match->tick : 0;
    };
    hooks.fixed_clock = [](void* context) { return bound(context).fixed_clock; };
    hooks.match = answer_match;
    hooks.room = answer_room;
    hooks.screen_watch = [](void* /*context*/) -> ScreenWatch* { return &event_watch(); };
    hooks.send_events = send_events;
    hooks.start_capture = [](void* context, oa::ui::frontend_renderer::Surface* into) {
        const AutomationHost& host = bound(context).automation;
        return host.start_frame_capture(host.context, into);
    };
    hooks.stop_capture = [](void* context, const oa::ui::frontend_renderer::Surface* into) {
        const AutomationHost& host = bound(context).automation;
        host.stop_frame_capture(host.context, into);
    };
    hooks.composed = [](void* context) {
        const CheckHost& host = bound(context).check;
        return host.surface(host.context);
    };
    hooks.hold_key = [](void* context, uint32_t scancode, bool down) {
        const AutomationHost& host = bound(context).automation;
        host.hold_key(host.context, scancode, down);
    };
    hooks.hold_buttons = [](void* context, uint32_t buttons) {
        const AutomationHost& host = bound(context).automation;
        host.hold_buttons(host.context, buttons);
    };
    hooks.take_press = take_press;
    hooks.quit = [](void* context) {
        const AutomationHost& host = bound(context).automation;
        host.quit(host.context);
    };
    return hooks;
}

void send_loading_events(Endpoint& endpoint, std::span<const uint8_t> rows) {
    const AutomationHost& host = bound(endpoint.game().context).automation;
    const oa::World* match = host.match_world != nullptr ? host.match_world(host.context) : nullptr;
    watch_loading(event_watch(), match, rows, endpoint_hooks(endpoint));
    if (status_following())
        status_on_loading(match, rows);
}

void send_match_gone(Endpoint& endpoint) {
    watch_match_gone(event_watch(), endpoint_hooks(endpoint));
    if (status_following())
        status_on_match_gone();
}

void report_status_frame(Runtime& runtime) {
    if (!status_following())
        return;
    const CheckHost check = oa::app::check_host(runtime);
    const AutomationHost host = oa::app::automation_host(runtime);
    const std::string shown = screen_name(check.screen(check.context));
    const Observed now = observe_game(check, host, status_screen_due(shown), false);
    status_on_observed(now);
}

} // namespace oa::app::automation
