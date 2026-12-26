// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' extension table. A build with no extension leaves the War Room
// entry on the connection screen. A test extension is called only while the
// list is running.

#include "oa/kingdoms/app/extension.hpp"
#include "oa/kingdoms/app/hook_call.hpp"

#include "oa/platform/allocator.hpp"
#include "oa/test/check.hpp"

#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using oa::kingdoms::app::BattleHandover;
using oa::kingdoms::app::Extension;
using oa::kingdoms::app::ExtensionList;
using oa::kingdoms::app::GameReport;
using oa::kingdoms::app::LobbyLaunch;
using oa::kingdoms::app::LobbyRequest;
using oa::kingdoms::app::OnlineEntry;
using oa::kingdoms::app::RegisteredExtension;
using oa::kingdoms::app::RunPaths;
using oa::kingdoms::app::RunningExtensions;
using oa::kingdoms::app::WarRoomBattleStart;
using oa::kingdoms::app::WarRoomLaunchEnd;
using oa::kingdoms::app::HookError;
using oa::kingdoms::app::call_hook;
using oa::kingdoms::app::extension_honours_option;
using oa::kingdoms::app::hand_over_battle;
using oa::kingdoms::app::leave_war_room;
using oa::kingdoms::app::leave_war_room_battle;
using oa::kingdoms::app::notify_run_paths;
using oa::kingdoms::app::offer_lobby_launch;
using oa::kingdoms::app::offer_war_room;
using oa::kingdoms::app::pump_war_room;
using oa::kingdoms::app::registered_extensions;
using oa::kingdoms::app::report_end_of_game;
using oa::kingdoms::app::report_war_room_scores;
using oa::kingdoms::app::shutdown_extensions;
using oa::kingdoms::app::start_war_room_battle;
using oa::kingdoms::app::war_room_dialogue;
using oa::kingdoms::app::war_room_network_available;

struct Probe {
    int inits{0};
    int releases{0};
    int options{0};
    int paths{0};
    int networks{0};
    int online{0};
    int pumps{0};
    int leaves{0};
    int battles_left{0};
    int shutdowns{0};
    int lobby{0};
    int battles{0};
    int reports{0};
    bool honours_answer{false};
    bool network_answer{false};
    const char* refusal{};
    OnlineEntry online_answer{OnlineEntry::unavailable};
    LobbyLaunch lobby_answer{LobbyLaunch::declined};
    bool throw_online{false};
    const char* seen_option{};
    const char* seen_install{};
    const char* seen_player_folder{};
    uint32_t seen_clock{0};
    uint32_t seen_area{0};
    const char* seen_address{};
    const char* seen_player{};
    const char* seen_map{};
    int32_t seen_players{0};
    int32_t seen_winner{0};
    std::vector<std::string>* order{};
    const char* label{};
    oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue* dialogue{};
};

std::vector<std::string> calls;

void note(Probe& probe, const char* what) {
    if (probe.order != nullptr)
        probe.order->push_back(std::string(probe.label) + " " + what);
}

bool probe_honours_option(void* context, const char* option) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.options;
    probe.seen_option = option;
    note(probe, "option");
    return probe.honours_answer;
}

void probe_run_paths(void* context, const RunPaths& paths) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.paths;
    probe.seen_install = paths.install_dir;
    probe.seen_player_folder = paths.player_folder;
    note(probe, "paths");
}

bool probe_network(void* context) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.networks;
    note(probe, "network");
    return probe.network_answer;
}

OnlineEntry probe_online(void* context, const char** reason) {
    auto& probe = *static_cast<Probe*>(context);
    if (probe.online_answer == OnlineEntry::refused)
        *reason = probe.refusal;
    ++probe.online;
    note(probe, "online");
    if (probe.throw_online)
        throw std::runtime_error("online entry refused");
    return probe.online_answer;
}

void probe_pump(void* context, uint32_t clock_ms) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.pumps;
    probe.seen_clock = clock_ms;
    note(probe, "pump");
}

oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue* probe_dialogue(void* context) {
    auto& probe = *static_cast<Probe*>(context);
    note(probe, "dialogue");
    return probe.dialogue;
}

void probe_leave(void* context) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.leaves;
    note(probe, "leave");
}

void probe_battle_left(void* context) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.battles_left;
    note(probe, "battle left");
}

