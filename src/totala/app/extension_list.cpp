// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The combined extension table (extension_list.hpp): each hook of it calls
// the extensions' own hooks by the rules extension.hpp gives. It is part of
// the table, so it calls them directly: what one throws passes through the
// combined hook to the engine's guarded call of it (hook_call.hpp), and the
// extensions after it are not called for that call.
#include "oa/app/extension_list.hpp"

#include "oa/app/command_line.hpp"
#include "oa/app/shell/hook_call.hpp"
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

// One extension of the list.
//
// `game_slot` holds the Total Annihilation table and its init/release
// lifecycle. `shell_slot` holds the shell table: filled once when the list is
// built, and never turned off.
struct ListedExtension {
    const char* name{}; // RegisteredExtension::name
    ExtensionGame game{ExtensionGame::totala};
    ExtensionSlot<Extension> game_slot{};
    ExtensionSlot<ShellExtension> shell_slot{};
};

// The owners of a host's entries: for each pointer-sized entry, the name of
// the extension that set it, or null while none has.
template <typename Host>
using EntryOwners = std::array<const char*, sizeof(Host) / sizeof(void*)>;

struct ExtensionListState {
    std::vector<ListedExtension> extensions; // in list order
    Extension combined{};
    ShellExtension shell_combined{};
    // The switch handlers the extensions returned, in list order, and the
    // handler that offers each letter to them.
    std::vector<const command_line::SwitchHandler*> switch_handlers;
    command_line::SwitchHandler switch_handler{};
    // The joined usage texts, by ExtensionText.
    std::array<std::string, 5> texts;
    // The frontend's launch values, copied from the answers the combined
    // frontend_entry gives.
    std::string entry_game_name;
    std::string entry_nickname;
    // Which extension set each entry of the hosts message_hooks,
    // console_host and team_panel_host fill.
    EntryOwners<sim::messages::Hooks> message_hook_owners{};
    EntryOwners<ui::console::ConsoleHost> console_host_owners{};
    EntryOwners<ui::hud::TeamPanelHost> team_panel_host_owners{};
};

namespace {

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
ExtensionListState& state_of(void* context) {
    return *static_cast<ExtensionListState*>(context);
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
    call_every_extension(
        state_of(context).extensions, &ListedExtension::game_slot, hook, arguments...
    );
}

/// Calls a shell hook of every extension that fills it, in list order.
template <typename Hook, typename... Arguments>
void call_every_shell(void* context, Hook ShellExtension::* hook, Arguments&... arguments) {
    call_every_extension(
        state_of(context).extensions, &ListedExtension::shell_slot, hook, arguments...
    );
}

/// Calls a shell hook of every extension that fills it, in reverse list order.
template <typename Hook, typename... Arguments>
void call_every_reversed_shell(
    void* context, Hook ShellExtension::* hook, Arguments&... arguments
) {
    call_every_extension_reversed(
        state_of(context).extensions, &ListedExtension::shell_slot, hook, arguments...
    );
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
    return first_extension_to_take(
        state_of(context).extensions, &ListedExtension::game_slot, hook, arguments...
    );
}

/// Asks the extensions that fill a hook, the last in the list first, for
/// a text, until one gives one that `none` does not reject.
///
/// @param context Extension::context of the combined table
/// @param slot which of the extension's slots the hook is on
/// @param hook the hook
/// @param none tells the answers that count as none
/// @param arguments what follows the context
/// @return the first text taken, or null
template <typename Table, typename Hook, typename... Arguments>
const char* first_text_on(
    void* context,
    ExtensionSlot<Table> ListedExtension::* slot,
    Hook Table::* hook,
    bool (*none)(const char*),
    Arguments&... arguments
) {
    return first_extension_to_take(
        state_of(context).extensions,
        slot,
        hook,
        [none](const char* text) { return !none(text); },
        static_cast<const char*>(nullptr),
        arguments...
    );
}

template <typename Hook, typename... Arguments>
const char* first_text(
    void* context, Hook Extension::* hook, bool (*none)(const char*), Arguments&... arguments
) {
    return first_text_on(context, &ListedExtension::game_slot, hook, none, arguments...);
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
        if (extension.game_slot.table.*hook == nullptr)
            continue;
        std::array<uintptr_t, kEntries> before{};
        std::memcpy(before.data(), &host, sizeof host);
        (extension.game_slot.table.*hook)(extension.game_slot.table.context, runtime, host);
        std::array<uintptr_t, kEntries> after{};
        std::memcpy(after.data(), &host, sizeof host);
        for (std::size_t entry = 0; entry < kEntries; ++entry) {
            if (before[entry] == after[entry])
                continue;
            const char* owner = owners[entry];
            if (owner != nullptr && std::strcmp(owner, extension.name) != 0) {
                std::string name = "an entry";
                for (const auto& known : names)
                    if (known.offset == entry * sizeof(void*))
                        name = known.name;
                throw std::runtime_error(
                    std::string("the extensions ") + owner + " and " + extension.name +
                    " both set " + name + " of " + what + ", which one extension at most may set"
                );
            }
            owners[entry] = extension.name;
        }
    }
}

