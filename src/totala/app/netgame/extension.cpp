// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Network play's extension, filled by oa_extension_init_netgame: the hooks
// through which oa-game runs the multiplayer screens, networked matches, .tad
// playback (a --play-demo run's, and a recording the engine hands over to
// replay one tick at a time) and the network checks. The extension owns
// network play's state for each runtime its hooks are called for
// (NetworkPlay, network_play.hpp), and RuntimeExtension turns each hook into
// work on that state. The screen host and services, which
// stay the same while the runtime lives, are kept from an overlay registered
// for them: a request to close the window and the leaves it leads to end the
// program through them. An extension built on network play reaches it
// through oa/app/netgame/extension_api.hpp, whose hooks this extension calls.
#include "oa/app/runtime.hpp"
#include "oa/platform/log_files.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "battle_lines.hpp"
#include "close_handlers.hpp"
#include "demo_state.hpp"
#include "launch_binding.hpp"
#include "multiplayer_menu_check.hpp"
#include "net_options.hpp"
#include "net_state.hpp"
#include "network_play.hpp"
#include "recording_partials.hpp"
#include "traffic_overlay.hpp"

#include "oa/app/check_host.hpp"
#include "oa/app/netgame/opened_launch.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/netgame/frontend/multiplayer_states.hpp"
#include "oa/netgame/messages/departures.hpp"
#include "oa/session/demo.hpp"
#include "oa/sim/messages.hpp"
#include "oa/formats/tad.hpp"
#include "oa/ui/hud/team_panels.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_multiplayer/connect.hpp"
#include "oa/ui/frontend_multiplayer/lobby.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

// The version of the engine's extension table these hooks follow. A build
// against a table of another version stops here until the engine's change
// has been read and the hooks follow it. Version 14 adds functions an
// extension calls rather than hooks (extension.hpp lists them).
// These hooks call none of them. Version 15 adds the OA UI kit, which these
// hooks do not use. Version 16 adds run_mutators, which these hooks do not
// call. Version 17 adds hear_remote_seat_chat, which the match's seat-chat
// hook calls. Version 18 adds the kit's key pictures, which these hooks
// do not use. Version 19 is Kit 2's look in the kit's headers, which these
// hooks do not use. Version 20 adds ExtensionControl's masked, text_length,
// scroll_up and scroll_down members, and the calls answer_multiplayer_entry,
// defer_inactive_loop_release, post_extension_note and take_extension_notes.
// None is a hook. Version 21 adds accessibility fields on controls. It is
// not a hook, and these hooks do not fill them.
// Version 21 also adds the replay viewer's eight hooks, which these hooks
// fill. Version 21 also adds the rectangle where an extension window's art
// takes the press. It is not a hook, and these hooks do not state one.
// Version 21 also adds ScreenServices::main_menu_order_owns_key. These hooks
// do not call it. Version 21 also adds ScreenServices::bound_focus_action.
// These hooks do not call it. Version 23: the kit's colour tokens read the
// active tone set. It is not a hook, and these hooks do not select one.
// Version 24 moves take_option, check_options, switch_handler, text,
// startup, ready, shutdown, frame and release_runtime onto the shell
// table. This extension fills both tables. No hook was added.
// Version 25 moves RGB drawing into the kit and keeps both hook tables.
// Version 26 adds focus_chosen and dialog_opened to ScreenServices.
// Version 28: the kit's colour tokens name tones, and the canvas an extension
// is handed carries the table they are read from. No hook was added.
constexpr uint32_t kExtensionApiVersionFollowed = 28;
static_assert(
    oa::app::extension_api_version == kExtensionApiVersionFollowed,
    "the engine's extension table changed: follow its change, then raise "
    "kExtensionApiVersionFollowed"
);

