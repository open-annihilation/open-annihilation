// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The console's cheat gate against the running app: the flag each mission
// start sets, the chat line's command mask, where a cheat's echo goes, the
// Game Settings sheet's Cheat Codes row, and what each cheat does to the
// running match in a campaign and a skirmish.
#include "oa/app/runtime.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "match_fault.hpp"

#include "oa/audio/unit_announcements.hpp"
#include "oa/data/campaign/campaign_file.hpp"
#include "oa/sim/scenario/commander_rules.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/simulation_state.hpp"
#include "oa/sim/weapon_execution/weapon_launch.hpp"
#include "oa/ui/console/console.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/frontend/ingame_menu.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

namespace oa::app {

namespace console = oa::ui::console;

namespace {

void require(bool ok, const std::string& what) {
    if (!ok)
        throw std::runtime_error("console cheat check: " + what);
}

// "<name> " as the chat formatter starts a line the local player sends.
std::string speaker_prefix(const oa::World& world) {
    const auto& name = world.game.players[world.game.local_player_index].second_name;
    return "<" + std::string(name, strnlen(name, sizeof name)) + "> ";
}

bool last_line_is(const std::vector<std::string>& lines, std::string_view text) {
    return !lines.empty() && lines.back() == text;
}

bool logged(const std::vector<std::string>& lines, std::string_view text) {
    return std::find(lines.begin(), lines.end(), text) != lines.end();
}

bool developer(const oa::Game& game) {
    return (console::console_flags(game) & console::console_flag::developer) != 0;
}

/// The sight rules the LOS cheats switch: mapping, line of sight and its type.
constexpr uint8_t kSightRules = console::visibility_flag::mapping |
                                console::visibility_flag::line_of_sight |
                                console::visibility_flag::los_type;

/// The damage a test shot deals before the damage cheats change it.
constexpr int32_t kTestShotDamage = 1000;

/// The folder below the save root that "+MakePoster" writes to in the check.
constexpr const char* kPosterFolder = "cheat-posters";

/// Counts live units in a match.
std::size_t live_unit_count(const oa::sim::match_runtime::Match& match) {
    std::size_t count = 0;
    for (const auto& slot : match.world().slots)
        if (slot.unit != nullptr && slot.record.type_index != 0 &&
            (slot.record.flags & OA_UNIT_FLAG_LIVE) != 0)
            ++count;
    return count;
}

/// Tests whether a message logged at or after `from` contains `text`.
bool lines_contain(const std::vector<std::string>& lines, std::size_t from, std::string_view text) {
    for (std::size_t index = from; index < lines.size(); ++index)
        if (lines[index].find(text) != std::string::npos)
            return true;
    return false;
}

char upper_ascii(char letter) {
    return letter >= 'a' && letter <= 'z' ? static_cast<char>(letter - 'a' + 'A') : letter;
}

bool same_unit_name(const char* unit, const char* wanted) {
    while (*unit != '\0' && *wanted != '\0' && upper_ascii(*unit) == upper_ascii(*wanted)) {
        ++unit;
        ++wanted;
    }
    return *unit == '\0' && *wanted == '\0';
}

/// A unit name the spawn check can type as one token. A commander or a kbot
/// when the data has one, otherwise the first name with no space.
const char* spawn_unit_name(const oa::World& world) {
    for (const char* wanted : {"ARMCOM", "CORCOM", "ARMPW", "CORAK"})
        for (uint32_t type = 1; type < world.unit_def_count; ++type)
            if (same_unit_name(world.unit_defs[type].unit_name, wanted))
                return world.unit_defs[type].unit_name;
    for (uint32_t type = 1; type < world.unit_def_count; ++type) {
        const char* unit = world.unit_defs[type].unit_name;
        if (unit[0] == '\0')
            continue;
        bool spaced = false;
        for (const char* letter = unit; *letter != '\0'; ++letter)
            spaced = spaced || *letter == ' ';
        if (!spaced)
            return unit;
    }
    return nullptr;
}

} // namespace

void Runtime::check_console_skirmish_cheats(const std::function<void(const char*)>& enter_line) {
    require(
        match_session_kind() == oa::data::campaign::SessionKind::skirmish &&
            session_cheats_allowed_,
        "the skirmish start did not allow cheats"
    );
    oa::World& world = match_->state();
    oa::Game& game = world.game;
    require(!developer(game), "the developer passphrase is already set");
    const console::Console* con = match_console();
    require(
        con != nullptr && console::console_chat_mask(con) ==
                              (console::command_class::option | console::command_class::cheat |
                               console::command_class::private_echo),
        "the skirmish chat line does not run options and cheats"
    );
    const auto prefix = speaker_prefix(world);
    const auto viewer = game.viewpoint_player;
    const float metal = game.players[viewer].metal;
    const auto mode = game.chat_mode;
    enter_line("+atm");
    // The console adds its ATM amount: 1000, or a mod profile's.
    const float atm = con->atm_amount;
    require(game.players[viewer].metal == metal + atm, "+atm did not add the ATM amount of metal");
    require(last_line_is(match_message_lines(), prefix + "+atm"), "+atm was not echoed");
    require(game.chat_mode == mode, "the cheat's echo left its chat mode set");
    enter_line("+xyzzy");
    require(
        last_line_is(match_message_lines(), prefix + "+xyzzy"),
        "an unknown +word was not sent as chat"
    );
    const auto effects = check_console_cheat_effects(enter_line, false);

    show_match_pause_menu();
    activate_pause_gadget("MISSION");
    require(match_hud_.has_value(), "MISSION left no panel");
    std::vector<std::string> rows;
    for (const auto& gadget : match_hud_->layout.gadgets)
        if (const auto* label = std::get_if<oa::ui::gui_layout::LabelFields>(&gadget.fields))
            rows.push_back(label->text);
    require(
        logged(rows, "Difficulty:") && logged(rows, "Max Units:") && !logged(rows, "Cheat Codes:"),
        "MISSION did not open the skirmish's Game Settings sheet"
    );
    renderer::Surface sheet;
    compose_match_frame(sheet);
    const fs::path report_directory = "local/reports";
    fs::create_directories(report_directory);
    write_ppm(report_directory / "native-game-settings.ppm", sheet);
    activate_pause_gadget("OK");
    require(
        match_paused_ && match_hud_.has_value() &&
            std::any_of(
                match_hud_->layout.gadgets.begin(),
                match_hud_->layout.gadgets.end(),
                [](const auto& gadget) { return gadget.common.name == "MISSION"; }
            ),
        "the sheet's OK did not return to the options panel"
    );
    resume_match_pause();
    check_console_takeover_and_spawn(enter_line);
    std::cout << "console cheat check: a skirmish runs +atm and echoes it to everyone, sends an "
                 "unknown +word as chat and shows its Game Settings without Cheat Codes; "
              << effects << "; +control and +ai take a player and hand it back, and a unit name "
              << "refuses a missing player\n";
}

void Runtime::check_console_campaign_cheats() {
    require(
        match_session_kind() == oa::data::campaign::SessionKind::campaign &&
            session_cheats_allowed_,
        "the campaign start did not allow cheats"
    );
    oa::World& world = match_->state();
    oa::Game& game = world.game;
    require(!developer(game), "the developer passphrase is already set");
    const console::Console* con = match_console();
    require(
        con != nullptr && console::console_chat_mask(con) ==
                              (console::command_class::option | console::command_class::cheat |
                               console::command_class::private_echo),
        "the campaign chat line does not run options and cheats"
    );
    const auto prefix = speaker_prefix(world);
    const auto viewer = game.viewpoint_player;
    const float metal = game.players[viewer].metal;
    const auto mode = game.chat_mode;
    const auto enter_line = [this](const char* line) { enter_console_check_line(line); };
    enter_line("+atm");
    require(
        game.players[viewer].metal == metal + con->atm_amount,
        "+atm did not add the ATM amount of metal in a campaign"
    );
    require(last_line_is(match_message_lines(), prefix + "+atm"), "+atm was not echoed");
    require(game.chat_mode == mode, "the cheat's echo left its chat mode set");
    const auto clock = console::console_flags(game) & console::console_flag::clock;
    enter_line("+clock");
    require(
        (console::console_flags(game) & console::console_flag::clock) != clock,
        "+clock did not run in a campaign"
    );
    enter_line("+clock");
    const auto effects = check_console_cheat_effects(enter_line, true);
    const auto sung = check_console_sing_command(enter_line);
    check_console_takeover_and_spawn(enter_line);
    require(!developer(game), "a cheat set the developer passphrase");
    std::cout << "console cheat check: a campaign runs +atm and echoes it, runs +clock; " << effects
              << "; +sing " << sung
              << "; +control and +ai take a player and hand it back, and a unit name refuses a "
                 "missing player\n";
}

void Runtime::check_console_takeover_and_spawn(const std::function<void(const char*)>& enter_line) {
    oa::World& world = match_->state();
    oa::Game& game = world.game;
    const uint8_t local = game.local_player_index;
    uint8_t other = OA_PLAYER_COUNT;
    for (uint8_t index = 0; index < OA_PLAYER_COUNT && other == OA_PLAYER_COUNT; ++index)
        if (index != local && sim::simulation_state::player_slot_active(index, game.players[index]))
            other = index;
    require(other != OA_PLAYER_COUNT, "no other player to take over");
    const auto line = [&](const std::string& text) { enter_line(text.c_str()); };

    line("+control " + std::to_string(other));
    require(
        game.local_player_index == other && game.viewpoint_player == other,
        "+control did not take the other player"
    );
    line("+control " + std::to_string(local));
    require(
        game.local_player_index == local && game.viewpoint_player == local,
        "+control did not hand the player back"
    );

    // A computer seated in the game is already a computer. +AI says so and
    // leaves them, including when a human beside them is handed back.
    const auto computer_status = game.players[other].status;
    auto* computer_info = oa::world_player_info(&world, &game.players[other]);
    const auto computer_state =
        computer_info != nullptr ? computer_info->state : static_cast<uint8_t>(0);
    const auto noticed = match_message_lines().size();
    line("+ai " + std::to_string(other));
    require(
        game.players[other].status == computer_status &&
            (computer_info == nullptr || computer_info->state == computer_state),
        "+ai changed a computer player"
    );
    require(
        lines_contain(match_message_lines(), noticed, "Already a computer player"),
        "+ai on a computer player said nothing"
    );

    const auto mine_status = game.players[local].status;
    auto* mine_info = oa::world_player_info(&world, &game.players[local]);
    const auto mine_state = mine_info != nullptr ? mine_info->state : mine_status;
    line("+ai " + std::to_string(local));
    require(game.players[local].status != mine_status, "+ai did not take the local player");
    line("+ai " + std::to_string(local));
    require(
        game.players[local].status == mine_status &&
            (mine_info == nullptr || mine_info->state == mine_state),
        "+ai did not hand the local player back"
    );
    require(
        game.players[other].status == computer_status &&
            (computer_info == nullptr || computer_info->state == computer_state),
        "+ai's hand-back changed the computer player"
    );

    const char* found = spawn_unit_name(world);
    require(found != nullptr, "the match has no unit name to spawn");
    const std::string name(found, strnlen(found, sizeof oa::UnitDef::unit_name));
    const auto before = live_unit_count(*match_);
    const auto noticed_at = match_message_lines().size();
    line("+" + name + " 99");
    require(live_unit_count(*match_) == before, "+UNITNAME for a missing player created a unit");
    require(
        lines_contain(match_message_lines(), noticed_at, "No such player"),
        "+UNITNAME for a missing player said nothing"
    );

    const oa::Unit* anchor = nullptr;
    for (const auto& slot : match_->world().slots)
        if (anchor == nullptr && slot.unit != nullptr && slot.record.type_index != 0 &&
            slot.record.owner_index == local && (slot.record.flags & OA_UNIT_FLAG_LIVE) != 0)
            anchor = &slot.record;
    if (anchor != nullptr) {
        constexpr int32_t kBeside = 128 << 16;
        game.cursor_position = anchor->position;
        const int64_t limit = static_cast<int64_t>(game.map_pixel_width) << 16;
        if (static_cast<int64_t>(game.cursor_position.x) + kBeside < limit)
            game.cursor_position.x += kBeside;
        else if (game.cursor_position.x >= kBeside)
            game.cursor_position.x -= kBeside;
    }
    const auto spawned_at = match_message_lines().size();
    line("+" + name);
    const bool spawned = live_unit_count(*match_) > before;
    const bool refused = lines_contain(match_message_lines(), spawned_at, "spawn:");
    require(spawned || refused, "+UNITNAME neither created a unit nor said why");
}

void Runtime::check_console_network_takeover(
    Runtime& peer, const std::function<void(bool)>& advance
) {
    constexpr int kNetworkCheatWait = 200;
    oa::World& world = match_->state();
    oa::Game& game = world.game;
    const bool allowed = session_cheats_allowed_;
    const auto wait = [&](const auto& done, const char* what) {
        for (int i = 0; i < kNetworkCheatWait && !done(); ++i)
            advance(true);
        require(done(), what);
    };
    const auto count_line = [](Runtime& side, std::string_view sought) {
        int count = 0;
        for (const auto& row : side.match_message_lines())
            count += row == sought ? 1 : 0;
        return count;
    };
    const auto flag_on = [](Runtime& side) {
        return (console::console_flags(side.match_->state().game) &
                console::console_flag::shoot_all) != 0;
    };
    const auto prefix = speaker_prefix(world);
    // +ShootAll changes who units fire at, so both machines run it. Turn it
    // back off before the wait, or the units keep firing while the line travels.
    const bool shoot = flag_on(*this);
    const std::string shoot_line = prefix + "+shootall";
    const int shoot_seen = count_line(peer, shoot_line);
    enter_console_check_line("+shootall");
    require(flag_on(*this) != shoot, "+shootall did not run");
    enter_console_check_line("+shootall");
    require(flag_on(*this) == shoot, "+shootall did not turn back");
    wait(
        [&] { return count_line(peer, shoot_line) >= shoot_seen + 2 && flag_on(peer) == shoot; },
        "+shootall did not run on the peer and turn back"
    );

    const uint8_t mine = game.local_player_index;
    const auto mine_status = game.players[mine].status;
    const uint32_t mine_id = game.players[mine].player_id;
    // The same person is a different slot on each machine: each human is
    // seated at slot 0 on their own. Follow the player id.
    const auto slot_for_id = [](const oa::Game& players, uint32_t id) -> int {
        for (uint8_t index = 0; index < OA_PLAYER_COUNT; ++index)
            if (players.players[index].in_use != 0 && players.players[index].player_id == id)
                return static_cast<int>(index);
        return -1;
    };
    uint8_t other_status[OA_PLAYER_COUNT];
    uint8_t other_state[OA_PLAYER_COUNT];
    uint8_t other_known[OA_PLAYER_COUNT];
    uint8_t peer_other_status[OA_PLAYER_COUNT];
    uint8_t peer_other_state[OA_PLAYER_COUNT];
    uint8_t peer_other_known[OA_PLAYER_COUNT];
    for (uint8_t index = 0; index < OA_PLAYER_COUNT; ++index) {
        other_status[index] = game.players[index].status;
        const auto* info = oa::world_player_info(&world, &game.players[index]);
        other_known[index] = info != nullptr ? 1 : 0;
        other_state[index] = info != nullptr ? info->state : static_cast<uint8_t>(0);
        peer_other_status[index] = peer.match_->state().game.players[index].status;
        const auto* remote_info =
            oa::world_player_info(&peer.match_->state(), &peer.match_->state().game.players[index]);
        peer_other_known[index] = remote_info != nullptr ? 1 : 0;
        peer_other_state[index] =
            remote_info != nullptr ? remote_info->state : static_cast<uint8_t>(0);
    }
    oa::Game& remote_game = peer.match_->state().game;
    const int peer_found = slot_for_id(remote_game, mine_id);
    require(peer_found >= 0, "the peer has no copy of this player");
    const auto peer_slot = static_cast<uint8_t>(peer_found);
    const auto peer_status = remote_game.players[peer_slot].status;
    const auto peer_state_of = [&] {
        const auto* info = oa::world_player_info(
            &peer.match_->state(), &peer.match_->state().game.players[peer_slot]
        );
        return info != nullptr ? info->state : static_cast<uint8_t>(0);
    };
    const auto peer_state = peer_state_of();
    const std::string ai = "+ai " + std::to_string(static_cast<unsigned>(mine));
    const std::string ai_line = prefix + ai;
    const int ai_seen = count_line(peer, ai_line);
    if (allowed) {
        // +AI hands over the player this machine runs, and nothing on the
        // peer: each player runs it on their own machine. The line still
        // reaches the peer as chat.
        const auto peer_unchanged = [&] {
            const auto& copy = peer.match_->state().game.players[peer_slot];
            return copy.status == peer_status && peer_state_of() == peer_state;
        };
        enter_console_check_line(ai.c_str());
        require(game.players[mine].status != mine_status, "+ai did not take the local player");
        wait(
            [&] { return count_line(peer, ai_line) >= ai_seen + 1; },
            "+ai's line did not reach the peer"
        );
        require(peer_unchanged(), "+ai changed the peer's copy of the player");
        enter_console_check_line(ai.c_str());
        require(game.players[mine].status == mine_status, "+ai did not hand the local player back");
        wait(
            [&] { return count_line(peer, ai_line) >= ai_seen + 2; },
            "+ai's second line did not reach the peer"
        );
        require(peer_unchanged(), "+ai changed the peer's copy of the player");
    } else {
        enter_console_check_line(ai.c_str());
        require(game.players[mine].status == mine_status, "+ai ran with cheats disallowed");
        for (int waited = 0; waited < kNetworkCheatWait && count_line(peer, ai_line) == ai_seen;
             ++waited)
            advance(true);
        require(
            peer.match_->state().game.players[peer_slot].status == peer_status &&
                peer_state_of() == peer_state,
            "+ai changed the peer with cheats disallowed"
        );
    }
    // A computer seated beside this player, and every other person, stays as
    // they were. Handing this player back does not take their controller.
    // The same slot number is a different person on the peer.
    for (uint8_t slot = 0; slot < OA_PLAYER_COUNT; ++slot) {
        if (game.players[slot].in_use != 0 && game.players[slot].player_id == mine_id)
            continue;
        require(game.players[slot].status == other_status[slot], "+ai changed another player");
        if (other_known[slot] != 0) {
            const auto* kept = oa::world_player_info(&world, &game.players[slot]);
            require(
                kept != nullptr && kept->state == other_state[slot],
                "+ai changed another player's record"
            );
        }
    }
    for (uint8_t slot = 0; slot < OA_PLAYER_COUNT; ++slot) {
        const auto& remote_player = peer.match_->state().game.players[slot];
        if (remote_player.in_use != 0 && remote_player.player_id == mine_id)
            continue;
        require(
            remote_player.status == peer_other_status[slot],
            "+ai changed another player on the peer"
        );
        if (peer_other_known[slot] != 0) {
            const auto* kept = oa::world_player_info(&peer.match_->state(), &remote_player);
            require(
                kept != nullptr && kept->state == peer_other_state[slot],
                "+ai changed another player's record on the peer"
            );
        }
    }
    require(
        peer.match_->state().game.players[peer_slot].status == OA_PLAYER_STATUS_MIRRORED,
        "the peer's copy of this player is not mirrored"
    );

    uint8_t target = OA_PLAYER_COUNT;
    for (uint8_t index = 0; index < OA_PLAYER_COUNT; ++index)
        if (index != mine && sim::simulation_state::player_slot_active(index, game.players[index]))
            target = index;
    require(target != OA_PLAYER_COUNT, "no other player to control");
    const auto peer_index = peer.match_->state().game.local_player_index;
    const std::string control = "+control " + std::to_string(static_cast<unsigned>(target));
    const std::string control_line = prefix + control;
    if (allowed) {
        enter_console_check_line(control.c_str());
        require(game.local_player_index == target, "+control did not take the other player");
        enter_console_check_line(
            ("+control " + std::to_string(static_cast<unsigned>(mine))).c_str()
        );
        require(game.local_player_index == mine, "+control did not hand the player back");
        // The command runs before the line is shown, so the echo carries the
        // player just taken, not the one who typed it.
        wait(
            [&] {
                const auto lines = peer.match_message_lines();
                return std::any_of(lines.begin(), lines.end(), [&](const std::string& row) {
                    return row.find(control) != std::string::npos;
                });
            },
            "+control did not reach the peer"
        );
    } else {
        enter_console_check_line(control.c_str());
        require(game.local_player_index == mine, "+control ran with cheats disallowed");
        for (int waited = 0;
             waited < kNetworkCheatWait && !logged(peer.match_message_lines(), control_line);
             ++waited)
            advance(true);
    }
    require(
        peer.match_->state().game.local_player_index == peer_index,
        "+control changed the peer's player"
    );
    std::cout << "console cheat check: +shootall ran on both machines; +ai "
              << (allowed ? "took this player and handed it back" : "was refused")
              << " without changing the peer's player; +control stayed on this machine\n";
}

std::string Runtime::check_console_cheat_effects(
    const std::function<void(const char*)>& enter_line, bool start_strike
) {
    namespace visibility_flag = console::visibility_flag;
    namespace console_flag = console::console_flag;
    namespace game_audio = oa::audio::game_audio;
    oa::World& world = match_->state();
    oa::Game& game = world.game;
    const uint8_t local = game.local_player_index;
    const console::Console* con = match_console();
    require(
        con != nullptr && (console::console_chat_mask(con) & console::command_class::cheat) != 0,
        "the chat line does not run cheats"
    );
    require(
        game.viewpoint_player == local && match_view_player() == local,
        "the match does not view the local player"
    );
    const auto line = [&](const std::string& text) { enter_line(text.c_str()); };
    const auto flag_on = [&](uint16_t bit) { return (console::console_flags(game) & bit) != 0; };
    const auto sight = [&] { return static_cast<uint8_t>(game.visibility_flags & kSightRules); };
    const auto sight_at_start = sight();
    // The live units of other players than the viewed one that the view
    // does not show.
    const auto hidden_units = [&] {
        std::size_t count = 0;
        const auto viewer = match_view_player();
        for (const auto& slot : match_->world().slots)
            if (slot.unit != nullptr && slot.record.type_index != 0 &&
                slot.record.owner_index != viewer && (slot.record.flags & OA_UNIT_FLAG_LIVE) != 0 &&
                !match_->unit_shown(viewer, slot.unit_index))
                ++count;
        return count;
    };
    // Whether a unit of `owner` answers when selected: only the viewed
    // player's units speak.
    const auto speaks = [&](uint8_t owner) {
        oa::sim::unit_spawn::Slot* speaker = nullptr;
        for (auto& slot : match_->world().slots)
            if (speaker == nullptr && slot.unit != nullptr && slot.record.type_index != 0 &&
                slot.record.owner_index == owner && (slot.record.flags & OA_UNIT_FLAG_LIVE) != 0)
                speaker = &slot;
        require(speaker != nullptr, "player " + std::to_string(owner) + " has no live unit");
        // The queue is emptied first, so that only this request is presented.
        for (std::size_t pump = 0; pump < game_audio::AnnouncementQueue::capacity; ++pump)
            std::ignore = offline_services_.pump_announcements();
        offline_services_.command_sound(
            *speaker, static_cast<uint32_t>(game_audio::UnitAnnouncementCategory::select)
        );
        const auto presented = offline_services_.pump_announcements();
        return std::any_of(presented.begin(), presented.end(), [&](const auto& event) {
            return event.unit_index == speaker->unit_index;
        });
    };
    std::vector<std::string> done;

    // +ATM: the viewed player's metal and energy grow by the console's amount.
    {
        const auto& player = game.players[game.viewpoint_player];
        const float metal = player.metal;
        const float energy = player.energy;
        enter_line("+atm");
        require(
            player.metal == metal + con->atm_amount && player.energy == energy + con->atm_amount,
            "+atm did not add its amount of metal and energy to the viewed player"
        );
        done.push_back("+atm added its amount");
    }

    // +Radar: the minimap shows every unit, in radar contact or not.
    {
        ensure_radar_surfaces();
        compose_radar_final();
        const auto contacts = radar_state_.hot_unit_count;
        std::size_t units = 0;
        for (uint32_t slot = 0; slot < world.unit_slot_count; ++slot)
            units += world.units[slot].type_index != 0 ? 1U : 0U;
        enter_line("+radar");
        require(flag_on(console_flag::full_radar), "+radar did not turn full radar on");
        compose_radar_final();
        const auto everyone = radar_state_.hot_unit_count;
        require(
            everyone == std::min(units, radar_state_.hot_units.size()) && everyone > contacts,
            "+radar did not put every unit on the minimap"
        );
        enter_line("+radar");
        compose_radar_final();
        require(
            !flag_on(console_flag::full_radar) && radar_state_.hot_unit_count == contacts,
            "+radar did not take the units out of contact off the minimap again"
        );
        done.push_back(
            "+radar showed " + std::to_string(everyone) + " units for " + std::to_string(contacts)
        );
    }

    // +View: the match views another player, whose stores +ATM fills and
    // whose units speak; +View back returns to the local player.
    {
        uint8_t other = OA_PLAYER_COUNT;
        for (uint8_t index = 0; index < OA_PLAYER_COUNT && other == OA_PLAYER_COUNT; ++index)
            if (index != local &&
                sim::simulation_state::player_slot_active(index, game.players[index]))
                other = index;
        require(other != OA_PLAYER_COUNT, "no other player is in the game");
        require(speaks(local) && !speaks(other), "the local view does not hear its own units only");
        line("+view " + std::to_string(other));
        require(
            game.viewpoint_player == other && match_view_player() == other,
            "+view did not move the view to the other player"
        );
        // The view now hides what the viewed player cannot see.
        const auto hidden_from_other = hidden_units();
        require(hidden_from_other > 0, "+view did not hide what the viewed player cannot see");
        const float metal = game.players[other].metal;
        enter_line("+atm");
        require(
            game.players[other].metal == metal + con->atm_amount,
            "+atm did not fill the viewed player's stores"
        );
        require(
            speaks(other) && !speaks(local), "+view did not let the viewed player's units speak"
        );
        line("+view " + std::to_string(local));
        require(
            game.viewpoint_player == local && match_view_player() == local && speaks(local),
            "+view did not move the view back"
        );
        done.push_back(
            "+view moved the view to player " + std::to_string(other) + ", which hid " +
            std::to_string(hidden_from_other) + " units, and back"
        );
    }

    // +LOS and +Mapping switch their rule; the view draws by them.
    {
        enter_line("+los");
        const bool los = (sight() & visibility_flag::line_of_sight) != 0;
        require(
            sight() == (sight_at_start ^ visibility_flag::line_of_sight) &&
                match_line_of_sight_on() == los,
            "+los did not switch line of sight"
        );
        if (!los) {
            refresh_radar_mapped();
            require(
                std::all_of(
                    radar_state_.coverage.begin(),
                    radar_state_.coverage.end(),
                    [](uint8_t seen) { return seen != 0; }
                ),
                "with line of sight off the minimap still greys ground out of sight"
            );
        }
        enter_line("+los");
        require(sight() == sight_at_start, "+los did not switch line of sight back");
        enter_line("+mapping");
        const bool mapping = (sight() & visibility_flag::mapping) != 0;
        require(
            sight() == (sight_at_start ^ visibility_flag::mapping) && match_mapping_on() == mapping,
            "+mapping did not switch mapping"
        );
        if (!mapping) {
            const auto bit = static_cast<uint16_t>(1U << local);
            const auto& bits = match_->sight().player_bits;
            require(
                std::all_of(
                    bits.begin(), bits.end(), [bit](uint16_t mapped) { return (mapped & bit) != 0; }
                ),
                "with mapping off the view still has unmapped ground"
            );
        }
        enter_line("+mapping");
        require(sight() == sight_at_start, "+mapping did not switch mapping back");
        done.push_back("+los and +mapping switched their rules");
    }

    // +NowISee: mapping and line of sight off, so every unit shows.
    {
        const auto hidden = hidden_units();
        require(hidden > 0, "every unit of the other players is in sight already");
        enter_line("+nowisee");
        require(
            sight() == (sight_at_start &
                        ~(visibility_flag::mapping | visibility_flag::line_of_sight)) &&
                hidden_units() == 0,
            "+nowisee did not show every unit"
        );
        if ((sight_at_start & visibility_flag::mapping) != 0)
            enter_line("+mapping");
        if ((sight_at_start & visibility_flag::line_of_sight) != 0)
            enter_line("+los");
        require(
            sight() == sight_at_start && hidden_units() == hidden,
            "the sight rules did not come back after +nowisee"
        );
        done.push_back("+nowisee showed " + std::to_string(hidden) + " hidden units");
    }

    // +DoubleShot and +HalfShot: the damage every shot deals.
    {
        const auto rules = match_->rules_view();
        const auto damage = [&] {
            return oa::sim::weapon_execution::projectile_damage(
                kTestShotDamage, 1.0F, nullptr, game, rules
            );
        };
        require(damage() == kTestShotDamage, "a shot's damage is already changed");
        enter_line("+doubleshot");
        require(
            flag_on(console_flag::double_shot) && damage() == 2 * kTestShotDamage,
            "+doubleshot did not double a shot's damage"
        );
        enter_line("+halfshot");
        require(damage() == kTestShotDamage, "+halfshot did not halve the doubled damage");
        enter_line("+doubleshot");
        require(
            !flag_on(console_flag::double_shot) && damage() == kTestShotDamage / 2,
            "+halfshot did not halve a shot's damage"
        );
        enter_line("+halfshot");
        require(
            !flag_on(console_flag::half_shot) && damage() == kTestShotDamage,
            "+halfshot did not turn off"
        );
        done.push_back("+doubleshot and +halfshot doubled and halved a shot");
    }

    // +Meteor 1 and 0 turn storms on and off; +Meteor alone starts a strike,
    // whose first meteor falls with the next tick.
    {
        const bool storms = meteor_enabled();
        enter_line("+meteor 1");
        require(meteor_enabled(), "+meteor 1 did not turn storms on");
        enter_line("+meteor 0");
        require(!meteor_enabled(), "+meteor 0 did not turn storms off");
        if (storms)
            enter_line("+meteor 1");
        std::string strike;
        if (start_strike) {
            const auto shots = match_->projectiles().size();
            enter_line("+meteor");
            ++match_timing_.tick;
            match_->simulation().tick = match_timing_.tick;
            tick_or_raise(*match_);
            require(match_->projectiles().size() > shots, "+meteor did not drop a meteor");
            strike = ", +meteor dropped a meteor";
        }
        done.push_back("+meteor turned storms on and off" + strike);
    }

    // +MakePoster: a picture of the map around the view in the output
    // directory's screenshots folder, here one below the save root.
    {
        const std::string kept_output(
            game.output_directory, strnlen(game.output_directory, sizeof game.output_directory)
        );
        const auto folder = save_game_root() / kPosterFolder;
        std::error_code error;
        fs::remove_all(folder, error);
        std::snprintf(game.output_directory, sizeof game.output_directory, "%s", kPosterFolder);
        enter_line("+makeposter 640 480");
        const auto poster = folder / "screenshots" / "BIGSHOT0001.bmp";
        const bool written = fs::is_regular_file(poster, error) && fs::file_size(poster, error) > 0;
        fs::remove_all(folder, error);
        std::snprintf(
            game.output_directory, sizeof game.output_directory, "%s", kept_output.c_str()
        );
        require(written, "+makeposter wrote no picture");
        done.push_back("+makeposter wrote " + path_to_utf8(poster.filename()));
    }

    require(
        game.viewpoint_player == local && sight() == sight_at_start &&
            !flag_on(console_flag::full_radar) && !flag_on(console_flag::double_shot) &&
            !flag_on(console_flag::half_shot),
        "the cheats did not leave the match as they found it"
    );
    std::string report;
    for (const auto& part : done)
        report += (report.empty() ? "" : ", ") + part;
    return report;
}

} // namespace oa::app
