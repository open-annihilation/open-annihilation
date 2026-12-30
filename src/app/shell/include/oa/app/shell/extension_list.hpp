// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The list of the extensions that fill one table, and the table that combines
// theirs: one class for the shell's table and for each game's.
//
// A table's own source gives the rules by which its hooks are combined. It
// derives from ExtensionListState and defines make_extension_list_state for
// the table, in the table's namespace.
#pragma once

#include "oa/app/shell/extension.hpp"

#include <cstddef>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace oa::app {

/// An extension the build registered with oa_add_extension, for one table.
template <typename Table>
struct RegisteredExtension {
    /// Its library's CMake target, which messages name.
    const char* name{};
    /// Fills the table, zeroed on entry.
    ///
    /// Called when the list first runs, and again after `release` has freed
    /// the extension's state. Not called again when `release` is null: the
    /// filled table is kept and restored.
    void (*init)(Table* table){};
    /// Frees the context the extension handed the table, when the list stops
    /// running.
    ///
    /// Null when the extension keeps that context until the process exits.
    /// Not called when the context is null. It must not throw.
    void (*release)(void* context){};
    /// The record of the game the extension serves, for the shell's table: its
    /// session hooks are called in that game's sessions alone, and in every
    /// game's when it is null. A game's own table does not read it.
    const oa::platform::GameIdentity* game{};
};

/// One extension of a list.
template <typename Table>
struct ListedExtension {
    RegisteredExtension<Table> registered{};
    Table filled{}; ///< what init wrote
    Table table{};  ///< what the combined hooks read: `filled`, or zero while the list is stopped
    bool inited{};
};

/// What a list keeps, and what the combined hooks are given as their context.
template <typename Table>
struct ExtensionListState {
    virtual ~ExtensionListState() = default;

    /// Fills `combined`, which is zero on entry, from the live tables.
    virtual void combine() = 0;

    std::vector<ListedExtension<Table>> extensions{}; ///< in list order
    Table combined{};
    bool running{false};
};

/// Makes the shell table's state, by the rules extension_list.cpp gives.
///
/// @return the state
[[nodiscard]] std::unique_ptr<ExtensionListState<ShellExtension>>
make_extension_list_state(const ShellExtension*);

/// The extensions of one table, and the table that combines theirs.
///
/// While the list is stopped every hook of the combined table is null, so the
/// engine keeps its own behaviour and no extension is called. The combined
/// table's context is state the list keeps, so the list must outlive every
/// copy of that table and every call of its hooks. The table is updated in
/// place, so a reference to it stays valid.
template <typename Table>
class ExtensionList {
  public:

    /// Stores the extensions and, when `running` is true, activates them.
    ///
    /// Throws what activate() throws.
    ///
    /// @param extensions the extensions in list order; each name must live
    ///        as long as the list
    /// @param running true to activate them now
    explicit ExtensionList(std::span<const RegisteredExtension<Table>> extensions, bool running)
        : state_(make_extension_list_state(static_cast<const Table*>(nullptr))) {
        state_->extensions.reserve(extensions.size());
        for (const auto& extension : extensions)
            state_->extensions.push_back({.registered = extension});
        if (running)
            activate();
    }

    /// Stops the extensions, as deactivate() does.
    ~ExtensionList() { deactivate(); }

    ExtensionList(const ExtensionList&) = delete;
    ExtensionList& operator=(const ExtensionList&) = delete;
    ExtensionList(ExtensionList&&) = delete;
    ExtensionList& operator=(ExtensionList&&) = delete;

    /// Fills every extension's table and combines them. Does nothing when the
    /// list is running.
    ///
    /// Throws std::runtime_error naming the extension when one registers no
    /// init, and when the table's rules refuse two extensions together. What
    /// it throws leaves the list stopped and its extensions released.
    void activate() {
        if (state_->running)
            return;
        try {
            for (auto& extension : state_->extensions)
                fill(extension);
            state_->combine();
        } catch (...) {
            stop();
            throw;
        }
        state_->running = true;
    }

    /// Stops calling the extensions, and calls each one's release function in
    /// reverse list order. Does nothing when the list is stopped.
    void deactivate() {
        if (state_->running)
            stop();
    }

    /// @return true while the extensions are being called
    [[nodiscard]] bool running() const noexcept { return state_->running; }

    /// @return the combined table; a hook no running extension fills is null in it
    [[nodiscard]] const Table& table() const noexcept { return state_->combined; }

    /// Returns one extension's context while the list is running.
    ///
    /// @param name the extension's registration name
    /// @return the context its table holds; null when the name is unknown,
    ///         the list is stopped, or the extension set no context
    [[nodiscard]] void* context_of(const char* name) const noexcept {
        if (name == nullptr)
            return nullptr;
        for (const auto& extension : state_->extensions)
            if (extension.registered.name != nullptr &&
                std::strcmp(extension.registered.name, name) == 0)
                return extension.table.context;
        return nullptr;
    }

  private:

    /// Has an extension fill its table, or restores the one it filled.
    ///
    /// @param[in,out] extension the extension
    static void fill(ListedExtension<Table>& extension) {
        if (!extension.inited) {
            const auto& [name, init, release, game] = extension.registered;
            if (init == nullptr)
                throw std::runtime_error(
                    std::string("the extension ") + (name != nullptr ? name : "(unnamed)") +
                    " registers no init"
                );
            // An init that threw before may have left part of a table.
            extension.filled = {};
            init(&extension.filled);
            extension.inited = true;
        }
        extension.table = extension.filled;
    }