namespace oa::app {

void report_direct_game_progress();

namespace {

namespace mp = oa::ui::frontend_multiplayer;
namespace report_event = oa::app::netgame::extension_api::report_event;
namespace demo = oa::session::demo;

// ScreenContext::host and ::services, kept from the overlay registered for
// them; null until the runtime creates its overlays. The screen shown, and
// whether a match's world is bound, as the overlay last ticked.
struct KeptServices {
    void* host{};
    const ScreenServices* services{};
    ScreenId screen{};
    bool world{};
};

KeptServices g_services;

// The handler a request to end the program runs, as the game keeps it
// installed.
CloseHandlers g_close;

// What --check-host-not-found has seen: whether the game list has begun to
// wait for the host, and when it first showed "Host not found.  Exiting...".
struct HostNotFoundCheck {
    bool waited{};
    std::optional<uint32_t> exiting_shown; ///< host_not_found_clock_ms() when it first showed
};

HostNotFoundCheck g_host_check;

// The simulated time of --check-host-not-found, and the step it takes each
// frame: one frame at 30 frames a second.
uint32_t g_host_check_clock_ms = 0;
constexpr uint32_t kHostCheckFrameMs = 1000 / 30;

/// Tells whether --check-host-not-found's launch has ended (LaunchBinding::launch_ended).
///
/// @return false until the game list begins to wait for the host, true from then on
bool host_wait_began() {
    if (mp::multiplayer_connect().host_waiting)
        g_host_check.waited = true;
    return g_host_check.waited;
}

/// Runs --check-host-not-found's part of a frame.
///
/// Until a multiplayer screen shows, each frame asks for a frontend pass, as
/// the game's frontend runs one every frame, so the "-n1" launch opens
/// multiplayer without input. The frame at which the game list first shows
/// "Host not found.  Exiting..." is reported.
void host_not_found_frame() {
    g_host_check_clock_ms += kHostCheckFrameMs;
    if (!mp::multiplayer_showing() && !g_host_check.waited && g_services.services != nullptr &&
        g_services.services->run_frontend != nullptr)
        g_services.services->run_frontend(g_services.host);
    if (g_host_check.exiting_shown || mp::multiplayer_message() != mp::kHostNotFoundExitingText)
        return;
    g_host_check.exiting_shown = g_host_check_clock_ms;
    std::cout << "host-not-found check: the game list shows \"" << mp::kHostNotFoundExitingText
              << "\"\n";
}

/// Reports, for --check-host-not-found, the end of the run the game asks for.
///
/// @param reason the text shown first; null for none
/// @param exit_code the program's exit status
void report_host_not_found_quit(const char* reason, int exit_code) {
    std::cout << "host-not-found check: ";
    if (g_host_check.exiting_shown)
        std::cout << g_host_check_clock_ms - *g_host_check.exiting_shown << " ms later ";
    std::cout << "the game leaves with ";
    if (reason != nullptr)
        std::cout << "the reason \"" << reason << '"';
    else
        std::cout << "no reason";
    std::cout << " and exit status " << exit_code << '\n';
}

// What the direct game's lines (--host, --join) have reported: how far it
// had got when last reported, whether a multiplayer screen has shown yet,
// and the battle room's players as last listed.
struct DirectGameReport {
    mp::DirectGameStep reported = mp::DirectGameStep::connecting;
    bool shown{};
    uint32_t frames{}; // frames run before a multiplayer screen first showed
    std::string players;
    std::string seats; // under a launch: each seat's side, team and colour as last listed
};

// The most frames that ask for a frontend pass while no multiplayer screen
// has shown yet; game data that offers no multiplayer stays on the main
// menu.
constexpr uint32_t kDirectGameOpeningFrames = 300;

DirectGameReport g_direct_report;

/// How far the transport a launch names has taken the main menu to multiplayer (transport_frame).
struct TransportOpening {
    bool settled{};    ///< the screens showed, or there was nothing to open
    uint32_t frames{}; ///< frames that asked for a frontend pass
};

TransportOpening g_transport_opening;

/// Names the players seated in the battle room, in slot order.
///
/// @param lobby the multiplayer screens' lobby
/// @return the names joined by ", "; empty when the lobby has no game
std::string battle_room_players(mp::Lobby& lobby) {
    std::string names;
    if (lobby.game == nullptr)
        return names;
    for (int32_t slot = 0; slot < mp::kSlotCount; ++slot) {
        const auto& player = mp::slot_player(lobby, slot);
        const std::string name(player.name, ::strnlen(player.name, sizeof player.name));
        if (player.in_use == 0 || name.empty())
            continue;
        if (!names.empty())
            names += ", ";
        names += name;
    }
    return names;
}

/// Describes each player the battle room seats: side, team, colour, and a computer player's difficulty.
///
/// @param lobby the multiplayer screens' lobby
/// @return the seats in slot order, such as "Commander arm team 1 colour 1"; empty without a game
std::string battle_room_seats(mp::Lobby& lobby) {
    std::string seats;
    if (lobby.game == nullptr)
        return seats;
    for (int32_t slot = 0; slot < mp::kSlotCount; ++slot) {
        auto& player = mp::slot_player(lobby, slot);
        const std::string name(player.name, ::strnlen(player.name, sizeof player.name));
        const auto* info = mp::slot_info(lobby, slot);
        if (player.in_use == 0 || name.empty() || info == nullptr)
            continue;
        std::string seat = name + " ";
        if ((info->options & mp::option::watcher) != 0)
            seat += "watcher";
        else if (info->side <= 1)
            seat += info->side == 0 ? "arm" : "core";
        else
            seat += "side " + std::to_string(info->side + 1);
        const uint8_t team = mp::lobby_player_team(player);
        seat += team == mp::kNoTeam ? " no team" : " team " + std::to_string(team + 1);
        seat += info->color == mp::kNoColor ? " no colour"
                                            : " colour " + std::to_string(info->color + 1);
        if (player.status == mp::kSlotComputer) {
            static constexpr const char* difficulties[] = {"easy", "medium", "hard"};
            const uint8_t difficulty =
                lobby.computer_difficulty_set[slot] ? lobby.computer_difficulty[slot] : 2;
            seat += std::string(" ") + difficulties[difficulty < 3 ? difficulty : 2];
        }
        if (!seats.empty())
            seats += ", ";
        seats += seat;
    }
    return seats;
}

/// Writes the battle room's map and rules when a launch opened it.
///
/// The password is not written. Each line is flushed.
///
/// @param lobby the battle room
void report_launch_battle_room(mp::Lobby& lobby) {
    if (lobby.game == nullptr)
        return;
    const auto& info = mp::local_info(lobby);
    const std::string map(info.map_name, ::strnlen(info.map_name, sizeof info.map_name));
    oa::platform::log_files::write_line("multiplayer: battle room map: " + map);
    const auto commander = (info.options & mp::option::commander_mask) >> 11;
    const char* commander_name = "continues";
    if (commander == 1)
        commander_name = "ends";
    else if (commander == 2)
        commander_name = "deathmatch";
    const char* sight = "permanent";
    if ((info.options & mp::option::los_limited) != 0 && (info.options & mp::option::los_true) != 0)
        sight = "true";
    else if ((info.options & mp::option::los_limited) != 0)
        sight = "circular";
    const char* mapping_name = (info.options & mp::option::unmapped) != 0 ? "unmapped" : "mapped";
    const char* starts = (info.options & mp::option::fixed_locations) != 0 ? "fixed" : "random";
    const char* cheats = (info.options & mp::option::cheats_allowed) != 0 ? "on" : "off";
    const char* watchers = (info.options & mp::option::watching_allowed) != 0 ? "on" : "off";
    const int32_t players = mp::lobby_session_players(*lobby.game);
    std::string rules = "multiplayer: battle room rules: commander " + std::string(commander_name) +
                        ", metal " + std::to_string(static_cast<int>(info.metal_hundreds) * 100) +
                        ", energy " + std::to_string(static_cast<int>(info.energy_hundreds) * 100);
    if (net_launch_switches().block.max_units != 0)
        rules += ", units " + std::to_string(net_launch_switches().block.max_units);
    rules += ", los " + std::string(sight) + ", mapping " + mapping_name + ", starts " + starts +
             ", cheats " + cheats + ", watchers " + watchers + ", player limit " +
             std::to_string(players);
    oa::platform::log_files::write_line(rules);
}

/// Takes the main menu to the multiplayer screens without input when the start names a transport and no game.
///
/// "-n", or the connect key of a launcher's file, names the transport. The
/// main menu then goes to multiplayer at once, as in 3.1c, whose frontend
/// runs every frame; this game's frontend runs a pass when asked, so until a
/// multiplayer screen first shows, each frame asks for one, for
/// kDirectGameOpeningFrames frames at most. The screens then take the
/// transport as 3.1c's do: with TCP/IP and an address the address step
/// completes by itself and the game list shows the games there for the
/// player to choose; without an address it waits for one; a transport this
/// game does not have leaves the provider list up. A game to host or join
/// is direct_game_frame's, and --check-host-not-found asks for its own
/// passes.
void transport_frame() {
    auto& opening = g_transport_opening;
    if (opening.settled)
        return;
    const NetOptions& options = net_options();
    if (options.direct_game.kind != mp::DirectGame::Kind::none || options.check_host_not_found ||
        mp::multiplayer_showing() || opening.frames >= kDirectGameOpeningFrames ||
        (opening.frames == 0 && launch_connection_type(nullptr) == 0)) {
        opening.settled = true;
        return;
    }
    if (g_services.services == nullptr || g_services.services->run_frontend == nullptr)
        return;
    ++opening.frames;
    g_services.services->run_frontend(g_services.host);
}

/// Runs the part of a frame that follows the game --host or --join asked for.
///
/// Until a multiplayer screen first shows, each frame asks for a frontend
/// pass, so multiplayer opens without input, for kDirectGameOpeningFrames
/// frames at most. Each of these is reported once, as its own flushed line,
/// through the log so it is not mixed into a launcher's status stream: the
/// battle room opening, with the game's name and the local player's; when a
/// launch opened the room, the map and the rules; the players the battle
/// room lists, whenever they change while it shows, and under a launch each
/// seat's side, team and colour as they change; and a join or a game the
/// screens refused, with the notice they showed. The password is not written.
void direct_game_frame() {
    const auto& game = net_options().direct_game;
    if (game.kind == mp::DirectGame::Kind::none)
        return;
    auto& report = g_direct_report;
    if (mp::multiplayer_showing())
        report.shown = true;
    if (!report.shown && report.frames < kDirectGameOpeningFrames &&
        g_services.services != nullptr && g_services.services->run_frontend != nullptr) {
        ++report.frames;
        g_services.services->run_frontend(g_services.host);
    }
    report_direct_game_progress();
    // A local player the host refused is on its way out, and lists no one.
    auto& lobby = mp::multiplayer_lobby();
    if (report.reported != mp::DirectGameStep::battle_room || !mp::multiplayer_showing() ||
        lobby.game == nullptr || mp::local_player(lobby).reject_reason != 0)
        return;
    auto players = battle_room_players(lobby);
    if (!players.empty() && players != report.players) {
        report.players = std::move(players);
        oa::platform::log_files::write_line("multiplayer: battle room players: " + report.players);
    }
    if (!net_options().launch_planned)
        return;
    auto seats = battle_room_seats(lobby);
    if (seats.empty() || seats == report.seats)
        return;
    report.seats = std::move(seats);
    oa::platform::log_files::write_line("multiplayer: battle room seats: " + report.seats);
}

// --check-opened-launch menu has opened its file in the game.
bool g_opened_launch_check_sent = false;
// Frames in a row the main menu has shown settled, for an opened launch file.
uint32_t g_launch_menu_frames = 0;

/// Returns where the game stands for a launch file the system opened.
///
/// In a match while one runs, on its own screen or beneath its menu, the
/// network match included; on the main menu once it has shown for
/// netgame::kOpenedLaunchMenuFrames frames in a row with no dialog over it;
/// on the single-player menu; passing on a loading screen; and elsewhere on
/// any other screen, the end of a match among them. The screen is the one
/// the services overlay last ticked on. Run every frame while a file waits.
///
/// @param runtime the running app
/// @param play network play's state for it
/// @return where it stands
oa::app::netgame::GameStanding launch_standing(const Runtime& runtime, const NetworkPlay& play) {
    using oa::app::netgame::GameStanding;
    if (runtime.match_running() || play.net_match_active()) {
        g_launch_menu_frames = 0;
        return GameStanding::match;
    }
    if (g_services.screen == screen_id(Screen::main_menu) && !g_services.world) {
        if (oa::ui::frontend_dialogs::dialog_count() != 0) {
            g_launch_menu_frames = 0;
            return GameStanding::passing;
        }
        if (g_launch_menu_frames < oa::app::netgame::kOpenedLaunchMenuFrames)
            ++g_launch_menu_frames;
        return g_launch_menu_frames >= oa::app::netgame::kOpenedLaunchMenuFrames
                   ? GameStanding::main_menu
                   : GameStanding::passing;
    }
    g_launch_menu_frames = 0;
    if (g_services.screen == screen_id(Screen::single_player))
        return GameStanding::single_player;
    if (g_services.screen == screen_id(Screen::loading))
        return GameStanding::passing;
    return GameStanding::elsewhere;
}

/// Tells the player that the game did not open a launch file, and the log.
///
/// In a match the line goes to its message log; elsewhere, or when no match
/// takes it, a notice on the OA layer shows it over the menus.
///
/// @param play network play's state for the running app
/// @param why the line, already in the language shown
/// @param in_match the game stands in a match
void tell_launch_not_opened(NetworkPlay& play, std::string_view why, bool in_match) {
    oa::platform::log_files::write_line("multiplayer: launch file not opened: " + std::string(why));
    if (in_match && play.post_match_line(why))
        return;
    if (g_services.services == nullptr || g_services.services->show_notice == nullptr)
        return;
    const std::string title(oa::data::languages::interface_text("LAUNCH FILE NOT OPENED"));
    const std::string paragraph(why);
    const char* const paragraphs[] = {paragraph.c_str()};
    NoticeRequest request{};
    request.title = title.c_str();
    request.paragraphs = paragraphs;
    request.paragraph_count = 1;
    static_cast<void>(g_services.services->show_notice(g_services.host, &request));
}

/// Shows the sentence a failed jump left, on the pump after the match closes.
///
/// The line is taken and cleared here, so the notice is not asked for from
/// inside the frame that ends the match. The strings are copied at once.
///
/// @param runtime the running app
void show_replay_stop_notice(Runtime& runtime) {
    NetworkPlay* play = NetworkPlay::find(runtime);
    if (play == nullptr)
        return;
    const std::string sentence = play->take_replay_stop_notice();
    if (sentence.empty() || g_services.services == nullptr ||
        g_services.services->show_notice == nullptr)
        return;
    NoticeRequest request{};
    request.title = sentence.c_str();
    request.paragraph_count = 0;
    static_cast<void>(g_services.services->show_notice(g_services.host, &request));
}

/// Opens a file in the game as the system opens one, double-clicked or dropped on the window:
/// as SDL's drop event, which the engine's watch on SDL's events takes as it is queued.
///
/// @param file the file, UTF-8
void open_as_the_system_does(const std::string& file) {
    // SDL keeps the pointer: the text lives until the next file is opened so.
    static std::string dropped;
    dropped = file;
    SDL_Event drop{};
    drop.type = SDL_EVENT_DROP_FILE;
    drop.drop.data = dropped.c_str();
    if (!SDL_PushEvent(&drop))
        oa::platform::log_files::write_line(
            std::string("opened-launch check: the file could not be opened: ") + SDL_GetError()
        );
}

/// Opens the battle room of a launch put in place while the game shows the main menu.
///
/// As a launch named on the command line does from the start, the launch is active and the
/// multiplayer screens host or join its game as they are next entered; the main menu then
/// leaves for them, as it does when -n names a connection, and each frame asks for a pass of
/// the frontend until a multiplayer screen shows (direct_game_frame).
void open_launched_battle_room() {
    set_launch_active(true);
    mp::multiplayer_bind_direct_game(net_options().direct_game);
    g_direct_report = DirectGameReport{};
    if (g_services.services == nullptr)
        return;
    if (g_services.services->set_frontend_signal != nullptr)
        g_services.services->set_frontend_signal(
            g_services.host, oa::ui::frontend_state::signal_id::multiplayer
        );
    if (g_services.services->run_frontend != nullptr)
        g_services.services->run_frontend(g_services.host);
}

/// Takes, steers or refuses a launch file the system opened while the game runs.
///
/// From the main menu the file becomes the launch and the game goes to its battle room; the
/// single-player menu goes back to the main menu first. During a match, a game being set up,
/// on any other screen, or while a launch is already under way, the file is taken and the
/// player is told it was not opened. A file the battle room cannot use, or that plays other
/// content than the game plays now, is told the same way. In the intro, a loading screen or a
/// change of screen the file waits. --check-opened-launch menu opens its file once the main
/// menu has settled. Run every frame.
///
/// @param runtime the running app
/// @param play network play's state for it
/// Writes one launch mutator as `--mutator` writes it.
///
/// @param one the mutator
/// @return its text
std::string launch_mutator_text(const oa::app::netgame::LaunchMutator& one) {
    oa::data::mutators::MutatorChoice choice;
    choice.target = one.id;
    choice.options = one.options;
    return oa::data::mutators::format_choice(choice);
}

void follow_opened_launches(Runtime& runtime, NetworkPlay& play) {
    namespace net = oa::app::netgame;
    const NetOptions& options = net_options();
    const bool check_due =
        options.opened_launch_check == OpenedLaunchCheck::menu && !g_opened_launch_check_sent;
    if (!check_due && !net::opened_launch_waiting())
        return;
    const net::GameStanding standing = launch_standing(runtime, play);
    if (check_due) {
        if (standing == net::GameStanding::main_menu) {
            g_opened_launch_check_sent = true;
            oa::platform::log_files::write_line(
                "opened-launch check: the main menu shows; the file is opened in the game"
            );
            open_as_the_system_does(options.opened_launch_check_file);
        }
        return;
    }
    namespace languages = oa::data::languages;
    const bool under_way = options.launch_planned || launch_active(nullptr);
    switch (net::opened_launch_step(standing, under_way)) {
    case net::OpenedLaunchStep::wait:
        return;
    case net::OpenedLaunchStep::back_to_main_menu:
        if (g_services.services != nullptr && g_services.services->request_screen != nullptr)
            g_services.services->request_screen(g_services.host, screen_id(Screen::main_menu));
        return;
    case net::OpenedLaunchStep::refuse_in_match:
        std::ignore = net::take_opened_launch();
        tell_launch_not_opened(
            play,
            languages::interface_text("Launch file not opened: finish or leave this game first."),
            true
        );
        return;
    case net::OpenedLaunchStep::refuse:
        std::ignore = net::take_opened_launch();
        tell_launch_not_opened(
            play,
            under_way ? languages::interface_text(
                            "A launch is already open. Quit Open Annihilation, then open the file "
                            "again."
                        )
                      : languages::interface_text(
                            "Open Annihilation opens a launch file's battle room from the main "
                            "menu. Go back to the main menu, then open the file again."
                        ),
            false
        );
        return;
    case net::OpenedLaunchStep::go_to_battle_room:
        break;
    }
    const std::optional<net::OpenedLaunch> opened = net::take_opened_launch();
    if (!opened)
        return;
    try {
        net::LaunchPlan plan = net::read_opened_launch_plan(*opened);
        if (net::launch_content_differs(plan.content, play.running_content())) {
            tell_launch_not_opened(
                play,
                languages::interface_text(
                    "This launch plays other content than the game plays now. Quit Open "
                    "Annihilation, then open the file again."
                ),
                false
            );
            return;
        }
        if (plan.content.mutators_named) {
            std::vector<std::string> texts;
            std::vector<std::string> versions;
            std::vector<std::string> fields;
            texts.reserve(plan.content.mutators.size());
            versions.reserve(plan.content.mutators.size());
            fields.reserve(plan.content.mutators.size());
            for (std::size_t index = 0; index < plan.content.mutators.size(); ++index) {
                const net::LaunchMutator& one = plan.content.mutators[index];
                texts.push_back(launch_mutator_text(one));
                versions.push_back(one.version);
                fields.push_back("content.mutators[" + std::to_string(index + 1) + "]");
            }
            // A missing mutator is told before the launch is put in place.
            // The list is handed over once the launch is the battle room's.
            const std::string problem =
                runtime.launch_mutator_refusal(plan.source, texts, versions, fields);
            if (!problem.empty())
                throw net::LaunchRefusal(problem);
            NetgameContext& netgame = netgame_context();
            const NetOptions saved_options = netgame.options;
            const oa::app::netgame::launch::LaunchSwitches saved_launch = netgame.launch;
            put_launch_in_place(netgame, std::move(plan));
            const std::string taken =
                runtime.take_launch_mutators(opened->source, texts, versions, fields);
            if (!taken.empty()) {
                netgame.options = saved_options;
                netgame.launch = saved_launch;
                throw net::LaunchRefusal(taken);
            }
        } else {
            put_launch_in_place(netgame_context(), std::move(plan));
        }
    } catch (const net::LaunchRefusal& refusal) {
        tell_launch_not_opened(play, refusal.what(), false);
        return;
    }
    oa::platform::log_files::write_line(
        "multiplayer: a launch file opened at the main menu goes to its battle room: " +
        opened->source
    );
    open_launched_battle_room();
}

/// Keeps the screen host and services an overlay's create is given.
///
/// @param ctx the overlay's context
/// @param state unused
void keep_services(ScreenContext* ctx, void* /*state*/) {
    g_services.host = ctx->host;
    g_services.services = ctx->services;
}

/// Keeps the screen shown, and whether a match's world is bound, as the overlay ticks.
///
/// @param ctx the overlay's context
/// @param state unused
void note_screen(ScreenContext* ctx, void* /*state*/) {
    g_services.screen = ctx->screen;
    g_services.world = ctx->world != nullptr;
}

/// Ends the run through the kept screen services (ScreenServices::quit).
///
/// @param reason text shown first; null for none
/// @param exit_code the program's exit status
void quit_through_services(const char* reason, int exit_code) {
    if (net_options().check_host_not_found)
        report_host_not_found_quit(reason, exit_code);
    if (g_services.services != nullptr && g_services.services->quit != nullptr)
        g_services.services->quit(g_services.host, reason, exit_code);
}

/// Tells whether the kept screen services can end the run (ScreenServices::quit).
///
/// @return false until the overlay that keeps them is created
bool can_quit() {
    return g_services.services != nullptr && g_services.services->quit != nullptr;
}

/// Opens SELPROV.GUI, the multiplayer provider list (the setup step's service select).
///
/// @param ctx Screen context of the dispatcher step.
/// @param user Step data (unused).
void step_setup_service_select(ScreenContext* ctx, void* /*user*/) {
    screen_request(ctx, mp::kScreenProviders);
}

/// Reloads the unit headers through the frontend Game block the lobby reads.
///
/// @param ctx Screen context of the dispatcher step.
/// @param user Step data (unused).
void step_reload_unit_overrides(ScreenContext* ctx, void* /*user*/) {
    mp::multiplayer_reload_unit_headers(ctx);
}

/// Returns where a launch lands in the running game, without the leave, which needs the runtime.
///
/// With --check-host-not-found a launch ends as the game list begins to wait
/// for the host (host_wait_began).
///
/// @return the launch block and the switches, the pending flag and
///         mode of the frontend states and the close handlers
LaunchBinding netgame_launch_binding() {
    auto& netgame = netgame_context();
    LaunchBinding launch{};
    launch.block = &netgame.launch.block;
    launch.switches = &netgame.launch;
    launch.launch_pending = &netgame.frontend.state.launch_pending;
    launch.app_mode_pending = &netgame.frontend.state.pending_app_mode;
    launch.close_handlers = &g_close;
    if (net_options().check_host_not_found)
        launch.launch_ended = host_wait_began;
    return launch;
}

/// Registers network play's screens, dispatcher steps and queries (Extension::register_screens).
///
/// The multiplayer screens register first, then the overlay that keeps the
/// screen services and the screen shown, the steps that reload the unit overrides and open the
/// setup's provider list, and the answers to the frontend's questions about
/// joining and leaving a session. A launch lands in the launch block
/// the switches write, which the multiplayer screens, the frontend states and
/// the frontend's entry read. A launch file, and --check-host-not-found, count
/// as active from here. The host-not-found launch stays active until the game
/// list begins to wait for the host.
///
/// @param context Extension context (unused).
/// @param[in,out] registry Screen registry of the app.
void register_screens(void* /*context*/, ScreenRegistry* registry) {
    register_multiplayer_screens(registry);
    OverlayDesc services{};
    services.name = "netgame-screen-services";
    services.screen = kScreenAny;
    services.create = keep_services;
    services.tick = note_screen;
    (void)overlay_register(registry, &services);
    auto& netgame = netgame_context();
    bind_launch(netgame_launch_binding());
    if (net_options().check_host_not_found || net_options().launch_planned)
        set_launch_active(true);
    mp::multiplayer_bind_launch_link(launch_link());
    mp::multiplayer_bind_direct_game(net_options().direct_game);
    netgame.launch_active = launch_active;
    netgame.frontend.host.connection_type = launch_connection_type;
    register_frontend_state_queries(registry);
    (void)step_register(
        registry,
        oa::ui::frontend_state::Step::reload_unit_overrides,
        step_reload_unit_overrides,
        nullptr
    );
    (void)step_register(
        registry,
        oa::netgame::frontend::step::setup_service_select,
        step_setup_service_select,
        nullptr
    );
}

// What the replay's status reports once the replay has ended under the
// engine: its match is no longer the running one.
constexpr const char* kReplayEnded = "the replay ended: its match is no longer the running one";
// What the replay's status reports when it could not be read.
constexpr const char* kReplayStatusUnread = "the replay's status could not be read";

/// Reports on standard error an error a hook that must not throw caught
/// itself (extension.hpp's hooks that must not throw).
///
/// @param hook the hook's name
/// @param message what was thrown
void report_caught(const char* hook, const char* message) noexcept {
    std::fprintf(stderr, "network play: %s: %s\n", hook, message);
}

// --check-recording-hook's inputs that the hook must decline or refuse: a
// text that is no recording, and a recording's header chunk that claims
// more bytes than follow its magic.
constexpr std::string_view kCheckOtherBytes = "A director script names the recording it shows.\n";
constexpr const char* kCheckOtherName = "script.txt";
constexpr const char* kCheckTruncatedName = "truncated.tad";

/// Returns a recording's header cut short after its magic.
///
/// @return The header chunk's length field, which counts the whole fixed
///         header, and the magic; nothing else.
std::vector<uint8_t> truncated_recording_header() {
    constexpr std::size_t claimed =
        oa::formats::tad::layout::chunk_length_bytes + oa::formats::tad::layout::header_fixed_bytes;
    std::vector<uint8_t> bytes{static_cast<uint8_t>(claimed), static_cast<uint8_t>(claimed >> 8)};
    bytes.insert(bytes.end(), oa::formats::tad::magic.begin(), oa::formats::tad::magic.end());
    return bytes;
}

/// Reads a whole file.
///
/// @param path The file.
/// @return Its bytes; throws std::runtime_error when it cannot be opened.
std::vector<uint8_t> read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw std::runtime_error("cannot open " + path_to_utf8(path));
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// Leads MULTI into the multiplayer screens through the main menu's own step (Extension::select_multiplayer).
///
/// @param context Extension context (unused).
/// @param runtime The running app (unused).
/// @return Always frontend.
MultiplayerSelection select_multiplayer(void* /*context*/, Runtime& /*runtime*/) {
    return MultiplayerSelection::frontend;
}

/// Returns the frontend's Game block, which the multiplayer screens keep (Extension::frontend_game).
///
/// The screens replace their block when they reset, so it is looked up on
/// every call.
///
/// @param context Extension context (unused).
/// @return The multiplayer screens' Game block; never null.
oa::Game* frontend_game(void* /*context*/) {
    return &mp::multiplayer_game();
}

/// Returns the end-of-game screen's text for a player's disconnect reason (Extension::disconnect_text).
///
/// @param context Extension context (unused).
/// @param reason Reject reason of the player record.
/// @return The multiplayer screens' text for the reason.
const char* disconnect_text(void* /*context*/, uint8_t reason) {
    return mp::reject_reason_text(reason);
}

} // namespace

oa::netgame::sock::HostClock host_not_found_clock() noexcept {
    oa::netgame::sock::HostClock clock;
    clock.now_ms = [](void*) { return g_host_check_clock_ms; };
    clock.advance = [](void*, uint32_t milliseconds) { g_host_check_clock_ms += milliseconds; };
    return clock;
}

uint32_t host_not_found_clock_ms() noexcept {
    return g_host_check_clock_ms;
}

namespace {

/// Returns network play's state of every runtime its hooks have been called for.
///
/// Never destroyed: a run that ends without destroying its runtime leaves
/// that runtime's state as it is, sessions included.
///
/// @return The states, one for each such runtime not yet destroyed.
std::vector<std::unique_ptr<NetworkPlay>>& network_plays() {
    static auto* const plays = new std::vector<std::unique_ptr<NetworkPlay>>();
    return *plays;
}

} // namespace

NetworkPlay::NetworkPlay(Runtime& runtime) noexcept : runtime_(runtime) {
}

NetworkPlay& NetworkPlay::of(Runtime& runtime) {
    if (auto* play = find(runtime))
        return *play;
    return *network_plays().emplace_back(std::make_unique<NetworkPlay>(runtime));
}

NetworkPlay* NetworkPlay::find(const Runtime& runtime) noexcept {
    for (const auto& play : network_plays())
        if (&play->runtime_ == &runtime)
            return play.get();
    return nullptr;
}

void NetworkPlay::free_for(const Runtime& runtime) noexcept {
    auto& plays = network_plays();
    const auto gone = std::find_if(plays.begin(), plays.end(), [&runtime](const auto& play) {
        return &play->runtime_ == &runtime;
    });
    if (gone == plays.end())
        return;
    // Taken out of the list before it is freed, so that nothing freeing it
    // finds it.
    const std::unique_ptr<NetworkPlay> play = std::move(*gone);
    plays.erase(gone);
}

std::optional<std::size_t> NetworkPlay::match_ticks() const {
    return runtime_options(runtime_).match_ticks;
}

void NetworkPlay::post_departure(oa::World& world, uint32_t player_id) {
    oa::netgame::messages::post_departure(world, player_id, runtime_.message_hooks());
}

struct RuntimeExtension {
    /// Returns the network session of a runtime's network play.
    ///
    /// @param runtime The running app.
    /// @return The session, or null when network play has none for it.
    static NetState* net_of(const Runtime& runtime) noexcept {
        const auto* play = NetworkPlay::find(runtime);
        return play != nullptr ? play->net_.get() : nullptr;
    }