void probe_shutdown(void* context) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.shutdowns;
    note(probe, "shutdown");
}

LobbyLaunch probe_lobby(void* context, const LobbyRequest& request) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.lobby;
    probe.seen_address = request.address;
    probe.seen_player = request.player_name;
    note(probe, "lobby");
    return probe.lobby_answer;
}

void probe_battle(void* context, const BattleHandover& battle) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.battles;
    probe.seen_map = battle.map_name;
    probe.seen_players = battle.players;
    note(probe, "battle");
}

void probe_report(void* context, const GameReport& report) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.reports;
    probe.seen_map = report.map_name;
    probe.seen_winner = report.winner;
    note(probe, "report");
}

void probe_battle_started(void* context, const WarRoomBattleStart& start) {
    auto& probe = *static_cast<Probe*>(context);
    probe.seen_area = start.area_id;
    note(probe, "started");
}

void probe_battle_scores(void* context, const WarRoomLaunchEnd& scores) {
    auto& probe = *static_cast<Probe*>(context);
    probe.seen_area = scores.area_id;
    note(probe, "scores");
}

void init_probe(Extension* table, Probe& probe) {
    ++probe.inits;
    table->context = &probe;
    table->honours_option = probe_honours_option;
    table->run_paths = probe_run_paths;
    table->network_available = probe_network;
    table->online_entry = probe_online;
    table->online_pump = probe_pump;
    table->online_dialogue = probe_dialogue;
    table->online_leave = probe_leave;
    table->war_room_battle_left = probe_battle_left;
    table->shutdown = probe_shutdown;
    table->lobby_launch = probe_lobby;
    table->battle_handover = probe_battle;
    table->end_of_game_report = probe_report;
    table->war_room_battle_started = probe_battle_started;
    table->war_room_battle_scores = probe_battle_scores;
}

Probe early_probe;
Probe later_probe;
Probe kept_probe;

void init_early(Extension* table) {
    init_probe(table, early_probe);
}

void init_later(Extension* table) {
    init_probe(table, later_probe);
}

void init_kept(Extension* table) {
    init_probe(table, kept_probe);
}

void release_probe(void* context) {
    auto& probe = *static_cast<Probe*>(context);
    ++probe.releases;
    note(probe, "release");
}

void reset(Probe& probe) {
    probe = {};
}

const RegisteredExtension kExtensions[] = {
    {"early", init_early, release_probe},
    {"later", init_later, release_probe},
    {"kept", init_kept, nullptr},
};

void check_absent() {
    const Extension empty{};
    OA_CHECK(!extension_honours_option(empty, "--example"));
    notify_run_paths(empty, RunPaths{"/install", "/player"});
    OA_CHECK(!war_room_network_available(empty));
    const auto stayed = offer_war_room(empty);
    OA_CHECK(!stayed.opened);
    OA_CHECK(stayed.notice != nullptr);
    OA_CHECK(std::strcmp(stayed.notice, "The War Room is not in this build.") == 0);
    pump_war_room(empty, 42);
    start_war_room_battle(empty, WarRoomBattleStart{});
    report_war_room_scores(empty, WarRoomLaunchEnd{});
    OA_CHECK(war_room_dialogue(empty) == nullptr);
    leave_war_room(empty);
    leave_war_room_battle(empty);
    shutdown_extensions(empty);
    const LobbyRequest launch{"alpha.example", "Ada"};
    OA_CHECK(offer_lobby_launch(empty, launch) == LobbyLaunch::declined);
    hand_over_battle(empty, BattleHandover{"Athri Cay", 2});
    report_end_of_game(empty, GameReport{"Athri Cay", -1});

    ExtensionList idle(registered_extensions(), false);
    OA_CHECK(!idle.running());
    const auto registered = offer_war_room(idle.table());
    OA_CHECK(!registered.opened);
    OA_CHECK(std::strcmp(registered.notice, "The War Room is not in this build.") == 0);
}

