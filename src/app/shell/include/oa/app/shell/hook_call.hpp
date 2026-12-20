// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shared hook-call guard and extension-list combinators, parameterised over
// any game's extension table type.
//
// Each game's own hook_call.hpp includes this header and lists its table's
// OA_HOOK_ENTRY entries in that table's namespace. Engine code calls every
// hook pointer through call_hook, call_hook_or_raise or call_hook_or_report,
// catching whatever the hook throws before it reaches engine code. Combined
// tables call each extension's hook through the list combinators below so
// exceptions propagate to the outer guarded call of the combined hook.
#pragma once

#include <cstdint>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace oa::app {

/// What the engine does with an error a hook throws.
enum class HookErrorHandling : uint8_t {
    /// The engine raises the hook's message as its own error at the call, and
    /// the error takes the engine's path from there.
    raise,
    /// The engine reports the message and carries on as it does for a null
    /// hook.
    report,
    /// The hook must not throw; one that throws all the same is reported and
    /// the engine carries on as it does for a null hook.
    must_not_throw,
};

/// A hook's name, as reports give it, and the handling of its errors.
struct HookEntry {
    const char* name{};
    HookErrorHandling handling{};
};

/// What a guarded call caught.
struct HookError {
    bool caught{};       ///< the hook threw
    std::string message; ///< what it threw: its what(), or a line saying it was no std::exception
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

/// Tag carrying a hook's member pointer for namespace-local entry lookup.
template <auto Hook>
struct HookTag {};

/// The entry of each hook, found in the hook's table's namespace; a hook with
/// no OA_HOOK_ENTRY fails to compile.
template <auto Hook>
struct HookTraits {
    static constexpr HookEntry entry =
        oa_hook_entry(static_cast<const HookTableOf<Hook>*>(nullptr), HookTag<Hook>{});
};

#define OA_HOOK_ENTRY(table, hook, handling_kind)                                                  \
    inline constexpr ::oa::app::HookEntry oa_hook_entry(                                           \
        const table*, ::oa::app::HookTag<&table::hook>                                             \
    ) noexcept {                                                                                   \
        return {#hook, ::oa::app::HookErrorHandling::handling_kind};                               \
    }

/// Keeps what a hook threw in a guarded call's error.
///
/// @param[out] error the call's error, caught from here on
/// @param text the exception's text
inline void keep_hook_error(HookError& error, const char* text) noexcept {
    error.caught = true;
    try {
        error.message = text != nullptr ? text : "";
    } catch (...) {
        error.message.clear();
    }
}

/// Calls a hook of a table, catching whatever it throws: the one call of a
/// hook pointer engine code makes.
///
/// A null hook is not called. A hook that throws a std::exception leaves its
/// what() in `error`; one that throws anything else leaves a line that says
/// so.
///
/// @tparam Hook the hook, a member pointer of a table with an OA_HOOK_ENTRY
/// @param table the table that holds the hook, whose context goes first
/// @param[out] error cleared, then what the hook threw, when it threw
/// @param arguments what follows the context
/// @return the hook's answer; the answer's zero value when the hook is null
///         or threw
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

/// Calls a hook whose error the engine raises as its own
/// (HookErrorHandling::raise).
///
/// Throws std::runtime_error with the hook's message when the hook threw;
/// the hook's own exception never leaves the guarded call.
///
/// @tparam Hook the hook
/// @param table the table that holds it
/// @param arguments what follows the context
/// @return the hook's answer; the answer's zero value when the hook is null
template <auto Hook, typename... Arguments>
HookAnswerOf<Hook> call_hook_or_raise(const HookTableOf<Hook>& table, Arguments&&... arguments) {
    static_assert(
        HookTraits<Hook>::entry.handling == HookErrorHandling::raise,
        "the hook's error is reported, not raised: call it with call_hook_or_report"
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

/// Hands a caught error to its report, which must not stop the call.
///
/// A report that throws all the same is replaced by one line on standard
/// error.
///
/// @tparam Report callable accepting the hook name and message
/// @param report takes the hook's name and the message
/// @param name the hook's name
/// @param error the caught error
template <typename Report>
void pass_hook_error(Report& report, const char* name, const HookError& error) noexcept {
    try {
        report(name, error.message.c_str());
    } catch (...) {
        std::fprintf(
            stderr, "open-annihilation: extension hook %s: %s\n", name, error.message.c_str()
        );
    }
}

/// Calls a hook whose error the engine reports and carries on from
/// (HookErrorHandling::report and must_not_throw).
///
/// @tparam Hook the hook
/// @tparam Report callable accepting the hook name and message
/// @param table the table that holds it
/// @param report takes the hook's name and the message, when the hook threw
/// @param arguments what follows the context
/// @return the hook's answer; the answer's zero value when the hook is null
///         or threw
template <auto Hook, typename Report, typename... Arguments>
HookAnswerOf<Hook> call_hook_or_report(
    const HookTableOf<Hook>& table, Report&& report, Arguments&&... arguments
) noexcept {
    static_assert(
        HookTraits<Hook>::entry.handling != HookErrorHandling::raise,
        "the hook's error is raised, not reported: call it with call_hook_or_raise"
    );
    HookError error;
    if constexpr (std::is_void_v<HookAnswerOf<Hook>>) {
        call_hook<Hook>(table, error, std::forward<Arguments>(arguments)...);
        if (error.caught)
            pass_hook_error(report, HookTraits<Hook>::entry.name, error);
    } else {
        auto answer = call_hook<Hook>(table, error, std::forward<Arguments>(arguments)...);
        if (error.caught)
            pass_hook_error(report, HookTraits<Hook>::entry.name, error);
        return answer;
    }
}

/// One extension's table and its init/release lifecycle.
///
/// `filled` holds what init wrote. `table` is what combined hooks read, and is
/// zero while the slot is inactive. When `release` is null, `filled` stays
/// across deactivation and is restored on the next activation without calling
/// init again.
template <typename Table>
struct ExtensionSlot {
    void (*init)(Table* table){};
    void (*release)(void* context){};
    Table filled{};
    Table table{};
    bool inited{};
    bool active{};
};

/// Fills one extension slot when needed and makes its table live.
///
/// An already active slot is left unchanged. A slot whose init has not run
/// yet, or whose release ran, starts from a zeroed table so a retry after a
/// failed init sees clean state. Throws std::runtime_error naming the
/// extension when it registers no init.
///
/// @tparam Table the extension table type
/// @param[in,out] slot the extension's slot
/// @param name the extension's registration name, or null
/// @param init_kind wording for the missing-init message ("init" or "shell init")
template <typename Table>
void activate_extension_slot(
    ExtensionSlot<Table>& slot, const char* name, const char* init_kind = "init"
) {
    if (slot.active)
        return;
    if (!slot.inited) {
        if (slot.init == nullptr) {
            const char* const label = name != nullptr ? name : "(unnamed)";
            throw std::runtime_error(
                std::string("the extension ") + label + " registers no " + init_kind
            );
        }
        slot.filled = {};
        slot.init(&slot.filled);
        slot.inited = true;
    }
    slot.table = slot.filled;
    slot.active = true;
}

/// Makes one extension slot inactive and calls its release function when set.
///
/// A null release keeps `filled`, so the next activation restores it without
/// calling init again. A release function frees a non-null context and clears
/// `filled` so the next activation calls init again.
///
/// @tparam Table the extension table type
/// @param[in,out] slot the extension's slot
template <typename Table>
void deactivate_extension_slot(ExtensionSlot<Table>& slot) {
    if (!slot.active)
        return;
    if (slot.release != nullptr) {
        if (slot.table.context != nullptr)
            slot.release(slot.table.context);
        slot.filled = {};
        slot.inited = false;
    }
    slot.table = {};
    slot.active = false;
}

/// Deactivates and releases every matching slot in reverse list order.
///
/// @tparam Entries a bidirectional container of list items
/// @tparam Table the extension table type
/// @tparam Predicate filter over each item; returns true for items to release
/// @param[in,out] entries the list items in list order
/// @param slot_member the slot member on each item
/// @param should_release returns true for items to deactivate
template <typename Entries, typename Table, typename Predicate>
void release_extension_slots(
    Entries& entries,
    ExtensionSlot<Table> Entries::value_type::* slot_member,
    Predicate&& should_release
) {
    for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
        if (should_release(*entry))
            deactivate_extension_slot((*entry).*slot_member);
    }
}

/// Deactivates and releases every slot in reverse list order.
///
/// @tparam Entries a bidirectional container of list items
/// @tparam Table the extension table type
/// @param[in,out] entries the list items in list order
/// @param slot_member the slot member on each item
template <typename Entries, typename Table>
void release_extension_slots(
    Entries& entries, ExtensionSlot<Table> Entries::value_type::* slot_member
) {
    release_extension_slots(entries, slot_member, [](const auto&) { return true; });
}

/// Sets a hook on `combined` when at least one entry's live table fills it.
///
/// @tparam Entries a container of list items
/// @tparam Table the extension table type
/// @tparam Hook the hook function-pointer type
/// @param entries the list items
/// @param slot_member the slot member on each item
/// @param[in,out] combined the combined table being built
/// @param hook the hook member on Table
/// @param fn the combined hook function to install
template <typename Entries, typename Table, typename Hook>
void combine_extension_hook(
    const Entries& entries,
    ExtensionSlot<Table> Entries::value_type::* slot_member,
    Table& combined,
    Hook Table::* hook,
    std::type_identity_t<Hook> fn
) noexcept {
    for (const auto& entry : entries) {
        if (((entry.*slot_member).table).*hook != nullptr) {
            combined.*hook = fn;
            return;
        }
    }
}

/// Calls a hook on every entry whose live table fills it, in list order.
///
/// Part of the combined table: calls each extension's hook directly so any
/// exception reaches the guarded call (call_hook) of the combined hook.
///
/// @tparam Entries a container of list items
/// @tparam Table the extension table type
/// @tparam Hook the hook function-pointer type
/// @param entries the list items in list order
/// @param slot_member the slot member on each item
/// @param hook the hook member on Table
/// @param arguments what follows the context
template <typename Entries, typename Table, typename Hook, typename... Arguments>
void call_every_extension(
    const Entries& entries,
    ExtensionSlot<Table> Entries::value_type::* slot_member,
    Hook Table::* hook,
    Arguments&&... arguments
) {
    for (const auto& entry : entries) {
        const Table& live = (entry.*slot_member).table;
        const auto fn = live.*hook;
        if (fn != nullptr)
            fn(live.context, arguments...);
    }
}

/// Calls a hook on every entry whose live table fills it, in reverse list
/// order.
///
/// @tparam Entries a bidirectional container of list items
/// @tparam Table the extension table type
/// @tparam Hook the hook function-pointer type
/// @param entries the list items in list order
/// @param slot_member the slot member on each item
/// @param hook the hook member on Table
/// @param arguments what follows the context
template <typename Entries, typename Table, typename Hook, typename... Arguments>
void call_every_extension_reversed(
    const Entries& entries,
    ExtensionSlot<Table> Entries::value_type::* slot_member,
    Hook Table::* hook,
    Arguments&&... arguments
) {
    for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
        const Table& live = ((*entry).*slot_member).table;
        const auto fn = live.*hook;
        if (fn != nullptr)
            fn(live.context, arguments...);
    }
}

/// Asks entries in reverse list order until one fills `hook` and gives an
/// answer that `taken` accepts.
///
/// @tparam Entries a bidirectional container of list items
/// @tparam Table the extension table type
/// @tparam Answer the hook's return type
/// @tparam Parameters the hook's parameter types after context
/// @tparam Taken predicate taking Answer and returning true when taken
/// @param entries the list items in list order
/// @param slot_member the slot member on each item
/// @param hook the hook member on Table
/// @param taken returns true for an answer that takes the call
/// @param fallback returned when no entry takes the call
/// @param arguments what follows the context
/// @return the first taken answer, or `fallback`
template <
    typename Entries,
    typename Table,
    typename Answer,
    typename... Parameters,
    typename Taken,
    typename... Arguments>
    requires(
        sizeof...(Arguments) == sizeof...(Parameters) && std::is_invocable_r_v<bool, Taken&, Answer>
    )
Answer first_extension_to_take(
    const Entries& entries,
    ExtensionSlot<Table> Entries::value_type::* slot_member,
    Answer (*Table::*hook)(void*, Parameters...),
    Taken&& taken,
    Answer fallback,
    Arguments&&... arguments
) {
    for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
        const Table& live = ((*entry).*slot_member).table;
        const auto fn = live.*hook;
        if (fn == nullptr)
            continue;
        const Answer answer = fn(live.context, arguments...);
        if (taken(answer))
            return answer;
    }
    return fallback;
}

/// Asks entries in reverse list order until one fills a bool hook and returns
/// true.
///
/// @tparam Entries a bidirectional container of list items
/// @tparam Table the extension table type
/// @tparam Parameters the hook's parameter types after context
/// @param entries the list items in list order
/// @param slot_member the slot member on each item
/// @param hook the bool hook member on Table
/// @param arguments what follows the context
/// @return true when an entry answered true
template <typename Entries, typename Table, typename... Parameters, typename... Arguments>
    requires(sizeof...(Arguments) == sizeof...(Parameters))
bool first_extension_to_take(
    const Entries& entries,
    ExtensionSlot<Table> Entries::value_type::* slot_member,
    bool (*Table::*hook)(void*, Parameters...),
    Arguments&&... arguments
) {
    return first_extension_to_take(
        entries, slot_member, hook, [](bool answer) { return answer; }, false, arguments...
    );
}

} // namespace oa::app