/// Offers a switch letter to the extensions' handlers, the last in the list
/// first, until one takes it (command_line::SwitchHandler::take).
///
/// @param context the list state
/// @param letter the switch letter, in lower case
/// @param arguments what follows the letter
/// @param[out] effects switch effects of the handler that took it
/// @return nonzero when a handler took the letter
int take_switch(
    void* context, char letter, const command_line::SwitchArguments* arguments, uint32_t* effects
) {
    const auto& handlers = state_of(context).switch_handlers;
    for (auto handler = handlers.rbegin(); handler != handlers.rend(); ++handler)
        if ((*handler)->take != nullptr &&
            (*handler)->take((*handler)->context, letter, arguments, effects) != 0)
            return 1;
    return 0;
}

/// Resets every extension's handler, in list order (command_line::SwitchHandler::reset).
///
/// @param context the list state
void reset_switches(void* context) {
    for (const auto* handler : state_of(context).switch_handlers)
        if (handler->reset != nullptr)
            handler->reset(handler->context);
}

/// Sets a hook of the combined table when an extension fills it.
///
/// @param[in,out] state the list state
/// @param hook the hook
/// @param combined the combined hook
template <typename Hook>
void combine(
    ExtensionListState& state, Hook Extension::* hook, std::type_identity_t<Hook> combined
) {
    combine_extension_hook(
        state.extensions, &ListedExtension::game_slot, state.combined, hook, combined
    );
}

template <typename Hook>
void combine_shell(
    ExtensionListState& state, Hook ShellExtension::* hook, std::type_identity_t<Hook> combined
) {
    combine_extension_hook(
        state.extensions, &ListedExtension::shell_slot, state.shell_combined, hook, combined
    );
}

/// Returns the one extension that fills a hook only one may fill.
///
/// Throws std::runtime_error naming both when two fill it.
///
/// @param state the list state
/// @param hook the hook
/// @param what the hook's name
/// @return the extension's index in the list, or the list's size when none fills it
template <typename Hook>
std::size_t only_owner(const ExtensionListState& state, Hook Extension::* hook, const char* what) {
    std::size_t owner = state.extensions.size();
    for (std::size_t index = 0; index < state.extensions.size(); ++index) {
        if (state.extensions[index].game_slot.table.*hook == nullptr)
            continue;
        if (owner != state.extensions.size())
            throw std::runtime_error(
                std::string("the extensions ") + state.extensions[owner].name + " and " +
                state.extensions[index].name + " both fill " + what +
                ", which one extension at most may fill"
            );
        owner = index;
    }
    return owner;
}