void check_only_while_running() {
    reset(early_probe);
    reset(later_probe);
    reset(kept_probe);
    early_probe.label = "early";
    later_probe.label = "later";
    kept_probe.label = "kept";
    early_probe.order = &calls;
    later_probe.order = &calls;
    kept_probe.order = &calls;
    calls.clear();

    ExtensionList list(std::span(kExtensions, 3), false);
    OA_CHECK(!list.running());
    OA_CHECK(early_probe.inits == 0);
    OA_CHECK(list.context_of("early") == nullptr);
    OA_CHECK(!offer_war_room(list.table()).opened);
    OA_CHECK(early_probe.online == 0);
    OA_CHECK(later_probe.online == 0);

    list.activate();
    OA_CHECK(list.running());
    OA_CHECK(early_probe.inits == 1);
    OA_CHECK(later_probe.inits == 1);
    OA_CHECK(kept_probe.inits == 1);
    OA_CHECK(list.context_of("early") == &early_probe);
    OA_CHECK(list.context_of("kept") == &kept_probe);
    OA_CHECK(list.context_of("missing") == nullptr);
    OA_CHECK(list.context_of(nullptr) == nullptr);

    list.activate();
    OA_CHECK(early_probe.inits == 1);

    kept_probe.online_answer = OnlineEntry::taken;
    const auto taken_last = offer_war_room(list.table());
    OA_CHECK(taken_last.opened);
    OA_CHECK(taken_last.notice == nullptr);
    OA_CHECK(kept_probe.online == 1);
    OA_CHECK(later_probe.online == 0);
    OA_CHECK(early_probe.online == 0);
    OA_CHECK(calls.size() == 1);
    OA_CHECK(calls[0] == "kept online");

    kept_probe.online_answer = OnlineEntry::unavailable;
    later_probe.online_answer = OnlineEntry::taken;
    calls.clear();
    const auto opened = offer_war_room(list.table());
    OA_CHECK(opened.opened);
    OA_CHECK(opened.notice == nullptr);
    OA_CHECK(kept_probe.online == 2);
    OA_CHECK(later_probe.online == 1);
    OA_CHECK(early_probe.online == 0);
    OA_CHECK(calls.size() == 2);
    OA_CHECK(calls[0] == "kept online");
    OA_CHECK(calls[1] == "later online");

    later_probe.online_answer = OnlineEntry::unavailable;
    early_probe.online_answer = OnlineEntry::taken;
    calls.clear();
    OA_CHECK(offer_war_room(list.table()).opened);
    OA_CHECK(kept_probe.online == 3);
    OA_CHECK(later_probe.online == 2);
    OA_CHECK(early_probe.online == 1);
    OA_CHECK(calls.size() == 3);
    OA_CHECK(calls[0] == "kept online");
    OA_CHECK(calls[1] == "later online");
    OA_CHECK(calls[2] == "early online");

    // A refusal gives its own reason and nobody else is asked.
    later_probe.online_answer = OnlineEntry::refused;
    later_probe.refusal = "The yard is closed.";
    calls.clear();
    const auto closed = offer_war_room(list.table());
    OA_CHECK(!closed.opened);
    OA_CHECK(std::strcmp(closed.notice, "The yard is closed.") == 0);
    OA_CHECK(calls == (std::vector<std::string>{"kept online", "later online"}));
    later_probe.refusal = nullptr;
    const auto unexplained = offer_war_room(list.table());
    OA_CHECK(!unexplained.opened);
    OA_CHECK(std::strcmp(unexplained.notice, "The War Room could not open.") == 0);
    later_probe.online_answer = OnlineEntry::unavailable;

    calls.clear();
    OA_CHECK(!war_room_network_available(list.table()));
    OA_CHECK(calls == (std::vector<std::string>{"kept network", "later network", "early network"}));
    later_probe.network_answer = true;
    calls.clear();
    OA_CHECK(war_room_network_available(list.table()));
    OA_CHECK(calls == (std::vector<std::string>{"kept network", "later network"}));
    OA_CHECK(kept_probe.networks == 2 && later_probe.networks == 2 && early_probe.networks == 1);

    // The last extension with a dialogue shows it; without one there is none.
    calls.clear();
    OA_CHECK(war_room_dialogue(list.table()) == nullptr);
    OA_CHECK(
        calls == (std::vector<std::string>{"kept dialogue", "later dialogue", "early dialogue"})
    );
    early_probe.dialogue =
        reinterpret_cast<oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue*>(&early_probe);
    later_probe.dialogue =
        reinterpret_cast<oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue*>(&later_probe);
    calls.clear();
    OA_CHECK(war_room_dialogue(list.table()) == later_probe.dialogue);
    OA_CHECK(calls == (std::vector<std::string>{"kept dialogue", "later dialogue"}));

    later_probe.lobby_answer = LobbyLaunch::started;
    calls.clear();
    const LobbyRequest launch{"alpha.example", "Ada"};
    OA_CHECK(offer_lobby_launch(list.table(), launch) == LobbyLaunch::started);
    OA_CHECK(kept_probe.lobby == 1);
    OA_CHECK(later_probe.lobby == 1);
    OA_CHECK(early_probe.lobby == 0);
    OA_CHECK(std::strcmp(later_probe.seen_address, "alpha.example") == 0);
    OA_CHECK(std::strcmp(later_probe.seen_player, "Ada") == 0);
    OA_CHECK(calls.size() == 2);
    OA_CHECK(calls[0] == "kept lobby");
    OA_CHECK(calls[1] == "later lobby");

    calls.clear();
    hand_over_battle(list.table(), BattleHandover{"Athri Cay", 4});
    OA_CHECK(early_probe.battles == 1);
    OA_CHECK(later_probe.battles == 1);
    OA_CHECK(kept_probe.battles == 1);
    OA_CHECK(early_probe.seen_players == 4);
    OA_CHECK(std::strcmp(early_probe.seen_map, "Athri Cay") == 0);
    OA_CHECK(calls.size() == 3);
    OA_CHECK(calls[0] == "early battle");
    OA_CHECK(calls[1] == "later battle");
    OA_CHECK(calls[2] == "kept battle");

    calls.clear();
    later_probe.honours_answer = true;
    OA_CHECK(extension_honours_option(list.table(), "--example"));
    OA_CHECK(kept_probe.options == 1 && later_probe.options == 1 && early_probe.options == 0);
    OA_CHECK(std::strcmp(later_probe.seen_option, "--example") == 0);
    OA_CHECK(calls.size() == 2 && calls[0] == "kept option" && calls[1] == "later option");

    calls.clear();
    notify_run_paths(list.table(), RunPaths{"/game", "/user"});
    OA_CHECK(early_probe.paths == 1 && later_probe.paths == 1 && kept_probe.paths == 1);
    OA_CHECK(std::strcmp(early_probe.seen_install, "/game") == 0);
    OA_CHECK(std::strcmp(early_probe.seen_player_folder, "/user") == 0);
    OA_CHECK(calls.size() == 3 && calls[0] == "early paths" && calls[2] == "kept paths");

    calls.clear();
    pump_war_room(list.table(), 123);
    OA_CHECK(early_probe.pumps == 1 && later_probe.pumps == 1 && kept_probe.pumps == 1);
    OA_CHECK(early_probe.seen_clock == 123);
    OA_CHECK(calls.size() == 3 && calls[0] == "early pump" && calls[2] == "kept pump");

    // Every extension hears of a launched battle's start and of its running scores.
    calls.clear();
    WarRoomBattleStart start{};
    start.area_id = 11;
    start_war_room_battle(list.table(), start);
    OA_CHECK(calls == (std::vector<std::string>{"early started", "later started", "kept started"}));
    OA_CHECK(early_probe.seen_area == 11 && kept_probe.seen_area == 11);
    calls.clear();
    WarRoomLaunchEnd scores{};
    scores.area_id = 12;
    report_war_room_scores(list.table(), scores);
    OA_CHECK(calls == (std::vector<std::string>{"early scores", "later scores", "kept scores"}));
    OA_CHECK(early_probe.seen_area == 12 && kept_probe.seen_area == 12);

    calls.clear();
    leave_war_room_battle(list.table());
    OA_CHECK(early_probe.battles_left == 1);
    OA_CHECK(later_probe.battles_left == 1);
    OA_CHECK(kept_probe.battles_left == 1);
    OA_CHECK(calls.size() == 3);

    calls.clear();
    leave_war_room(list.table());
    OA_CHECK(early_probe.leaves == 1 && later_probe.leaves == 1 && kept_probe.leaves == 1);
    OA_CHECK(calls.size() == 3 && calls[0] == "kept leave" && calls[2] == "early leave");

    calls.clear();
    shutdown_extensions(list.table());
    OA_CHECK(early_probe.shutdowns == 1 && later_probe.shutdowns == 1 && kept_probe.shutdowns == 1);
    OA_CHECK(calls.size() == 3 && calls[0] == "kept shutdown" && calls[2] == "early shutdown");

    calls.clear();
    report_end_of_game(list.table(), GameReport{"Athri Cay", 2});
    OA_CHECK(early_probe.reports == 1);
    OA_CHECK(later_probe.reports == 1);
    OA_CHECK(kept_probe.reports == 1);
    OA_CHECK(early_probe.seen_winner == 2);
    OA_CHECK(calls.size() == 3);
    OA_CHECK(calls[0] == "early report");
    OA_CHECK(calls[1] == "later report");
    OA_CHECK(calls[2] == "kept report");

    later_probe.throw_online = true;
    calls.clear();
    bool threw = false;
    try {
        (void)offer_war_room(list.table());
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::strcmp(error.what(), "online entry refused") == 0);
    }
    OA_CHECK(threw);
    OA_CHECK(kept_probe.online == 6);
    OA_CHECK(later_probe.online == 5);
    OA_CHECK(early_probe.online == 1);
    later_probe.throw_online = false;

    const int early_online = early_probe.online;
    kept_probe.online_answer = OnlineEntry::taken;
    const int kept_online = kept_probe.online;
    calls.clear();
    list.deactivate();
    OA_CHECK(!list.running());
    OA_CHECK(early_probe.releases == 1);
    OA_CHECK(later_probe.releases == 1);
    OA_CHECK(kept_probe.releases == 0);
    OA_CHECK(calls.size() == 2);
    OA_CHECK(calls[0] == "later release");
    OA_CHECK(calls[1] == "early release");
    OA_CHECK(list.table().online_entry == nullptr);
    OA_CHECK(list.table().lobby_launch == nullptr);
    OA_CHECK(list.table().battle_handover == nullptr);
    OA_CHECK(list.table().end_of_game_report == nullptr);
    OA_CHECK(list.context_of("early") == nullptr);
    OA_CHECK(list.context_of("kept") == nullptr);
    OA_CHECK(kept_probe.online == kept_online);
    OA_CHECK(!offer_war_room(list.table()).opened);
    OA_CHECK(
        std::strcmp(offer_war_room(list.table()).notice, "The War Room is not in this build.") == 0
    );
    OA_CHECK(early_probe.online == early_online);

    list.activate();
    OA_CHECK(early_probe.inits == 2);
    OA_CHECK(later_probe.inits == 2);
    OA_CHECK(kept_probe.inits == 1);
    OA_CHECK(list.context_of("kept") == &kept_probe);
    list.deactivate();
    OA_CHECK(early_probe.releases == 2);
    OA_CHECK(kept_probe.inits == 1);
}