    /// Posts a line to the running network match's message log (bind_battle_lines).
    ///
    /// @param context Network play's state for the running app.
    /// @param line The line.
    /// @return False when no network match runs.
    static bool post_to_match(void* context, const char* line) {
        auto& play = *static_cast<NetworkPlay*>(context);
        auto* state = play.net_.get();
        oa::World* world = play.reporter_world();
        if (state == nullptr || !state->active || state->console_host == nullptr ||
            state->console_host->post_message == nullptr || world == nullptr)
            return false;
        post_wrapped_line(
            line,
            [](void* host, const char* part) {
                const auto* console = static_cast<const oa::ui::console::ConsoleHost*>(host);
                console->post_message(
                    console->context,
                    part,
                    oa::sim::messages::kind_notice,
                    oa::sim::messages::sender_none
                );
            },
            const_cast<oa::ui::console::ConsoleHost*>(state->console_host),
            world->game
        );
        return true;
    }

    /// Binds the multiplayer screens to the network session once every screen exists (Extension::ready).
    ///
    /// The session then follows a launch: a launched host admits joiners
    /// into a closed game, and the lines posted to the battle reach the
    /// running match's message log. The launch's leave is bound to the
    /// runtime's network play.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    static void ready(void* /*context*/, ShellSession* session) {
        Runtime& runtime = session_runtime(session);
        auto& play = NetworkPlay::of(runtime);
        play.net_bind_multiplayer();
        if (auto* state = play.net_.get())
            state->connection.launch_active = launch_active;
        LaunchBinding launch = netgame_launch_binding();
        launch.leave_context = &play;
        launch.leave_game = leave_game;
        bind_launch(launch);
        bind_battle_lines(&play, post_to_match);
    }

