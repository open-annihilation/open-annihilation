// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the shell table's hooks are combined (extension.hpp gives each one's
// rule), and the shell table of the process.
#include "oa/app/shell/extension_list.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <ranges>
#include <string>
#include <vector>

namespace oa::app {

namespace {

struct ShellState final : ExtensionListState<ShellExtension> {
    void combine() override;

    // The switch handlers the extensions returned, in list order, and the
    // handler that offers each letter to them.
    std::vector<const ShellSwitchHandler*> switch_handlers{};
    ShellSwitchHandler chained_handler{};
    // The joined usage texts, by ExtensionText.
    std::array<std::string, 5> texts{};
};

ShellState& state_of(void* context) {
    return *static_cast<ShellState*>(context);
}

/// Tells whether an extension reads the sessions of the game that plays.
bool serves(const ListedExtension<ShellExtension>& extension, const ShellSession& session) {
    const oa::platform::GameIdentity* game = extension.registered.game;
    return game == nullptr || game == session.game;
}

/// Calls a session hook of one extension that fills it and serves the session's game.
template <auto Hook, typename... Arguments>
void call_in_session(
    const ListedExtension<ShellExtension>& extension, ShellSession* session, Arguments... arguments
) {
    if (extension.table.*Hook != nullptr && serves(extension, *session))
        (extension.table.*Hook)(extension.table.context, session, arguments...);
}

/// The combined session hook that calls the extensions in list order.
template <auto Hook, typename... Arguments>
void call_in_order(void* context, ShellSession* session, Arguments... arguments) {
    for (const auto& extension : state_of(context).extensions)
        call_in_session<Hook>(extension, session, arguments...);
}

/// The combined session hook that calls the extensions in reverse list order.
template <auto Hook>
void call_in_reverse(void* context, ShellSession* session) {
    for (const auto& extension : state_of(context).extensions | std::views::reverse)
        call_in_session<Hook>(extension, session);
}

/// Offers an option to the extensions, the last in the list first. An
/// extension that declines it changes no effects.
bool take_option(void* context, const char* name, const OptionValues& values, uint32_t& effects) {
    for (const auto& extension : state_of(context).extensions | std::views::reverse) {
        uint32_t taken_effects = 0;
        if (extension.table.take_option != nullptr &&
            extension.table.take_option(extension.table.context, name, values, taken_effects)) {
            effects = taken_effects;
            return true;
        }
    }
    return false;
}

/// Offers a switch letter to the extensions' handlers, the last in the list
/// first, until one takes it.
int take_switch(
    void* context, char letter, const ShellSwitchArguments* arguments, uint32_t* effects
) {
    for (const auto* handler : state_of(context).switch_handlers | std::views::reverse)
        if (handler->take != nullptr &&
            handler->take(handler->context, letter, arguments, effects) != 0)
            return 1;
    return 0;
}

/// Resets every extension's handler, in list order.
void reset_switches(void* context) {
    for (const auto* handler : state_of(context).switch_handlers)
        if (handler->reset != nullptr)
            handler->reset(handler->context);
}

/// Collects the extensions' handlers behind one that offers them each letter.
const ShellSwitchHandler* switch_handler(void* context) {
    auto& state = state_of(context);
    state.switch_handlers.clear();
    for (const auto& extension : state.extensions)
        if (extension.table.switch_handler != nullptr)
            if (const auto* handler = extension.table.switch_handler(extension.table.context))
                state.switch_handlers.push_back(handler);
    if (state.switch_handlers.empty())
        return nullptr;
    state.chained_handler = {&state, take_switch, reset_switches};
    return &state.chained_handler;
}

/// Gives the first answer to the note and the refused switch, and every
/// answer to the other texts, joined in list order.
const char* text(void* context, ExtensionText which) {
    auto& state = state_of(context);
    if (which == ExtensionText::usage_note || which == ExtensionText::register_switch)
        return first_extension_answer(
            state,
            &ShellExtension::text,
            [](const char* answer) { return answer != nullptr; },
            nullptr,
            which
        );
    auto& joined = state.texts.at(static_cast<std::size_t>(which));
    joined.clear();
    bool any = false;
    for (const auto& extension : state.extensions) {
        if (extension.table.text == nullptr)
            continue;
        if (const char* answer = extension.table.text(extension.table.context, which)) {
            joined += answer;
            any = true;
        }
    }
    return any ? joined.c_str() : nullptr;
}

void ShellState::combine() {
    using Table = ShellExtension;
    combined.context = this;
    combine_hook(*this, &Table::take_option, take_option);
    combine_hook(*this, &Table::check_options, [](void* context) {
        call_every_extension(state_of(context), &Table::check_options);
    });
    combine_hook(*this, &Table::switch_handler, switch_handler);
    combine_hook(*this, &Table::text, text);
    combine_hook(*this, &Table::startup, call_in_order<&Table::startup>);
    combine_hook(*this, &Table::ready, call_in_order<&Table::ready>);
    combine_hook(*this, &Table::shutdown, call_in_reverse<&Table::shutdown>);
    combine_hook(*this, &Table::frame, call_in_order<&Table::frame, FrameStage>);
    combine_hook(*this, &Table::release_runtime, call_in_reverse<&Table::release_runtime>);
}

/// Returns the list start_shell_extensions made, or null.
std::unique_ptr<ExtensionList<ShellExtension>>& process_list() noexcept {
    static std::unique_ptr<ExtensionList<ShellExtension>> list;
    return list;
}

} // namespace

std::unique_ptr<ExtensionListState<ShellExtension>>
make_extension_list_state(const ShellExtension*) {
    return std::make_unique<ShellState>();
}

const ShellExtension&
start_shell_extensions(std::span<const RegisteredExtension<ShellExtension>> extensions) {
    process_list() = std::make_unique<ExtensionList<ShellExtension>>(extensions, true);
    return process_list()->table();
}

const ShellExtension& shell_extensions() noexcept {
    static const ShellExtension none{};
    return process_list() != nullptr ? process_list()->table() : none;
}

} // namespace oa::app