Probe owned_probe;
int partial_calls{0};
bool partial_saw_dirty{false};

void init_owned(Extension* table) {
    ++owned_probe.inits;
    table->context = &owned_probe;
}

void init_throws(Extension*) {
    throw std::runtime_error("second init failed");
}

void release_owned_probe(void* context) {
    ++static_cast<Probe*>(context)->releases;
}

void init_partial(Extension* table) {
    ++partial_calls;
    if (partial_calls == 1) {
        table->online_entry = probe_online;
        table->lobby_launch = probe_lobby;
        table->battle_handover = probe_battle;
        table->end_of_game_report = probe_report;
        table->context = &owned_probe;
        throw std::runtime_error("init stopped");
    }
    partial_saw_dirty = table->online_entry != nullptr || table->lobby_launch != nullptr ||
                        table->battle_handover != nullptr || table->end_of_game_report != nullptr ||
                        table->context != nullptr;
    init_probe(table, owned_probe);
}

OnlineEntry throw_online_message(void*, const char**) {
    throw std::runtime_error("online entry refused");
}

OnlineEntry throw_other(void*, const char**) {
    throw 1;
}

void check_destructor_releases() {
    reset(owned_probe);
    const RegisteredExtension row{"owned", init_owned, release_owned_probe};
    {
        ExtensionList list(std::span(&row, 1), true);
        OA_CHECK(list.running());
        OA_CHECK(owned_probe.inits == 1);
        OA_CHECK(owned_probe.releases == 0);
    }
    OA_CHECK(owned_probe.releases == 1);
}

