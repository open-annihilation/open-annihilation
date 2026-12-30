// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' extension table: what a library linked into the game adds to
// Kingdoms alone. The build registers it with oa_add_extension
// (cmake/OaExtensions.cmake) and GAME kingdoms:
// void <init>(oa::kingdoms::app::Extension* table). What it does at the start,
// in each frame and at the end of a run it registers with SHELL_INIT, for the
// shell's table (oa/app/shell/extension.hpp), whose session hooks are called
// for it in Kingdoms' sessions; session_paths reads such a session.
//
// The init here is called only while Kingdoms runs. When Kingdoms shuts down,
// the release function the registration names is called with
// Extension::context, and the hooks are not called again until Kingdoms runs.
// A registration that names no release function keeps the context: the same
// one is restored, without another init, the next time Kingdoms runs.
//
// The list (extension_list.hpp) combines the extensions by these rules: the
// last extension in the list is asked first for honours_option, until one
// answers true, and one extension at most may hand over a War Room. A second
// one stops the start with a message naming both.
#pragma once

#include "oa/app/shell/extension.hpp"
#include "oa/kingdoms/app/war_room_hooks.hpp"
#include "oa/platform/preferences/identity.hpp"

#include <cstdint>
#include <optional>
#include <stdexcept>

/// The version of Kingdoms' own table (Extension) and of the War Room's hooks.
/// An extension checks oa::kingdoms::app::kingdoms_extension_api_version, its
/// typed copy below, with static_assert. Raise it when a hook is added,
/// removed or renamed, or its parameters, return, null meaning, call order or
/// error behaviour change. Version 12 hands the War Room over as one record,
/// leaves the start and the shutdown to the shell's session hooks, and drops
/// the lobby launch, the battle hand-over and the end-of-game report, which
/// the game never called.
#define OA_KINGDOMS_EXTENSION_API_VERSION 13

namespace oa {
class AssetStore;
}

namespace oa::platform::text_font {
class FontStack;
}

namespace oa::ui::game_switch {
class GameServices;
}

namespace oa::kingdoms::app {

/// OA_KINGDOMS_EXTENSION_API_VERSION, typed.
inline constexpr uint32_t kingdoms_extension_api_version = OA_KINGDOMS_EXTENSION_API_VERSION;

/// Reads the loadout selected for a War Room battle, up to shutdown.
struct WarRoomLoadoutHooks {
    void* context{};
    /// Supplies the active mod flag and mutator count. Null means a plain game.
    void (*read)(void* context, bool& mod, uint32_t& mutators){};
};

/// Gives the files of the game being played: its folder and archives, with the
/// selected mod and mutators over them.
struct GameFilesHook {
    void* context{};
    /// The store in use now, or null before one is open. Switching the mod or
    /// mutators opens another, so ask again for each use. Null means no store.
    const oa::AssetStore* (*store)(void* context){};
};

/// The directories of a run of Kingdoms, which its session gives the shell's
/// session hooks (session_paths). They live as long as the session.
struct RunPaths {
    /// UTF-8 path of the Kingdoms installation folder. Null when none.
    const char* install_dir{};
    /// UTF-8 path of the player's own folder. Null when none.
    const char* player_folder{};
    WarRoomLoadoutHooks loadout{};
    GameFilesHook files{};
    /// Puts the faces of the language shown on a font stack when they have
    /// changed since `generation`, and tells whether they did. Null adds none.
    bool (*follow_language_fonts)(
        oa::platform::text_font::FontStack* stack, std::optional<uint64_t>& generation
    ){};
    /// What the engine does for the game while it runs. Null when none.
    oa::ui::game_switch::GameServices* services{};
};

/// The directories of a session a shell hook was given.
///
/// Throws std::logic_error for another game's session.
///
/// @param session the session
/// @return the directories
[[nodiscard]] inline const RunPaths& session_paths(const oa::app::ShellSession* session) {
    if (session->game != &oa::platform::kingdoms())
        throw std::logic_error("the session is not Kingdoms'");
    return *static_cast<const RunPaths*>(session->owner);
}

/// Kingdoms' extension table.
///
/// An extension fills a zeroed table from its init and leaves null what it
/// does not serve.
struct Extension {
    /// Passed back to every hook of this table; owned by the extension.
    void* context{};

    /// Tells whether this extension honours a command-line option that the
    /// Kingdoms start does not list in honoured_options().
    ///
    /// Called during command-line validation for each option word not in
    /// honoured_options(). The last extension in the list is asked first.
    ///
    /// @param context Extension::context
    /// @param option the option word (for example "--some-option")
    /// @return true when this extension honours `option`
    bool (*honours_option)(void* context, const char* option){};

    /// The War Room, or null for an extension without one. One extension at
    /// most may fill it. The extension owns the record, which lives as long as
    /// the extension is registered.
    const WarRoomHooks* war_room{};
};

} // namespace oa::kingdoms::app
