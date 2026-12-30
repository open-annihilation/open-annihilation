// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shell's extension table: the option hooks, which run before a game
// exists, and the session hooks, which run in the session of whichever game
// plays. Each game's own table (oa/app/extension.hpp for Total Annihilation,
// oa/kingdoms/app/extension.hpp for Kingdoms) holds only what is that game's
// and repeats none of these.
//
// An extension registers with oa_add_extension (cmake/OaExtensions.cmake).
// GAME shell makes its INIT fill this table: void <init>(ShellExtension*).
// GAME totala, the default, and GAME kingdoms make its INIT fill that game's
// table; SHELL_INIT <shell_init> on the same call names the function that
// fills this one. The shell list calls it once, when the list is built, and
// keeps the filled table for the process. The tables are combined separately.
// No hook is copied from one onto the other.
//
// The option hooks of every extension are called, whichever game plays. The
// session hooks (startup, ready, frame, shutdown and release_runtime) of a
// GAME shell extension are called in every game's session, and those of a
// game's extension only in that game's: it never sees a session it cannot
// read. This table's context is kept until the process exits; the release
// function a registration names is for its game's table alone.
#pragma once

#include <cstddef>
#include <cstdint>

/// The shell table's own version (ShellExtension). An extension checks
/// oa::app::shell_extension_api_version, its typed copy below, with
/// static_assert. Raise it when a hook here is added, removed or renamed, or
/// its parameters, return, null meaning, call order or error behaviour
/// change. The shared contract's version is OA_EXTENSION_API_VERSION, in
/// oa/app/extension.hpp. This one starts at 1 beside version 24 of that
/// contract. Version 2 calls the session hooks in Kingdoms' sessions too and
/// says in ShellSession which game's session it is.
#define OA_SHELL_EXTENSION_API_VERSION 2

namespace oa::platform {
struct GameIdentity;
} // namespace oa::platform

