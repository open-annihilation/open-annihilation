// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Single-player controls, seat changes, match rules and launch checks.
#include "pointer.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/damaged_archive.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"

#include <algorithm>
#include <bit>
#include <fstream>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using oa::kingdoms::ui::gui::panel::find_deep;
using namespace oa::kingdoms::ui::screens_skirmish;
using oa::formats::gui::Widget;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/screens/skirmish/tests/cases/room_test.txt"
};

enum RoomClickBuffer : int8_t {
    room_click_room,
    room_click_event,
    room_click_holder,
    room_click_settings,
    room_click_screen,
    room_click_control,
    room_click_label
};

struct RoomClickCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref click{};
    oa::test::Ref preferences{};
    uint32_t locked{};
    bool locked_written{};
    uint32_t locked_after{};
    /// Index into room_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RoomClickCalled : uint8_t {
    room_click_calls_update_map,
    room_click_calls_allocate,
    room_click_calls_options,
    room_click_calls_load,
    room_click_calls_local_seat,
    room_click_calls_play,
    room_click_calls_side,
    room_click_calls_occupied,
    room_click_calls_reset,
    room_click_calls_panel,
    room_click_calls_main,
    room_click_calls_rows,
    room_click_calls_rules
};

inline const auto& room_click_cases = reference_file.cases<RoomClickCase, 5>("room_click");
inline const auto& room_click_changes = reference_file.changes<5>("room_click");
inline const auto& room_click_calls = reference_file.calls<RoomClickCalled, 4, 19>("room_click");

enum RoomColourBuffer : int8_t {
    room_colour_room,
    room_colour_game,
    room_colour_local_seat,
    room_colour_computer_seat
};

struct RoomColourCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint8_t local_seat_colour{};
    uint8_t computer_seat_colour{};
    oa::test::Ref owner{};
    uint32_t result{};
};

inline const auto& room_colour_cases = reference_file.cases<RoomColourCase, 10>("room_colour");

enum RoomPlayBuffer : int8_t {
    room_play_room,
    room_play_game,
    room_play_local_seat,
    room_play_computer_seat
};

struct RoomPlayCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint32_t game_human_taken{};
    uint32_t game_computer_taken{};
    oa::test::Ref owner{};
    /// Index into room_play_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_play_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RoomPlayCalled : uint8_t {
    room_play_calls_local_seat,
    room_play_calls_campaign,
    room_play_calls_restricted,
    room_play_calls_mode,
    room_play_calls_count,
    room_play_calls_teams,
    room_play_calls_same,
    room_play_calls_allocate,
    room_play_calls_close
};

inline const auto& room_play_cases = reference_file.cases<RoomPlayCase, 3>("room_play");
inline const auto& room_play_changes = reference_file.changes<2>("room_play");
inline const auto& room_play_calls = reference_file.calls<RoomPlayCalled, 2, 29>("room_play");

enum RoomPlayerBuffer : int8_t {
    room_player_room,
    room_player_names,
    room_player_event,
    room_player_control,
    room_player_label
};

struct RoomPlayerCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref panel{};
    oa::test::Ref strings{};
    oa::test::Ref click{};
    uint32_t locked{};
    uint32_t network{};
    bool locked_written{};
    uint32_t locked_after{};
    bool network_written{};
    uint32_t network_after{};
    /// Index into room_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RoomPlayerCalled : uint8_t {
    room_player_calls_status,
    room_player_calls_mode,
    room_player_calls_controller,
    room_player_calls_side,
    room_player_calls_colour,
    room_player_calls_team,
    room_player_calls_change_team
};

inline const auto& room_player_cases = reference_file.cases<RoomPlayerCase, 10>("room_player");
inline const auto& room_player_calls = reference_file.calls<RoomPlayerCalled, 3, 23>("room_player");

enum RoomRuleBuffer : int8_t {
    room_rule_rules,
    room_rule_event,
    room_rule_room,
    room_rule_holder,
    room_rule_game,
    room_rule_settings,
    room_rule_control,
    room_rule_info,
    room_rule_cheats,
    room_rule_table
};

struct RoomRuleCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref menu{};
    oa::test::Ref click{};
    int32_t settings_limit{};
    int32_t settings_monarch{};
    uint8_t settings_los{};
    uint8_t settings_random{};
    uint8_t settings_mapping{};
    int32_t control_state{};
    oa::test::Ref preferences{};
    uint32_t locked{};
    oa::test::Ref owner{};
    bool locked_written{};
    uint32_t locked_after{};
    /// Index into room_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_rule_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RoomRuleCalled : uint8_t {
    room_rule_calls_online,
    room_rule_calls_allowed,
    room_rule_calls_clear,
    room_rule_calls_refresh,
    room_rule_calls_slider
};

inline const auto& room_rule_cases = reference_file.cases<RoomRuleCase, 18>("room_rule");
inline const auto& room_rule_changes = reference_file.changes<15>("room_rule");
inline const auto& room_rule_calls = reference_file.calls<RoomRuleCalled, 3, 16>("room_rule");

enum RoomSideBuffer : int8_t { room_side_room, room_side_game };

struct RoomSideCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    oa::test::Ref owner{};
    /// Index into room_side_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RoomSideCalled : uint8_t {
    room_side_calls_side,
    room_side_calls_online,
    room_side_calls_set_side
};

inline const auto& room_side_cases = reference_file.cases<RoomSideCase, 5>("room_side");
inline const auto& room_side_calls = reference_file.calls<RoomSideCalled, 3, 15>("room_side");

enum RoomCapacityBuffer : int8_t {
    room_capacity_room,
    room_capacity_game,
    room_capacity_local_seat,
    room_capacity_computer_seat
};

struct RoomCapacityCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint8_t game_human_status{};
    uint8_t game_computer_status{};
    uint32_t game_human_taken{};
    uint32_t game_computer_taken{};
    uint8_t local_seat_flags{};
    uint8_t computer_seat_flags{};
    oa::test::Ref owner{};
    /// Index into room_capacity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_capacity_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RoomCapacityCalled : uint8_t {
    room_capacity_calls_local_seat,
    room_capacity_calls_campaign,
    room_capacity_calls_restricted,
    room_capacity_calls_mode,
    room_capacity_calls_count,
    room_capacity_calls_teams,
    room_capacity_calls_same,
    room_capacity_calls_allocate,
    room_capacity_calls_close,
    room_capacity_calls_capacity,
    room_capacity_calls_lookup,
    room_capacity_calls_format,
    room_capacity_calls_reset
};

inline const auto& room_capacity_cases = reference_file.cases<RoomCapacityCase, 6>("room_capacity");
inline const auto& room_capacity_changes = reference_file.changes<3>("room_capacity");
inline const auto& room_capacity_calls =
    reference_file.calls<RoomCapacityCalled, 3, 62>("room_capacity");

enum RoomCensusBuffer : int8_t {
    room_census_room,
    room_census_game,
    room_census_local_seat,
    room_census_computer_seat
};

struct RoomCensusCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint8_t game_human_status{};
    uint8_t game_computer_status{};
    uint32_t game_human_taken{};
    uint32_t game_computer_taken{};
    uint8_t game_index{};
    uint8_t game_human_index{};
    uint16_t game_count{};
    uint8_t local_seat_flags{};
    uint8_t computer_seat_flags{};
    uint8_t computer_seat_hi{};
    oa::test::Ref owner{};
    /// Index into room_census_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_census_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RoomCensusCalled : uint8_t {
    room_census_calls_local_seat,
    room_census_calls_campaign,
    room_census_calls_restricted,
    room_census_calls_mode,
    room_census_calls_teams,
    room_census_calls_same,
    room_census_calls_allocate,
    room_census_calls_close,
    room_census_calls_capacity,
    room_census_calls_lookup,
    room_census_calls_format
};