    /// Leaves the game and ends the program with exit status 0, as the game does when a request to
    /// close the window or its answer leaves.
    ///
    /// The local player's disconnect reason, with `with_reason`, is read
    /// first. Without it a running score report hears outcome event 8
    /// (session_closed), as the exit confirmation's first choice reports it.
    /// A network match's session closes as a finished one does; outside a
    /// match the multiplayer screens' session closes, which the other
    /// machines see as this machine's players departing. No close handler is
    /// left installed, the frontend Game's leaving bit rises, then the run
    /// ends through ScreenServices::quit, with the reason shown first when
    /// there is one.
    ///
    /// @param context Network play's state for the running app.
    /// @param with_reason Whether the disconnect reason shows first.
    static void leave_game(void* context, bool with_reason) {
        auto& play = *static_cast<NetworkPlay*>(context);
        const char* reason = with_reason ? leave_reason(mp::multiplayer_game()) : nullptr;
        if (!with_reason)
            play.close_reporter();
        play.net_leave();
        if (auto* state = play.net_.get(); state != nullptr && state->connected) {
            const auto net = oa::netgame::match::session_lobby_net(&state->connection);
            net.close(net.context);
        }
        g_close.installed = CloseHandler::none;
        oa::Game& game = mp::multiplayer_game();
        game.outcome_flags = static_cast<uint16_t>(game.outcome_flags | mp::kOutcomeLeaving);
        quit_through_services(reason, 0);
    }

    /// Follows the game's application mode into the installed close handler.
    ///
    /// A network match counts from its launch, a match played on this
    /// machine while its screen shows; the mode is otherwise the frontend
    /// Game's, which the engine sets.
    ///
    /// @param runtime The running app.
    static void observe_close_handlers(const Runtime& runtime) {
        close_handlers_observe(g_close, close_observation(runtime));
    }

    /// Returns what the installed close handler follows, as the game stands.
    ///
    /// @param runtime The running app.
    /// @return The frontend Game's mode and whether a match runs (a network
    ///         match from its launch, a match played on this machine while
    ///         its screen shows).
    static CloseObservation close_observation(const Runtime& runtime) {
        CloseObservation now{};
        now.frontend_mode = mp::multiplayer_game().mode;
        const auto* play = NetworkPlay::find(runtime);
        now.match_runs = (play != nullptr && play->net_match_active()) || runtime.match_running();
        return now;
    }

