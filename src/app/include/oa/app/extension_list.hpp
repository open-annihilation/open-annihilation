// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The extensions a build registers, and the two tables that combine
// theirs by the rules extension.hpp gives: one shell table and one Total
// Annihilation table. An extension that needs both fills both. Its
// registration (oa_add_extension) names INIT for Extension and SHELL_INIT
// for ShellExtension. The generated entry is
// {name, init, ExtensionGame::totala, shell_init}. A shell-only extension
// is {name, nullptr, ExtensionGame::shell, init}. A Total Annihilation
// extension that fills no shell hook stays {name, init}.
#pragma once

#include "oa/app/extension.hpp"

#include <memory>
#include <span>

namespace oa::app {

// An extension the build registered with oa_add_extension.
//
// A positional {name, init} serves Total Annihilation. The fields after
// init are defaulted so those registrations keep their meaning.
struct RegisteredExtension {
    const char* name{}; // its library's CMake target, which messages name
    /// Fills the Total Annihilation table.
    ///
    /// Null when the extension serves the shell: init_shell fills that table
    /// instead. Called with a zeroed table the first time the extension's
    /// game becomes active, and again after release has freed its state. Not
    /// called again when release is null: the filled table is kept and restored.
    ///
    /// @param[out] table the extension's own table, zeroed on entry
    void (*init)(Extension* table){};
    /// The table this extension serves. Omitted, it serves Total Annihilation.
    ExtensionGame game{ExtensionGame::totala};
    /// Fills the shell table.
    ///
    /// Null when the extension fills no shell hook. Set for a shell
    /// extension, and for a Total Annihilation extension that also fills the
    /// shell table (its registration's SHELL_INIT). Called once, with a
    /// zeroed table, when the list is built. The shell stays active for the
    /// process. The Total Annihilation init is separate and runs only while
    /// that game is active.
    ///
    /// @param[out] table the extension's own shell table, zeroed on entry
    void (*init_shell)(ShellExtension* table){};
    /// Frees the context the extension handed the shell, when its game shuts down.
    ///
    /// Null when the extension keeps that context for the process: the shell
    /// stops calling it while the game is inactive and restores the same
    /// context when the game is active again, without calling init. The shell
    /// does not call it for a shell extension, and does not call it when the
    /// context is null. It must not throw.
    ///
    /// @param context the extension's context
    void (*release)(void* context){};
};

/// Returns the extensions the build registered, in the order the game
/// combines them: an extension after every registered extension its library
/// links, the rest in the order they were registered.
///
/// Defined in the source the build generates from the registrations
/// (cmake/OaExtensions.cmake); empty when none is registered.
///
/// @return the extensions, which live as long as the process
[[nodiscard]] std::span<const RegisteredExtension> registered_extensions() noexcept;

// What the combined table's hooks keep: each extension's table, and what
// the combined answers need while the list lives.
struct ExtensionListState;

// The tables of several extensions and the one table that combines them.
// The combined table's context is state the list keeps, so the list must
// outlive every copy of that table and every call of its hooks.
class ExtensionList {
  public:

    /// Fills the shell extensions and the extensions of `active`, and combines
    /// the tables.
    ///
    /// Shell extensions are filled in every list. `active` defaults to Total
    /// Annihilation, which oa-game passes by omitting it, so that game's
    /// extensions are filled before the command line is parsed. A list whose
    /// active game is the shell leaves Total Annihilation's extensions
    /// unfilled: they are inactive and hold no state.
    ///
    /// Throws std::runtime_error naming both extensions when two of them
    /// fill frontend_game, or two fill frontend_states, which one extension
    /// at most may fill. Throws when an active extension registers no init
    /// for its table.
    ///
    /// @param extensions the extensions in list order; each name must live
    ///        as long as the list
    /// @param active the game whose extensions are filled now, beside the shell
    explicit ExtensionList(
        std::span<const RegisteredExtension> extensions,
        ExtensionGame active = ExtensionGame::totala
    );
    /// Frees the list's own state. An extension's context stays the
    /// extension's, unless deactivate already called its release function.
    ~ExtensionList();
    ExtensionList(const ExtensionList&) = delete;
    ExtensionList& operator=(const ExtensionList&) = delete;
    ExtensionList(ExtensionList&&) = delete;
    ExtensionList& operator=(ExtensionList&&) = delete;

    /// Returns the table that combines the extensions' hooks.
    ///
    /// A hook no extension fills is null in it, so the engine keeps its own
    /// behaviour there; with no extension every hook is null.
    ///
    /// @return the combined Total Annihilation table, whose context this list keeps
    [[nodiscard]] const Extension& combined() const noexcept;

    /// Returns the table that combines the shell hooks.
    ///
    /// A hook no extension fills is null in it. The shell extensions, and
    /// every Total Annihilation extension that also filled a shell table,
    /// are combined here for the whole process.
    ///
    /// @return the combined shell table, whose context this list keeps
    [[nodiscard]] const ShellExtension& shell() const noexcept;

    /// Makes `game`'s extensions active and combines the tables again.
    ///
    /// An extension that was never filled, or whose release function ran, has
    /// its init called. One whose release is null and that was filled before
    /// is restored without another init. An extension that is already active
    /// stays as it is. The shell is always active, so shell does nothing.
    ///
    /// @param game the game to activate
    void activate(ExtensionGame game);

    /// Makes `game`'s extensions inactive and combines the tables again.
    ///
    /// Calls each such extension's release function, in reverse list order,
    /// when it names one and its context is not null, then stops calling it.
    /// The shell is always active, so shell does nothing.
    ///
    /// @param game the game to shut down
    void deactivate(ExtensionGame game);

    /// Tells whether `game`'s extensions are being called.
    ///
    /// The shell is always active. Another game is active when one of its
    /// extensions is.
    ///
    /// @param game the game
    /// @return true when that game's extensions are active
    [[nodiscard]] bool active(ExtensionGame game) const noexcept;

    /// Returns one extension's context while it is active.
    ///
    /// @param name the extension's registration name
    /// @return the context its live table holds; null when the name is
    ///         unknown, the extension is inactive, or it set no context
    [[nodiscard]] void* context_of(const char* name) const noexcept;

  private:

    std::unique_ptr<ExtensionListState> state_;
};

} // namespace oa::app