inline const auto& room_census_cases = reference_file.cases<RoomCensusCase, 9>("room_census");
inline const auto& room_census_changes = reference_file.changes<24>("room_census");
inline const auto& room_census_calls = reference_file.calls<RoomCensusCalled, 3, 76>("room_census");

enum RoomResetBuffer : int8_t {
    room_reset_room,
    room_reset_game,
    room_reset_local_seat,
    room_reset_computer_seat,
    room_reset_added
};

struct RoomResetCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint32_t controller{};
    uint8_t game_human_status{};
    uint8_t game_computer_status{};
    uint32_t game_human_taken{};
    uint32_t game_computer_taken{};
    uint32_t game_third_taken{};
    uint8_t game_third_status{};
    uint8_t local_seat_flags{};
    uint8_t computer_seat_flags{};
    oa::test::Ref owner{};
    uint32_t result{};
    /// Index into room_reset_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RoomResetCalled : uint8_t {
    room_reset_calls_mode,
    room_reset_calls_remove,
    room_reset_calls_name,
    room_reset_calls_add,
    room_reset_calls_colour
};

inline const auto& room_reset_cases = reference_file.cases<RoomResetCase, 3>("room_reset");
inline const auto& room_reset_changes = reference_file.changes<6>("room_reset");
inline const auto& room_reset_calls = reference_file.calls<RoomResetCalled, 4, 10>("room_reset");

enum RoomShuffleBuffer : int8_t { room_shuffle_table, room_shuffle_slots, room_shuffle_stream };

struct RoomShuffleCase {
    const char* name{};
    oa::test::Ref owner{};
    uint32_t stream_seed{};
    /// Index into room_shuffle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_shuffle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RoomShuffleCalled : uint8_t {
    room_shuffle_calls_variant,
    room_shuffle_calls_open,
    room_shuffle_calls_section,
    room_shuffle_calls_value,
    room_shuffle_calls_rand_state,
    room_shuffle_calls_release
};

using RoomShuffleCall = oa::test::Call<RoomShuffleCalled, 3>;

inline const auto& room_shuffle_cases = reference_file.cases<RoomShuffleCase, 2>("room_shuffle");
inline const auto& room_shuffle_changes = reference_file.changes<8>("room_shuffle");
inline const auto& room_shuffle_calls =
    reference_file.calls<RoomShuffleCalled, 3, 106>("room_shuffle");

Widget& named(Widget& root, std::string_view name) {
    auto* widget = find_deep(root, name);
    OA_CHECK(widget);
    if (!widget)
        std::abort();
    return *widget;
}

void open_room(Room& room, Widget& root, const oa::AssetStore& store, Battle& battle) {
    const bool loaded = room.open(store, root, battle);
    OA_CHECK(loaded);
    if (!loaded)
        std::abort();
}

Action press(Room& room, Widget& root, std::string_view label) {
    return room.click(named(root, label), 0, 0);
}

// Press the installed controls through the desktop. Keep the file's nested
// controls for their rectangles and for coverage; the desktop alone picks
// which visible child gets the event.
struct Walk {
    Widget layout{};
    std::vector<const Widget*> visited{};
    oa::kingdoms::platform::Options options{};
    Setup setup;
    Battle& battle;

    Walk(const oa::AssetStore& store, Battle& match, PlayerProfiles& profiles)
        : setup(store, match, profiles, options), battle(match) {
        if (!load_screen(store, "battlemenusingle", layout) || !setup.open(Page::room)) {
            OA_CHECK(false);
            std::abort();
        }
    }

    const Widget& visible(std::string_view name, int32_t row = -1) const {
        for (const auto& child : setup.panel().children)
            if (child.name.text == name && (row < 0 || row == child.y))
                return child;
        std::fprintf(stderr, "Missing room control %s at row %d\n", std::string(name).c_str(), row);
        std::abort();
    }

    void
    hit(const Widget& item,
        int32_t x,
        int32_t y,
        std::string_view receiver,
        Outcome expected = Outcome::stay) {
        if (std::find(visited.begin(), visited.end(), &item) == visited.end())
            visited.push_back(&item);
        OA_CHECK(press_at(setup, receiver, x, y) == expected);
    }

    void click(const Widget& item, Outcome expected = Outcome::stay) {
        hit(item, item.x + item.width / 2, item.y + item.height / 2, item.name.text, expected);
    }

    // Static text and group margins have no action. Disabled controls must
    // not activate a different control through their overlapping rectangles.
    void passive(const Widget& item) {
        const auto rules = battle.rules;
        const auto seats = battle.info;
        const auto map = setup.selection();
        hit(item, item.x + 1, item.y + 1, "");
        OA_CHECK(setup.page() == Page::room);
        OA_CHECK(setup.selection() == map);
        OA_CHECK(std::memcmp(&battle.rules, &rules, sizeof rules) == 0);
        OA_CHECK(std::memcmp(battle.info.data(), seats.data(), sizeof seats) == 0);
    }
};

void walk_map(Walk& path) {
    auto& list = named(path.layout, "MapList");
    auto& rail = named(list, "slider");
    auto& frame = named(list, "MapNameEntryTemplate");
    auto& text = named(frame, "MapNameTemplate");
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    namespace app = oa::kingdoms::app;
    const auto move = [&](int32_t key) {
        app::MenuInput menu(path.setup.panel(), false, nullptr, nullptr, false, true);
        const app::MenuEvent event{app::MenuEvent::Kind::key, 0, 0, key};
        return path.setup.navigate_maps([&](oa::kingdoms::KingdomsListBox& list) {
            return menu.navigate_list(list, event, false);
        });
    };
    OA_CHECK(!move(app::menu_keys::up));
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    for (const auto* name :
         {"Alkhest Quadrille",
          "Angvir's Maze",
          "Athri Cay",
          "Berms Of Glyn",
          "Black Heart Jungle"}) {
        OA_CHECK(move(app::menu_keys::down));
        OA_CHECK(path.setup.selection() == name);
    }
    OA_CHECK(path.visible("MapList").first_row == 1);
    for (int i = 0; i < 5; ++i)
        OA_CHECK(move(app::menu_keys::up));
    OA_CHECK(path.visible("MapList").first_row == 0);
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    // Page Down chooses the map one page on and shows it first; Page Up goes the same way back.
    OA_CHECK(move(app::menu_keys::page_down));
    OA_CHECK(path.setup.selection() == "Black Heart Jungle");
    OA_CHECK(path.visible("MapList").first_row == 5);
    OA_CHECK(move(app::menu_keys::page_up));
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    OA_CHECK(path.visible("MapList").first_row == 0);
    OA_CHECK(move(app::menu_keys::end));
    OA_CHECK(path.visible("MapList").last_row == path.visible("MapList").selection);
    OA_CHECK(path.setup.selection() != "Abnar's Terrace");
    OA_CHECK(move(app::menu_keys::home));
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    // The list names itself under the pointer.
    OA_CHECK(path.visible("MapList").help.text.text == "Select map");
    for (const auto* row : {&frame, &text}) {
        path.hit(list, 230, 303, "MapList");
        OA_CHECK(path.setup.selection() == "Alkhest Quadrille");
        path.hit(*row, row->x + 1, row->y + 1, "MapList");
        OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    }
    path.click(named(rail, "decbutton"));
    OA_CHECK(path.visible("MapList").first_row == 1);
    path.click(named(rail, "incbutton"));
    OA_CHECK(path.visible("MapList").first_row == 0);
    const auto& thumb = path.visible("sbutton");
    OA_CHECK(thumb.x == named(rail, "sbutton").x);
    path.hit(named(rail, "sbutton"), thumb.x + 4, thumb.y + 4, "sbutton");
    OA_CHECK(path.visible("MapList").first_row == 0);
    // The wheel scrolls the list under the pointer, its bar included, and the map stays chosen.
    int32_t rows_hidden = 0;
    const auto turn = [&](int32_t x, int32_t y, int32_t rows) {
        return path.setup.scroll(x, y, [&](int32_t first, int32_t last) {
            rows_hidden = last;
            return first + rows;
        });
    };
    OA_CHECK(turn(list.x + 5, list.y + 5, 3));
    OA_CHECK(path.visible("MapList").first_row == 3);
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    OA_CHECK(rows_hidden > 3);
    OA_CHECK(turn(rail.x + 2, rail.y + rail.height / 2, 1000));
    OA_CHECK(path.visible("MapList").first_row == rows_hidden);
    OA_CHECK(path.visible("MapList").last_row == path.visible("MapList").item_count - 1);
    OA_CHECK(!turn(list.x + 5, list.y + 5, 3));
    OA_CHECK(!turn(list.x - 3, list.y + 5, -3));
    OA_CHECK(turn(list.x + 5, list.y + 5, -1000));
    OA_CHECK(path.visible("MapList").first_row == 0);
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    path.hit(rail, 570, 356, "slider");
    OA_CHECK(path.visible("MapList").first_row == 1);
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    OA_CHECK(path.battle.rules.unit_modulus == 150);
    // The keys go on choosing maps after a press on the list or on any part of its bar, and the
    // list shows the chosen map again. At the first map Up moves nothing, not even the list.
    OA_CHECK(!move(app::menu_keys::up));
    OA_CHECK(path.setup.key(oa::kingdoms::ui::gui::toolkit_rules::keys().up) == Outcome::stay);
    OA_CHECK(path.visible("MapList").first_row == 1);
    OA_CHECK(move(app::menu_keys::down));
    OA_CHECK(path.setup.selection() == "Alkhest Quadrille");
    OA_CHECK(path.visible("MapList").first_row == 1);
    path.click(named(rail, "decbutton"));
    OA_CHECK(path.visible("MapList").first_row == 2);
    OA_CHECK(move(app::menu_keys::up));
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    OA_CHECK(path.visible("MapList").first_row == 0);
    path.hit(rail, 570, 356, "slider");
    path.hit(list, 230, 303, "MapList");
    const std::string pressed(path.setup.selection());
    OA_CHECK(move(app::menu_keys::up) && path.setup.selection() != pressed);
    OA_CHECK(move(app::menu_keys::home));
    path.hit(rail, 570, 356, "slider");
    OA_CHECK(path.visible("MapList").first_row == 1);
    const auto& moved = path.visible("sbutton");
    OA_CHECK(press_at(path.setup, "sbutton", moved.x + 4, moved.y + 4, 380) == Outcome::stay);
    const auto& bottom = path.visible("MapList");
    OA_CHECK(bottom.first_row == bottom.item_count - 5);
    OA_CHECK(path.battle.rules.unit_modulus == 150);
}

