// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' War Room extension registration. On the shell's table it peeks
// --boneyards-replay and --boneyards-server, configures the War Room session
// as a run of Kingdoms starts and shuts it down as the run ends. On Kingdoms'
// table it hands the game the War Room.
#include "oa/boneyards/kingdoms_warroom.hpp"

#include "oa/boneyards/kingdoms_launch.hpp"
#include "oa/boneyards/kingdoms_report.hpp"
#include "oa/boneyards/network_link.hpp"
#include "oa/boneyards/overlay_launch.hpp"
#include "oa/boneyards/screens/after_battle.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

static_assert(
    oa::kingdoms::app::kingdoms_extension_api_version == 13,
    "Kingdoms extension table version changed: update the War Room extension hooks"
);
static_assert(
    oa::app::shell_extension_api_version == 2,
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

/// Configures the War Room session with the run's folders and shell options.
///
/// Throws std::runtime_error when --boneyards-server or --boneyards-replay
/// cannot be used, which ends the start with the reason.
///
/// @param context pointer to ShellOptions
/// @param run the run of Kingdoms that starts
void hook_shell_startup(void* context, oa::app::ShellSession* run) {
    const oa::kingdoms::app::RunPaths& paths = oa::kingdoms::app::session_paths(run);
    const ShellOptions& options = *static_cast<ShellOptions*>(context);
    SessionConfig config{};
    if (paths.install_dir != nullptr)
        config.install_dir = paths.install_dir;
    if (paths.player_folder != nullptr)
        config.player_folder = paths.player_folder;
    config.loadout = paths.loadout;
    config.files = paths.files;
    config.follow_faces = paths.follow_language_fonts;
    config.services = paths.services;
    config.server_list = options.server_list;
    config.replay_file = options.replay_file;
    std::string error;
    if (!WarRoomSession::instance().configure(config, &error))
        throw std::runtime_error(error);
}

/// Finishes any pending logout and tears down replay state on shutdown.
void hook_shell_shutdown(void* /*context*/, oa::app::ShellSession* /*run*/) {
    WarRoomSession::instance().shutdown();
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
oa::kingdoms::app::OnlineEntry hook_enter(void* context, const char** reason) {
    static std::string error;
    auto& session = *static_cast<WarRoomSession*>(context);
    if (session.open(&error))
        return oa::kingdoms::app::OnlineEntry::taken;
    *reason = error.c_str();
    return oa::kingdoms::app::OnlineEntry::refused;
}

/// The wire type of the launch last handed over, and how Share… opens the Library.
struct RecordedShare {
    /// For Fun is 0. -1 until a launch is handed over.
    int32_t wire{-1};
    void* library{};
    bool (*open_library)(void* library, const char* recording){};
    std::string recording{};
};

/// The process's recorded-battle offer.
///
/// @return the offer
RecordedShare& recorded_share() noexcept {
    static RecordedShare share;
    return share;
}

/// Pumps the War Room session once per frame while open or closing.
///
/// @param context pointer to WarRoomSession
/// @param clock_ms the game's running clock, in milliseconds
void hook_pump(void* context, uint32_t clock_ms) {
    static_cast<WarRoomSession*>(context)->pump(clock_ms);
    oa::boneyards::kingdoms_report::print_new_battle_reports();
    // Share… records the choice. This frame opens the Library on that recording.
    if (oa::boneyards::screens::take_after_battle_share()) {
        RecordedShare& share = recorded_share();
        if (share.open_library != nullptr)
            (void)share.open_library(share.library, share.recording.c_str());
    }
}

/// Asks the shared question when this launch was a recorded For Fun battle
/// the game says can be shared.
///
/// @param context pointer to WarRoomSession (unused)
/// @param battle the recording and the game's offer; null asks nothing
void hook_recorded_battle(
    void* /*context*/, const oa::kingdoms::app::WarRoomRecordedBattle* battle
) {
    if (battle == nullptr)
        return;
    RecordedShare& share = recorded_share();
    share.library = battle->library;
    share.open_library = battle->open_library;
    share.recording = battle->recording != nullptr ? battle->recording : "";
    oa::boneyards::screens::offer_war_room_share_prompt(
        battle->ask_prompt,
        const_cast<oa::kingdoms::app::WarRoomRecordedBattle*>(battle),
        share.wire,
        !share.recording.empty(),
        battle->can_share
    );
}

/// Gives the War Room console with the battle and profile dialogues over it.
///
/// @param context pointer to WarRoomSession
/// @return the session's one dialogue
oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue* hook_dialogue(void* context) {
    auto& session = *static_cast<WarRoomSession*>(context);
    if (!session.movies().screen().empty())
        return &session.movies();
    return &session.dialogue();
}

/// Closes the War Room session when the player leaves the War Room.
///
/// @param context pointer to WarRoomSession
void hook_leave(void* context) {
    static_cast<WarRoomSession*>(context)->leave();
}

/// The texts of the launch last handed to the game, kept until the next
/// launch is handed over or the battle ends.
struct LaunchTexts {
    std::string session{};
    std::string address{};
    std::string password{};
    std::string mission{};
    std::string player{};
    std::string game_id{};
};

/// Returns the process's handed-over launch texts.
///
/// @return launch texts storage
LaunchTexts& launch_texts() noexcept {
    static LaunchTexts texts;
    return texts;
}

/// Hands a stored launch to the game as a plain description.
///
/// @param context pointer to WarRoomSession
/// @param[out] launch the launch; its texts stay valid until the next
///        launch is handed over, the battle ends, or shutdown
/// @return true when a launch was waiting
bool hook_take_launch(void* /*context*/, oa::kingdoms::app::WarRoomLaunch* launch) {
    if (launch == nullptr)
        return false;
    const auto plan = oa::boneyards::kingdoms_launch::take_launch();
    if (!plan)
        return false;
    auto& texts = launch_texts();
    texts.session = plan->session;
    texts.address = plan->address;
    texts.password = plan->password;
    texts.mission = plan->mission;
    texts.player = plan->player;
    texts.game_id = plan->game_id;
    *launch = oa::kingdoms::app::WarRoomLaunch{};
    launch->hosting = plan->hosting;
    launch->session = texts.session.c_str();
    launch->address = texts.address.c_str();
    launch->password = texts.password.c_str();
    launch->mission = texts.mission.c_str();
    launch->player_name = texts.player.c_str();
    launch->game_id = texts.game_id.c_str();
    launch->area_id = plan->area_id;
    recorded_share().wire = plan->wire_type;
    launch->has_overlay = plan->has_overlay;
    if (plan->has_overlay)
        for (int i = 0; i < 4; ++i)
            launch->overlay_ip[i] = plan->overlay.overlay_ip[i];
    return true;
}

/// The host sends the settings and players before everyone leaves chat at Play.
///
/// @param context pointer to WarRoomSession
/// @param start the battle
void hook_battle_started(void* context, const oa::kingdoms::app::WarRoomBattleStart& start) {
    auto& session = *static_cast<WarRoomSession*>(context);
    if (session.permit_start()) {
        (void)oa::boneyards::kingdoms_report::send_war_room_battle(start);
        session.console().battle_started();
    }
}

/// Sends the host's scores of a battle still played.
///
/// @param context pointer to WarRoomSession
/// @param scores the battle so far
void hook_battle_scores(void* context, const oa::kingdoms::app::WarRoomLaunchEnd& scores) {
    if (static_cast<WarRoomSession*>(context)->permit_report())
        (void)oa::boneyards::kingdoms_report::send_war_room_scores_so_far(scores);
}

/// Sends the winner's scores and removes the ended battle's overlay route.
///
/// @param context pointer to WarRoomSession
/// @param[out] end the battle's direct-packet count; may be null
void hook_launch_ended(void* context, oa::kingdoms::app::WarRoomLaunchEnd* end) {
    if (end != nullptr) {
        end->direct_packets = oa::boneyards::kingdoms_launch::direct_packets();
        if (end->game_id != nullptr && end->game_id[0] != '\0') {
            const int32_t handed = static_cast<WarRoomSession*>(context)->permit_report()
                                       ? oa::boneyards::kingdoms_report::send_war_room_scores(*end)
                                       : 0;
            std::cout << "Kingdoms war room launch: handed score reports " << handed << '\n'
                      << std::flush;
        }
    }
    oa::boneyards::kingdoms_launch::finish_launch();
    launch_texts() = {};
}

/// Tells the service that the player has left the launched battle, once for each
/// launch, and takes the player back to the gathering.
///
/// @param context pointer to WarRoomSession
void hook_battle_left(void* context) {
    static_cast<WarRoomSession*>(context)->battle_left();
}

/// Tells whether the command line names a server or replies for the War Room.
///
/// @return true when either option was given
bool hook_session_named(void* /*context*/) {
    const ShellOptions& options = shell_options();
    return !options.replay_file.empty() || !options.server_list.empty();
}

/// Gives the relay-failure sentence once the route has reported it.
///
/// @param context pointer to WarRoomSession
/// @return the sentence, or null when no failure waits
const char* hook_launch_notice(void* /*context*/) {
    return oa::boneyards::kingdoms_launch::take_relay_failure() ? oa::boneyards::kRelayFailedText
                                                                : nullptr;
}

} // namespace

void fill_kingdoms_extension(oa::kingdoms::app::Extension* table) {
    if (table == nullptr)
        return;
    static const oa::kingdoms::app::WarRoomHooks war_room{
        .context = &WarRoomSession::instance(),
        .network_available = hook_network_available,
        .enter = hook_enter,
        .pump = hook_pump,
        .dialogue = hook_dialogue,
        .leave = hook_leave,
        .take_launch = hook_take_launch,
        .battle_started = hook_battle_started,
        .battle_scores = hook_battle_scores,
        .launch_ended = hook_launch_ended,
        .battle_left = hook_battle_left,
        .session_named = hook_session_named,
        .launch_notice = hook_launch_notice,
        .take_disconnect =
            [](void* context, oa::kingdoms::app::WarRoomDisconnect* drop) {
                return drop != nullptr &&
                       static_cast<WarRoomSession*>(context)->take_disconnect(*drop);
            },
        .recorded_battle = hook_recorded_battle,
    };
    table->honours_option = hook_honours_option;
    table->war_room = &war_room;
}

void fill_shell_extension(oa::app::ShellExtension* table) {
    if (table == nullptr)
        return;
    table->context = &shell_options();
    table->take_option = hook_shell_take_option;
    table->startup = hook_shell_startup;
    table->shutdown = hook_shell_shutdown;
}

} // namespace oa::boneyards::kingdoms_warroom

void oa_extension_init_kingdoms_warroom(oa::kingdoms::app::Extension* table) {
    oa::boneyards::kingdoms_warroom::fill_kingdoms_extension(table);
}

void oa_extension_init_kingdoms_warroom_shell(oa::app::ShellExtension* table) {
    oa::boneyards::kingdoms_warroom::fill_shell_extension(table);
}
