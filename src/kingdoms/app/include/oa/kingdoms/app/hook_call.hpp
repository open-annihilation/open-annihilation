// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the game calls the hooks of Kingdoms' extension table (extension.hpp):
// through call_hook, which catches whatever the hook throws before it
// reaches the game, and call_hook_or_raise, which raises that message.
// Each hook's handling is listed here (HookTraits). The check of hook calls
// fails when the game calls a hook pointer other than through call_hook.
#pragma once

#include "oa/kingdoms/app/extension.hpp"

#include <cstdint>
#include <exception>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace oa::kingdoms::app {

/// What the game does with an error a hook throws.
enum class HookErrorHandling : uint8_t {
    /// The game raises the hook's message as its own error at the call.
    raise,
    /// The game reports the message and carries on as it does for a null hook.
    report,
    /// The hook must not throw; one that throws is reported and the game carries on.
    must_not_throw,
};

/// A hook's name, as reports give it, and the handling of its errors.
struct HookEntry {
    const char* name{};
    HookErrorHandling handling{};
};

/// The entry of each hook; a hook with none has no specialisation, so a call
/// of it does not compile.
template <auto Hook>
struct HookTraits;

#define OA_HOOK_ENTRY(table, hook, handling_kind)                                                  \
    template <>                                                                                    \
    struct HookTraits<&table::hook> {                                                              \
        static constexpr HookEntry entry{#hook, HookErrorHandling::handling_kind};                 \
    }

OA_HOOK_ENTRY(Extension, online_entry, raise);
OA_HOOK_ENTRY(Extension, lobby_launch, raise);
OA_HOOK_ENTRY(Extension, battle_handover, raise);
OA_HOOK_ENTRY(Extension, end_of_game_report, raise);

#undef OA_HOOK_ENTRY

/// What a guarded call caught.
struct HookError {
    bool caught{};         ///< the hook threw
    std::string message{}; ///< what it threw: its what(), or a line saying it was no std::exception
};

/// The table a hook belongs to and the answer it gives, from its member pointer.
template <typename Member>
struct HookSignature;

template <typename Table, typename Answer, typename... Parameters>
struct HookSignature<Answer (*Table::*)(void*, Parameters...)> {
    using HookTable = Table;
    using HookAnswer = Answer;
};

template <auto Hook>
using HookTableOf = typename HookSignature<decltype(Hook)>::HookTable;

template <auto Hook>
using HookAnswerOf = typename HookSignature<decltype(Hook)>::HookAnswer;

/// Keeps what a hook threw in a guarded call's error.
///
/// @param[out] error the call's error, caught from here on
/// @param text the exception's text
inline void keep_hook_error(HookError& error, const char* text) noexcept {
    error.caught = true;
    error.message.assign(text != nullptr ? text : "");
}

/// Calls a hook of a table, catching whatever it throws: the one call of a
/// hook pointer the game makes.
///
/// A null hook is not called. A hook that throws a std::exception leaves its
/// what() in `error`; one that throws anything else leaves a line that says so.
///
/// @tparam Hook the hook, a member pointer of Extension with an entry in HookTraits
/// @param table the table that holds the hook, whose context goes first
/// @param[out] error cleared, then what the hook threw, when it threw
/// @param arguments what follows the context
/// @return the hook's answer; the answer's zero value when the hook is null or threw
template <auto Hook, typename... Arguments>
HookAnswerOf<Hook>
call_hook(const HookTableOf<Hook>& table, HookError& error, Arguments&&... arguments) noexcept {
    static_assert(HookTraits<Hook>::entry.name != nullptr);
    using Answer = HookAnswerOf<Hook>;
    error.caught = false;
    error.message.clear();
    const auto hook = table.*Hook;
    if (hook != nullptr) {
        try {
            return hook(table.context, std::forward<Arguments>(arguments)...);
        } catch (const std::exception& thrown) {
            keep_hook_error(error, thrown.what());
        } catch (...) {
            keep_hook_error(error, "an exception that is not a std::exception");
        }
    }
    if constexpr (!std::is_void_v<Answer>)
        return Answer{};
}

/// Calls a hook whose error the game raises as its own (HookErrorHandling::raise).
///
/// Throws std::runtime_error with the hook's message when the hook threw.
/// The hook's own exception never leaves the guarded call.
///
/// @tparam Hook the hook
/// @param table the table that holds it
/// @param arguments what follows the context
/// @return the hook's answer; the answer's zero value when the hook is null
template <auto Hook, typename... Arguments>
HookAnswerOf<Hook> call_hook_or_raise(const HookTableOf<Hook>& table, Arguments&&... arguments) {
    static_assert(
        HookTraits<Hook>::entry.handling == HookErrorHandling::raise,
        "only a hook whose error is raised is called here"
    );
    HookError error;
    if constexpr (std::is_void_v<HookAnswerOf<Hook>>) {
        call_hook<Hook>(table, error, std::forward<Arguments>(arguments)...);
        if (error.caught)
            throw std::runtime_error(error.message);
    } else {
        auto answer = call_hook<Hook>(table, error, std::forward<Arguments>(arguments)...);
        if (error.caught)
            throw std::runtime_error(error.message);
        return answer;
    }
}

} // namespace oa::kingdoms::app