void walk_players(Walk& path) {
    auto& battle = path.battle;
    for (int row = 0; row < 8; ++row) {
        auto& box = named(path.layout, std::to_string(row));
        auto& name = named(box, "PlayerName");
        auto& colour = named(box, "PlayerColor");
        auto& team = named(box, "PlayerTeam");
        auto& side = named(box, "PlayerSide");
        path.passive(box);
        auto& seat = battle.game.players[row];
        auto& info = battle.info[static_cast<size_t>(row)];
        if (row == 0) {
            path.click(name);
            OA_CHECK(seat.status == 1 && seat.occupied == 1);
        } else if (row > 1) {
            path.passive(colour);
            path.passive(team);
            path.passive(side);
            path.click(name);
            OA_CHECK(seat.status == 2 && seat.occupied == 1);
        }
        OA_CHECK(path.visible("PlayerName", name.y).texts.at(1).text.text == seat.name);
        OA_CHECK(seat.name[0]);
        const auto old_colour = info.colour;
        path.click(colour);
        OA_CHECK(info.colour != old_colour);
        const auto& caption = path.visible("PlayerName", name.y);
        for (const auto& face : caption.texts) {
            OA_CHECK(face.text.text == seat.name);
            OA_CHECK(face.text.length == static_cast<int32_t>(std::strlen(seat.name)));
        }
        const auto& swatch = path.visible("PlayerColor", colour.y);
        OA_CHECK(swatch.frames.at(static_cast<size_t>(swatch.state)).frame == info.colour + 2);
        path.click(team);
        OA_CHECK(path.visible("PlayerTeam", team.y).state == 2);
        path.click(side);
        OA_CHECK(info.side == (row == 1 ? 2 : 1));
        OA_CHECK(
            path.visible("PlayerSide", side.y).texts.at(2).text.text ==
            (row == 1 ? "Veruna" : "Taros")
        );
        if (row) {
            path.click(name);
            OA_CHECK(seat.occupied == 0 && info.colour == 255);
            path.passive(colour);
        }
    }
    path.click(named(named(path.layout, "1"), "PlayerName"));
    OA_CHECK(battle.game.players[1].occupied == 1);
}

void walk_rules(Walk& path) {
    auto& rules = path.battle.rules;
    for (auto& group : path.layout.children) {
        if (auto* text = find_deep(group, "Static0")) {
            path.passive(group);
            path.passive(*text);
        }
    }
    path.passive(named(path.layout, "NumberOfUnits"));
    path.passive(named(path.layout, "SlowGame"));
    OA_CHECK(!rules.option_high);
    auto toggle = [&](const char* name, int32_t state) {
        path.click(named(path.layout, name));
        OA_CHECK(path.visible(name).state == state);
    };
    toggle("LineOfSight", 3);
    OA_CHECK(rules.los_on == 0);
    toggle("StartLocations", 3);
    OA_CHECK(rules.random_start_locations == 0);
    toggle("CheatCodes", 4);
    OA_CHECK(rules.allow_cheating == 1);
    toggle("MonarchDeath", 4);
    OA_CHECK(rules.monarch_death == 0);
    toggle("Mapping", 4);
    OA_CHECK(rules.mapping_on == 0);
    toggle("CrusadesBalance", 4);
    OA_CHECK(rules.crusades_balance == 1);
    auto& units = named(path.layout, "MaxUnits");
    path.hit(units, 500, 224, "MaxUnits");
    OA_CHECK(path.visible("MaxUnits").value == 131);
    OA_CHECK(path.visible("NumberOfUnits").texts.at(1).text.text == "151");
    path.hit(named(units, "sbutton"), 465, 224, "sbutton");
    OA_CHECK(rules.unit_modulus == 151);
    path.click(named(units, "incbutton"));
    OA_CHECK(rules.unit_modulus == 152);
    path.click(named(units, "decbutton"));
    OA_CHECK(rules.unit_modulus == 151);
}

// The installed file contains 49 numbered names. The next visit must
// continue the same stream even when the menu object has been destroyed.
void check_shuffle(const Battle& battle, const RoomShuffleCase& c) {
    uint32_t expected = c.stream_seed;
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = room_shuffle_changes[i];
        const uint32_t shift = 8 * (change.offset - 20);
        expected = (expected & ~(0xffu << shift)) | (uint32_t{change.value} << shift);
    }
    OA_CHECK(battle.seed == expected);
}

// Each name after the first accounts for one draw. The next computer after
// the full list takes the same name as the initial opponent.
void name_cycle(const oa::AssetStore& store) {
    const auto& c = room_shuffle_cases[0];
    const auto draws = std::count_if(
        room_shuffle_calls + c.first_call,
        room_shuffle_calls + c.first_call + c.call_count,
        [](const RoomShuffleCall& call) { return call.called == room_shuffle_calls_rand_state; }
    );
    auto battle = std::make_unique<Battle>();
    Room room;
    Widget root;
    open_room(room, root, store, *battle);
    auto& opponent = named(root, "1");
    const std::string initial = battle->game.players[1].name;
    OA_CHECK(initial.starts_with("AI "));
    for (int i = 0; i <= draws; ++i) {
        OA_CHECK(press(room, opponent, "PlayerName") == Action::changed);
        OA_CHECK(press(room, opponent, "PlayerName") == Action::changed);
        const std::string_view name = battle->game.players[1].name;
        OA_CHECK(name.starts_with("AI "));
        OA_CHECK(named(opponent, "PlayerName").texts.at(1).text.text == name);
    }
    OA_CHECK(initial == battle->game.players[1].name);
}