namespace oa::app {

/// OA_SHELL_EXTENSION_API_VERSION, typed.
inline constexpr uint32_t shell_extension_api_version = OA_SHELL_EXTENSION_API_VERSION;

/// The session the session hooks run in.
///
/// The game that plays makes it, and it lives until release_runtime returns.
/// An extension reads the owner through the function its game declares:
/// session_runtime (oa/app/extension.hpp) or session_paths
/// (oa/kingdoms/app/extension.hpp), each of which throws for another game's
/// session.
struct ShellSession {
    /// The record of the game that plays (oa/platform/preferences/identity.hpp),
    /// one object a game for the whole process. Never null.
    const oa::platform::GameIdentity* game{};
    /// What the game keeps for the session.
    void* owner{};
};

/// The arguments that follow a long option.
struct OptionValues {
    void* arguments{};
    /// Takes the next argument of the command line.
    ///
    /// @param arguments OptionValues::arguments
    /// @return the argument, which lives as long as the process; throws
    ///         "<option> requires a value" when none is left or it is empty
    const char* (*next)(void* arguments){};
    /// Names the next argument without taking it, so an extension can read
    /// a value another extension takes.
    ///
    /// @param arguments OptionValues::arguments
    /// @return the argument, which lives as long as the process; null when
    ///         none is left. Empty when the argument is empty
    const char* (*following)(void* arguments){};
};

/// Engine options an extension option implies (ShellExtension::take_option).
namespace option_effect {
inline constexpr uint32_t headless_check = 1;
inline constexpr uint32_t skip_intro = 2;
inline constexpr uint32_t unattended = 4; // a scripted run: nobody answers a dialog
/// A program on this machine may control the run through the extension,
/// which serves it from its frame hook: the main loop runs every frame while
/// the window is inactive, as it does for a live multiplayer game.
inline constexpr uint32_t remote_controlled = 8;
} // namespace option_effect

/// Text an extension may word in place of the engine's (ShellExtension::text).
enum class ExtensionText : uint8_t {
    usage_checks,    ///< --help: its check options, after the engine's
    usage_runs,      ///< --help: its run options, after the engine's
    usage_switches,  ///< --help: the game switches it takes, ahead of "-s"
    usage_note,      ///< --help: the line after the usage ("" for none)
    register_switch, ///< why -r stops the start
};

/// The three points of each frame where the extension works.
enum class FrameStage : uint8_t {
    pump,       ///< charged to the frame profile's pump bucket
    after_pump, ///< after that bucket closes, before the match clock runs
    presented,  ///< after the frame is drawn and shown in the window
};

/// The text a switch handler reads after its letter.
///
/// `attached` is the text on the letter, possibly empty. next_token takes
/// the tokens after it; a token taken this way is not parsed as a switch,
/// and next_token returns null past the last one. peek_token looks at that
/// same next token without taking it, so a handler can decline the letter
/// and leave the token for the handler that follows. A null peek_token
/// cannot look ahead. The text it returns is valid until the next peek on
/// these tokens, or until the parse returns.
struct ShellSwitchArguments {
    const char* attached{};
    const char* (*next_token)(void* tokens){};
    void* tokens{};
    const char* (*peek_token)(void* tokens){};
};

/// An effect a switch handler asks the parse to apply for a letter it took.
///
/// skip intro. The value is 1, the same bit the engine's own parse stores.
inline constexpr uint32_t kShellSwitchEffectSkipIntro = 1;

/// Launch switches the engine leaves to an extension.
///
/// take returns 0 when it does not take the letter. reset is called at the
/// start of every parse.
struct ShellSwitchHandler {
    void* context{};
    /// @param context ShellSwitchHandler::context
    /// @param letter the switch letter, in lower case
    /// @param arguments the text after the letter
    /// @param[out] effects bits such as kShellSwitchEffectSkipIntro
    /// @return nonzero when the handler took the letter
    int (*take)(
        void* context, char letter, const ShellSwitchArguments* arguments, uint32_t* effects
    ){};
    /// @param context ShellSwitchHandler::context
    void (*reset)(void* context){};
};

/// The shell's extension table.
///
/// Nine hooks: long options, the option check, game switches, usage text,
/// and the session's startup, ready, shutdown, frame and release. The engine
/// calls the combined shell table (oa/app/shell/extension_list.hpp). The
/// Kingdoms demo plays without extensions and has no session.
///
/// player_folder and the other functions an extension calls are not hooks
/// of this table. They stay free functions of the game that provides them.
///
/// OA_SHELL_EXTENSION_API_VERSION is this table's own version.
struct ShellExtension {
    /// Passed back to every hook; owned by the extension.
    ///
    /// The extension keeps it until the process exits. It may hand its game's
    /// table a context of its own; this one is not freed when that game shuts
    /// down.
    void* context{};

    /// Takes a long option the engine does not know.
    ///
    /// Called while the command line is parsed, before a game directory is
    /// looked up, once for each argument that starts with "--" and is not
    /// the engine's, in command-line order, until an extension takes it. An
    /// extension that does not take the option leaves its values untaken. An
    /// option no extension takes stops the start with "unknown option: <name>".
    /// The last extension in the list is asked first.
    ///
    /// @param context ShellExtension::context
    /// @param name the option as given ("--name"); lives as long as the process
    /// @param values takes the arguments that follow the option; valid for this call
    /// @param[out] effects option_effect bits the option implies; 0 on entry
    /// @return true when the extension took the option; false when it is not
    ///         the extension's
    bool (*take_option)(
        void* context, const char* name, const OptionValues& values, uint32_t& effects
    ){};

    /// Checks the options take_option took, as a whole.
    ///
    /// Called once, when every argument and game switch is parsed and the
    /// engine has checked which of its options go together (all but
    /// --choose-game-dir's checks, which follow), before a game directory
    /// is looked up. Not called when --help, a refused option or switch, or
    /// options that do not go together end the parse first. Throws to
    /// refuse the options. Every extension is called, in list order.
    ///
    /// @param context ShellExtension::context
    void (*check_options)(void* context){};