    /// Installs the close handler of the application mode the frontend set (Extension::app_mode_set).
    ///
    /// Every mode set installs its handler, a mode set again to the one the
    /// game runs included (close_handlers_mode_set), as each application mode
    /// the game sets does.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param mode The application mode set.
    static void app_mode_set(void* /*context*/, Runtime& runtime, int32_t mode) noexcept {
        try {
            close_handlers_mode_set(g_close, mode, close_observation(runtime));
        } catch (const std::exception& error) {
            report_caught("app_mode_set", error.what());
        }
    }

    /// Answers a request to end the program with the installed close handler (Extension::close_requested).
    ///
    /// An extension built on network play is asked first and may answer it
    /// itself. The exit confirmation is the engine's surrender confirmation
    /// in a match, and opens over the multiplayer screens elsewhere; anywhere
    /// else the engine ends the run.
    /// The leave has the game leave (leave_game) while a multiplayer session
    /// is open or a disconnect reason is to be shown; with neither there is
    /// nothing to leave, and the engine's end of the run, at once, is the
    /// leave. With no handler, or before the screen services that end the
    /// run are kept, the engine ends the run at once too.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @return False when the engine answers.
    static bool close_requested(void* /*context*/, Runtime& runtime) {
        observe_close_handlers(runtime);
        switch (g_close.installed) {
        case CloseHandler::none:
            return false;
        case CloseHandler::exit_confirm:
            return !g_close.in_match && mp::multiplayer_request_exit_confirm();
        case CloseHandler::leave:
            break;
        }
        auto& play = NetworkPlay::of(runtime);
        const bool something_to_leave = play.net_session_open() || play.net_match_active() ||
                                        leave_reason(mp::multiplayer_game()) != nullptr;
        if (!something_to_leave || !can_quit())
            return false;
        leave_game(&play, true);
        return true;
    }

    /// Runs network play's own modes (Extension::run_mode).
    ///
    /// At the start of every run, whatever else it does, a recording that a
    /// crash left in the player's own folder is finished and put in its place
    /// (finish_partial_recordings); a folder that holds none is not touched.
    /// First of the headless runs --net-loopback-check; then
    /// --check-recording-hook, or else a headless --play-demo (--match-ticks
    /// ticks, kDefaultDemoTicks without it), or else a headless
    /// --replay-viewer join, which sets READY once it is seated in the battle
    /// room and has reported its unit types, followed by a preferences flush.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param phase Point of Runtime::run offering the run.
    /// @param[out] exit_code Receives the mode's exit code when one ran.
    /// @return True when a mode ran, which ends Runtime::run.
    static bool run_mode(void* /*context*/, Runtime& runtime, RunPhase phase, int& exit_code) {
        const auto& options = net_options();
        switch (phase) {
        case RunPhase::start: {
            const PartialsFinished finished = finish_partial_recordings(runtime.user_folder());
            for (const std::string& line : finished.lines)
                std::cerr << "open-annihilation: " << line << '\n';
            return false;
        }
        case RunPhase::headless_first:
            if (!options.net_loopback_ticks)
                return false;
            exit_code =
                NetworkPlay::of(runtime).run_net_loopback_check(*options.net_loopback_ticks);
            return true;
        case RunPhase::headless: {
            auto& play = NetworkPlay::of(runtime);
            const bool demo = options.check_recording_hook || !options.play_demo.empty();
            const bool viewer =
                options.replay_viewer && options.direct_game.kind == mp::DirectGame::Kind::join;
            if (!demo && !viewer)
                return false;
            if (demo) {
                const auto ticks = play.match_ticks().value_or(kDefaultDemoTicks);
                exit_code = options.check_recording_hook ? check_recording_hook(runtime, ticks)
                                                         : play.run_headless_demo(ticks);
            } else {
                exit_code = play.run_headless_replay_viewer();
            }
            const auto host = check_host(runtime);
            host.write_preferences(host.context);
            return true;
        }
        }
        return false;
    }

    /// Opens a TA Demo recording the engine hands over and starts its match (Extension::open_recording).
    ///
    /// Bytes without the recording's magic are declined. A recording is
    /// staged for start_demo_playback, which loads it in place of the
    /// --play-demo file and refuses, when input.strict is set, a unit table
    /// that differs from the installed one; the match is then the watcher's,
    /// as a --play-demo run's. A recording named by its file is staged by
    /// that file, which playback reads as it goes, as it reads --play-demo's.
    /// The replay's ticks, status and close act on the runtime's playback.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app, with no match running.
    /// @param input The recording's name and bytes.
    /// @param[out] replay Receives the replay's hooks, whose context is the runtime's network play.
    /// @param[out] info Receives what the recording holds.
    /// @return False when the bytes are not a TA Demo recording; throws
    ///         std::runtime_error, naming the recording, for one that cannot be
    ///         replayed, and when a recording is already being replayed.
    static bool open_recording(
        void* /*context*/,
        Runtime& runtime,
        const RecordingInput& input,
        ReplayHooks& replay,
        RecordingInfo& info
    ) {
        if (input.bytes == nullptr || !demo::demo_recognised({input.bytes, input.byte_count}))
            return false;
        const std::string name = input.name != nullptr ? input.name : "";
        auto& play = NetworkPlay::of(runtime);
        if (play.demo_)
            throw std::runtime_error(name + ": a recording is already being replayed");
        if (input.path != nullptr)
            netgame_context().staged_recording =
                StagedRecording{name, {}, input.strict, path_from_utf8(input.path)};
        else
            netgame_context().staged_recording = StagedRecording{
                name,
                std::vector<uint8_t>(input.bytes, input.bytes + input.byte_count),
                input.strict
            };
        try {
            play.start_demo_playback();
        } catch (const std::runtime_error& error) {
            throw std::runtime_error(name + ": " + error.what());
        }
        const auto& session = *play.demo_;
        // The end stays unknown (0): the packet layer spreads the last
        // frame's records over up to 30 ticks after it is due, behind those
        // still queued, so a recording finishes some tens of ticks after its
        // last frame is due, by an amount only the replay tells.
        info.expected_end_tick = 0;
        info.duration_ms = demo::demo_duration_ms(session.playback);
        // A viewer with no slot of its own looks through the first recorded player's.
        info.viewer_player = session.watcher_slot < OA_PLAYER_COUNT ? session.watcher_slot : 0;
        info.player_count = static_cast<uint8_t>(session.playback.demo.players.size());
        info.content_differs = play.demo_unit_table_differs_;
        // Filled by position: ReplayHooks::step shares its name with a
        // private member of Runtime, whose uses here may not grow.
        replay = ReplayHooks{&play, replay_tick, replay_status, replay_close};
        return true;
    }

    /// Runs the replay's next tick (ReplayHooks::step).
    ///
    /// A tick that throws counts as a failed tick: in the replay's errors,
    /// with its message as the last error, and the replay goes on.
    ///
    /// @param context Network play's state for the running app.
    /// @return False once the replay has ended: its match is no longer the running one.
    static bool replay_tick(void* context) noexcept {
        auto& play = *static_cast<NetworkPlay*>(context);
        try {
            play.step_demo_frame();
        } catch (const std::exception& error) {
            if (play.demo_) {
                ++play.demo_->tick_errors;
                try {
                    play.demo_->last_error = error.what();
                } catch (...) {
                    play.demo_->last_error.clear();
                }
            }
            report_caught("replay step", error.what());
        }
        return play.demo_ != nullptr;
    }

    /// Tells where the replay stands (ReplayHooks::status).
    ///
    /// Errors count the records that failed, the ticks that failed, the
    /// creates refused and, while the unit table is the recording's, the
    /// creates past the table; the last error is the last failed tick's.
    ///
    /// @param context Network play's state for the running app.
    /// @param[out] status Receives the replay's state; once the replay has
    ///             ended, only a last error that says so, and when the state
    ///             cannot be read, only a last error that says that.
    static void replay_status(void* context, RecordingStatus& status) noexcept {
        try {
            read_replay_status(*static_cast<const NetworkPlay*>(context), status);
        } catch (const std::exception& error) {
            status = {};
            status.last_error = kReplayStatusUnread;
            report_caught("replay status", error.what());
        }
    }

    /// Reads where the replay stands (replay_status).
    ///
    /// @param play Network play's state for the running app.
    /// @param[out] status Receives the replay's state.
    static void read_replay_status(const NetworkPlay& play, RecordingStatus& status) {
        const auto* session = play.demo_.get();
        if (session == nullptr || session->match == nullptr) {
            status.last_error = kReplayEnded;
            return;
        }
        const bool differs = play.demo_unit_table_differs_;
        const auto verdict = demo::demo_session_verdict(*session, differs);
        status.tick = session->match->state().game.tick;
        status.finished = demo::demo_session_finished(*session);
        status.clean = verdict.clean;
        status.paced = verdict.paced;
        status.errors = session->net.record_errors + session->tick_errors +
                        session->binding.refused_creates +
                        (differs ? 0u : session->binding.creates_past_table);
        status.last_error = session->last_error.empty() ? nullptr : session->last_error.c_str();
    }

    /// Ends the replay and frees its playback; the match stays the engine's (ReplayHooks::close).
    ///
    /// @param context Network play's state for the running app.
    static void replay_close(void* context) noexcept {
        static_cast<NetworkPlay*>(context)->demo_.reset();
    }