// A name list that cannot be read leaves the computers without names and draws nothing.
void damaged_names(const std::filesystem::path& folder) {
    const auto archive = folder / "names.hpi";
    oa::test::write_damaged_archive(
        archive, "GameData/AINames.tdf", "[AI_NAMES]{Name0=Ada;Name1=Bea;Name2=Cyd;}"
    );
    oa::AssetStore store(folder);
    store.mount(archive);
    constexpr uint32_t start = 7;
    uint32_t seed = start;
    ComputerNames names;
    names.load(store, seed);
    OA_CHECK(names.next() == nullptr);
    OA_CHECK(seed == start);
}

void walk(const oa::AssetStore& store) {
    auto battle = std::make_unique<Battle>();
    PlayerProfiles profiles;
    OA_CHECK(battle->seed == room_shuffle_cases[0].stream_seed);
    Walk path(store, *battle, profiles);
    check_shuffle(*battle, room_shuffle_cases[0]);
    for (auto& label : path.layout.children)
        if (label.name.text == "Name" || label.name.text == "Team")
            path.passive(label);
    for (const auto* name : {"Side", "Color", "MapDescription", "HelpText", "SelectedMapView"})
        path.passive(named(path.layout, name));
    walk_map(path);
    for (const auto* group : {"2", "3", "4"})
        path.click(named(named(path.layout, group), "PlayerName"));
    path.click(named(path.layout, "Play"), Outcome::refused);
    OA_CHECK(path.setup.refusal() == "This map can only accommodate 4 players.");
    // The sentence belongs in a box. The help line stays free for the buttons' help.
    OA_CHECK(path.visible("HelpText").texts.at(1).text.text.empty());
    for (const auto* group : {"2", "3", "4"})
        path.click(named(named(path.layout, group), "PlayerName"));
    walk_players(path);
    walk_rules(path);
    path.click(named(path.layout, "Options"));
    OA_CHECK(path.setup.page() == Page::options);
    OA_CHECK(path.setup.key(27) == Outcome::stay);
    OA_CHECK(path.setup.page() == Page::room);
    path.click(named(path.layout, "LoadSkirmish"), Outcome::load);
    OA_CHECK(path.setup.page() == Page::room);
    path.click(named(path.layout, "Play"), Outcome::play);
    OA_CHECK(battle->map == "Abnar's Terrace");
    OA_CHECK(battle->capacity == 4);
    OA_CHECK(battle->game.players[0].status == 1);
    OA_CHECK(battle->game.players[1].status == 2);
    OA_CHECK(battle->rules.unit_modulus == 151 && !battle->rules.los_on);
    OA_CHECK(battle->rules.crusades_balance == 1 && battle->rules.allow_cheating == 1);

    path.click(named(path.layout, "Previous"), Outcome::back);
    OA_CHECK(path.visited.size() == 88);
    OA_CHECK(battle->rules.favorite_units == 151);
    OA_CHECK(battle->rules.multi_timeout_secs == 60);
    OA_CHECK(battle->rules.can_drop_player == 1);
    OA_CHECK(battle->rules.disable_map_script == 1);
    OA_CHECK(battle->rules.option_low == 1);
    OA_CHECK(battle->seed == room_shuffle_cases[1].stream_seed);
    Setup reopened(store, *battle, profiles, path.options);
    OA_CHECK(reopened.open(Page::room));
    check_shuffle(*battle, room_shuffle_cases[1]);
    OA_CHECK(battle->info[0].side == 1 && battle->info[1].side == 2);
    OA_CHECK(battle->rules.unit_modulus == 151);
    OA_CHECK(!battle->rules.los_on);
}

void navigation(const oa::AssetStore& store) {
    walk(store);
    for (const auto& c : room_click_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        const auto action = press(room, root, c.name);
        switch (room_click_calls[c.first_call + c.call_count - 1].called) {
        case room_click_calls_options:
            OA_CHECK(action == Action::options);
            break;
        case room_click_calls_load:
            OA_CHECK(action == Action::load);
            break;
        case room_click_calls_main:
            OA_CHECK(action == Action::previous);
            OA_CHECK(press(room, root, "Options") == Action::none);
            for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
                const auto& change = room_click_changes[i];
                if (change.buffer == room_click_settings)
                    OA_CHECK(battle->rules.enemy_side == change.value);
            }
            break;
        case room_click_calls_play:
            OA_CHECK(action == Action::play);
            break;
        case room_click_calls_rules:
            OA_CHECK(action == Action::none);
            break;
        default:
            OA_CHECK(false);
        }
    }
}

enum PlayTeamsBuffer : int8_t {
    play_teams_room,
    play_teams_game,
    play_teams_p0,
    play_teams_p1,
    play_teams_p2,
    play_teams_unused
};

struct PlayTeamsCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    oa::test::Ref owner{};
    /// Index into play_teams_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into play_teams_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlayTeamsCalled : uint8_t {
    play_teams_calls_local_seat,
    play_teams_calls_campaign,
    play_teams_calls_restricted,
    play_teams_calls_mode,
    play_teams_calls_teams,
    play_teams_calls_allocate,
    play_teams_calls_close,
    play_teams_calls_capacity,
    play_teams_calls_lookup,
    play_teams_calls_format
};

inline const auto& play_teams_cases = reference_file.cases<PlayTeamsCase, 2>("play_teams");
inline const auto& play_teams_changes = reference_file.changes<5>("play_teams");
inline const auto& play_teams_calls = reference_file.calls<PlayTeamsCalled, 2, 19>("play_teams");

enum SideChoiceBuffer : int8_t {
    side_choice_room,
    side_choice_game,
    side_choice_p0,
    side_choice_p1,
    side_choice_p2,
    side_choice_unused
};

struct SideChoiceCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint32_t value{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    oa::test::Ref owner{};
    uint8_t checked{};
    uint8_t available{};
    bool checked_written{};
    uint8_t checked_after{};
    bool available_written{};
    uint8_t available_after{};
    /// Index into side_choice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into side_choice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SideChoiceCalled : uint8_t {
    side_choice_calls_mode,
    side_choice_calls_suppress,
    side_choice_calls_path,
    side_choice_calls_open,
    side_choice_calls_close
};

inline const auto& side_choice_cases = reference_file.cases<SideChoiceCase, 3>("side_choice");
inline const auto& side_choice_changes = reference_file.changes<3>("side_choice");
inline const auto& side_choice_calls = reference_file.calls<SideChoiceCalled, 5, 20>("side_choice");

enum TakenColourBuffer : int8_t {
    taken_colour_room,
    taken_colour_game,
    taken_colour_p0,
    taken_colour_p1,
    taken_colour_p2,
    taken_colour_unused
};

struct TakenColourCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    oa::test::Ref owner{};
    uint32_t result{};
};

inline const auto& taken_colour_cases = reference_file.cases<TakenColourCase, 5>("taken_colour");

enum TeamChoiceBuffer : int8_t {
    team_choice_room,
    team_choice_game,
    team_choice_p0,
    team_choice_p1,
    team_choice_p2,
    team_choice_unused
};