/// Fills the combined shell table. The caller zeros `state.shell_combined` first.
///
/// The walk is the same list, and the same direction, as the rules
/// extension.hpp gives for these hooks. An extension whose shell table is
/// zero adds nothing.
///
/// @param[in,out] state the list state, its shell tables filled
void combine_shell_hooks(ExtensionListState& state) {
    state.shell_combined.context = &state;
    combine_shell(
        state,
        &ShellExtension::take_option,
        [](void* context, const char* name, const OptionValues& values, uint32_t& effects) {
            const auto& extensions = state_of(context).extensions;
            for (auto extension = extensions.rbegin(); extension != extensions.rend();
                 ++extension) {
                if (extension->shell_slot.table.take_option == nullptr)
                    continue;
                uint32_t taken_effects = 0;
                if (extension->shell_slot.table.take_option(
                        extension->shell_slot.table.context, name, values, taken_effects
                    )) {
                    effects = taken_effects;
                    return true;
                }
            }
            return false;
        }
    );
    combine_shell(state, &ShellExtension::check_options, [](void* context) {
        call_every_shell(context, &ShellExtension::check_options);
    });
    combine_shell(
        state, &ShellExtension::switch_handler, [](void* context) -> const ShellSwitchHandler* {
            auto& list = state_of(context);
            list.switch_handlers.clear();
            for (const auto& extension : list.extensions) {
                if (extension.shell_slot.table.switch_handler == nullptr)
                    continue;
                if (const auto* handler = extension.shell_slot.table.switch_handler(
                        extension.shell_slot.table.context
                    ))
                    list.switch_handlers.push_back(handler);
            }
            if (list.switch_handlers.empty())
                return nullptr;
            list.switch_handler = {&list, take_switch, reset_switches};
            return &list.switch_handler;
        }
    );
    combine_shell(
        state, &ShellExtension::text, [](void* context, ExtensionText which) -> const char* {
            if (which == ExtensionText::usage_note || which == ExtensionText::register_switch)
                return first_text_on(
                    context, &ListedExtension::shell_slot, &ShellExtension::text, null_text, which
                );
            auto& list = state_of(context);
            auto& joined = list.texts.at(static_cast<std::size_t>(which));
            joined.clear();
            bool any = false;
            for (const auto& extension : list.extensions) {
                if (extension.shell_slot.table.text == nullptr)
                    continue;
                if (const char* text = extension.shell_slot.table.text(
                        extension.shell_slot.table.context, which
                    )) {
                    joined += text;
                    any = true;
                }
            }
            return any ? joined.c_str() : nullptr;
        }
    );
    combine_shell(state, &ShellExtension::startup, [](void* context, ShellSession* session) {
        call_every_shell(context, &ShellExtension::startup, session);
    });
    combine_shell(state, &ShellExtension::ready, [](void* context, ShellSession* session) {
        call_every_shell(context, &ShellExtension::ready, session);
    });
    combine_shell(state, &ShellExtension::shutdown, [](void* context, ShellSession* session) {
        call_every_reversed_shell(context, &ShellExtension::shutdown, session);
    });
    combine_shell(
        state, &ShellExtension::frame, [](void* context, ShellSession* session, FrameStage stage) {
            call_every_shell(context, &ShellExtension::frame, session, stage);
        }
    );
    combine_shell(
        state, &ShellExtension::release_runtime, [](void* context, ShellSession* session) {
            call_every_reversed_shell(context, &ShellExtension::release_runtime, session);
        }
    );
}