    /// Runs --check-recording-hook: hands open_recording bytes that are no
    /// recording, which it must decline, and a recording's truncated header,
    /// which it must refuse, then with --play-demo that recording, which it
    /// replays through the replay hooks it returns.
    ///
    /// The recording is replayed until it has finished or `ticks` ran, as a
    /// headless --play-demo run replays it, with the unit table checked
    /// unless --demo-unit-table ignore is given, and closed. Standard output
    /// reports each step, and the replay's end with its digest and status.
    ///
    /// @param runtime The running app, headless, with no match running.
    /// @param ticks Most ticks to replay.
    /// @return 0 when the replay was clean and paced, or without --play-demo;
    ///         1 otherwise. A hook that answers wrongly throws std::runtime_error.
    static int check_recording_hook(Runtime& runtime, std::size_t ticks) {
        const auto open = [&runtime](
                              const char* name,
                              std::span<const uint8_t> bytes,
                              bool strict,
                              ReplayHooks& replay,
                              RecordingInfo& info
                          ) {
            const RecordingInput input{name, bytes.data(), bytes.size(), strict};
            return open_recording(&netgame_context(), runtime, input, replay, info);
        };
        const auto& play = NetworkPlay::of(runtime);
        ReplayHooks replay{};
        RecordingInfo info{};
        const std::span<const uint8_t> other{
            reinterpret_cast<const uint8_t*>(kCheckOtherBytes.data()), kCheckOtherBytes.size()
        };
        if (open(kCheckOtherName, other, true, replay, info) || play.demo_ ||
            replay.context != nullptr)
            throw std::runtime_error(
                "recording hook check: bytes that are no recording were taken"
            );
        std::cout << "recording hook: " << kCheckOtherName << " is declined\n";

        const auto truncated = truncated_recording_header();
        std::string refusal;
        try {
            (void)open(kCheckTruncatedName, truncated, true, replay, info);
        } catch (const std::runtime_error& error) {
            refusal = error.what();
        }
        if (refusal.empty() || play.demo_ || replay.context != nullptr)
            throw std::runtime_error(
                "recording hook check: a truncated recording header was not refused"
            );
        std::cout << "recording hook: " << refusal << '\n';

        const auto& options = net_options();
        if (options.play_demo.empty())
            return 0;
        const auto name = path_to_utf8(options.play_demo.filename());
        const auto bytes = read_file(options.play_demo);
        if (!open(name.c_str(), bytes, !options.demo_ignore_unit_table, replay, info))
            throw std::runtime_error("recording hook check: " + name + " was declined");
        std::printf(
            "recording hook: %s opened: %llu ms, viewer player %u, %u players%s\n",
            name.c_str(),
            static_cast<unsigned long long>(info.duration_ms),
            static_cast<unsigned>(info.viewer_player),
            static_cast<unsigned>(info.player_count),
            info.content_differs ? ", unit definitions differ" : ""
        );
        // Bound by position, as open_recording fills them.
        const auto [replay_context, run_tick, report, finish] = replay;
        RecordingStatus status{};
        report(replay_context, status);
        for (std::size_t tick = 0; tick < ticks && !status.finished; ++tick) {
            if (!run_tick(replay_context))
                break;
            status = {};
            report(replay_context, status);
        }
        const auto* world = play.demo_ ? &play.demo_->match->state() : nullptr;
        std::printf(
            "recording hook tick %u: digest %016llx, %s, %s, %s, %u errors%s%s\n",
            status.tick,
            static_cast<unsigned long long>(demo::demo_world_digest(world)),
            status.finished ? "finished" : "not finished",
            status.clean ? "clean" : "not clean",
            status.paced ? "paced" : "not paced",
            status.errors,
            status.last_error != nullptr ? "; last error: " : "",
            status.last_error != nullptr ? status.last_error : ""
        );
        std::fflush(stdout);
        finish(replay_context);
        if (play.demo_)
            throw std::runtime_error("recording hook check: the replay's close left its playback");
        return status.clean && status.paced ? 0 : 1;
    }

    /// Starts --play-demo playback as the first scene (Extension::start_scene).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @return False without --play-demo, leaving the start to the menu music.
    static bool start_scene(void* /*context*/, Runtime& runtime) {
        // A pending replay is borrowed for this start only. The options live
        // in a function-static that a soft restart does not clear, so a path
        // copied here would play again when the player's mod is put back.
        const bool borrowed =
            net_options().play_demo.empty() && !runtime.pending_demo_path().empty();
        if (borrowed)
            netgame_context().options.play_demo = path_from_utf8(runtime.pending_demo_path());
        if (net_options().play_demo.empty())
            return false;
        const fs::path demo = net_options().play_demo;

        struct ReleaseBorrowed {
            bool borrowed = false;

            ~ReleaseBorrowed() {
                if (borrowed)
                    netgame_context().options.play_demo.clear();
            }
        } borrow{borrowed};

        if (runtime.offer_content_switch(demo, path_to_utf8(demo.filename()), true))
            return false;
        try {
            NetworkPlay::of(runtime).start_demo_playback();
        } catch (const std::exception& error) {
            // A pending replay whose map cannot be loaded must not quit. The
            // player's mod and expansions come back, as they do when a replay
            // is stopped. A replay this start was asked to play still quits.
            if (!borrowed)
                throw;
            runtime.abandon_pending_replay(error.what());
            return false;
        }
        return true;
    }