struct TeamChoiceCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint32_t value{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    oa::test::Ref owner{};
    /// Index into team_choice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into team_choice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TeamChoiceCalled : uint8_t { team_choice_calls_mode, team_choice_calls_send };

inline const auto& team_choice_cases = reference_file.cases<TeamChoiceCase, 2>("team_choice");
inline const auto& team_choice_changes = reference_file.changes<19>("team_choice");
inline const auto& team_choice_calls = reference_file.calls<TeamChoiceCalled, 1, 6>("team_choice");

enum RemoteTeamBuffer : int8_t {
    remote_team_room,
    remote_team_game,
    remote_team_p0,
    remote_team_p1,
    remote_team_p2,
    remote_team_unused
};

struct RemoteTeamCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    oa::test::Ref owner{};
    /// Index into remote_team_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remote_team_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RemoteTeamCalled : uint8_t {
    remote_team_calls_local_seat,
    remote_team_calls_campaign,
    remote_team_calls_restricted,
    remote_team_calls_mode,
    remote_team_calls_teams,
    remote_team_calls_allocate,
    remote_team_calls_close,
    remote_team_calls_capacity,
    remote_team_calls_lookup,
    remote_team_calls_format
};

inline const auto& remote_team_cases = reference_file.cases<RemoteTeamCase, 1>("remote_team");
inline const auto& remote_team_changes = reference_file.changes<3>("remote_team");
inline const auto& remote_team_calls = reference_file.calls<RemoteTeamCalled, 2, 9>("remote_team");

enum SpareColourBuffer : int8_t {
    spare_colour_room,
    spare_colour_game,
    spare_colour_p0,
    spare_colour_p1,
    spare_colour_p2,
    spare_colour_unused,
    spare_colour_spare
};

struct SpareColourCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t slot{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    uint8_t spare_colour{};
    oa::test::Ref owner{};
    uint32_t result{};
};

inline const auto& spare_colour_cases = reference_file.cases<SpareColourCase, 1>("spare_colour");

void recorded_roster(const oa::AssetStore& store) {
    namespace phases = oa::kingdoms::sim::core::phases;
    using oa::kingdoms::KingdomsNetPlayerSetup;
    // Keep the third seat's data in another valid slot. The spare record
    // has a controller and an ordinary index but cannot reserve a colour.
    for (const auto& c : spare_colour_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        auto& third = battle->game.players[2];
        third.status = c.game_status2;
        third.index = c.game_index2;
        third.player_info = 4;
        std::swap(battle->info[2], battle->info[3]);
        battle->game.players[3].player_info = 3;
        auto& spare = battle->game.players[10];
        spare.occupied = 1;
        spare.status = 2;
        spare.index = 4;
        spare.player_info = 11;
        battle->info[10].colour = c.spare_colour;
        OA_CHECK(press(room, named(root, "0"), "PlayerColor") == Action::changed);
        OA_CHECK(battle->info[c.slot].colour == c.result);
    }
    for (const auto& c : remote_team_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        battle->map = "Abnar's Terrace";
        const auto calls = std::span(remote_team_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == remote_team_calls_capacity)
                battle->capacity = static_cast<int32_t>(call.result.offset);
        OA_CHECK(battle->capacity == 4);
        OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        for (auto row : {"0", "1"})
            OA_CHECK(press(room, named(root, row), "PlayerTeam") == Action::changed);
        auto& third = battle->game.players[2];
        third.status = c.game_status2;
        third.index = c.game_index2;
        phases::info_alliance_mark(battle->info[2]).mark = c.p2_mark;
        third.player_info = 4;
        std::swap(battle->info[2], battle->info[3]);
        battle->game.players[3].player_info = 3;
        OA_CHECK(std::bit_cast<KingdomsNetPlayerSetup>(battle->info[3]).role == 2);
        OA_CHECK(press(room, root, "Play") == Action::play);
        const auto changes = std::span(remote_team_changes).subspan(c.first_change, c.change_count);
        OA_CHECK(battle->game.player_count == changes[0].value);
        OA_CHECK(battle->info[0].session_flags == changes[1].value);
        OA_CHECK(battle->info[1].session_flags == changes[2].value);
        OA_CHECK(battle->info[3].session_flags == 0);
    }
    for (const auto& c : taken_colour_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        auto& third = battle->game.players[2];
        third.status = c.game_status2;
        third.index = c.game_index2;
        OA_CHECK(press(room, named(root, "0"), "PlayerColor") == Action::changed);
        OA_CHECK(battle->info[c.slot].colour == c.result);
    }
    for (const auto& c : play_teams_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        battle->map = "Abnar's Terrace";
        const auto calls = std::span(play_teams_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == play_teams_calls_capacity)
                battle->capacity = static_cast<int32_t>(call.result.offset);
        OA_CHECK(battle->capacity == 4);
        OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        for (auto row : {"0", "1"})
            OA_CHECK(press(room, named(root, row), "PlayerTeam") == Action::changed);
        battle->info[2].flags_hi = 1;
        phases::info_alliance_mark(battle->info[2]).mark = c.p2_mark;
        const auto action = press(room, root, "Play");
        // Both paths close a panel. Only a launch writes the three ready bytes.
        const bool launch = c.change_count == 4;
        OA_CHECK(action == (launch ? Action::play : Action::changed));
        OA_CHECK(battle->game.player_count == play_teams_changes[c.first_change].value);
        for (size_t i = 0; i < 3; ++i)
            OA_CHECK(
                battle->info[i].session_flags ==
                (launch ? play_teams_changes[c.first_change + 1 + i].value : 0)
            );
    }
    for (const auto& c : team_choice_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        auto role = [&](size_t i) {
            return std::bit_cast<KingdomsNetPlayerSetup>(battle->info[i]).role;
        };
        OA_CHECK(role(0) == 1 && role(1) == 2);
        battle->map = "Abnar's Terrace";
        battle->capacity = 4;
        OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        OA_CHECK(press(room, named(root, "0"), "PlayerTeam") == Action::changed);
        auto& second = named(root, "1");
        OA_CHECK(press(room, second, "PlayerTeam") == Action::changed);
        if (c.value)
            OA_CHECK(press(room, second, "PlayerTeam") == Action::changed);
        // The team notification names the setup block belonging to the edited seat.
        for (const auto& call : std::span(team_choice_calls).subspan(c.first_call, c.call_count))
            if (call.called == team_choice_calls_send)
                OA_CHECK(
                    battle->game.players[c.slot].player_info ==
                    static_cast<uint32_t>(call.arguments[0].buffer - team_choice_p0 + 1)
                );
        OA_CHECK(press(room, root, "Play") == Action::play);
        OA_CHECK(battle->game.player_count == 3);
        OA_CHECK(
            phases::info_alliance_mark(battle->info[c.slot]).mark ==
            team_choice_changes[c.first_change + c.change_count - 1].value
        );
        auto check_links = [&](uint8_t expected) {
            for (size_t i = 0; i < 2; ++i) {
                auto& seat = battle->game.players[i];
                OA_CHECK(seat.allied[1 - i] == expected);
                OA_CHECK(phases::second_alliance_row(seat).allied[1 - i] == expected);
                OA_CHECK(seat.allied[i] == 1);
                OA_CHECK(phases::second_alliance_row(seat).allied[i] == 1);
            }
        };
        check_links(team_choice_changes[c.first_change + 1].value);
        OA_CHECK(press(room, second, "PlayerName") == Action::changed);
        check_links(0);
        OA_CHECK(role(1) == 0 && battle->game.players[1].status == 0);
        OA_CHECK(std::string_view(battle->game.players[1].name) == "Empty");
    }
}

