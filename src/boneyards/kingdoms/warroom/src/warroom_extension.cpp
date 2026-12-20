// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' War Room extension registration: peeks --boneyards-replay and
// --boneyards-server on the shell table and binds the War Room session to the
// Kingdoms extension table.
#include "oa/boneyards/kingdoms_warroom.hpp"

#include "oa/boneyards/network_link.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

static_assert(
    oa::kingdoms::app::kingdoms_extension_api_version == 3,
    "Kingdoms extension table version changed: update the War Room extension hooks"
);
static_assert(
    oa::app::shell_extension_api_version == 1,
    "Shell extension table version changed: update the War Room shell hooks"
);

namespace oa::boneyards::kingdoms_warroom {
namespace {

/// Process-wide command-line values observed on the shell table.
struct ShellOptions {
    std::string replay_file{};
    std::string server_list{};
};

/// Returns the process's shell options shared between the shell and Kingdoms tables.
///
/// @return shell options storage
ShellOptions& shell_options() noexcept {
    static ShellOptions options;
    return options;
}

/// Peeks --boneyards-replay and --boneyards-server without consuming them so
/// Total Annihilation's shell option handler still validates and takes them.
///
/// @param context pointer to ShellOptions
/// @param name option name
/// @param values option argument cursor
/// @return false so the next shell extension consumes the option
bool hook_shell_take_option(
    void* context, const char* name, const oa::app::OptionValues& values, uint32_t& /*effects*/
) {
    if (context == nullptr || name == nullptr || values.following == nullptr)
        return false;
    auto& options = *static_cast<ShellOptions*>(context);
    const std::string_view argument(name);
    if (argument == "--boneyards-replay") {
        const char* next = values.following(values.arguments);
        if (next != nullptr)
            options.replay_file = next;
        return false;
    }
    if (argument == "--boneyards-server") {
        const char* next = values.following(values.arguments);
        if (next != nullptr)
            options.server_list = next;
        return false;
    }
    return false;
}

/// Reports whether the War Room extension honours a Kingdoms command-line option.
///
/// @param option command-line option word
/// @return true for --boneyards-replay and --boneyards-server
bool hook_honours_option(void* /*context*/, const char* option) {
    if (option == nullptr)
        return false;
    const std::string_view argument(option);
    return argument == "--boneyards-replay" || argument == "--boneyards-server";
}

/// Configures the War Room session with the run's folders and shell options.
///
/// Throws std::runtime_error when --boneyards-server or --boneyards-replay
/// cannot be used, which ends the start with the reason.
///
/// @param context pointer to WarRoomSession
/// @param paths Kingdoms installation and player directories
void hook_run_paths(void* context, const oa::kingdoms::app::RunPaths& paths) {
    auto& session = *static_cast<WarRoomSession*>(context);
    const ShellOptions& options = shell_options();
    SessionConfig config{};
    if (paths.install_dir != nullptr)
        config.install_dir = paths.install_dir;
    if (paths.player_folder != nullptr)
        config.player_folder = paths.player_folder;
    config.server_list = options.server_list;
    config.replay_file = options.replay_file;
    std::string error;
    if (!session.configure(config, &error))
        throw std::runtime_error(error);
}

/// Tells whether a network interface other than the loopback is up.
///
/// @return true when one is
bool hook_network_available(void* /*context*/) {
    return network_link_available();
}

/// Opens the War Room session when the player chooses the War Room entry.
///
/// @param context pointer to WarRoomSession
/// @param[out] reason why the session did not open, kept until the next call
/// @return OnlineEntry::taken when the session opened, refused when it could not
oa::kingdoms::app::OnlineEntry hook_online_entry(void* context, const char** reason) {
    static std::string error;
    auto& session = *static_cast<WarRoomSession*>(context);
    if (session.open(&error))
        return oa::kingdoms::app::OnlineEntry::taken;
    *reason = error.c_str();
    return oa::kingdoms::app::OnlineEntry::refused;
}

/// Pumps the War Room session once per frame while open or closing.
///
/// @param context pointer to WarRoomSession
/// @param clock_ms the game's running clock, in milliseconds
void hook_online_pump(void* context, uint32_t clock_ms) {
    static_cast<WarRoomSession*>(context)->pump(clock_ms);
}

/// Gives the War Room console with the battle and profile dialogues over it.
///
/// @param context pointer to WarRoomSession
/// @return the session's one dialogue
oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue* hook_online_dialogue(void* context) {
    return &static_cast<WarRoomSession*>(context)->dialogue();
}

/// Closes the War Room session when the player leaves the War Room.
///
/// @param context pointer to WarRoomSession
void hook_online_leave(void* context) {
    static_cast<WarRoomSession*>(context)->leave();
}

/// Finishes any pending logout and tears down replay state on shutdown.
///
/// @param context pointer to WarRoomSession
void hook_shutdown(void* context) {
    static_cast<WarRoomSession*>(context)->shutdown();
}

} // namespace

void fill_kingdoms_extension(oa::kingdoms::app::Extension* table) {
    if (table == nullptr)
        return;
    table->context = &WarRoomSession::instance();
    table->honours_option = hook_honours_option;
    table->run_paths = hook_run_paths;
    table->network_available = hook_network_available;
    table->online_entry = hook_online_entry;
    table->online_pump = hook_online_pump;
    table->online_dialogue = hook_online_dialogue;
    table->online_leave = hook_online_leave;
    table->shutdown = hook_shutdown;
}

void fill_shell_extension(oa::app::ShellExtension* table) {
    if (table == nullptr)
        return;
    table->context = &shell_options();
    table->take_option = hook_shell_take_option;
}

} // namespace oa::boneyards::kingdoms_warroom

void oa_extension_init_kingdoms_warroom(oa::kingdoms::app::Extension* table) {
    oa::boneyards::kingdoms_warroom::fill_kingdoms_extension(table);
}

void oa_extension_init_kingdoms_warroom_shell(oa::app::ShellExtension* table) {
    oa::boneyards::kingdoms_warroom::fill_shell_extension(table);
}