    /// Leaves any network match once the main loop ends (Extension::shutdown).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    static void shutdown(void* /*context*/, ShellSession* session) {
        Runtime& runtime = session_runtime(session);
        NetworkPlay::of(runtime).net_leave();
    }

    /// Runs network play's part of --check-multiplayer-menu (Extension::check_multiplayer_menu).
    ///
    /// An extension built on network play runs its part after it.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    static void check_multiplayer_menu(void* /*context*/, [[maybe_unused]] Runtime& runtime) {
        if constexpr (self_checks_built)
            check_multiplayer_screens(check_host(runtime), runtime_options(runtime));
    }

    /// Reports the running game's extension_state bits (Extension::state).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @return multiplayer while a session is open, shared_match while a network
    ///         match is active, replay during a demo and local_watcher when the local
    ///         player of the network match only watches.
    static uint32_t state(void* /*context*/, const Runtime& runtime) {
        uint32_t bits = 0;
        const auto* play = NetworkPlay::find(runtime);
        if (play == nullptr)
            return bits;
        if (play->net_session_open())
            bits |= extension_state::multiplayer;
        if (play->net_match_active())
            bits |= extension_state::shared_match;
        if (play->demo_)
            bits |= extension_state::replay;
        if (play->net_local_watcher())
            bits |= extension_state::local_watcher;
        return bits;
    }

    /// Runs network play's work of one frame stage (Extension::frame).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param stage pump follows the game into its close handler (and runs
    ///              --check-host-not-found's part of the frame, takes or
    ///              refuses a launch file the system opened, takes the main
    ///              menu to the transport "-n" names, and runs the part
    ///              that follows --host's and --join's game), binds the
    ///              profile's rules again once Developer Mode changes them
    ///              and Unicode chat as it is now, then runs the network
    ///              match's frame; after_pump applies
    ///              the demo's recorded speed; presented, and the start of
    ///              pump, clear a skirmish recording's live-game bit so the
    ///              rest of the frame reads the game as a skirmish.
    static void frame(void* /*context*/, ShellSession* session, FrameStage stage) {
        Runtime& runtime = session_runtime(session);
        if (stage == FrameStage::pump) {
            // A step outside a frame, the one that arms the recording, leaves
            // the bit up. The pad has already run; clearing it here keeps the
            // pause and the rest of this frame on a skirmish.
            NetworkPlay::of(runtime).hide_skirmish_live_bit();
            show_replay_stop_notice(runtime);
            observe_close_handlers(runtime);
            if (net_options().check_host_not_found)
                host_not_found_frame();
            follow_opened_launches(runtime, NetworkPlay::of(runtime));
            transport_frame();
            direct_game_frame();
            // The rules Developer Mode lays over the profile reach the
            // multiplayer screens and the session.
            NetworkPlay::of(runtime).follow_profile_rules();
            NetworkPlay::of(runtime).follow_unicode_chat();
            NetworkPlay::of(runtime).follow_presence();
            NetworkPlay::of(runtime).net_frame();
        } else if (stage == FrameStage::after_pump) {
            NetworkPlay::of(runtime).demo_frame();
        } else if (stage == FrameStage::presented) {
            NetworkPlay::of(runtime).hide_skirmish_live_bit();
            NetworkPlay::of(runtime).note_replay_viewer();
        }
    }

    /// Runs a pending simulation step through the network binding, or as the demo's next tick (Extension::simulation_step).
    ///
    /// A live match's --match-export writes the lines of the tick before this
    /// one first, or opens before the first tick. A skirmish that is due a
    /// recording arms it here. A recording already open raises its send bit
    /// for this step and records the economy and any unit a command made
    /// while the bit was down. The function then returns false so the
    /// engine's own step runs, and that step is recorded.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @return False when neither a network match nor a demo runs, leaving the step to the engine.
    static bool simulation_step(void* /*context*/, Runtime& runtime) {
        auto& play = NetworkPlay::of(runtime);
        if (play.net_simulation_step())
            return true;
        if (play.demo_) {
            play.step_demo_frame();
            return true;
        }
        play.follow_match_export();
        play.consider_skirmish_recording();
        play.advance_skirmish_recording();
        return false;
    }

    /// Holds a finished network game on its outcome until the final economy is settled (Extension::outcome_ready).
    ///
    /// The match clock keeps stepping a shared match meanwhile, so its ticks
    /// and their records (0x2c, 0x28, 0x16) go on through simulation_step.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @return NetworkPlay::net_final_economy_settled().
    static bool outcome_ready(void* /*context*/, Runtime& runtime) {
        return NetworkPlay::of(runtime).net_final_economy_settled();
    }

    /// Follows the match's life cycle (Extension::match_event).
    ///
    /// A finished match leaves the session once its final economy has
    /// settled, before the end-of-game screen opens: closing the transport
    /// tells the other machines, and no record announces the leave. The
    /// match report stays up for the end-of-game event the screen sends. A
    /// torn-down match leaves the same way and also ends a demo.
    /// Leaving the match or releasing its results closes the match report; reported
    /// results and a defeated player who keeps watching are reported as game
    /// events. A match that finishes, is left or is torn down ends the match
    /// mode of the close handler.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param event What happened to the match.
    static void match_event(void* /*context*/, Runtime& runtime, MatchEvent event) {
        auto& play = NetworkPlay::of(runtime);
        switch (event) {
        case MatchEvent::finished:
            // The match is still the running match. Finish a recording now, so
            // a won or lost game keeps its tick and its outcome. A game that
            // is not being recorded is left for the torn-down event, which
            // clears the decision. The transport then closes; the match report
            // stays up for the end-of-game event the screen sends. A replay
            // viewer prints before that close, while the counts are still there.
            // A live match's export writes its last lines and closes.
            play.finish_match_export();
            play.note_replay_viewer();
            if (play.skirmish_ != nullptr)
                play.finish_skirmish_recording();
            if (play.net_)
                play.net_->game_finished = true;
            play.net_leave();
            close_handlers_match_ended(g_close);
            break;
        case MatchEvent::torn_down:
            // The match still exists, unless the finished event already moved
            // it. Finish a recording the finished event did not start, and
            // clear the decision, before the world goes, so a restart records
            // again. A won or lost game has already started packing on its own
            // thread: leave that thread, so the end screen does not wait for
            // the pack. The next recording or the play's destructor reaps it,
            // as a game that is left does, and the file is still written.
            play.finish_match_export();
            if (!play.skirmish_packing())
                play.finish_skirmish_recording();
            play.net_leave();
            play.demo_.reset();
            close_handlers_match_ended(g_close);
            break;
        case MatchEvent::left:
            play.close_reporter();
            close_handlers_match_ended(g_close);
            break;
        case MatchEvent::results_released:
            play.close_reporter();
            break;
        case MatchEvent::results_reported:
            play.report_game_event(report_event::game_ended);
            break;
        case MatchEvent::watching_kept:
            play.report_game_event(report_event::player_changed);
            break;
        }
    }

    /// Gives a console resource gift in a network match or a demo (Extension::give_resources).
    ///
    /// A network match sends the gift through its session; a demo only watches,
    /// so nothing is given.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param from Giving player index.
    /// @param to Receiving player index.
    /// @param amount Amount given.
    /// @param metal True for metal, false for energy.
    /// @return True during a demo or a network match, which dealt with the gift.
    static bool give_resources(
        void* /*context*/, Runtime& runtime, uint8_t from, uint8_t to, float amount, bool metal
    ) {
        auto& play = NetworkPlay::of(runtime);
        return play.demo_ || play.net_give(from, to, metal, amount);
    }

    /// Adds network play's message-log hooks (Extension::message_hooks).
    ///
    /// Chat lines go to every player and to the match report, and an open
    /// session makes the game kind multiplayer. A computer seat's line goes
    /// out from that seat.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app (unused; the hooks' context is the runtime).
    /// @param[in,out] hooks Message-log hooks to fill.
    static void
    message_hooks(void* /*context*/, Runtime& /*runtime*/, oa::sim::messages::Hooks& hooks) {
        hooks.share_chat = [](void* context, const char* chat) {
            NetworkPlay::of(*static_cast<Runtime*>(context)).net_send_chat(chat);
        };
        hooks.share_seat_chat = [](void* context,
                                   uint8_t seat,
                                   const char* line,
                                   uint8_t mode,
                                   const uint8_t* targets) {
            NetworkPlay::of(*static_cast<Runtime*>(context))
                .net_send_seat_chat(seat, line, mode, targets);
        };
        hooks.shared_chat_line =
            [](void* context, const char* chat, std::size_t index) -> const char* {
            return NetworkPlay::of(*static_cast<Runtime*>(context)).shared_chat_line(chat, index);
        };
        hooks.shared_chat_line_bytes = [](void* context) -> std::size_t {
            return NetworkPlay::of(*static_cast<Runtime*>(context)).shared_chat_line_bytes();
        };
        hooks.record_chat = [](void* context, const char* chat) {
            NetworkPlay::of(*static_cast<Runtime*>(context)).report_chat_line(chat);
        };
        hooks.game_kind = [](void* context) -> int32_t {
            const auto* play = NetworkPlay::find(*static_cast<const Runtime*>(context));
            return play != nullptr && play->net_session_open()
                       ? oa::sim::messages::game_kind_multiplayer
                       : 0;
        };
    }

    /// Announces a player leaving a network game (Extension::player_gone).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param[in,out] world Match world the departure is posted to.
    /// @param player Player that lost its last unit.
    /// @return False without an open session, leaving the announcement to the engine.
    static bool
    player_gone(void* /*context*/, Runtime& runtime, oa::World& world, const oa::Player& player) {
        auto& play = NetworkPlay::of(runtime);
        if (!play.net_session_open())
            return false;
        play.post_departure(world, player.player_id);
        return true;
    }

    /// Fills network play's part of the in-game console's host (Extension::console_host).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param[in,out] host Console host that gains the network commands.
    static void
    console_host(void* /*context*/, Runtime& runtime, oa::ui::console::ConsoleHost& host) {
        NetworkPlay::of(runtime).bind_console_network_hooks(host);
    }

    /// Runs the console network command check in --check-navigation's console check (Extension::check_console).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param enter_line Types one line into the console.
    /// @param user Context of `enter_line`.
    static void check_console(
        void* /*context*/,
        Runtime& runtime,
        void (*enter_line)(void* user, const char* line),
        void* user
    ) {
        NetworkPlay::of(runtime).check_console_network_commands(
            [enter_line, user](const char* line) { enter_line(user, line); }
        );
    }

    /// Draws a network load's player bars over the loading screen (Extension::draw_loading).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param[in,out] target Loading screen's locked surface.
    /// @param font Font of the names and the status text.
    static void draw_loading(
        void* /*context*/,
        Runtime& runtime,
        oa::Surface& target,
        const oa::present::GafSprites* font
    ) {
        NetworkPlay::of(runtime).draw_loading_players(target, font);
    }

    /// Shares the Pause key's pause with the other players (Extension::pause_changed).
    ///
    /// While a loaded network match runs, the bit the engine has just flipped
    /// goes to every player as 0x19 {kind 0, value} from the first player on
    /// this machine; a pause the other machines set arrives the same way. Before
    /// the match has loaded, or with no network match, the pause stays on this
    /// machine.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param paused The pause bit after the flip.
    static void pause_changed(void* /*context*/, Runtime& runtime, bool paused) {
        auto* state = net_of(runtime);
        if (state == nullptr || !state->active || state->loading)
            return;
        NetworkPlay::of(runtime).net_pause_key(paused);
    }

    /// Shares a speed the local player set with the other players (Extension::speed_changed).
    ///
    /// While a loaded network match runs, a speed the speed keys or the GAME
    /// slider have just set goes to every player as 0x19 {kind 1, speed}
    /// from the first player on this machine, never from a watcher's
    /// machine; a speed another machine sets arrives the same way, and the
    /// frame takes it in (NetworkPlay::net_frame). The preferences' Cancel, UNDO
    /// and RESTORE put a speed back without the engine reporting it, so it
    /// stays on this machine. Before the match has loaded, or with no
    /// network match, the speed stays on this machine too.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param speed The match's game speed now, 1 to 20.
    static void speed_changed(void* /*context*/, Runtime& runtime, uint16_t speed) noexcept {
        const auto* play = NetworkPlay::find(runtime);
        auto* state = play != nullptr ? play->net_.get() : nullptr;
        if (state == nullptr || !state->active || state->loading || play->net_local_watcher())
            return;
        oa::netgame::match::net_match_set_speed(state->net.get(), speed, true);
        state->speed_seen = speed;
    }

    /// Keeps a network launch's connection alive while its world is built (Extension::load_progress).
    ///
    /// While a launch builds its world, the rows are kept for the load
    /// progress records, and at most every 200 ms (the loading screen's pace)
    /// the connection is serviced and each local or computer player of the
    /// battle room sends a probe and its load progress, the mean of the rows
    /// (net_match_building_frame). The first such frame also sends the host's
    /// queued start record. Received frames stay queued for the match; the
    /// other players' progress in them is read ahead for the bars. Other
    /// loads change nothing.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param rows The loading screen's rows, each 0 to 100 percent.
    /// @param row_count How many rows `rows` holds.
    static void
    load_progress(void* /*context*/, Runtime& runtime, const uint8_t* rows, size_t row_count) {
        auto* state = net_of(runtime);
        if (state == nullptr || state->building_game == nullptr || rows == nullptr)
            return;
        std::copy_n(rows, std::min(row_count, state->load_rows.size()), state->load_rows.begin());
        oa::netgame::match::net_match_read_building_progress(
            &state->connection,
            *state->building_game,
            state->load_rows.data(),
            state->building_progress
        );
        if (!oa::netgame::match::loading_frame_due(
                &state->loading_pace, oa::netgame::match::net_connection_time(&state->connection)
            ))
            return;
        oa::netgame::match::net_match_building_frame(
            &state->connection, *state->building_game, state->load_rows.data()
        );
    }

    /// Returns the loaded network match a team panel's change goes to.
    ///
    /// @param context The panels' host context: the running app.
    /// @return The match, or null before it has loaded or without one.
    static oa::netgame::match::NetMatch* panel_match(void* context) {
        auto* state = net_of(*static_cast<const Runtime*>(context));
        return state != nullptr && state->active && !state->loading ? state->net.get() : nullptr;
    }

    /// Fills what the in-game team panels tell the other players' machines (Extension::team_panel_host).
    ///
    /// While a loaded network match runs: an ALLIES.GUI alliance change goes
    /// to that player's machine as 0x23; a changed setup block (allied
    /// victory, watching allowed) goes out as every local player's 0x20 and
    /// 0x24; CONTROL.GUI's removals go out as 0x1b with their reason and
    /// retire the player; its OK publishes the hosted session again;
    /// SHARE.GUI's gifts of metal and energy go to the receiver's machine as
    /// 0x16 subtype 2 or 1 when both players still take part, and its map
    /// as 0x16 subtype 3. Its gift of units reaches the other machines through
    /// the match (a 0x14 for each unit). Without a loaded match, nothing is
    /// told. A game the launch marks as a tournament game offers no
    /// CONTROL.GUI.
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app (unused; the host's context is the runtime).
    /// @param[in,out] host The panels' host to fill.
    static void
    team_panel_host(void* /*context*/, Runtime& /*runtime*/, oa::ui::hud::TeamPanelHost& host) {
        namespace nm = oa::netgame::match;
        host.alliance_changed = [](void* context, uint8_t from, uint8_t to, uint8_t allied) {
            if (auto* net = panel_match(context))
                nm::net_match_send_alliance(net, from, to, allied);
        };
        host.setup_changed = [](void* context) {
            if (auto* net = panel_match(context))
                nm::net_match_send_player_status(net, false);
        };
        host.remove_player = [](void* context, uint8_t player, uint8_t reason) {
            if (auto* net = panel_match(context))
                nm::net_match_remove_player(net, player, reason);
        };
        host.game_changed = [](void* context) {
            if (auto* net = panel_match(context))
                nm::net_match_republish(net);
        };
        host.resources_given =
            [](void* context, uint8_t from, uint8_t to, bool metal, float amount) {
                if (auto* net = panel_match(context))
                    nm::net_match_send_give(net, from, to, metal, amount);
            };
        host.sight_shared = [](void* context, uint8_t from, uint8_t to) {
            if (auto* net = panel_match(context))
                nm::net_match_share_sight(net, from, to);
        };
        host.tournament_game = [](void* /*context*/) { return launch_tournament(); };
    }

    /// Frees network play's state for a runtime that is being destroyed (Extension::release_runtime).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The runtime being destroyed.
    static void release_runtime(void* /*context*/, ShellSession* session) noexcept {
        Runtime& runtime = session_runtime(session);
        NetworkPlay::free_for(runtime);
    }

    /// Draws the traffic readouts over the battlefield (Extension::draw_match_overlay).
    ///
    /// The rates come from the connection's counters while a network match
    /// owns it, and read 0 otherwise.
    ///
    /// @param context Extension context (unused)
    /// @param runtime the running app
    /// @param overlay the battlefield and its painter
    static void
    draw_match_overlay(void* /*context*/, Runtime& runtime, const MatchOverlay& overlay) {
        auto* state = net_of(runtime);
        if (state == nullptr || !state->active || state->connection.packets == nullptr) {
            draw_traffic_overlay(overlay, nullptr, 0);
            return;
        }
        draw_traffic_overlay(
            overlay,
            &state->connection.packets->traffic,
            oa::netgame::match::net_connection_time(&state->connection)
        );
    }

    /// Runs one frame of a replay (Extension::replay_frame).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param now_ms the frame's clock, in milliseconds.
    /// @param host how the frame steps, draws and stops the match.
    static void replay_frame(
        void* /*context*/, Runtime& runtime, uint32_t now_ms, const ReplayFrameHost& host
    ) {
        if (NetworkPlay* play = NetworkPlay::find(runtime))
            play->run_replay_frame(now_ms, host);
    }

    /// Forgets the time an open menu held (Extension::replay_hold).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param now_ms the frame's clock, in milliseconds.
    static void replay_hold(void* /*context*/, Runtime& runtime, uint32_t now_ms) {
        if (NetworkPlay* play = NetworkPlay::find(runtime))
            play->replay_hold(now_ms);
    }

    /// Plays a paused replay (Extension::replay_play).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    static void replay_play(void* /*context*/, Runtime& runtime) {
        if (NetworkPlay* play = NetworkPlay::find(runtime))
            play->replay_play();
    }

    /// Pauses the replay (Extension::replay_pause).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    static void replay_pause(void* /*context*/, Runtime& runtime) {
        if (NetworkPlay* play = NetworkPlay::find(runtime))
            play->replay_pause();
    }

    /// Sets the speed a replay is watched at (Extension::replay_set_speed).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param milli the speed, 1000 at 1x.
    static void replay_set_speed(void* /*context*/, Runtime& runtime, int32_t milli) {
        if (NetworkPlay* play = NetworkPlay::find(runtime))
            play->replay_set_speed_milli(milli);
    }

    /// Steps that speed one place (Extension::replay_step_speed).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param delta positive to go faster, negative to go slower.
    static void replay_step_speed(void* /*context*/, Runtime& runtime, int32_t delta) {
        if (NetworkPlay* play = NetworkPlay::find(runtime))
            play->replay_step_speed(delta);
    }

    /// Asks to jump to a tick (Extension::replay_seek).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param tick the tick to land on.
    static void replay_seek(void* /*context*/, Runtime& runtime, uint32_t tick) {
        if (NetworkPlay* play = NetworkPlay::find(runtime))
            play->replay_seek_to(tick);
    }

    /// Fills what a caller reads about the replay (Extension::replay_state).
    ///
    /// @param context Extension context (unused).
    /// @param runtime The running app.
    /// @param[out] out the view, unchanged when this returns false.
    /// @return true when a replay is being watched and `out` was filled.
    static bool replay_state(void* /*context*/, Runtime& runtime, ReplayPlaybackView* out) {
        NetworkPlay* play = NetworkPlay::find(runtime);
        return play != nullptr && play->replay_fill_state(out);
    }
};