void expansion_sides(const oa::AssetStore& store) {
    const auto path = oa::test::make_scratch_directory("room-books");
    for (const auto* name :
         {"guis/BattleMenuSingle.gui", "gamedata/sidedata.tdf", "camps/the iron plague.tdf"}) {
        const auto file = store.read(name);
        const auto dest = path / name;
        std::filesystem::create_directories(dest.parent_path());
        std::ofstream(dest, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(file.bytes.data()),
                static_cast<std::streamsize>(file.bytes.size())
            );
    }
    const oa::AssetStore missing(path);
    for (const auto& c : side_choice_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        battle->suppress_expansion = side_choice_calls[c.first_call + 1].result.offset != 0;
        open_room(room, root, std::string_view(c.name) == "missing" ? missing : store, *battle);
        battle->info[c.slot].side = 3;
        OA_CHECK(press(room, named(root, "1"), "PlayerSide") == Action::changed);
        OA_CHECK(battle->info[c.slot].side == side_choice_changes[c.first_change].value);
        OA_CHECK(battle->expansion.checked == c.checked_after);
        OA_CHECK(battle->expansion.available == c.available_after);
    }
    std::filesystem::remove_all(path);
}

void unavailable_sides(const oa::AssetStore& store) {
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    for (const int32_t missing :
         {-1, static_cast<int32_t>(battle->game.side_count), std::numeric_limits<int32_t>::max()}) {
        battle->rules.side = missing;
        battle->rules.enemy_side = missing;
        open_room(room, root, store, *battle);
        OA_CHECK(battle->rules.side == 0 && battle->info[0].side == 0);
        OA_CHECK(battle->rules.enemy_side == 1 && battle->info[1].side == 1);
    }
}

void sides_and_colours(const oa::AssetStore& store) {
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    auto& human = named(root, "0");
    auto& colour = named(human, "PlayerColor");
    OA_CHECK(!std::string_view(battle->game.players[0].name).empty());
    OA_CHECK(battle->info[1].side == 1);
    // A vacated record may retain an index and colour. It owns neither.
    battle->game.players[2].index = 2;
    battle->info[2].colour = 2;
    for (const auto& c : room_colour_cases) {
        OA_CHECK(battle->info[1].colour == c.computer_seat_colour);
        if (c.local_seat_colour != 255) {
            OA_CHECK(battle->info[c.slot].colour == c.local_seat_colour);
            OA_CHECK(room.click(colour, 0, 0) == Action::changed);
        }
        OA_CHECK(battle->info[c.slot].colour == c.result);
        OA_CHECK(colour.state == static_cast<int32_t>(c.result) + 2);
        const auto& face = colour.frames.at(static_cast<size_t>(colour.state));
        OA_CHECK(face.frame == static_cast<int32_t>(c.result) + 2);
        OA_CHECK(face.gaf.text == "teamlogos.gaf");
        OA_CHECK(face.sequence.text == "ARAteam");
    }
    // Mixed-case side labels from a replacement side table keep their
    // lower-case letters when the row is repainted.
    std::memcpy(battle->game.sides[0].name, "Aramon", sizeof("Aramon"));
    OA_CHECK(press(room, human, "PlayerTeam") == Action::changed);
    OA_CHECK(named(human, "PlayerSide").texts.at(2).text.text == "Aramon");
    constexpr std::string_view sequences[] = {
        "ARAteam", "TARteam", "VERteam", "ZONteam", "", "", "", "CREteam"
    };
    for (const auto& c : room_side_cases) {
        const auto before = room_side_calls[c.first_call].result.offset;
        const auto after = room_side_calls[c.first_call + c.call_count - 1].arguments[2].offset;
        OA_CHECK(battle->info[c.slot].side == before);
        OA_CHECK(press(room, human, "PlayerSide") == Action::changed);
        OA_CHECK(battle->info[c.slot].side == after);
        OA_CHECK(colour.frames.at(2).sequence.text == sequences[after]);
    }
}

void players(const oa::AssetStore& store) {
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    auto& human = named(root, "0");
    auto& team = named(human, "PlayerTeam");
    OA_CHECK(team.state == 6);
    OA_CHECK(room.click(team, 0, 0) == Action::changed);
    for (const auto& c : room_player_cases) {
        const auto before = room_player_calls[c.first_call].result.offset;
        const auto& last = room_player_calls[c.first_call + c.call_count - 1];
        switch (last.called) {
        case room_player_calls_controller: {
            auto& row = named(root, before == 1 ? "0" : "2");
            const auto action = press(room, row, c.name);
            const auto requested = last.arguments[2].offset;
            OA_CHECK(action == (requested == 2 ? Action::none : Action::changed));
            OA_CHECK((named(row, "PlayerTeam").enabled != 0) == (requested != 4));
            break;
        }
        case room_player_calls_change_team:
            OA_CHECK(team.state == before + 2);
            OA_CHECK(press(room, human, c.name) == Action::changed);
            OA_CHECK(team.state == last.arguments[2].offset + 2);
            break;
        case room_player_calls_colour:
            OA_CHECK(press(room, human, c.name) == Action::changed);
            OA_CHECK(battle->info[0].colour == 2);
            break;
        case room_player_calls_side:
            OA_CHECK(press(room, human, c.name) == Action::changed);
            OA_CHECK(battle->info[0].side == 1);
            break;
        default:
            OA_CHECK(false);
        }
    }
    for (size_t i = 1; i < 8; ++i) {
        auto& group = named(root, std::to_string(i));
        if (i > 1) {
            OA_CHECK(press(room, group, "PlayerName") == Action::changed);
            OA_CHECK(battle->info[i].colour == 0);
        }
        for (const auto* name : {"PlayerColor", "PlayerTeam", "PlayerSide"})
            OA_CHECK(press(room, group, name) == Action::changed);
        OA_CHECK(press(room, group, "PlayerName") == Action::changed);
        OA_CHECK(std::string_view(battle->game.players[i].name) == "Empty");
        OA_CHECK(battle->info[i].colour == 255);
        for (const auto* name : {"PlayerColor", "PlayerTeam", "PlayerSide"})
            OA_CHECK(press(room, group, name) == Action::none);
    }
}

void drag(Room& room, Widget& slider, int32_t position) {
    auto& thumb = named(slider, "sbutton");
    OA_CHECK(room.press(thumb, thumb.x + thumb.width / 2));
    OA_CHECK(room.move(position));
    OA_CHECK(room.release());
    OA_CHECK(!room.move(500));
}

void rules(const oa::AssetStore& store) {
    for (const auto& c : room_rule_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        auto& control = named(root, c.name);
        auto& slider = named(root, "MaxUnits");
        auto& slow = named(root, "SlowGame");
        OA_CHECK(battle->rules.monarch_death == c.settings_monarch);
        OA_CHECK(battle->rules.los_on == c.settings_los);
        OA_CHECK(battle->rules.mapping_on == c.settings_mapping);
        OA_CHECK(battle->rules.random_start_locations == c.settings_random);
        OA_CHECK(slider.value == 130 && slider.maximum == 480);

        if (&control == &slow) {
            OA_CHECK(room.click(slow, 0, 0) == Action::none);
            slow.enabled = 1;
            drag(room, slider, 630);
        }
        if (c.control_state == 780) {
            slow.enabled = 1;
            OA_CHECK(room.click(slow, 0, 0) == Action::changed);
            OA_CHECK(slider.maximum == 780);
        }
        OA_CHECK(battle->rules.unit_modulus == c.settings_limit);
        auto settings = battle->rules;
        auto human = battle->info[0];
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto& change = room_rule_changes[i];
            if (change.buffer == room_rule_settings)
                reinterpret_cast<uint8_t*>(&settings)[change.offset] = change.value;
            else if (change.buffer == room_rule_info)
                reinterpret_cast<uint8_t*>(&human)[change.offset] = change.value;
            else
                OA_CHECK(false);
        }
        if (&control == &slider) {
            const auto position = room_rule_calls[c.first_call].result.offset;
            if (position == 130) {
                OA_CHECK(press(room, slider, "decbutton") == Action::changed);
                OA_CHECK(slider.value == 129);
                OA_CHECK(press(room, slider, "incbutton") == Action::changed);
            } else {
                drag(room, slider, position ? 630 : 100);
            }
        } else {
            control.state = c.control_state == 3 ? 4 : 3;
            OA_CHECK(room.click(control, 0, 0) == Action::changed);
            OA_CHECK(control.state == c.control_state);
        }
        OA_CHECK(std::memcmp(&settings, &battle->rules, sizeof settings) == 0);
        OA_CHECK(std::memcmp(&human, &battle->info[0], sizeof human) == 0);
        OA_CHECK(slider.value == settings.unit_modulus - 20);
        OA_CHECK(
            named(root, "NumberOfUnits").texts.at(1).text.text ==
            std::to_string(settings.unit_modulus)
        );
    }
}

