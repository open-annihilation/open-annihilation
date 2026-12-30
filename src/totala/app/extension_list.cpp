// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the Total Annihilation table's hooks are combined: each hook of the
// combined table calls the extensions' own by the rules extension.hpp gives.
#include "oa/app/extension_list.hpp"

#include "oa/sim/messages.hpp"
#include "oa/ui/console/console.hpp"
#include "oa/ui/hud/team_panels.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace oa::app {

namespace {

// The owners of a host's entries: for each pointer-sized entry, the name of
// the extension that set it, or null while none has.
template <typename Host>
using EntryOwners = std::array<const char*, sizeof(Host) / sizeof(void*)>;

struct TotalaState final : ExtensionListState<Extension> {
    void combine() override;

    // The frontend's launch values, copied from the answers the combined
    // frontend_entry gives.
    std::string entry_game_name{};
    std::string entry_nickname{};
    // Which extension set each entry of the hosts message_hooks,
    // console_host and team_panel_host fill.
    EntryOwners<sim::messages::Hooks> message_hook_owners{};
    EntryOwners<ui::console::ConsoleHost> console_host_owners{};
    EntryOwners<ui::hud::TeamPanelHost> team_panel_host_owners{};
};

// A host entry's name, by its offset in the host.
struct EntryName {
    std::size_t offset{};
    const char* name{};
};

constexpr EntryName kMessageHookNames[] = {
    {offsetof(sim::messages::Hooks, context), "context"},
    {offsetof(sim::messages::Hooks, play_sound), "play_sound"},
    {offsetof(sim::messages::Hooks, refresh_panel), "refresh_panel"},
    {offsetof(sim::messages::Hooks, translate), "translate"},
    {offsetof(sim::messages::Hooks, random), "random"},
    {offsetof(sim::messages::Hooks, share_chat), "share_chat"},
    {offsetof(sim::messages::Hooks, record_chat), "record_chat"},
    {offsetof(sim::messages::Hooks, game_kind), "game_kind"},
    {offsetof(sim::messages::Hooks, center_camera), "center_camera"},
    {offsetof(sim::messages::Hooks, shared_chat_line), "shared_chat_line"},
    {offsetof(sim::messages::Hooks, shared_chat_line_bytes), "shared_chat_line_bytes"},
    {offsetof(sim::messages::Hooks, share_seat_chat), "share_seat_chat"},
};

constexpr EntryName kConsoleHostNames[] = {
    {offsetof(ui::console::ConsoleHost, context), "context"},
    {offsetof(ui::console::ConsoleHost, post_message), "post_message"},
    {offsetof(ui::console::ConsoleHost, player_info_changed), "player_info_changed"},
    {offsetof(ui::console::ConsoleHost, extension_context), "extension_context"},
    {offsetof(ui::console::ConsoleHost, extend), "extend"},
};

constexpr EntryName kTeamPanelHostNames[] = {
    {offsetof(ui::hud::TeamPanelHost, context), "context"},
    {offsetof(ui::hud::TeamPanelHost, alliance_changed), "alliance_changed"},
    {offsetof(ui::hud::TeamPanelHost, setup_changed), "setup_changed"},
    {offsetof(ui::hud::TeamPanelHost, remove_player), "remove_player"},
    {offsetof(ui::hud::TeamPanelHost, game_changed), "game_changed"},
    {offsetof(ui::hud::TeamPanelHost, resources_given), "resources_given"},
    {offsetof(ui::hud::TeamPanelHost, sight_shared), "sight_shared"},
    {offsetof(ui::hud::TeamPanelHost, tournament_game), "tournament_game"},
};

/// Returns the list state a combined hook is given as its context.
///
/// @param context Extension::context of the combined table
/// @return the state
TotalaState& state_of(void* context) {
    return *static_cast<TotalaState*>(context);
}

/// Tells whether a text is null or empty.
///
/// @param text the text
/// @return true for null or ""
bool no_text(const char* text) {
    return text == nullptr || text[0] == '\0';
}

/// Calls a hook of every extension that fills it, in list order.
///
/// @param context Extension::context of the combined table
/// @param hook the hook
/// @param arguments what follows the context
template <typename Hook, typename... Arguments>
void call_every(void* context, Hook Extension::* hook, Arguments&... arguments) {
    call_every_extension(state_of(context), hook, arguments...);
}

/// Asks the extensions that fill a hook, the last in the list first, until
/// one answers true.
///
/// @param context Extension::context of the combined table
/// @param hook the hook
/// @param arguments what follows the context
/// @return true when an extension answered true
template <typename Hook, typename... Arguments>
bool first_to_take(void* context, Hook Extension::* hook, Arguments&... arguments) {
    return first_extension_to_take(state_of(context), hook, arguments...);
}

/// Asks the extensions that fill a hook, the last in the list first, for
/// a text, until one gives one that `none` does not reject.
///
/// @param context Extension::context of the combined table
/// @param hook the hook
/// @param none tells the answers that count as none
/// @param arguments what follows the context
/// @return the first text taken, or null
template <typename Hook, typename... Arguments>
const char* first_text(
    void* context, Hook Extension::* hook, bool (*none)(const char*), Arguments&... arguments
) {
    return first_extension_answer(
        state_of(context),
        hook,
        [none](const char* text) { return !none(text); },
        nullptr,
        arguments...
    );
}

/// Tells whether a text is null.
///
/// @param text the text
/// @return true for null
bool null_text(const char* text) {
    return text == nullptr;
}

/// Calls a hook that fills a host, in list order, holding each entry of the
/// host to one extension.
///
/// Throws std::runtime_error naming both extensions when an extension
/// changes an entry that another has set, in this call or an earlier one.
///
/// @param context Extension::context of the combined table
/// @param hook the hook
/// @param owners which extension set each entry
/// @param names the names of the entries a message names
/// @param what the host, as a message names it
/// @param[in,out] runtime the running app
/// @param[in,out] host the host being filled
template <typename Host, std::size_t NameCount>
void fill_host(
    void* context,
    void (*Extension::*hook)(void*, Runtime&, Host&),
    EntryOwners<Host>& owners,
    const EntryName (&names)[NameCount],
    const char* what,
    Runtime& runtime,
    Host& host
) {
    static_assert(std::is_trivially_copyable_v<Host> && sizeof(Host) % sizeof(void*) == 0);
    constexpr std::size_t kEntries = sizeof(Host) / sizeof(void*);
    for (const auto& extension : state_of(context).extensions) {
        if (extension.table.*hook == nullptr)
            continue;
        std::array<uintptr_t, kEntries> before{};
        std::memcpy(before.data(), &host, sizeof host);
        (extension.table.*hook)(extension.table.context, runtime, host);
        std::array<uintptr_t, kEntries> after{};
        std::memcpy(after.data(), &host, sizeof host);
        for (std::size_t entry = 0; entry < kEntries; ++entry) {
            if (before[entry] == after[entry])
                continue;
            const char* owner = owners[entry];
            if (owner != nullptr && std::strcmp(owner, extension.registered.name) != 0) {
                std::string name = "an entry";
                for (const auto& known : names)
                    if (known.offset == entry * sizeof(void*))
                        name = known.name;
                throw std::runtime_error(
                    std::string("the extensions ") + owner + " and " + extension.registered.name +
                    " both set " + name + " of " + what + ", which one extension at most may set"
                );
            }
            owners[entry] = extension.registered.name;
        }
    }
}

void TotalaState::combine() {
    entry_game_name.clear();
    entry_nickname.clear();
    message_hook_owners = {};
    console_host_owners = {};
    team_panel_host_owners = {};
    TotalaState& state = *this;
    combined.context = this;
    combine_hook(state, &Extension::register_screens, [](void* context, ScreenRegistry* registry) {
        call_every(context, &Extension::register_screens, registry);
    });
    combine_hook(
        state, &Extension::register_settings_pages, [](void* context, SettingsRegistry* registry) {
            call_every(context, &Extension::register_settings_pages, registry);
        }
    );
    combine_hook(state, &Extension::frontend_entry, [](void* context, FrontendEntry& entry) {
        auto& list = state_of(context);
        const char* game_name = nullptr;
        const char* nickname = nullptr;
        for (auto extension = list.extensions.rbegin(); extension != list.extensions.rend();
             ++extension) {
            if (extension->table.frontend_entry == nullptr)
                continue;
            FrontendEntry given{};
            extension->table.frontend_entry(extension->table.context, given);
            if (game_name == nullptr && !no_text(given.game_name)) {
                list.entry_game_name = given.game_name;
                game_name = list.entry_game_name.c_str();
            }
            if (nickname == nullptr && !no_text(given.nickname)) {
                list.entry_nickname = given.nickname;
                nickname = list.entry_nickname.c_str();
            }
        }
        entry.game_name = game_name;
        entry.nickname = nickname;
    });
    if (const auto owner = only_owner(state, &Extension::frontend_states, "frontend_states");
        owner < state.extensions.size())
        state.combined.frontend_states = [](void* context,
                                            ui::frontend_state::StateHandler& handler) {
            call_every(context, &Extension::frontend_states, handler);
        };
    combine_hook(
        state,
        &Extension::run_mode,
        [](void* context, Runtime& runtime, RunPhase phase, int& exit_code) {
            return first_to_take(context, &Extension::run_mode, runtime, phase, exit_code);
        }
    );
    combine_hook(state, &Extension::start_scene, [](void* context, Runtime& runtime) {
        return first_to_take(context, &Extension::start_scene, runtime);
    });
    combine_hook(state, &Extension::select_multiplayer, [](void* context, Runtime& runtime) {
        return first_extension_answer(
            state_of(context),
            &Extension::select_multiplayer,
            [](MultiplayerSelection answer) {
                return answer == MultiplayerSelection::frontend ||
                       answer == MultiplayerSelection::taken;
            },
            MultiplayerSelection::unavailable,
            runtime
        );
    });
    if (const auto owner = only_owner(state, &Extension::frontend_game, "frontend_game");
        owner < state.extensions.size())
        state.combined.frontend_game = [](void* context) -> oa::Game* {
            for (const auto& extension : state_of(context).extensions)
                if (extension.table.frontend_game != nullptr)
                    return extension.table.frontend_game(extension.table.context);
            return nullptr;
        };
    combine_hook(state, &Extension::keep_stored_password, [](void* context) {
        bool keep = false;
        for (const auto& extension : state_of(context).extensions)
            if (extension.table.keep_stored_password != nullptr &&
                extension.table.keep_stored_password(extension.table.context))
                keep = true;
        return keep;
    });
    combine_hook(state, &Extension::check_multiplayer_menu, [](void* context, Runtime& runtime) {
        call_every(context, &Extension::check_multiplayer_menu, runtime);
    });
    combine_hook(state, &Extension::state, [](void* context, const Runtime& runtime) {
        uint32_t bits = 0;
        for (const auto& extension : state_of(context).extensions)
            if (extension.table.state != nullptr)
                bits |= extension.table.state(extension.table.context, runtime);
        return bits;
    });
    combine_hook(state, &Extension::simulation_step, [](void* context, Runtime& runtime) {
        return first_to_take(context, &Extension::simulation_step, runtime);
    });
    combine_hook(state, &Extension::outcome_ready, [](void* context, Runtime& runtime) {
        bool ready = true;
        for (const auto& extension : state_of(context).extensions)
            if (extension.table.outcome_ready != nullptr &&
                !extension.table.outcome_ready(extension.table.context, runtime))
                ready = false;
        return ready;
    });
    combine_hook(state, &Extension::match_game, [](void* context, oa::Game& game) {
        call_every(context, &Extension::match_game, game);
    });
    combine_hook(
        state, &Extension::match_event, [](void* context, Runtime& runtime, MatchEvent event) {
            call_every(context, &Extension::match_event, runtime, event);
        }
    );
    combine_hook(state, &Extension::disconnect_text, [](void* context, uint8_t reason) {
        return first_text(context, &Extension::disconnect_text, null_text, reason);
    });
    combine_hook(
        state,
        &Extension::give_resources,
        [](void* context, Runtime& runtime, uint8_t from, uint8_t to, float amount, bool metal) {
            return first_to_take(
                context, &Extension::give_resources, runtime, from, to, amount, metal
            );
        }
    );
    combine_hook(
        state,
        &Extension::message_hooks,
        [](void* context, Runtime& runtime, sim::messages::Hooks& hooks) {
            fill_host(
                context,
                &Extension::message_hooks,
                state_of(context).message_hook_owners,
                kMessageHookNames,
                "the message log's hooks",
                runtime,
                hooks
            );
        }
    );
    combine_hook(
        state,
        &Extension::player_gone,
        [](void* context, Runtime& runtime, oa::World& world, const oa::Player& player) {
            return first_to_take(context, &Extension::player_gone, runtime, world, player);
        }
    );
    combine_hook(
        state,
        &Extension::console_host,
        [](void* context, Runtime& runtime, ui::console::ConsoleHost& host) {
            fill_host(
                context,
                &Extension::console_host,
                state_of(context).console_host_owners,
                kConsoleHostNames,
                "the console's host",
                runtime,
                host
            );
        }
    );
    combine_hook(
        state,
        &Extension::check_console,
        [](void* context,
           Runtime& runtime,
           void (*enter_line)(void* user, const char* line),
           void* user) {
            call_every(context, &Extension::check_console, runtime, enter_line, user);
        }
    );
    combine_hook(
        state,
        &Extension::draw_loading,
        [](void* context,
           Runtime& runtime,
           oa::Surface& target,
           const oa::present::GafSprites* font) {
            call_every(context, &Extension::draw_loading, runtime, target, font);
        }
    );
    combine_hook(state, &Extension::draw_match_hud, [](void* context, Runtime& runtime) {
        call_every(context, &Extension::draw_match_hud, runtime);
    });
    combine_hook(
        state,
        &Extension::draw_match_overlay,
        [](void* context, Runtime& runtime, const MatchOverlay& overlay) {
            call_every(context, &Extension::draw_match_overlay, runtime, overlay);
        }
    );
    combine_hook(
        state, &Extension::pause_changed, [](void* context, Runtime& runtime, bool paused) {
            call_every(context, &Extension::pause_changed, runtime, paused);
        }
    );
    combine_hook(
        state,
        &Extension::load_progress,
        [](void* context, Runtime& runtime, const uint8_t* rows, size_t row_count) {
            call_every(context, &Extension::load_progress, runtime, rows, row_count);
        }
    );
    combine_hook(
        state,
        &Extension::team_panel_host,
        [](void* context, Runtime& runtime, ui::hud::TeamPanelHost& host) {
            fill_host(
                context,
                &Extension::team_panel_host,
                state_of(context).team_panel_host_owners,
                kTeamPanelHostNames,
                "the team panels' host",
                runtime,
                host
            );
        }
    );
    combine_hook(state, &Extension::close_requested, [](void* context, Runtime& runtime) {
        return first_to_take(context, &Extension::close_requested, runtime);
    });
    combine_hook(state, &Extension::return_label, [](void* context) {
        return first_text(context, &Extension::return_label, no_text);
    });
    combine_hook(
        state, &Extension::speed_changed, [](void* context, Runtime& runtime, uint16_t speed) {
            call_every(context, &Extension::speed_changed, runtime, speed);
        }
    );
    combine_hook(
        state, &Extension::app_mode_set, [](void* context, Runtime& runtime, int32_t mode) {
            call_every(context, &Extension::app_mode_set, runtime, mode);
        }
    );
    combine_hook(
        state,
        &Extension::open_recording,
        [](void* context,
           Runtime& runtime,
           const RecordingInput& input,
           ReplayHooks& replay,
           RecordingInfo& info) {
            const auto& extensions = state_of(context).extensions;
            for (auto extension = extensions.rbegin(); extension != extensions.rend();
                 ++extension) {
                if (extension->table.open_recording == nullptr)
                    continue;
                // Each extension starts from zero, whatever one that
                // declined wrote; the caller's are filled only on a take.
                ReplayHooks opened{};
                RecordingInfo opened_info{};
                if (extension->table.open_recording(
                        extension->table.context, runtime, input, opened, opened_info
                    )) {
                    replay = opened;
                    info = opened_info;
                    return true;
                }
            }
            return false;
        }
    );
    combine_hook(
        state,
        &Extension::replay_frame,
        [](void* context, Runtime& runtime, uint32_t now_ms, const ReplayFrameHost& host) {
            call_every(context, &Extension::replay_frame, runtime, now_ms, host);
        }
    );
    combine_hook(
        state, &Extension::replay_hold, [](void* context, Runtime& runtime, uint32_t now_ms) {
            call_every(context, &Extension::replay_hold, runtime, now_ms);
        }
    );
    combine_hook(state, &Extension::replay_play, [](void* context, Runtime& runtime) {
        call_every(context, &Extension::replay_play, runtime);
    });
    combine_hook(state, &Extension::replay_pause, [](void* context, Runtime& runtime) {
        call_every(context, &Extension::replay_pause, runtime);
    });
    combine_hook(
        state, &Extension::replay_set_speed, [](void* context, Runtime& runtime, int32_t milli) {
            call_every(context, &Extension::replay_set_speed, runtime, milli);
        }
    );
    combine_hook(
        state, &Extension::replay_step_speed, [](void* context, Runtime& runtime, int32_t delta) {
            call_every(context, &Extension::replay_step_speed, runtime, delta);
        }
    );
    combine_hook(
        state, &Extension::replay_seek, [](void* context, Runtime& runtime, uint32_t tick) {
            call_every(context, &Extension::replay_seek, runtime, tick);
        }
    );
    combine_hook(
        state,
        &Extension::replay_state,
        [](void* context, Runtime& runtime, ReplayPlaybackView* out) {
            return first_to_take(context, &Extension::replay_state, runtime, out);
        }
    );
}

} // namespace

std::unique_ptr<ExtensionListState<Extension>> make_extension_list_state(const Extension*) {
    return std::make_unique<TotalaState>();
}

} // namespace oa::app