    /// Clears the combined table and releases the extensions in reverse list order.
    void stop() noexcept {
        state_->running = false;
        state_->combined = {};
        for (auto entry = state_->extensions.rbegin(); entry != state_->extensions.rend();
             ++entry) {
            const auto release = entry->registered.release;
            if (entry->inited && release != nullptr) {
                if (entry->table.context != nullptr)
                    release(entry->table.context);
                entry->inited = false;
            }
            entry->table = {};
        }
    }

    std::unique_ptr<ExtensionListState<Table>> state_;
};

/// Returns the extensions of the shell's table, in the order the game combines
/// them. Defined in the source the build generates from the registrations
/// (cmake/OaExtensions.cmake).
///
/// @return the extensions, which live as long as the process
[[nodiscard]] std::span<const RegisteredExtension<ShellExtension>>
registered_shell_extensions() noexcept;

/// Fills the shell table of the process, which every game's session calls.
///
/// The program calls it once, before it reads the command line. A test may
/// call it again with extensions of its own.
///
/// @param extensions the extensions in list order
/// @return the combined table, as shell_extensions() returns it
const ShellExtension&
start_shell_extensions(std::span<const RegisteredExtension<ShellExtension>> extensions);

/// Returns the shell table of the process.
///
/// @return the combined table; every hook is null before start_shell_extensions
[[nodiscard]] const ShellExtension& shell_extensions() noexcept;

// What a table's rules are written with. Each calls the extensions' hooks
// directly: what one throws passes through the combined hook to the engine's
// guarded call of it (hook_call.hpp), and the extensions after it are not
// called for that call.

/// Sets a hook of the combined table when an extension fills it.
///
/// @param[in,out] state the list's state
/// @param hook the hook
/// @param combined the function that calls the extensions' hooks
template <typename Table, typename Hook>
void combine_hook(
    ExtensionListState<Table>& state, Hook Table::* hook, std::type_identity_t<Hook> combined
) noexcept {
    for (const auto& extension : state.extensions)
        if (extension.table.*hook != nullptr) {
            state.combined.*hook = combined;
            return;
        }
}

/// Returns the one extension that fills a member of the table only one may fill.
///
/// Throws std::runtime_error naming both when two fill it.
///
/// @param state the list's state
/// @param member the hook, or another pointer of the table
/// @param what the member's name
/// @return the extension's index in the list, or the list's size when none fills it
template <typename Table, typename Member>
std::size_t
only_owner(const ExtensionListState<Table>& state, Member Table::* member, const char* what) {
    std::size_t owner = state.extensions.size();
    for (std::size_t index = 0; index < state.extensions.size(); ++index) {
        if (state.extensions[index].table.*member == nullptr)
            continue;
        if (owner != state.extensions.size())
            throw std::runtime_error(
                std::string("the extensions ") + state.extensions[owner].registered.name + " and " +
                state.extensions[index].registered.name + " both fill " + what +
                ", which one extension at most may fill"
            );
        owner = index;
    }
    return owner;
}

/// Calls a hook of every extension that fills it, in list order.
///
/// @param state the list's state
/// @param hook the hook
/// @param arguments what follows the context
template <typename Table, typename Hook, typename... Arguments>
void call_every_extension(
    const ExtensionListState<Table>& state, Hook Table::* hook, Arguments&&... arguments
) {
    for (const auto& extension : state.extensions)
        if (const auto call = extension.table.*hook)
            call(extension.table.context, arguments...);
}

/// Asks the extensions that fill a hook, the last in the list first, until
/// `taken` accepts an answer.
///
/// @param state the list's state
/// @param hook the hook
/// @param taken returns true for an answer that takes the call
/// @param fallback returned when no extension takes the call
/// @param arguments what follows the context
/// @return the answer taken, or `fallback`
template <
    typename Table,
    typename Answer,
    typename... Parameters,
    typename Taken,
    typename... Arguments>
    requires std::is_invocable_r_v<bool, Taken&, Answer>
Answer first_extension_answer(
    const ExtensionListState<Table>& state,
    Answer (*Table::*hook)(void*, Parameters...),
    Taken&& taken,
    std::type_identity_t<Answer> fallback,
    Arguments&&... arguments
) {
    for (auto entry = state.extensions.rbegin(); entry != state.extensions.rend(); ++entry) {
        const auto call = entry->table.*hook;
        if (call == nullptr)
            continue;
        const Answer answer = call(entry->table.context, arguments...);
        if (taken(answer))
            return answer;
    }
    return fallback;
}

/// Asks the extensions that fill a bool hook, the last in the list first,
/// until one answers true.
///
/// @param state the list's state
/// @param hook the hook
/// @param arguments what follows the context
/// @return true when an extension answered true
template <typename Table, typename... Parameters, typename... Arguments>
bool first_extension_to_take(
    const ExtensionListState<Table>& state,
    bool (*Table::*hook)(void*, Parameters...),
    Arguments&&... arguments
) {
    return first_extension_answer(
        state, hook, [](bool answer) { return answer; }, false, arguments...
    );
}

} // namespace oa::app