/// The slider ends at the unit limit in Settings, the original game's 500 among the limits a
/// player can choose there. Slow Game does not lengthen it, and a preference above it starts at it.
void unit_ceiling(const oa::AssetStore& store) {
    for (const int32_t ceiling : {200, 500, 800, 1500}) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        battle->unit_ceiling = ceiling;
        battle->rules.favorite_units = 1500;
        open_room(room, root, store, *battle);
        auto& slider = named(root, "MaxUnits");
        const auto shown = [&] { return named(root, "NumberOfUnits").texts.at(1).text.text; };
        OA_CHECK(slider.maximum == ceiling - 20 && slider.value == ceiling - 20);
        OA_CHECK(battle->rules.unit_modulus == ceiling && shown() == std::to_string(ceiling));

        auto& slow = named(root, "SlowGame");
        slow.enabled = 1;
        OA_CHECK(room.click(slow, 0, 0) == Action::changed);
        OA_CHECK(battle->rules.option_high == 1 && slider.maximum == ceiling - 20);

        drag(room, slider, 100);
        OA_CHECK(battle->rules.unit_modulus == 20 && slider.value == 0);
        drag(room, slider, 630);
        OA_CHECK(battle->rules.unit_modulus == ceiling && shown() == std::to_string(ceiling));
        OA_CHECK(press(room, slider, "decbutton") == Action::changed);
        OA_CHECK(battle->rules.unit_modulus == ceiling - 1);
    }
}

/// A mod's own range moves both ends of the slider and the limit a new room starts with.
void unit_floor(const oa::AssetStore& store) {
    struct Range {
        int32_t least, most, start, shown;
    };

    for (const Range range :
         {Range{40, 90, 60, 60}, {300, 450, 400, 400}, {30, 30, 30, 30}, {20, 80, 200, 80}}) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        battle->unit_floor = range.least;
        battle->unit_ceiling = range.most;
        battle->unit_start = range.start;
        open_room(room, root, store, *battle);
        auto& slider = named(root, "MaxUnits");
        OA_CHECK(battle->rules.unit_modulus == range.shown);
        // With nothing to choose the slider is out of use.
        if (range.least < range.most)
            OA_CHECK(slider.maximum == range.most - range.least);
        OA_CHECK(slider.value == range.shown - range.least);
        // Turning Slow Game off lowers a limit above the regular one, never past the least.
        auto& slow = named(root, "SlowGame");
        slow.enabled = 1;
        for (int turn = 0; turn < 2; ++turn)
            OA_CHECK(room.click(slow, 0, 0) == Action::changed);
        OA_CHECK(battle->rules.unit_modulus >= range.least);
        if (range.least == range.most)
            continue;
        drag(room, slider, 630);
        OA_CHECK(battle->rules.unit_modulus == range.most);
        drag(room, slider, 100);
        OA_CHECK(battle->rules.unit_modulus == range.least && slider.value == 0);
        OA_CHECK(named(root, "NumberOfUnits").texts.at(1).text.text == std::to_string(range.least));
    }
}

void play(const oa::AssetStore& store) {
    for (const auto& c : room_play_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        auto& second = named(root, "1");
        if (!c.game_computer_taken)
            OA_CHECK(press(room, second, "PlayerName") == Action::changed);
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = room_play_calls[i];
            if (call.called == room_play_calls_same && call.result.offset) {
                OA_CHECK(press(room, named(root, "0"), "PlayerTeam") == Action::changed);
                OA_CHECK(press(room, second, "PlayerTeam") == Action::changed);
            }
        }
        OA_CHECK(press(room, root, "Play") == (c.change_count ? Action::play : Action::changed));
        if (!c.game_computer_taken)
            OA_CHECK(room.notice() == "There are no opponents in the battle room.");
        else if (!c.change_count)
            OA_CHECK(room.notice() == "Every player is on the same team, game will not start.");
        else
            OA_CHECK(room.notice().empty());
        std::array<uint8_t, 2> expected{};
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto& change = room_play_changes[i];
            expected[change.buffer == room_play_local_seat ? 0 : 1] = change.value;
        }
        OA_CHECK(battle->info[0].session_flags == expected[0]);
        OA_CHECK(battle->info[1].session_flags == expected[1]);
    }
}

// Play reads the map's capacity before it inspects the local player.
template <class Case>
void set_roster(Battle& battle, const Case& c) {
    battle.game.players[0].occupied = c.game_human_taken;
    battle.game.players[1].occupied = c.game_computer_taken;
    battle.game.players[0].status = c.game_human_status;
    battle.game.players[1].status = c.game_computer_status;
    battle.info[0].session_flags = c.local_seat_flags;
    battle.info[1].session_flags = c.computer_seat_flags;
}

template <class Case, class Changes>
void check_flags(const Battle& battle, const Case& c, const Changes& changes, int8_t local) {
    std::array<uint8_t, 2> expected{c.local_seat_flags, c.computer_seat_flags};
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        expected[change.buffer == local ? 0 : 1] = change.value;
    }
    OA_CHECK(battle.info[0].session_flags == expected[0]);
    OA_CHECK(battle.info[1].session_flags == expected[1]);
}

/// Applies the recorded writes to the initial total and both ready bytes.
void check_census(const Battle& battle, const RoomCensusCase& c) {
    auto count = c.game_count;
    auto bytes = std::as_writable_bytes(std::span(&count, 1));
    std::array<uint8_t, 2> flags{c.local_seat_flags, c.computer_seat_flags};
    for (const auto& change :
         std::span(room_census_changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer == room_census_game) {
            const auto offset = change.offset - offsetof(oa::kingdoms::KingdomsGame, player_count);
            OA_CHECK(offset < bytes.size());
            if (offset < bytes.size())
                bytes[offset] = std::byte{change.value};
        } else {
            OA_CHECK(
                change.buffer == room_census_local_seat ||
                change.buffer == room_census_computer_seat
            );
            OA_CHECK(change.offset == offsetof(oa::kingdoms::KingdomsPlayerInfo, session_flags));
            flags[change.buffer == room_census_local_seat ? 0 : 1] = change.value;
        }
    }
    OA_CHECK(battle.game.player_count == count);
    OA_CHECK(battle.info[0].session_flags == flags[0]);
    OA_CHECK(battle.info[1].session_flags == flags[1]);
}