void report_direct_game_progress() {
    const auto& game = net_options().direct_game;
    if (game.kind == mp::DirectGame::Kind::none)
        return;
    auto& report = g_direct_report;
    const auto& progress = mp::multiplayer_direct_game_progress();
    if (progress.reached == report.reported)
        return;
    report.reported = progress.reached;
    if (progress.reached == mp::DirectGameStep::battle_room) {
        oa::platform::log_files::write_line(
            "multiplayer: in the battle room of \"" + progress.game_name + "\" as " +
            progress.player_name
        );
        if (net_options().launch_planned)
            report_launch_battle_room(mp::multiplayer_lobby());
    } else if (
        progress.reached == mp::DirectGameStep::failed && game.kind == mp::DirectGame::Kind::join
    )
        oa::platform::log_files::write_line(
            "multiplayer: could not join " + game.address + ": " + progress.notice
        );
    else if (progress.reached == mp::DirectGameStep::failed)
        oa::platform::log_files::write_line(
            "multiplayer: could not host the game: " + progress.notice
        );
}

} // namespace oa::app

/// Fills network play's Total Annihilation table (its oa_add_extension INIT).
///
/// The option hooks and ready, shutdown, frame and release_runtime are on
/// the shell table (oa_extension_init_netgame_shell). Both tables hold the
/// same context. This registration names no release function, so that
/// context stays for the process and this init runs once.
///
/// @param[out] table network play's table, zeroed on entry
void oa_extension_init_netgame(oa::app::Extension* table) {
    using oa::app::RuntimeExtension;
    *table = {};
    oa::app::fill_game_hooks(*table, oa::app::netgame_context());
    table->register_screens = oa::app::register_screens;
    table->run_mode = RuntimeExtension::run_mode;
    table->start_scene = RuntimeExtension::start_scene;
    table->select_multiplayer = oa::app::select_multiplayer;
    table->frontend_game = oa::app::frontend_game;
    table->check_multiplayer_menu = RuntimeExtension::check_multiplayer_menu;
    table->state = RuntimeExtension::state;
    table->simulation_step = RuntimeExtension::simulation_step;
    table->outcome_ready = RuntimeExtension::outcome_ready;
    table->match_event = RuntimeExtension::match_event;
    table->disconnect_text = oa::app::disconnect_text;
    table->give_resources = RuntimeExtension::give_resources;
    table->message_hooks = RuntimeExtension::message_hooks;
    table->player_gone = RuntimeExtension::player_gone;
    table->console_host = RuntimeExtension::console_host;
    table->check_console = RuntimeExtension::check_console;
    table->draw_loading = RuntimeExtension::draw_loading;
    table->draw_match_overlay = RuntimeExtension::draw_match_overlay;
    table->pause_changed = RuntimeExtension::pause_changed;
    table->load_progress = RuntimeExtension::load_progress;
    table->team_panel_host = RuntimeExtension::team_panel_host;
    table->close_requested = RuntimeExtension::close_requested;
    table->speed_changed = RuntimeExtension::speed_changed;
    table->app_mode_set = RuntimeExtension::app_mode_set;
    table->open_recording = RuntimeExtension::open_recording;
    table->replay_frame = RuntimeExtension::replay_frame;
    table->replay_hold = RuntimeExtension::replay_hold;
    table->replay_play = RuntimeExtension::replay_play;
    table->replay_pause = RuntimeExtension::replay_pause;
    table->replay_set_speed = RuntimeExtension::replay_set_speed;
    table->replay_step_speed = RuntimeExtension::replay_step_speed;
    table->replay_seek = RuntimeExtension::replay_seek;
    table->replay_state = RuntimeExtension::replay_state;
}

/// Fills network play's shell table (its oa_add_extension SHELL_INIT).
///
/// Every shell init runs before the first Total Annihilation init, and this
/// one first of all, so the launch is bound here.
///
/// @param[out] table network play's shell table, zeroed on entry
void oa_extension_init_netgame_shell(oa::app::ShellExtension* table) {
    using oa::app::RuntimeExtension;
    oa::app::fill_option_hooks(*table, oa::app::netgame_context());
    // The launch block, the switches and the close handlers exist from here:
    // an extension built on network play reaches them from its own inits.
    oa::app::bind_launch(oa::app::netgame_launch_binding());
    table->ready = RuntimeExtension::ready;
    table->shutdown = RuntimeExtension::shutdown;
    table->frame = RuntimeExtension::frame;
    table->release_runtime = RuntimeExtension::release_runtime;
}