void check_constructor_releases() {
    reset(owned_probe);
    const RegisteredExtension rows[] = {
        {"owned", init_owned, release_owned_probe},
        {"second", init_throws, release_owned_probe},
    };
    bool threw = false;
    try {
        ExtensionList list(std::span(rows, 2), true);
        (void)list;
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::strcmp(error.what(), "second init failed") == 0);
    }
    OA_CHECK(threw);
    OA_CHECK(owned_probe.inits == 1);
    OA_CHECK(owned_probe.releases == 1);
}

void check_retry_after_stopped_init() {
    reset(owned_probe);
    partial_calls = 0;
    partial_saw_dirty = false;
    const RegisteredExtension row{"partial", init_partial, release_owned_probe};
    ExtensionList list(std::span(&row, 1), false);
    bool threw = false;
    try {
        list.activate();
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::strcmp(error.what(), "init stopped") == 0);
    }
    OA_CHECK(threw);
    OA_CHECK(!list.running());
    list.activate();
    OA_CHECK(list.running());
    OA_CHECK(!partial_saw_dirty);
    OA_CHECK(owned_probe.inits == 1);
    OA_CHECK(list.context_of("partial") == &owned_probe);
}

void check_call_hook_resets() {
    HookError error;
    Extension table{};
    table.online_entry = throw_online_message;
    const char* reason = nullptr;
    const OnlineEntry refused = call_hook<&Extension::online_entry>(table, error, &reason);
    OA_CHECK(refused == OnlineEntry::unavailable);
    OA_CHECK(error.caught);
    OA_CHECK(error.message == "online entry refused");

    table.online_entry = nullptr;
    const OnlineEntry quiet = call_hook<&Extension::online_entry>(table, error, &reason);
    OA_CHECK(quiet == OnlineEntry::unavailable);
    OA_CHECK(!error.caught);
    OA_CHECK(error.message.empty());
}