/// Fills the combined table's hooks by the rules extension.hpp gives.
///
/// An inactive extension's table is zero, so it adds no hook. The caller
/// zeros `state.combined` first: a hook no active extension fills must not
/// keep the function a previous combination installed.
///
/// @param[in,out] state the list state, its active extensions filled
void combine_hooks(ExtensionListState& state) {
    state.combined.context = &state;
    combine(state, &Extension::register_screens, [](void* context, ScreenRegistry* registry) {
        call_every(context, &Extension::register_screens, registry);
    });
    combine(
        state, &Extension::register_settings_pages, [](void* context, SettingsRegistry* registry) {
            call_every(context, &Extension::register_settings_pages, registry);
        }
    );
    combine(state, &Extension::frontend_entry, [](void* context, FrontendEntry& entry) {
        auto& list = state_of(context);
        const char* game_name = nullptr;
        const char* nickname = nullptr;
        for (auto extension = list.extensions.rbegin(); extension != list.extensions.rend();
             ++extension) {
            if (extension->game_slot.table.frontend_entry == nullptr)
                continue;
            FrontendEntry given{};
            extension->game_slot.table.frontend_entry(extension->game_slot.table.context, given);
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
    combine(
        state,
        &Extension::run_mode,
        [](void* context, Runtime& runtime, RunPhase phase, int& exit_code) {
            return first_to_take(context, &Extension::run_mode, runtime, phase, exit_code);
        }
    );
    combine(state, &Extension::start_scene, [](void* context, Runtime& runtime) {
        return first_to_take(context, &Extension::start_scene, runtime);
    });
    combine(state, &Extension::select_multiplayer, [](void* context, Runtime& runtime) {
        return first_extension_to_take(
            state_of(context).extensions,
            &ListedExtension::game_slot,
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
                if (extension.game_slot.table.frontend_game != nullptr)
                    return extension.game_slot.table.frontend_game(
                        extension.game_slot.table.context
                    );
            return nullptr;
        };
    combine(state, &Extension::keep_stored_password, [](void* context) {
        bool keep = false;
        for (const auto& extension : state_of(context).extensions)
            if (extension.game_slot.table.keep_stored_password != nullptr &&
                extension.game_slot.table.keep_stored_password(extension.game_slot.table.context))
                keep = true;
        return keep;
    });
    combine(state, &Extension::check_multiplayer_menu, [](void* context, Runtime& runtime) {
        call_every(context, &Extension::check_multiplayer_menu, runtime);
    });
    combine(state, &Extension::state, [](void* context, const Runtime& runtime) {
        uint32_t bits = 0;
        for (const auto& extension : state_of(context).extensions)
            if (extension.game_slot.table.state != nullptr)
                bits |= extension.game_slot.table.state(extension.game_slot.table.context, runtime);
        return bits;
    });
    combine(state, &Extension::simulation_step, [](void* context, Runtime& runtime) {
        return first_to_take(context, &Extension::simulation_step, runtime);
    });
    combine(state, &Extension::outcome_ready, [](void* context, Runtime& runtime) {
        bool ready = true;
        for (const auto& extension : state_of(context).extensions)
            if (extension.game_slot.table.outcome_ready != nullptr &&
                !extension.game_slot.table.outcome_ready(
                    extension.game_slot.table.context, runtime
                ))
                ready = false;
        return ready;
    });
    combine(state, &Extension::match_game, [](void* context, oa::Game& game) {
        call_every(context, &Extension::match_game, game);
    });
    combine(state, &Extension::match_event, [](void* context, Runtime& runtime, MatchEvent event) {
        call_every(context, &Extension::match_event, runtime, event);
    });
    combine(state, &Extension::disconnect_text, [](void* context, uint8_t reason) {
        return first_text(context, &Extension::disconnect_text, null_text, reason);
    });
    combine(
        state,
        &Extension::give_resources,
        [](void* context, Runtime& runtime, uint8_t from, uint8_t to, float amount, bool metal) {
            return first_to_take(
                context, &Extension::give_resources, runtime, from, to, amount, metal
            );
        }
    );
    combine(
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
    combine(
        state,
        &Extension::player_gone,
        [](void* context, Runtime& runtime, oa::World& world, const oa::Player& player) {
            return first_to_take(context, &Extension::player_gone, runtime, world, player);
        }
    );
    combine(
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
    combine(
        state,
        &Extension::check_console,
        [](void* context,
           Runtime& runtime,
           void (*enter_line)(void* user, const char* line),
           void* user) {
            call_every(context, &Extension::check_console, runtime, enter_line, user);
        }
    );
    combine(
        state,
        &Extension::draw_loading,
        [](void* context,
           Runtime& runtime,
           oa::Surface& target,
           const oa::present::GafSprites* font) {
            call_every(context, &Extension::draw_loading, runtime, target, font);
        }
    );
    combine(state, &Extension::draw_match_hud, [](void* context, Runtime& runtime) {
        call_every(context, &Extension::draw_match_hud, runtime);
    });
    combine(
        state,
        &Extension::draw_match_overlay,
        [](void* context, Runtime& runtime, const MatchOverlay& overlay) {
            call_every(context, &Extension::draw_match_overlay, runtime, overlay);
        }
    );
    combine(state, &Extension::pause_changed, [](void* context, Runtime& runtime, bool paused) {
        call_every(context, &Extension::pause_changed, runtime, paused);
    });
    combine(
        state,
        &Extension::load_progress,
        [](void* context, Runtime& runtime, const uint8_t* rows, size_t row_count) {
            call_every(context, &Extension::load_progress, runtime, rows, row_count);
        }
    );
    combine(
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
    combine(state, &Extension::close_requested, [](void* context, Runtime& runtime) {
        return first_to_take(context, &Extension::close_requested, runtime);
    });
    combine(state, &Extension::return_label, [](void* context) {
        return first_text(context, &Extension::return_label, no_text);
    });
    combine(state, &Extension::speed_changed, [](void* context, Runtime& runtime, uint16_t speed) {
        call_every(context, &Extension::speed_changed, runtime, speed);
    });
    combine(state, &Extension::app_mode_set, [](void* context, Runtime& runtime, int32_t mode) {
        call_every(context, &Extension::app_mode_set, runtime, mode);
    });
    combine(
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
                if (extension->game_slot.table.open_recording == nullptr)
                    continue;
                // Each extension starts from zero, whatever one that
                // declined wrote; the caller's are filled only on a take.
                ReplayHooks opened{};
                RecordingInfo opened_info{};
                if (extension->game_slot.table.open_recording(
                        extension->game_slot.table.context, runtime, input, opened, opened_info
                    )) {
                    replay = opened;
                    info = opened_info;
                    return true;
                }
            }
            return false;
        }
    );
    combine(
        state,
        &Extension::replay_frame,
        [](void* context, Runtime& runtime, uint32_t now_ms, const ReplayFrameHost& host) {
            call_every(context, &Extension::replay_frame, runtime, now_ms, host);
        }
    );
    combine(state, &Extension::replay_hold, [](void* context, Runtime& runtime, uint32_t now_ms) {
        call_every(context, &Extension::replay_hold, runtime, now_ms);
    });
    combine(state, &Extension::replay_play, [](void* context, Runtime& runtime) {
        call_every(context, &Extension::replay_play, runtime);
    });
    combine(state, &Extension::replay_pause, [](void* context, Runtime& runtime) {
        call_every(context, &Extension::replay_pause, runtime);
    });
    combine(
        state, &Extension::replay_set_speed, [](void* context, Runtime& runtime, int32_t milli) {
            call_every(context, &Extension::replay_set_speed, runtime, milli);
        }
    );
    combine(
        state, &Extension::replay_step_speed, [](void* context, Runtime& runtime, int32_t delta) {
            call_every(context, &Extension::replay_step_speed, runtime, delta);
        }
    );
    combine(state, &Extension::replay_seek, [](void* context, Runtime& runtime, uint32_t tick) {
        call_every(context, &Extension::replay_seek, runtime, tick);
    });
    combine(
        state,
        &Extension::replay_state,
        [](void* context, Runtime& runtime, ReplayPlaybackView* out) {
            return first_to_take(context, &Extension::replay_state, runtime, out);
        }
    );
}

/// Zeros both combined tables and the answers they keep, then combines again.
///
/// The owner arrays are written when a combined host hook runs, not while
/// combining, so a later run must not see the previous run's owners. A hook
/// no active extension fills must not keep the function a previous
/// combination installed.
///
/// @param[in,out] state the list state
void rebuild(ExtensionListState& state) {
    state.combined = {};
    state.shell_combined = {};
    state.switch_handlers.clear();
    state.switch_handler = {};
    for (auto& text : state.texts)
        text.clear();
    state.entry_game_name.clear();
    state.entry_nickname.clear();
    state.message_hook_owners = {};
    state.console_host_owners = {};
    state.team_panel_host_owners = {};
    combine_hooks(state);
    combine_shell_hooks(state);
}

/// Fills the shell table once. It stays for the process.
///
/// A Total Annihilation extension with no shell init is left alone. A shell
/// extension that registers no shell init throws. Release is not called for
/// this table, and it is never turned off.
///
/// @param[in,out] listed the extension
void turn_on_shell(ListedExtension& listed) {
    if (listed.shell_slot.init == nullptr && listed.game != ExtensionGame::shell)
        return;
    activate_extension_slot(listed.shell_slot, listed.name, "shell init");
}

/// Fills the Total Annihilation table and makes it live.
///
/// A shell extension has no such table. An extension that is already active
/// is left as it is. One whose release function ran is filled again. One
/// whose release is null keeps the table init wrote and has it copied back.
///
/// Throws std::runtime_error when it registers no init.
///
/// @param[in,out] listed the extension
void turn_on_game(ListedExtension& listed) {
    if (listed.game == ExtensionGame::shell)
        return;
    activate_extension_slot(listed.game_slot, listed.name);
}

} // namespace

ExtensionList::ExtensionList(std::span<const RegisteredExtension> extensions, ExtensionGame active)
    : state_(std::make_unique<ExtensionListState>()) {
    state_->extensions.reserve(extensions.size());
    for (const auto& extension : extensions) {
        ListedExtension listed;
        listed.name = extension.name;
        listed.game = extension.game;
        listed.game_slot.init = extension.init;
        listed.game_slot.release = extension.release;
        listed.shell_slot.init = extension.init_shell;
        state_->extensions.push_back(listed);
    }
    for (auto& listed : state_->extensions) {
        turn_on_shell(listed);
        if (listed.game == active)
            turn_on_game(listed);
    }
    rebuild(*state_);
}

ExtensionList::~ExtensionList() = default;

const Extension& ExtensionList::combined() const noexcept {
    return state_->combined;
}

const ShellExtension& ExtensionList::shell() const noexcept {
    return state_->shell_combined;
}

void ExtensionList::activate(ExtensionGame game) {
    if (game == ExtensionGame::shell)
        return;
    for (auto& listed : state_->extensions) {
        if (listed.game == game)
            turn_on_game(listed);
    }
    rebuild(*state_);
}

void ExtensionList::deactivate(ExtensionGame game) {
    if (game == ExtensionGame::shell)
        return;
    release_extension_slots(
        state_->extensions, &ListedExtension::game_slot, [game](const ListedExtension& listed) {
            return listed.game == game;
        }
    );
    rebuild(*state_);
}

bool ExtensionList::active(ExtensionGame game) const noexcept {
    if (game == ExtensionGame::shell)
        return true;
    for (const auto& listed : state_->extensions) {
        if (listed.game == game && listed.game_slot.active)
            return true;
    }
    return false;
}

void* ExtensionList::context_of(const char* name) const noexcept {
    if (name == nullptr)
        return nullptr;
    for (const auto& listed : state_->extensions) {
        if (listed.name == nullptr || std::strcmp(listed.name, name) != 0)
            continue;
        // A shell extension's context is the shell table's, which stays for
        // the process. A Total Annihilation extension's context is its game
        // table's, and is null while that game is inactive, even when the
        // same registration also filled a shell table.
        if (listed.game == ExtensionGame::shell)
            return listed.shell_slot.active ? listed.shell_slot.table.context : nullptr;
        return listed.game_slot.active ? listed.game_slot.table.context : nullptr;
    }
    return nullptr;
}

} // namespace oa::app