    /// Returns the handler of the game switches the extension takes.
    ///
    /// Called once, after the long options, while the game switches are
    /// parsed. Each letter the engine does not handle itself is offered to
    /// the handlers until one takes it; a reserved letter that no handler
    /// takes stops the start with "-<switch> is not handled by this build".
    /// Null, or a null handler, takes no switch. An entry of the handler
    /// that throws stops the start with its message once the switches are
    /// parsed; the handler is not called again in that parse. Handlers are
    /// collected in list order. A letter is offered to the last of them
    /// first, and every handler's reset runs in list order.
    ///
    /// @param context ShellExtension::context
    /// @return the handler, kept by the extension; valid until the switches
    ///         are parsed, or null
    const ShellSwitchHandler* (*switch_handler)(void* context){};

    /// Returns the extension's wording of a text the engine prints.
    ///
    /// Called while --help prints the usage (usage_checks, usage_runs,
    /// usage_switches, usage_note in that order) and when the game switch -r
    /// stops the start (register_switch), before a game session exists.
    /// Null, or a null text, keeps the engine's. usage_note and
    /// register_switch take the first answer, asking the last extension
    /// first; an empty text is an answer. The other texts are joined in
    /// list order.
    ///
    /// @param context ShellExtension::context
    /// @param which the text asked for
    /// @return the text, kept by the extension and read at once, or null
    const char* (*text)(void* context, ExtensionText which){};

    /// Starts the extension's part of the session.
    ///
    /// Called once while the session is built. Total Annihilation calls it
    /// after its display starts, before the sounds load and the screens
    /// register; Kingdoms before its mods are listed and its window opens.
    /// The session lives until the run returns, so the extension may keep the
    /// handle. Every extension is called, in list order. One that throws ends
    /// the start with its message.
    ///
    /// @param context ShellExtension::context
    /// @param[in,out] session the session being built
    void (*startup)(void* context, ShellSession* session){};

    /// Tells the extension the session can be used.
    ///
    /// Called once while the session is built. Total Annihilation calls it
    /// after every screen is registered and before the preferences file
    /// loads; Kingdoms when its first screen stands, before the main loop.
    /// Every extension is called, in list order.
    ///
    /// @param context ShellExtension::context
    /// @param[in,out] session the running session
    void (*ready)(void* context, ShellSession* session){};

    /// Stops the extension's work once the main loop ends.
    ///
    /// Called once. Total Annihilation calls it after the interactive main
    /// loop ends and before the preferences are written; not after a headless
    /// run, a check or a run an extension took for itself, nor when an
    /// exception ended the run. Kingdoms calls it as the last step of every
    /// run that opened its first screen, with or without a window, after the
    /// player has left any room and battle. Every extension is called, in
    /// reverse list order.
    ///
    /// @param context ShellExtension::context
    /// @param[in,out] session the running session
    void (*shutdown)(void* context, ShellSession* session){};

    /// Does the extension's work of one frame stage.
    ///
    /// Called every frame of the main loop and of the checks that step it,
    /// including every frame of a pause, once with FrameStage::pump and then
    /// once with after_pump, before the match clock runs and the frame is
    /// drawn, and once with presented after the frame is drawn and shown.
    /// A frame that ends the run before it is drawn has no presented stage;
    /// one the game does not show, as while its device is lost, has it all
    /// the same. Every extension is called, in list order.
    ///
    /// @param context ShellExtension::context
    /// @param[in,out] session the running session
    /// @param stage the point of the frame
    void (*frame)(void* context, ShellSession* session, FrameStage stage){};

    /// Frees what the extension keeps for a session that is being destroyed.
    ///
    /// Called once for every session the engine creates, as that session is
    /// destroyed, also when its constructor throws after these hooks were
    /// first called for it. The handle names which session goes: nothing of
    /// it may be used but through the game's own helper, and only for the
    /// address. No other hook is called for it afterwards. It must not
    /// throw; one that throws is reported and the session is destroyed all
    /// the same. Null keeps nothing to free. Every extension is called, in
    /// reverse list order.
    ///
    /// This is that session's own release, not the release a registration
    /// names for when its game shuts down.
    ///
    /// @param context ShellExtension::context
    /// @param session the session being destroyed
    void (*release_runtime)(void* context, ShellSession* session){};

    /// Compare every hook and the context it receives across game sessions.
    bool operator==(const ShellExtension&) const = default;
};

} // namespace oa::app