void check_other_exception() {
    Extension table{};
    table.online_entry = throw_other;
    bool threw = false;
    try {
        (void)offer_war_room(table);
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::strcmp(error.what(), "an exception that is not a std::exception") == 0);
    }
    OA_CHECK(threw);
}

void check_missing_init() {
    const RegisteredExtension broken{"broken", nullptr, nullptr};
    bool threw = false;
    try {
        ExtensionList list(std::span(&broken, 1), true);
        (void)list;
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::string(error.what()) == "the extension broken registers no init");
    }
    OA_CHECK(threw);

    const RegisteredExtension unnamed{nullptr, nullptr, nullptr};
    threw = false;
    try {
        ExtensionList list(std::span(&unnamed, 1), true);
        (void)list;
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::string(error.what()) == "the extension (unnamed) registers no init");
    }
    OA_CHECK(threw);
}

void check_table_storage() {
    const auto before = oa::platform::heap_stats();
    {
        const ExtensionList empty({}, true);
        const auto live = oa::platform::heap_stats();
        OA_CHECK(live.live_blocks == before.live_blocks + 1);
        OA_CHECK(live.live_bytes > before.live_bytes);
    }
    const auto after = oa::platform::heap_stats();
    OA_CHECK(after.live_blocks == before.live_blocks);
    OA_CHECK(after.live_bytes == before.live_bytes);
}

void check_this_build_starts() {
    const RunningExtensions online;
    const auto stayed = offer_war_room(online.table());
    if (online.table().online_entry == nullptr) {
        OA_CHECK(!stayed.opened);
        OA_CHECK(std::strcmp(stayed.notice, "The War Room is not in this build.") == 0);
    } else if (stayed.opened) {
        leave_war_room(online.table());
        shutdown_extensions(online.table());
    }
}

} // namespace

int main() {
    OA_CHECK(oa::kingdoms::app::kingdoms_extension_api_version == 10);
    OA_CHECK(OA_KINGDOMS_EXTENSION_API_VERSION == 10);
    check_absent();
    check_only_while_running();
    check_destructor_releases();
    check_constructor_releases();
    check_retry_after_stopped_init();
    check_call_hook_resets();
    check_other_exception();
    check_missing_init();
    check_table_storage();
    check_this_build_starts();
    return oa::test::check_exit_status();
}