void capacity(const oa::AssetStore& store) {
    for (const auto& c : room_capacity_cases) {
        auto battle = std::make_unique<Battle>();
        Room room;
        Widget root;
        open_room(room, root, store, *battle);
        set_roster(*battle, c);
        battle->map = "Abnar's Terrace";
        const auto* calls = room_capacity_calls + c.first_call;
        battle->capacity = static_cast<int32_t>(calls[4].result.offset);
        const auto last = calls[c.call_count - 1].called;
        const auto result = press(room, root, "Play");
        if (last == room_capacity_calls_reset) {
            OA_CHECK(result == Action::changed);
            if (calls[5].called == room_capacity_calls_capacity) {
                OA_CHECK(room.notice() == "This map can only accommodate 1 players.");
            } else {
                OA_CHECK(room.notice() == "There are no human players in the battle room.");
            }
        } else {
            OA_CHECK(
                result == (last == room_capacity_calls_close ? Action::play : Action::changed)
            );
            check_flags(*battle, c, room_capacity_changes, room_capacity_local_seat);
            if (last == room_capacity_calls_allocate)
                OA_CHECK(room.notice() == "There are no opponents in the battle room.");
        }
    }
    // Run Play with the live participant count and readiness reset. Watching,
    // unassigned or empty seats do not provide an opponent.
    for (const auto& c : room_census_cases) {
        auto battle = std::make_unique<Battle>();
        Room room;
        Widget root;
        open_room(room, root, store, *battle);
        set_roster(*battle, c);
        battle->map = "Abnar's Terrace";
        const auto* calls = room_census_calls + c.first_call;
        OA_CHECK(calls[3].called == room_census_calls_capacity);
        battle->capacity = static_cast<int32_t>(calls[3].result.offset);
        battle->game.player_count = c.game_count;
        battle->game.players[0].index = c.game_human_index;
        battle->game.players[1].index = c.game_index;
        battle->info[1].flags_hi = c.computer_seat_hi;
        battle->rules.enemy_side = 0;
        const auto last = calls[c.call_count - 1].called;
        const auto action = press(room, root, "Play");
        OA_CHECK(action == (last == room_census_calls_close ? Action::play : Action::changed));
        check_census(*battle, c);
        if (action == Action::play && battle->game.players[1].occupied)
            OA_CHECK(battle->rules.enemy_side == battle->info[1].side);
        if (last == room_census_calls_close)
            OA_CHECK(room.notice().empty());
        else if (calls[4].called == room_census_calls_capacity)
            OA_CHECK(
                room.notice() == (calls[4].result.offset == 0
                                      ? "This map can only accommodate 0 players."
                                      : "This map can only accommodate 1 players.")
            );
        else if (last == room_census_calls_allocate)
            OA_CHECK(room.notice() == "There are no opponents in the battle room.");
        else
            OA_CHECK(room.notice() == "There are no human players in the battle room.");
    }
}

void resets(const oa::AssetStore& store) {
    for (const auto& c : room_reset_cases) {
        auto battle = std::make_unique<Battle>();
        Room room;
        Widget root;
        open_room(room, root, store, *battle);
        if (c.game_third_taken)
            OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        OA_CHECK(press(room, root, "Play") == Action::play);
        OA_CHECK(battle->info[0].session_flags == 0x20);
        OA_CHECK(battle->info[1].session_flags == 0x20);
        // Unrelated player flags must survive the change.
        set_roster(*battle, c);
        const auto& third = battle->game.players[2];
        OA_CHECK(third.status == c.game_third_status);
        OA_CHECK(third.occupied == c.game_third_taken);
        const auto* calls = room_reset_calls + c.first_call;
        const auto action = press(room, named(root, std::to_string(c.slot)), "PlayerName");
        if (calls[1].called == room_reset_calls_name) {
            OA_CHECK(action == Action::changed);
            OA_CHECK(third.occupied == 1);
            OA_CHECK(third.status == calls[2].arguments[1].offset);
        } else if (calls[1].called == room_reset_calls_remove) {
            OA_CHECK(action == Action::changed);
            OA_CHECK(!third.occupied);
        } else {
            OA_CHECK(battle->game.players[0].status == 1 && battle->game.players[0].occupied);
        }
        check_flags(*battle, c, room_reset_changes, room_reset_local_seat);
    }
}

/// Clearing the human's ready mark stops at the ten walked seats.
void spare_seat_ready(const oa::AssetStore& store) {
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    auto& spare = battle->game.players[OA_KINGDOMS_PLAYER_COUNT];
    spare.occupied = 1;
    spare.status = 2;
    battle->info[OA_KINGDOMS_PLAYER_COUNT].session_flags = 0x20;
    OA_CHECK(press(room, named(root, "0"), "PlayerName") == Action::none);
    OA_CHECK(battle->info[OA_KINGDOMS_PLAYER_COUNT].session_flags == 0x20);
}

/// An occupied seat with no controller is not a teammate. Play still starts.
void watcher_is_not_a_team(const oa::AssetStore& store) {
    namespace phases = oa::kingdoms::sim::core::phases;
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    battle->map = "Abnar's Terrace";
    battle->capacity = 4;
    OA_CHECK(press(room, named(root, "0"), "PlayerTeam") == Action::changed);
    OA_CHECK(press(room, named(root, "1"), "PlayerTeam") == Action::changed);
    OA_CHECK(press(room, named(root, "1"), "PlayerTeam") == Action::changed);
    auto& seat = battle->game.players[2];
    seat.occupied = 1;
    seat.status = 0;
    seat.index = 2;
    // An empty seat keeps the unused colour. Painting that index walks off the row.
    battle->info[2].colour = 0;
    const auto mark = phases::info_alliance_mark(battle->info[0]).mark;
    phases::info_alliance_mark(battle->info[2]).mark = mark;
    OA_CHECK(press(room, root, "Play") == Action::play);
    OA_CHECK(room.notice().empty());
}

/// A brain chosen for a computer player stays with that player: another player
/// of the row and a person start without it, and the room opens on it again.
void chosen_brains(const oa::AssetStore& store) {
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    const oa::ui::brain_picker::Choice choice{
        .brain = "patrol", .level = "second", .options = {{"hold", "true"}}
    };
    const auto holds = [&](std::size_t seat, bool chosen) {
        const auto& kept = battle->brain_choices[seat];
        return battle->brains[seat] == (chosen ? "patrol" : "") &&
               kept.brain == battle->brains[seat] && kept.level == (chosen ? "second" : "") &&
               kept.options.size() == (chosen ? 1U : 0U);
    };
    OA_CHECK(!computer_seat(*battle, 0) && computer_seat(*battle, 1));
    OA_CHECK(!computer_seat(*battle, 2) && !computer_seat(*battle, -1));
    OA_CHECK(!computer_seat(*battle, OA_KINGDOMS_PLAYER_COUNT));

    choose_brain(*battle, 0, choice, false);
    choose_brain(*battle, 2, choice, false);
    OA_CHECK(holds(0, false) && holds(1, false) && holds(2, false));
    choose_brain(*battle, 1, choice, false);
    OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
    OA_CHECK(holds(1, true) && holds(2, false));
    choose_brain(*battle, 1, choice, true);
    OA_CHECK(holds(0, false) && holds(1, true) && holds(2, true));

    OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
    OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
    OA_CHECK(computer_seat(*battle, 2) && holds(1, true) && holds(2, false));

    Room again;
    Widget reopened;
    open_room(again, reopened, store, *battle);
    OA_CHECK(holds(1, true));

    // The original computer player is a choice of its own, with its level.
    choose_brain(*battle, 1, {.level = "easy"}, false);
    OA_CHECK(battle->brains[1] == "builtin");
    OA_CHECK(battle->brain_choices[1].brain.empty());
    OA_CHECK(battle->brain_choices[1].level == "easy");
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        oa::AssetStore store(oa::test::require_kingdoms_game_directory("the skirmish room"));
        store.discover(oa::kingdoms_discovery_plan());
        navigation(store);
        name_cycle(store);
        unavailable_sides(store);
        sides_and_colours(store);
        players(store);
        recorded_roster(store);
        expansion_sides(store);
        rules(store);
        unit_ceiling(store);
        unit_floor(store);
        play(store);
        capacity(store);
        resets(store);
        spare_seat_ready(store);
        watcher_is_not_a_team(store);
        chosen_brains(store);
    } else {
        const auto path = oa::test::make_scratch_directory("kingdoms-room");
        Room room;
        Widget root;
        OA_CHECK(room.click(root, 0, 0) == Action::none);
        auto battle = std::make_unique<Battle>();
        OA_CHECK(!room.open(oa::AssetStore(path), root, *battle));
        OA_CHECK(room.notice().empty());
        damaged_names(path);
        std::filesystem::remove_all(path);
    }
    return oa::test::check_exit_status();
}
