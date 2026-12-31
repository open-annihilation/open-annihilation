// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Network games: the local room and the War Room, connecting to a room, its
// chat and recording, the launch of a battle the War Room started, and the
// room's input.

#include "oa/kingdoms/app/hook_call.hpp"
#include "oa/kingdoms/netgame/launch.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "runtime_calls.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/kingdoms/data/languages.hpp"

#include <algorithm>
#include <ctime>

namespace oa::kingdoms::app {

namespace runtime_calls {

const char* room_panel(const Runtime& runtime) {
    return runtime.war_room_launch_active ? "bybattlemenumulti" : "battlemenumulti";
}

int wheel_rows(const MenuEvent& event) {
    constexpr float rows_per_notch = 3;
    return -static_cast<int>(event.notches * rows_per_notch);
}

} // namespace runtime_calls

namespace {

bool launch_failed(Runtime& runtime, std::string problem);

/// Says why a player's name is refused.
constexpr const char* long_name = "The player's name is longer than 16 characters.";

/// The chat list of the battle rooms.
constexpr std::string_view room_list = "UserChat";

/// The list of the people in the gathering, in the War Room and in its battle room.
constexpr std::string_view people_list = "PeopleList";

/// Puts the room's chat lines in its list. A long line takes more rows. The
/// list follows the newest line unless the player has scrolled back.
///
/// The network room writes the name and the words side by side, as its layout
/// shows them, and the lines stand on the list's lower edge. The War Room's
/// battle room writes them as the War Room's own chat does.
///
/// @param[in,out] runtime the run, with the room's panel open
void fill_room_list(Runtime& runtime) {
    // Between the end of the words and the list's bar.
    constexpr int32_t before_bar = 3;
    // A list whose bar is held is filled again when the bar is let go.
    if (runtime.slider_held && runtime.slider_held->moves_rows())
        return;
    auto& root = runtime.panel_root;
    auto* box = ui::gui::panel::find(root, room_list);
    if (box == nullptr)
        return;
    const auto place = static_cast<std::size_t>(box - root.children.data());
    const auto bar = ui::gui::panel::slider_at(root, place + 1);
    if (bar.empty())
        return;
    multiplayer::DialogueList list;
    list.control = room_list;
    list.rows = runtime.room_lines;
    list.follows = true;
    box->rows_at_bottom = 1;
    if (runtime.talk_row.size() == multiplayer::DialogueList::spoken_cells) {
        list.shape = multiplayer::DialogueRows::spoken;
        list.example = runtime.talk_row;
    } else {
        list.shape = multiplayer::DialogueRows::wrapped;
        list.wrap = bar.front().x - box->x - before_bar;
    }
    const auto as_written = [](const std::string& text) { return text; };
    multiplayer::fill_list(root, place, list, as_written, runtime.session);
}

/// Puts the people of the War Room's gathering in the battle room's list when they have changed.
///
/// @param[in,out] runtime the run, with the room's panel open
/// @return true when the list was filled
bool fill_people_list(Runtime& runtime) {
    // A list whose bar is held is filled again when the bar is let go.
    if (!runtime.war_room_launch_active || runtime.slider_held)
        return false;
    const auto* war_room = call_hook_or_raise<&WarRoomHooks::dialogue>(runtime.war_room);
    if (war_room == nullptr)
        return false;
    multiplayer::DialogueList list{people_list, multiplayer::DialogueRows::people};
    if (runtime.public_chat) {
        const auto lists = war_room->lists();
        const auto people = std::ranges::find_if(lists, [](const auto& item) {
            return item.control == people_list && item.shape == multiplayer::DialogueRows::people;
        });
        if (people != lists.end()) {
            list = *people;
            // The number of battles heads the console's list alone.
            if (!list.rows.empty() && list.rows.front().heading)
                list.rows = list.rows.subspan(1);
        }
    }
    auto& root = runtime.panel_root;
    const auto* box = ui::gui::panel::find(root, people_list);
    if (box == nullptr || runtime.people_shown == list.revision)
        return false;
    const auto place = static_cast<std::size_t>(box - root.children.data());
    const auto as_written = [](const std::string& text) { return text; };
    multiplayer::fill_list(root, place, list, as_written, runtime.session);
    runtime.people_shown = list.revision;
    return true;
}

/// Keeps the most recent lines from the room and its gathering.
void append_room_line(Runtime& runtime, multiplayer::DialogueRow line) {
    constexpr auto most_lines = static_cast<std::size_t>(ui::gui::panel::RowList::usual_limit);
    auto& lines = runtime.room_lines;
    if (lines.size() == most_lines)
        lines.erase(lines.begin());
    lines.push_back(std::move(line));
}

/// Adds one line to the room's chat.
///
/// @param[in,out] runtime the run
/// @param seat the writer's seat, or none for a warning
/// @param text what they wrote
void show_room_line(Runtime& runtime, std::optional<uint32_t> seat, std::string_view text) {
    constexpr multiplayer::DialogueColour warning{255, 0, 0};
    constexpr multiplayer::DialogueColour player_line{0xe6, 0xe6, 0xaa};
    const auto name = seat ? runtime.lan->player_name(*seat) : std::string{};
    multiplayer::DialogueRow line;
    const auto said = name.empty() ? std::string(text) : name + ": " + std::string(text);
    if (runtime.talk_row.empty()) {
        line.text = said;
        line.colour = seat ? player_line : warning;
    } else {
        line.speaker = name.empty() ? name : name + ":";
        line.text = text;
    }
    std::cout << (runtime.war_room_launch_active ? "Kingdoms war room chat "
                                                 : "Kingdoms room chat ")
              << said << '\n'
              << std::flush;
    append_room_line(runtime, std::move(line));
    fill_room_list(runtime);
}

} // namespace

namespace runtime_calls {

bool open_room(Runtime& runtime) {
    // The panel is made anew for every change in the room. Its chat list stays
    // where the player left it.
    std::optional<formats::gui::Widget> shown;
    if (!runtime.room_lines.empty() && runtime.room_open())
        if (const auto* list = ui::gui::panel::find(runtime.panel_root, room_list))
            shown = *list;
    const auto keep_chat = [&] {
        if (auto* list = ui::gui::panel::find(runtime.panel_root, room_list); list && shown)
            *list = std::move(*shown);
        fill_room_list(runtime);
        runtime.people_shown.reset();
        (void)fill_people_list(runtime);
        return true;
    };
    if (!runtime.war_room_launch_active)
        return open_panel(runtime, room_panel(runtime)) && keep_chat();
    auto& panels = *runtime.panels;
    constexpr int32_t network_game = 1;
    constexpr uint32_t online = 1;
    panels.open(
        menu::Destination::machine,
        panels.reserve(sizeof(netgame::lobby::BattleRoomMenu)),
        network_game,
        online
    );
    // The panel is shown from here, not from a click on the main menu.
    (void)panels.take();
    if (!panels.problem.empty() || !panels.root) {
        auto problem = std::exchange(panels.problem, {});
        if (problem.empty())
            problem = "This installation has no online battle room.";
        return launch_failed(runtime, std::move(problem));
    }
    return open_panel(runtime, room_panel(runtime), Destination::pause, &*panels.root) &&
           keep_chat();
}

bool close_room_dialog(Runtime& runtime) {
    return open_panel(runtime, "selectgame");
}

/// Closes the map box over a room that ends or starts its battle.
void close_room_map(Runtime& runtime) {
    if (!runtime.in_room || !runtime.skirmish)
        return;
    runtime.skirmish.reset();
    runtime.behind_dialog.reset();
}

void forget_room(Runtime& runtime) {
    runtime.public_chat = false;
    runtime.public_chat_hint.reset();
    runtime.room_lines.clear();
    runtime.room_typed.clear();
    // The War Room can cover the old editor until the next battle opens. A panel
    // rebuilt in the same room copies its draft, so clear that source too.
    if (runtime.menu && runtime.menu->chatting())
        runtime.menu->set_chat({}, {});
    runtime.room_rows.clear();
    runtime.room_map.clear();
    runtime.pad_focus.reset();
}

WarRoomLaunchEnd launch_scores(const Runtime::WarRoomScoreHandoff& scores) {
    WarRoomLaunchEnd end{};
    end.area_id = scores.area_id;
    end.game_id = scores.game_id.c_str();
    end.local_seat = scores.local_seat;
    end.link_flags = scores.link_flags;
    end.finish_clock = scores.finish_clock;
    const int32_t count =
        scores.seat_count < war_room_score_seats ? scores.seat_count : war_room_score_seats;
    end.seat_count = count;
    for (int32_t index = 0; index < count; ++index)
        end.seats[index] = scores.seats[index];
    return end;
}

WarRoomLaunchEnd close_launch(Runtime& runtime, const Runtime::WarRoomScoreHandoff* scores) {
    close_room_map(runtime);
    end_room(runtime);
    runtime.in_room = false;
    runtime.war_room_launch_active = false;
    runtime.launch_opening = false;
    WarRoomLaunchEnd end{};
    if (scores != nullptr)
        end = launch_scores(*scores);
    runtime.launch_plan.reset();
    runtime.launch_scores.reset();
    forget_room(runtime);
    call_hook_or_raise<&WarRoomHooks::launch_ended>(runtime.war_room, &end);
    return end;
}

WarRoomLaunchEnd end_launch(Runtime& runtime, const Runtime::WarRoomScoreHandoff* scores) {
    const auto end = close_launch(runtime, scores);
    call_hook_or_raise<&WarRoomHooks::battle_left>(runtime.war_room);
    return end;
}

void leave_online(Runtime& runtime) {
    runtime.war_room_disconnected = false;
    if (runtime.war_room_launch_active) {
        (void)end_launch(runtime);
        std::cout << "Kingdoms war room launch: cancelled with the War Room\n" << std::flush;
    }
    if (std::exchange(runtime.in_war_room, false))
        call_hook_or_raise<&WarRoomHooks::leave>(runtime.war_room);
}

void show_war_room(Runtime& runtime) {
    if (runtime.war_room_disconnected) {
        leave_online(runtime);
        const auto entry = offer_war_room(runtime.war_room);
        if (!entry.opened) {
            (void)connection_error(runtime, entry.notice);
            return;
        }
    }
    runtime.in_war_room = true;
    runtime.lan_background.reset();
    if (!runtime.opponents)
        runtime.opponents = std::make_unique<multiplayer::Screens>(*runtime.store, runtime.session);
    runtime.opponents->open("byupdateconsole");
    runtime.pending.emplace_back("Multiplayer screen byupdateconsole");
}

} // namespace runtime_calls

namespace {

/// Tells the War Room once when the launched battle starts on this machine.
///
/// @param[in,out] runtime the run, with every player's settings agreed
void report_battle_start(Runtime& runtime) {
    if (!runtime.war_room_launch_active || !runtime.launch_plan ||
        std::exchange(runtime.launch_plan->reported, true))
        return;
    WarRoomBattleStart start{};
    start.hosting = runtime.launch_plan->hosting;
    start.area_id = runtime.launch_plan->area_id;
    start.game_id = runtime.launch_plan->game_id.c_str();
    LanRoom& room = *runtime.lan;
    const auto& launch = *netgame::launch::net_get_online_launch_block();
    const KingdomsMatchSettings rules = room.settings();
    const std::string mission = room.host_info().map_name;
    start.mission = mission.c_str();
    start.lock_options = launch.lock_options;
    start.player_limit = launch.player_limit > 1
                             ? std::min<int32_t>(launch.player_limit, war_room_score_seats)
                             : war_room_score_seats;
    start.max_units = rules.unit_modulus;
    start.tournament = launch.tournament;
    start.monarch_death = rules.monarch_death != 0;
    start.random_start = rules.random_start_locations != 0;
    start.watching = rules.option_low != 0;
    start.map_revealed = rules.mapping_on == 0;
    start.map_script = rules.disable_map_script == 0;
    std::array<std::string, war_room_score_seats> names{};
    for (uint8_t seat = 0; seat < names.size(); ++seat) {
        const auto& player = room.game().players[seat];
        if (!player.occupied)
            continue;
        names[seat] = room.player_name(seat);
        auto& row = start.players[start.player_count++];
        row.dpid = player.directplay_id;
        row.name = names[seat].c_str();
        const auto side =
            std::ranges::find(runtime.playable_sides, room.info(seat).side, [](const auto& each) {
                return each.first;
            });
        row.side = side != runtime.playable_sides.end() ? side->second.c_str() : "";
        // The last mark is no team, which the service is told as 0.
        const int32_t mark = std::min<int32_t>(room.seat_team(seat), ui::multiplayer::no_team);
        row.team = (mark + 1) % (ui::multiplayer::no_team + 1);
    }
    start.clock_context = &room;
    start.start_score_clock = [](void* context) {
        static_cast<LanRoom*>(context)->start_score_clock();
    };
    call_hook_or_raise<&WarRoomHooks::battle_started>(runtime.war_room, start);
}

/// Ends a launched battle that could not be played and shows the player
/// the reason in the War Room. A scripted run fails with it instead.
///
/// @param[in,out] runtime the run
/// @param problem the reason the battle could not be played
/// @return true when the frame changed
bool launch_failed(Runtime& runtime, std::string problem) {
    (void)end_launch(runtime);
    if (runtime.headless && !runtime.opponents) {
        fail(runtime, std::move(problem));
        return false;
    }
    show_war_room(runtime);
    runtime.opponents->refuse(std::move(problem));
    runtime.pending.emplace_back(runtime.opponents->notice());
    return true;
}

} // namespace

namespace runtime_calls {

std::unique_ptr<LanRoom> new_room(const Runtime& runtime, bool hosting) {
    auto room = std::make_unique<LanRoom>(hosting, std::cout, runtime.services);
    room->limit_units(runtime.profile.get());
    const auto& facts = runtime.tour.facts;
    if (runtime.headless || (facts && facts->unattended))
        room->show_frames();
    room->name_computers(computer_name_format(runtime));
    const auto* votes =
        runtime.latest_profile ? &runtime.latest_profile->network.vote_reject : nullptr;
    const bool voting = votes && votes->enabled;
    if (voting)
        room->vote_on_removals(
            static_cast<uint32_t>(votes->vote_timeout_s),
            static_cast<uint32_t>(votes->timeout_vote_s)
        );
    room->show_views(
        runtime.ui_rules.whiteboard.enabled || runtime.ui_rules.camera_sharing.enabled ||
        runtime.ui_rules.resource_panel.enabled || voting
    );
    return room;
}

bool connection_error(Runtime& runtime, std::string problem) {
    close_room_map(runtime);
    if (runtime.war_room_launch_active)
        return launch_failed(runtime, std::move(problem));
    end_room(runtime);
    if (runtime.headless && !runtime.opponents) {
        fail(runtime, std::move(problem));
        return false;
    }
    if (runtime.opponents) {
        runtime.opponents->open("selectgame");
        runtime.opponents->refuse(data::languages::pack_wording(problem.c_str()));
        runtime.pending.push_back(std::move(problem));
        return true;
    }
    if (!open_game_list(runtime))
        return false;
    if (runtime.opponents)
        runtime.opponents->refuse(data::languages::pack_wording(problem.c_str()));
    runtime.pending.push_back(std::move(problem));
    return true;
}

} // namespace runtime_calls

namespace {

/// Fills in the host fields the command left to the game's preferences.
void keep_host_preferences(Runtime& runtime) {
    const auto saved = [&](std::string_view key) {
        for (const auto& spec : platform::text_rules)
            if (spec.name == key)
                return platform::text_value(runtime.options, spec, "");
        return std::string{};
    };
    ui::multiplayer::keep_saved_host_texts(
        runtime.session.command, saved("PlayerName"), saved("GameName"), saved("GamePassword")
    );
}

/// Opens the password prompt for a locked game chosen on the plain game list,
/// which a scripted match shows in place of the connection screens.
bool ask_password(Runtime& runtime, const ui::frontend::messages::ListedGame& game) {
    open_connection_screens(runtime);
    if (!runtime.opponents)
        return false;
    auto& screens = *runtime.opponents;
    screens.discovered({&game, 1});
    const auto controls = screens.controls();
    const auto join = std::ranges::find_if(controls, [](const auto& control) {
        return same_name(control.name.text, "Join");
    });
    if (join != controls.end())
        static_cast<void>(screens.activate(static_cast<std::size_t>(join - controls.begin())));
    runtime.pending.emplace_back("Multiplayer screen " + std::string(screens.current()));
    return true;
}

/// Opens the recording of the game the room has just started, and leaves the
/// line the battle shows this machine's player about it.
void open_recording(Runtime& runtime, LanRoom& lan) {
    if (!lan.listening())
        return;
    const auto file = next_recording(runtime, lan.host_info().map_name, runtime.recording_name);
    const auto problem = lan.open_recording(file, played_mod(runtime), OA_ENGINE_VERSION);
    lan.note_recording(recording_notice(runtime, file, problem));
}

} // namespace

namespace runtime_calls {

bool take_room_line(Runtime& runtime) {
    const auto typed = runtime.menu->edit_text();
    const auto start = typed.find_first_not_of(' ');
    const auto line =
        start == std::string::npos ? std::string_view{} : std::string_view(typed).substr(start);
    const auto command = oa::netgame::parse_recorder_command(typed.c_str());
    std::string notice;
    if (command.command == oa::netgame::RecorderCommand::record) {
        runtime.recording_name = command.argument;
        notice = runtime.lan->listening() ? ui::multiplayer::recording_notice(command.argument)
                                          : "Recording of network games is off.";
        runtime.pending.push_back(notice);
    } else if (!line.empty()) {
        auto* console = runtime.war_room_launch_active
                            ? call_hook_or_raise<&WarRoomHooks::dialogue>(runtime.war_room)
                            : nullptr;
        if (console && console->battle_command(line)) {
            runtime.menu->set_chat({}, {});
            return true;
        }
        // A player alone in the room reads what they say too.
        const bool alone = runtime.lan->stage() == LanStage::waiting;
        notice = alone ? std::string{} : runtime.lan->send_chat(line);
        if (notice.empty()) {
            show_room_line(runtime, runtime.lan->game().local_seat, line);
            if (runtime.public_chat && console)
                console->say_in_gathering(line);
        }
    }
    runtime.menu->set_chat({}, std::move(notice));
    return true;
}

bool type_room_line(Runtime& runtime, std::string_view text) {
    if (!runtime.room_open() || !runtime.menu->chatting())
        return false;
    bool changed = false;
    for (const auto letter : ui::gui::letter_keys(text)) {
        // The space bar presses the room's buttons until a line is begun.
        if (letter == ' ' && runtime.menu->edit_text().empty())
            continue;
        changed = runtime.menu->handle({MenuEvent::Kind::key, 0, 0, letter}) || changed;
    }
    return changed;
}

bool connect_room(
    Runtime& runtime,
    MenuAction action,
    std::string_view address,
    const multiplayer::HostedGame* hosted
) {
    if (!runtime.in_multiplayer || runtime.in_room ||
        (runtime.lan && runtime.lan->stage() >= LanStage::waiting))
        return false;
    const bool hosting = action == MenuAction::host;
    if (hosting || !runtime.lan || runtime.lan->stage() == LanStage::idle ||
        (runtime.opponents && action == MenuAction::refresh)) {
        runtime.lan.reset();
        play_latest_profile(runtime);
        runtime.lan = new_room(runtime, hosting);
        // A scripted host skips the form but still hosts the game it names.
        if (hosting && !hosted)
            keep_host_preferences(runtime);
        const auto& command = runtime.session.command;
        const std::string_view player = hosted && !hosted->player.empty()
                                            ? std::string_view(hosted->player)
                                        : command.player_set ? std::string_view(command.player)
                                                             : std::string_view{};
        const std::string_view title = hosted && !hosted->title.empty()
                                           ? std::string_view(hosted->title)
                                       : command.game_set ? std::string_view(command.game)
                                                          : std::string_view{};
        const std::string_view pass = hosted                 ? std::string_view(hosted->password)
                                      : command.password_set ? std::string_view(command.password)
                                                             : std::string_view{};
        if (!runtime.lan->name(player, title))
            return connection_error(runtime, long_name);
        if (hosting && !pass.empty() && !runtime.lan->password(pass))
            return connection_error(runtime, "The game password is longer than 15 characters.");
        runtime.lan->set_loadout(
            runtime.played_profile.get(), runtime.mutators, runtime.mutators_folder
        );
        // A battle the War Room launches draws no lots, and neither does a run
        // with a fixed seed, which plays the same battle every time.
        if (hosting && !runtime.seed)
            runtime.lan->draw_god(
                *runtime.store, static_cast<uint32_t>(std::time(nullptr)) + runtime.clock_ms()
            );
        if (!runtime.match_ticks)
            runtime.oa_screens->offer_room_packages(*runtime.lan);
        runtime.lan->read_drop_rule(runtime.options);
        const auto bind = oa::platform::environment_value("OA_KINGDOMS_BIND_ADDRESS");
        const auto host = oa::platform::environment_value("OA_KINGDOMS_JOIN_ADDRESS");
        auto entered = runtime.options.text("GameOptions", "IPAddress");
        if (!hosting && runtime.join_target_set)
            entered = runtime.join_target;
        if (runtime.opponents && !hosting)
            entered = address.empty() && host ? *host : std::string(address);
        if (!hosting && runtime.join_target_set) {
            const auto& target = runtime.join_target;
            std::cout << "Kingdoms join " << (target.empty() ? "local" : target) << '\n';
        }
        const auto local = bind.value_or(hosting || entered || host ? "" : "127.0.0.1");
        const auto advertised = oa::platform::environment_value("OA_KINGDOMS_ADVERTISE_ADDRESS");
        if (!runtime.lan->addresses(local, entered.value_or(host.value_or("127.0.0.1"))) ||
            !runtime.lan->advertise(advertised.value_or("")))
            return connection_error(runtime, "Could not resolve the local or host address.");
    }
    auto& lan = *runtime.lan;
    if (!hosting && (action == MenuAction::refresh || !lan.selection())) {
        // Headless input advances by frame, with no clock to pace it between
        // the search and the next click. Finish collecting before advancing.
        if (auto error = lan.search(runtime.headless || !runtime.opponents); !error.empty())
            return connection_error(runtime, std::move(error));
        if (runtime.opponents)
            return true;
        if (action == MenuAction::refresh || !lan.selection())
            return open_panel(runtime, "selectgame");
    }
    if (!hosting && !runtime.opponents &&
        (lan.selection()->description.flags_hi & OA_KINGDOMS_INFO_HI_PASSWORD))
        return ask_password(runtime, *lan.selection());
    if (!list_room_maps(runtime))
        return false;
    bind_map_scripts(runtime, lan);
    if (records_games(runtime))
        lan.listen();
    runtime.recording_name.clear();
    if (auto error = lan.connect(runtime.room_maps); !error.empty())
        return connection_error(runtime, std::move(error));
    forget_room(runtime);
    for (auto& control : runtime.panel_root.children)
        if (same_name(control.name.text, "GameStatus"))
            ui::gui::panel::caption_existing(control, hosting ? "Hosting" : "Joining");
    return true;
}

} // namespace runtime_calls

/// Keeps the advertised instance alive between discovery and the player's choice.
void bind_lan(Runtime& runtime) {
    using ui::frontend::messages::ListedGame;
    // The War Room's web links. Without a launch there is no player to show a page to.
    const bool unwatched = runtime.launch == nullptr || runtime.launch->headless;
    runtime.web_links.opener = Window::install_web_links(unwatched, runtime.web_links.requests);
    runtime.session.context = &runtime;
    runtime.session.sound = [](void* p, std::string_view name) {
        play_menu_sound(*static_cast<Runtime*>(p), std::string(name));
    };
    runtime.session.save_texts =
        [](void* p, std::string player, std::string game, std::string password) {
            auto& session = static_cast<Runtime*>(p)->session;
            session.saved_player = std::move(player);
            session.saved_game = std::move(game);
            session.saved_password = std::move(password);
        };
    runtime.session.connected = [](void* p) {
        return call_hook_or_raise<&WarRoomHooks::network_available>(
            static_cast<Runtime*>(p)->war_room
        );
    };
    runtime.session.war_room_dialogue = [](void* p) {
        return call_hook_or_raise<&WarRoomHooks::dialogue>(static_cast<Runtime*>(p)->war_room);
    };
    runtime.session.discover = [](void* p,
                                  std::string_view address) -> std::span<const ListedGame> {
        auto& owner = *static_cast<Runtime*>(p);
        owner.searched = address;
        if (!connect_room(owner, MenuAction::refresh, address) || !owner.lan)
            return {};
        return owner.lan->games();
    };
    runtime.session.join = [](void* p, const ListedGame& room, const char* player) {
        auto& owner = *static_cast<Runtime*>(p);
        if (!owner.lan || !owner.lan->select_game(room))
            return false;
        // The games were searched for before the player had a name.
        if (owner.lan->name_player(player))
            return true;
        if (owner.opponents)
            owner.opponents->refuse(long_name);
        return false;
    };
    runtime.session.host = [](void* p, const multiplayer::HostedGame& game) {
        auto& owner = *static_cast<Runtime*>(p);
        connect_room(owner, MenuAction::host, {}, &game);
    };
    runtime.session.password_code = ui::multiplayer::password_code;
    runtime.session.choose_team = [](void* p, uint8_t team) -> std::string {
        auto& owner = *static_cast<Runtime*>(p);
        return owner.lan ? owner.lan->choose_team(team) : std::string{};
    };
    runtime.session.seat_team = [](void* p, uint32_t seat) -> uint8_t {
        auto& owner = *static_cast<Runtime*>(p);
        return owner.lan ? owner.lan->seat_team(static_cast<uint8_t>(seat))
                         : ui::multiplayer::no_team;
    };
    runtime.session.chat = [](void* p, std::string_view text) {
        auto& owner = *static_cast<Runtime*>(p);
        if (owner.lan)
            static_cast<void>(owner.lan->send_chat(text));
    };
    runtime.session.record = [](void* p, std::string_view name) {
        static_cast<Runtime*>(p)->recording_name = name;
    };
    runtime.session.receive_chat = [](void* p, uint32_t& seat, std::string& text) {
        auto& owner = *static_cast<Runtime*>(p);
        if (!owner.lan)
            return false;
        return owner.lan->take_chat(seat, text);
    };
    runtime.session.player_name = [](void* p, uint32_t seat) -> std::string {
        auto& owner = *static_cast<Runtime*>(p);
        return owner.lan ? owner.lan->player_name(seat) : std::string{};
    };
}

namespace runtime_calls {

bool drive_war_room_launch(Runtime& runtime) {
    if (runtime.in_war_room) {
        WarRoomDisconnect drop{};
        if (!runtime.match && !runtime.showing_battle && !runtime.battle &&
            call_hook_or_raise<&WarRoomHooks::take_disconnect>(runtime.war_room, &drop)) {
            if (drop.battle_lines != 0 && runtime.war_room_launch_active) {
                // The players still have their own connection to the battle.
                runtime.war_room_disconnected = true;
                for (uint32_t i = 0; i < drop.battle_lines; ++i)
                    show_room_line(runtime, std::nullopt, drop.text);
                return true;
            }
            const multiplayer::DialogueNotice notice{drop.text};
            leave_online(runtime);
            if (!open_game_list(runtime) || !runtime.opponents)
                return false;
            if (runtime.opponents->show_notice(notice))
                runtime.pending.emplace_back("Multiplayer screen ok");
            runtime.pending.emplace_back(runtime.opponents->notice());
            return true;
        }
        if (const char* notice =
                call_hook_or_raise<&WarRoomHooks::launch_notice>(runtime.war_room)) {
            if (runtime.opponents) {
                runtime.opponents->refuse(data::languages::pack_wording(notice));
                runtime.pending.emplace_back(runtime.opponents->notice());
            } else
                runtime.pending.emplace_back(notice);
        }
    }
    if (runtime.war_room_launch_active) {
        if (runtime.showing_battle || runtime.battle)
            return false;
        if (runtime.lan && runtime.launch_plan) {
            if (runtime.launch_opening) {
                // A run without a window has no player to keep waiting.
                if (auto error = search_launched_room(
                        *runtime.lan,
                        runtime.launch_plan->password,
                        runtime.room_maps,
                        runtime.headless
                    );
                    !error.empty())
                    return launch_failed(runtime, std::move(error));
                if (runtime.lan->stage() == LanStage::idle)
                    return false;
                runtime.launch_opening = false;
                std::cout << "Kingdoms war room launch: the battle room is joined\n" << std::flush;
                return true;
            }
            if (runtime.match_completed && runtime.lan->stage() >= LanStage::starting)
                return return_from_battle(runtime);
            if (runtime.match_ticks) {
                if (auto error = advance_launched_room(*runtime.lan); !error.empty())
                    return launch_failed(runtime, std::move(error));
            }
        }
        return false;
    }
    if (!runtime.in_war_room)
        return false;
    WarRoomLaunch handed{};
    if (!call_hook_or_raise<&WarRoomHooks::take_launch>(runtime.war_room, &handed))
        return false;
    // Taking the launch installed its route, so every end from here removes it.
    runtime.war_room_launch_active = true;
    Runtime::LaunchedBattle plan{};
    plan.hosting = handed.hosting;
    plan.session = handed.session != nullptr ? handed.session : "";
    plan.address = handed.address != nullptr ? handed.address : "";
    plan.password = handed.password != nullptr ? handed.password : "";
    plan.mission = handed.mission != nullptr ? handed.mission : "";
    plan.player = handed.player_name != nullptr ? handed.player_name : "";
    plan.game_id = handed.game_id != nullptr ? handed.game_id : "";
    plan.area_id = handed.area_id;
    plan.has_overlay = handed.has_overlay;
    for (int i = 0; i < 4; ++i)
        plan.overlay_ip[i] = handed.overlay_ip[i];
    play_latest_profile(runtime);
    auto room = new_room(runtime, plan.hosting);
    // The War Room is still open behind the battle and answers its service while it loads.
    room->bind_wait_service([&runtime] {
        call_hook_or_raise<&WarRoomHooks::pump>(runtime.war_room, runtime.clock_ms());
    });
    // The online battle room has no Mutators button, so what a player chose in
    // another room does not follow into it.
    room->set_loadout(
        runtime.played_profile.get(),
        runtime.launched_mutators(),
        runtime.mutators_folder,
        [&runtime] { return !runtime.services.entry_files(runtime.folder, false).file.empty(); }
    );
    if (!runtime.match_ticks)
        runtime.oa_screens->offer_room_packages(*room);
    room->read_drop_rule(runtime.options);
    if (!list_room_maps(runtime))
        return launch_failed(runtime, "The installed maps could not be listed.");
    bind_map_scripts(runtime, *room);
    const auto bind = oa::platform::environment_value("OA_KINGDOMS_BIND_ADDRESS");
    const std::string local = bind.value_or("");
    std::string target, advertised;
    if (plan.has_overlay) {
        const auto& ip = plan.overlay_ip;
        advertised = std::to_string(ip[0]) + "." + std::to_string(ip[1]) + "." +
                     std::to_string(ip[2]) + "." + std::to_string(ip[3]);
        target = plan.address;
    } else {
        target = plan.address;
    }
    // A new battle starts with the last one's completion cleared, as the
    // terrain check clears it when the next battle starts.
    runtime.match_completed = false;
    runtime.launch_scores.reset();
    if (auto error = prepare_launched_room(
            *room,
            plan.hosting,
            plan.player,
            plan.session,
            plan.password,
            plan.mission,
            local,
            target,
            advertised,
            runtime.room_maps
        );
        !error.empty())
        return launch_failed(runtime, std::move(error));
    forget_room(runtime);
    runtime.launch_plan = std::move(plan);
    runtime.lan = std::move(room);
    runtime.in_room = true;
    runtime.launch_opening = !runtime.launch_plan->hosting;
    std::cout << "Kingdoms war room launch: "
              << (runtime.launch_opening ? "looking for the battle room"
                                         : "the battle room is hosted")
              << '\n'
              << std::flush;
    return true;
}

/// Shows what the room says about its map in the message box, over the room.
///
/// @param[in,out] runtime the run, with its room open
/// @param text the sentence in the player's language
/// @return false when the message cannot be shown
static bool show_map_message(Runtime& runtime, std::string text) {
    runtime.pending.push_back("Kingdoms room message: " + text);
    return compose_menu(runtime) &&
           show_message(runtime, {"ok", std::move(text), runtime.options.language()});
}

/// What the room tells its host about a map that a guest's game cannot play, and a guest of
/// a launched room about another release of the host's pack. Another room's guest reads that
/// on a line of its own.
///
/// @return the sentence in the player's language, empty when there is nothing to say
static std::string pack_notice(const Runtime& runtime) {
    const auto& lan = *runtime.lan;
    if (lan.guest_cannot_play_pack())
        return std::string(
            oa::data::languages::interface_text(
                "The other player plays the original game, which cannot play map packs. Choose "
                "another map."
            )
        );
    if (runtime.war_room_launch_active)
        return runtime.oa_screens->other_pack_release(lan);
    return {};
}

/// The host's map and what the room says about it, which the player is told once.
static std::string told_map(const Runtime& runtime) {
    return std::string(runtime.lan->host_info().map_name) + '\n' + pack_notice(runtime);
}

bool report_missing_map(Runtime& runtime) {
    auto& lan = *runtime.lan;
    const std::string map = lan.host_info().map_name;
    if (map.empty() || told_map(runtime) == runtime.room_map)
        return true;
    runtime.room_map = told_map(runtime);
    std::string text = pack_notice(runtime);
    // Nobody answers a message in a scripted match.
    if (runtime.match_ticks || (text.empty() && room_map_present(runtime, map)))
        return true;
    if (text.empty()) {
        text = pack_map_problem(packages_folder(runtime), map, iron_plague_installed(runtime));
        // The open room has a line and a button of its own for a pack. A launched room has none.
        if (!text.empty() && lan.host_loadout() && !runtime.war_room_launch_active) {
            runtime.pending.push_back("Kingdoms room message: " + text);
            return true;
        }
    }
    if (!text.empty())
        return show_map_message(runtime, std::move(text));
    data::languages::TranslationTable words{};
    if (!data::languages::load_translation_table(
            &words, *runtime.store, runtime.options.language().c_str()
        )) {
        fail(runtime, "The message catalogue could not be loaded.");
        return false;
    }
    text = data::languages::translate(&words, "MAP_DOESNT_EXIST");
    if (const auto at = text.find("%s"); at != std::string::npos)
        text.replace(at, 2, map);
    if (lan.info(lan.game().local_seat).host)
        text.append(" ").append(
            oa::data::languages::interface_text(
                "Use Settings > Game Content > Copy again from... to copy the extra maps."
            )
        );
    return show_map_message(runtime, std::move(text));
}

} // namespace runtime_calls

namespace {

/// Everything the room's rows show, to tell when they must be drawn anew.
///
/// @param runtime the run, with its room open
/// @return the host's settings, then one line for each player: row, name, side, team, colour
///     and ready mark, and last what the room says about the host's map
std::string room_rows(const Runtime& runtime) {
    const auto& lan = *runtime.lan;
    constexpr uint8_t ready_flag = 0x20;
    const auto& host = lan.host_info();
    std::string rows = std::to_string(host.unit_modulus_low) + ' ' + std::to_string(host.flags) +
                       ' ' + std::to_string(host.flags_hi) + '\n';
    for (uint8_t slot = 0; slot < OA_KINGDOMS_PLAYER_COUNT; ++slot) {
        if (!lan.game().players[slot].occupied)
            continue;
        const auto& info = lan.info(slot);
        rows += std::to_string(slot) + ' ' + lan.player_name(slot) + ' ' +
                std::to_string(lan.watching(slot));
        for (const int shown :
             {+info.side, +lan.seat_team(slot), +info.colour, info.session_flags & ready_flag})
            rows += ' ' + std::to_string(shown);
        rows += '\n';
    }
    return rows + pack_notice(runtime);
}

/// Shows each player's latest round trip in the room's rows.
///
/// The rows are not built again for it, which would take the chat line's text.
///
/// @param[in,out] runtime the run
/// @return whether a number changed
bool show_pings(Runtime& runtime) {
    const auto& players = runtime.lan->game().players;
    auto* const end = std::end(players);
    auto* player = std::begin(players);
    if (runtime.lan->watching(runtime.lan->game().local_seat))
        ++player;
    bool changed = false;
    // The rows stand in the order of the seats, and an empty one has no number.
    for (auto& cell : runtime.panel_root.children) {
        if (!same_name(cell.name.text, "PlayerPing"))
            continue;
        player = std::find_if(player, end, [](const auto& seat) { return seat.occupied != 0; });
        if (player == end)
            break;
        const auto seat = static_cast<uint8_t>(player - std::begin(players));
        const auto shown = std::to_string(runtime.lan->round_trip(seat));
        ++player;
        const auto face = static_cast<std::size_t>(std::max(cell.state, 0));
        if (face >= cell.texts.size() || cell.texts[face].text.text == shown)
            continue;
        ui::gui::panel::caption_existing(cell, shown);
        changed = true;
    }
    return changed;
}

} // namespace

namespace {

/// Shows the rows or the unit limit the held slider stands at.
///
/// @param[in,out] runtime the run
/// @param before the slider's place before the event
/// @return whether it moved
bool show_slider(Runtime& runtime, int32_t before) {
    runtime.slider_held->display();
    const int32_t place = runtime.slider_held->slider.value;
    if (place == before)
        return false;
    if (runtime.slider_held->moves_rows())
        return true;
    (void)ui::gui::panel::recaption(
        runtime.panel_root, "NumberOfUnits", std::to_string(runtime.lan->unit_floor() + place)
    );
    return true;
}

/// Sets the room's unit limit to what its slider shows.
///
/// @param[in,out] runtime the run
/// @param units the limit
/// @return whether the picture changed
bool take_unit_limit(Runtime& runtime, int32_t units) {
    if (auto error = runtime.lan->choose_units(units); !error.empty())
        return connection_error(runtime, std::move(error));
    runtime.pending.push_back("Unit limit " + std::to_string(units));
    return open_room(runtime);
}

/// Moves the unit limit with the arrows and the page keys while its slider has the focus.
///
/// @param[in,out] runtime the run
/// @param key the key pressed
/// @return whether the picture changed; empty when the key is not for the slider
std::optional<bool> step_unit_limit(Runtime& runtime, int32_t key) {
    namespace panel = ui::gui::panel;
    auto& root = runtime.panel_root;
    const auto* track = panel::find(root, units_slider_name);
    if (!track || !runtime.room_open() || !runtime.pad_focus || !runtime.lan->may_choose_units())
        return {};
    const auto parts =
        panel::slider_at(root, static_cast<std::size_t>(track - root.children.data()));
    const auto& focus = *runtime.pad_focus;
    if (std::ranges::none_of(parts, [&](const auto& part) {
            return part.name.text == focus.name && part.x == focus.x && part.y == focus.y;
        }))
        return {};
    panel::ScrollBar bar(parts);
    const int32_t before = bar.slider.value;
    if (!bar.step(setup_key(key)))
        return {};
    if (bar.slider.value == before)
        return false;
    return take_unit_limit(runtime, runtime.lan->unit_floor() + bar.slider.value);
}

} // namespace

std::optional<bool> take_room_slider(Runtime& runtime, const MenuEvent& event) {
    namespace panel = ui::gui::panel;
    if (event.right || event.middle || !runtime.in_room || runtime.lan_background)
        return {};
    auto& held = runtime.slider_held;
    if (event.kind == MenuEvent::Kind::key && !held)
        return step_unit_limit(runtime, event.key);
    if (event.kind == MenuEvent::Kind::press) {
        auto& root = runtime.panel_root;
        const auto* hit = panel::control_at(root, event.x, event.y);
        if (hit == nullptr)
            return {};
        const auto place = static_cast<std::size_t>(hit - root.children.data());
        const auto parts = panel::slider_at(root, place);
        if (parts.empty())
            return {};
        const auto track = static_cast<std::size_t>(parts.data() - root.children.data());
        const bool rows = runtime.room_open() && track > 0 &&
                          (root.children[track - 1].name.text == room_list ||
                           root.children[track - 1].name.text == people_list);
        if (!rows && !same_name(parts.front().name.text, units_slider_name))
            return {};
        (void)runtime.menu->handle({MenuEvent::Kind::move, event.x, event.y});
        // A guest's unit limit keeps its lit track, so the arrows tell that it is out of use.
        if (parts[1].state == oa::ui::toolkit::ops::face::disabled)
            return false;
        if (rows)
            held = std::make_unique<panel::RowList>(root, track - 1);
        else
            held = std::make_unique<panel::ScrollBar>(parts);
        held->sound_context = &runtime;
        held->sound = [](void* context, std::string_view name) {
            play_menu_sound(*static_cast<Runtime*>(context), std::string(name));
        };
        const int32_t before = held->slider.value;
        held->press(place - track, event.x, event.y);
        (void)show_slider(runtime, before);
        return true;
    }
    if (!held)
        return {};
    const int32_t before = held->slider.value;
    if (event.kind == MenuEvent::Kind::move) {
        (void)runtime.menu->handle(event);
        held->move(event.x, event.y);
        return show_slider(runtime, before);
    }
    if (event.kind != MenuEvent::Kind::release)
        return {};
    held->release();
    if (held->moves_rows()) {
        held->display();
        held.reset();
        fill_room_list(runtime);
        (void)fill_people_list(runtime);
        return true;
    }
    const int32_t units = runtime.lan->unit_floor() + held->slider.value;
    held.reset();
    return take_unit_limit(runtime, units);
}

bool repeat_room_slider(Runtime& runtime) {
    if (!runtime.slider_held)
        return false;
    const int32_t before = runtime.slider_held->slider.value;
    runtime.slider_held->pulse();
    return show_slider(runtime, before);
}

namespace runtime_calls {

bool click_room_name(Runtime& runtime, uint8_t row) {
    auto& lan = *runtime.lan;
    const bool host = lan.info(lan.game().local_seat).host != 0;
    switch (lan.click_name(row, *runtime.computer_names)) {
    case RowClick::none:
        return false;
    case RowClick::changed:
        return open_room(runtime);
    case RowClick::full:
        return show_message(
            runtime,
            {"ok",
             runtime.computer_names->label(host ? "ADD_PLAYER_HOST" : "ADD_PLAYER_JOINER"),
             runtime.options.language()}
        );
    case RowClick::ask:
        if (!show_message(
                runtime,
                {"okcancel",
                 runtime.computer_names->label("CREATOR_REJECT_PLAYER"),
                 runtime.options.language()}
            ))
            return false;
        runtime.asked_player = lan.game().players[row].directplay_id;
        return true;
    case RowClick::failed:
        break;
    }
    return connection_error(runtime, "Could not send the player's settings.");
}

bool answer_rejection(Runtime& runtime, uint32_t player, int32_t choice) {
    constexpr int32_t ok = 1;
    if (choice != ok)
        return false;
    if (auto error = runtime.lan->reject_player(player); !error.empty())
        return connection_error(runtime, std::move(error));
    return open_room(runtime);
}

/// Tells a guest over the room that its host has left, or has put them out. The answer
/// leads to the game list.
/// @return false when nobody is there to read it, or the War Room has its own way out
static bool show_room_closed(Runtime& runtime) {
    if (runtime.headless || runtime.war_room_launch_active || !runtime.computer_names)
        return false;
    runtime.options_dialog.reset();
    drop_message(runtime);
    if (runtime.in_room && runtime.skirmish) {
        close_room_map(runtime);
        if (!open_room(runtime))
            return false;
    }
    return show_message(
        runtime,
        {"ok",
         runtime.computer_names->label(
             runtime.lan->rejected() ? "CREATOR_REJECTED_YOU" : "CREATOR_WENT_AWAY"
         ),
         runtime.options.language()}
    );
}

bool poll_room(Runtime& runtime) {
    if (!runtime.lan || runtime.lan->stage() < LanStage::waiting ||
        runtime.lan->stage() >= LanStage::catalogue || runtime.lan->creator_left() ||
        runtime.lan->rejected())
        return false;
    auto& lan = *runtime.lan;
    const auto before = lan.stage();
    const std::string before_map = lan.host_info().map_name;
    const bool host = lan.info(lan.game().local_seat).host != 0;
    if (before != LanStage::starting) {
        do {
            if (auto error = lan.poll(!runtime.headless); !error.empty())
                return (lan.creator_left() || lan.rejected()) && show_room_closed(runtime)
                           ? true
                           : connection_error(runtime, std::move(error));
        } while (
            runtime.headless && !runtime.opponents && lan.stage() < LanStage::starting &&
            !(host && lan.stage() == LanStage::ready) &&
            !(!host && lan.stage() == LanStage::seated) &&
            // A host whose room is open still has things to do in it.
            !(runtime.room_open() && !runtime.match_ticks && lan.stage() == LanStage::waiting));
    }
    if (lan.stage() == LanStage::starting) {
        runtime.options_dialog.reset();
        drop_message(runtime);
        close_room_map(runtime);
        release_menu_pictures(runtime);
        auto battle =
            runtime.match_ticks ? nullptr : begin_room_battle(runtime, runtime.saves != nullptr);
        runtime.ground.moves = runtime.script.moves;
        open_recording(runtime, lan);
        report_battle_start(runtime);
        std::string report;
        // The host plays its own mutators; a guest plays the host's list.
        const auto room_mutators = lan.match_mutators();
        const std::vector<oa::data::mutators::ResolvedMutator> played(
            room_mutators.begin(), room_mutators.end()
        );
        WarRoomScoreRead score_read{};
        WarRoomScoreSeat score_seats[war_room_score_seats]{};
        if (runtime.war_room_launch_active) {
            score_read.seats = score_seats;
            score_read.capacity = war_room_score_seats;
        }

        // The match below does not return until it ends. A live session is
        // serviced from the match loop for that span, then forgotten.
        struct LivePump {
            bool armed{false};

            explicit LivePump(Runtime& runtime) {
                const auto live = oa::platform::environment_value("OA_BY_LIVE_SERVER");
                if (!runtime.war_room_launch_active || !live || live->empty())
                    return;
                runtime_calls::arm_live_war_room_pump(runtime.war_room);
                armed = true;
            }

            ~LivePump() {
                if (armed)
                    runtime_calls::disarm_live_war_room_pump();
            }

            LivePump(const LivePump&) = delete;
            LivePump& operator=(const LivePump&) = delete;
        } live_pump{runtime};

        const auto problem = check_terrain(
            runtime.keyboard,
            *runtime.store,
            lan.host_info().map_name,
            false,
            runtime.match_ticks.value_or(0),
            runtime.frame,
            report,
            runtime.match_completed,
            runtime.seed,
            runtime.trace_digest,
            nullptr,
            runtime.give_orders,
            &runtime.ground,
            battle.get(),
            nullptr,
            &lan,
            runtime.sound.get(),
            nullptr,
            runtime.options.language(),
            nullptr,
            runtime.played_profile.get(),
            played,
            runtime.mutators_folder,
            // The room's list is what both machines play: a guest started
            // with --no-mutators plays the host's list, which the host checked.
            false,
            {},
            runtime.user_folder,
            {},
            {},
            nullptr,
            options::battle_visuals(runtime.options),
            runtime.war_room_launch_active ? &score_read : nullptr,
            packages_folder(runtime)
        );
        if (!problem.empty())
            return connection_error(runtime, problem);
        if (runtime.war_room_launch_active && score_read.count > 0) {
            Runtime::HeldWarRoomScores held{};
            held.local_seat = score_read.local_seat;
            held.link_flags = score_read.link_flags;
            held.finish_clock = score_read.finish_clock;
            const int32_t count =
                score_read.count < war_room_score_seats ? score_read.count : war_room_score_seats;
            held.seat_count = count;
            for (int32_t index = 0; index < count; ++index)
                held.seats[index] = score_seats[index];
            runtime.launch_scores = held;
        }
        runtime.pending.push_back(std::move(report));
        if (battle && runtime.match_completed) {
            enter_battle(runtime, std::move(battle));
            return true;
        }
    }
    const bool settled = lan.stage() >= LanStage::seated;
    // The host of a War Room battle can still refuse its guest.
    if (runtime.war_room_launch_active && !host && !settled)
        return false;
    // The connection screen gives way to the room at once: nobody has to join first.
    const bool opening = runtime.opponents || !runtime.in_room;
    runtime.room_stale = runtime.room_stale || (settled && before != lan.stage()) ||
                         runtime.room_rows != room_rows(runtime) ||
                         before_map != lan.host_info().map_name;
    // Wait for Options or a message to close before changing the panel beneath it.
    if (runtime.options_dialog || (runtime.requester && runtime.behind_dialog))
        return false;
    // View Map follows the host even when the guest has no files for the new map.
    // The missing-map message covers the updated viewer until the guest answers.
    if (runtime.skirmish) {
        if (host || runtime.room_map == told_map(runtime))
            return false;
        return open_room_map(runtime);
    }
    // Keep a held slider and any other control between its press and release.
    if (runtime.slider_held || (runtime.room_open() && runtime.menu->pressing()))
        return false;
    if (!runtime.room_stale)
        return show_pings(runtime);
    runtime.room_stale = false;
    runtime.room_rows = room_rows(runtime);
    runtime.opponents.reset();
    if (!open_room(runtime) || ((host || settled) && !report_missing_map(runtime)))
        return false;
    if ((opening || (settled && before < LanStage::seated)) && runtime.in_room)
        runtime.pending.emplace_back("OA screen " + runtime.oa_screens->screen_id());
    return true;
}

} // namespace runtime_calls

namespace runtime_calls {

bool take_room_chat(Runtime& runtime) {
    if (!runtime.room_open())
        return false;
    uint32_t seat{};
    std::string text;
    bool arrived = fill_people_list(runtime);
    // A command can give local feedback even with Public Chat off.
    if (runtime.war_room_launch_active) {
        if (auto* console = call_hook_or_raise<&WarRoomHooks::dialogue>(runtime.war_room)) {
            auto heard = console->take_gathering_chat();
            if (!heard.empty()) {
                for (auto& line : heard)
                    append_room_line(runtime, std::move(line));
                fill_room_list(runtime);
                arrived = true;
            }
        }
    }
    while (runtime.lan->take_chat(seat, text)) {
        show_room_line(runtime, seat, text);
        arrived = true;
    }
    return arrived;
}

void open_connection_screens(Runtime& runtime) {
    if (runtime.session.context == &runtime)
        runtime.session.expansion = campaign::expansion_installed(
            *runtime.store, runtime.options.flag("", "PretendNoExpansion", false)
        );
    if (runtime.session.command.player_set || runtime.session.command.game_set ||
        runtime.session.command.password_set) {
        keep_host_preferences(runtime);
    }
    const auto units = unit_range(runtime.services, runtime.profile.get());
    runtime.session.unit_ceiling = units.most;
    runtime.session.unit_floor = units.least;
    runtime.session.unit_start = units.start;
    runtime.opponents = std::make_unique<multiplayer::Screens>(*runtime.store, runtime.session);
    if (runtime.opponents->current().empty()) {
        // Leave the panel up so the key that follows can return to the menu.
        runtime.opponents.reset();
        runtime.pending.emplace_back("This installation has no connection screen.");
        return;
    }
    if (!runtime.panels)
        return;
    if (auto promotion = std::exchange(runtime.panels->promotion, std::nullopt)) {
        runtime.options.set_text(boneyards_options, promotion->option, promotion->value);
        save_game_options(runtime);
        runtime.opponents->show_hint(
            {std::move(promotion->text), promotion->x, promotion->y, promotion->width}
        );
    }
}

bool open_game_list(Runtime& runtime) {
    if (!open_panel(runtime, "selectgame"))
        return false;
    // The original asks for the player's name again after a room. Its Host box keeps the
    // game's name and password.
    runtime.session.saved_player.clear();
    open_connection_screens(runtime);
    return true;
}

void leave_panel(Runtime& runtime) {
    if (!runtime.war_room_launch_active) {
        // A player who leaves a room chooses another game.
        const bool room = runtime.in_room && !runtime.match_ticks;
        const bool guest = room && runtime.lan && runtime.searched &&
                           !runtime.lan->info(runtime.lan->game().local_seat).host;
        if (room)
            runtime.lan.reset();
        if (!room || !open_game_list(runtime))
            close_panel(runtime);
        else if (guest && runtime.opponents && runtime.opponents->open("searchmessage"))
            // The room the guest left is still open: the list shows it again.
            runtime.searching = runtime.searched;
        return;
    }
    (void)end_launch(runtime);
    show_war_room(runtime);
    std::cout << "Kingdoms war room launch: left the battle room\n" << std::flush;
}

bool take_war_room_input(Runtime& runtime, const MenuEvent& event) {
    if (!runtime.in_war_room || !runtime.opponents || runtime.oa_screens->modal() || runtime.match)
        return false;
    auto& screens = *runtime.opponents;
    const auto before = screens.current();
    if (event.kind == MenuEvent::Kind::wheel)
        return screens.wheel(event.x, event.y, wheel_rows(event));
    if (event.kind == MenuEvent::Kind::text)
        screens.type(event.text);
    else if (event.kind == MenuEvent::Kind::press || event.kind == MenuEvent::Kind::release)
        static_cast<void>(
            screens.pointer(event.x, event.y, event.kind == MenuEvent::Kind::press, true)
        );
    else
        return false;
    if (screens.current() != before)
        runtime.pending.emplace_back("Multiplayer screen " + std::string(screens.current()));
    return true;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
