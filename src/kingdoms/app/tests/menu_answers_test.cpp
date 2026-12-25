// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the menus of the installed game do with the right button, with the keys of
// a list of maps, with Delete and Control in a line of text, and what the help line
// says of the list of maps.
#include "lan.hpp"
#include "menu_play.hpp"
#include "runtime_calls.hpp"

#include "oa/base/text.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>

namespace {
using namespace oa::kingdoms::app;
using oa::formats::gui::Widget;

const Widget* named(const Widget& root, std::string_view name) {
    for (const auto& child : root.children) {
        if (child.name.text == name)
            return &child;
        if (const auto* found = named(child, name))
            return found;
    }
    return nullptr;
}

/// The menus with players' names of their own, so a run leaves none in the game's folder.
struct Menus : MenuPlay {
    std::filesystem::path players{oa::test::make_scratch_directory("oa-menu-answers")};
    std::ostringstream log{};

    /// @param room whether the test puts a network room together, as a scripted match has it
    explicit Menus(bool room = false) {
        run.profiles = players;
        if (room)
            run.match_ticks = 1;
        OA_CHECK(hooks.create(&run));
        bind_lan(run);
    }

    Menus(const Menus&) = delete;
    Menus& operator=(const Menus&) = delete;

    ~Menus() {
        std::error_code ignored;
        std::filesystem::remove_all(players, ignored);
    }

    void send(const MenuEvent& event) {
        run.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(&run));
    }

    void press(int x, int y, bool right) {
        for (const auto kind :
             {MenuEvent::Kind::move, MenuEvent::Kind::press, MenuEvent::Kind::release}) {
            MenuEvent event{kind, x, y};
            event.right = right && kind != MenuEvent::Kind::move;
            send(event);
        }
    }

    void type(std::string_view letters) {
        for (const char letter : letters)
            key(letter);
    }

    /// Presses a letter with Control held.
    void command(char letter) {
        MenuEvent event{MenuEvent::Kind::key, 0, 0, letter};
        event.primary = true;
        send(event);
    }

    /// The control of this name on the screen that takes input.
    const Widget* control(std::string_view name) {
        shown = runtime_calls::shown_panels(run);
        for (auto panel = shown.panels.rbegin(); panel != shown.panels.rend(); ++panel)
            if (const auto* found = named(*panel, name))
                return found;
        return nullptr;
    }

    std::string typed(std::string_view name) {
        const auto* line = control(name);
        OA_CHECK(line != nullptr);
        return line ? line->edit_text.text : std::string{};
    }

    void open_story() { click(320, 300); }

    /// Opens the list of games without the box for an address.
    void open_connection() {
        click(518, 300);
        key(menu_keys::escape);
        OA_CHECK(run.opponents && run.opponents->current() == "selectgame");
    }

    /// Opens a room this player hosts, with a second player in it and no network.
    void open_network_room() {
        click(518, 300);
        run.room_maps = oa::kingdoms::ui::screens_skirmish::map_names(*run.store, false, nullptr);
        run.lan = std::make_unique<LanRoom>(true, log);
        LoadProbe::arm(*run.lan, 1, 2);
        for (uint8_t seat = 0; seat < 2; ++seat) {
            auto& info = LoadProbe::info(*run.lan, seat);
            info.host = seat == 0;
            info.side = info.colour = seat;
            oa::base::text::copy_terminated(info.map_name, "Abnar's Terrace");
        }
        OA_CHECK(runtime_calls::open_room(run));
        OA_CHECK(run.oa_screens->screen_id() == "battlemenumulti");
    }

    runtime_calls::ShownPanels shown{};
};

void describe(const Widget& control, std::ostream& out) {
    out << control.name.text << ' ' << control.enabled << ' ' << control.state << ' '
        << control.value << ' ' << control.first_row << ' ' << control.selection << ' '
        << control.edit_text.text;
    if (control.state >= 0 && static_cast<std::size_t>(control.state) < control.texts.size())
        out << ' ' << control.texts[static_cast<std::size_t>(control.state)].text.text;
    out << '\n';
    for (const auto& child : control.children)
        describe(child, out);
}

/// Everything the player can see of the menus: the screen, its boxes and every control.
std::string appearance(Menus& play) {
    std::ostringstream out;
    out << play.run.oa_screens->screen_id() << ' ' << play.run.oa_screens->modal() << '\n';
    // A lamp is lit from its rule and has no state of its own.
    if (play.run.in_setup) {
        const auto& rules = play.run.setup_battle->rules;
        out << rules.random_start_locations << '\n';
    }
    for (const auto& panel : runtime_calls::shown_panels(play.run).panels)
        describe(panel, out);
    return std::move(out).str();
}

struct Press {
    const char* name{};
    int x{}, y{};
    bool button{true}; ///< a button, and not a row or a track
};

/// Walks through the menus with the left button in one game and the right one in
/// another. After each press both games look the same; what is no button takes a
/// left press only, and the right one changes nothing.
void the_right_button_walks(
    const std::function<void(Menus&)>& open, std::initializer_list<Press> walk, bool room = false
) {
    Menus left(room), right(room);
    open(left);
    open(right);
    for (const auto& press : walk) {
        for (auto* play : {&left, &right})
            play->send({MenuEvent::Kind::move, press.x, press.y});
        const auto before = appearance(right);
        OA_CHECK(appearance(left) == before);
        right.press(press.x, press.y, true);
        const auto answered = appearance(right);
        // A row or a track leaves the right button alone, and the left one is not tried.
        if (press.button)
            left.press(press.x, press.y, false);
        const bool good = answered == appearance(left) && (answered != before) == press.button;
        if (!good)
            std::cerr << press.name << ": the right button "
                      << (answered == before ? "does nothing" : "acts") << '\n';
        OA_CHECK(good);
    }
}

void the_right_button_presses_buttons() {
    the_right_button_walks(
        [](Menus&) {},
        {
            {"Options", 553, 440},
            {"Unit Chat On", 270, 289},
            {"Game Speed arrow", 414, 204},
            {"Game Speed track", 390, 204, false},
            {"Options Cancel", 139, 373},
            {"Play Machine", 121, 298},
            {"side", 233, 71},
            {"computer's row", 86, 116},
            {"Random Start Locations", 564, 137},
            {"map row", 300, 330, false},
            {"Load", 142, 434},
            {"no saved games", 500, 308},
            {"Previous", 77, 434},
            {"Settings mark", 604, 36},
        }
    );
    the_right_button_walks(
        [](Menus& play) {
            play.open_story();
            play.type("ann");
        },
        {
            {"campaign row", 380, 240, false},
            {"name OK", 501, 374},
            {"Change User", 142, 434},
            {"name Cancel", 140, 372},
            {"Previous", 77, 434},
        }
    );
    the_right_button_walks(
        [](Menus& play) { play.open_connection(); },
        {{"Address", 128, 420}, {"address Cancel", 238, 308}, {"Host", 495, 435}}
    );
    the_right_button_walks(
        [](Menus& play) { play.open_network_room(); },
        {
            {"Options", 500, 434},
            {"Options Cancel", 139, 373},
            {"Map", 141, 434},
            {"map row", 200, 150, false},
            {"map arrow", 321, 215},
            {"Map Cancel", 141, 412},
        },
        true
    );
}

/// The keys choose maps in the skirmish room and in a host's box of maps, a page at a time
/// by the original's count of rows.
void keys_choose_maps() {
    for (const bool network : {false, true}) {
        Menus play(network);
        if (network) {
            play.open_network_room();
            play.click(141, 434);
        } else {
            play.click(121, 298);
            play.key(menu_keys::home);
        }
        OA_CHECK(play.run.skirmish != nullptr);
        if (!play.run.skirmish)
            return;
        const auto first_row = [&] {
            const auto* list = play.control("MapList");
            OA_CHECK(list != nullptr);
            return list ? list->first_row : -1;
        };
        const auto map = [&] { return play.run.skirmish->selection(); };
        play.key(menu_keys::home);
        const auto first = map();
        OA_CHECK(first == "Abnar's Terrace" && first_row() == 0);
        const auto* list = play.control("MapList");
        const int page = list ? list->last_row - list->first_row : 0;
        play.key(menu_keys::page_down);
        const auto second = map();
        OA_CHECK(page > 0 && first_row() == page + 1);
        if (network)
            OA_CHECK(second == play.run.room_maps.at(static_cast<std::size_t>(page) + 1));
        play.key(menu_keys::down);
        OA_CHECK(map() != second && first_row() == page + 1);
        play.key(menu_keys::up);
        OA_CHECK(map() == second);
        play.key(menu_keys::page_up);
        OA_CHECK(map() == first && first_row() == 0);
        play.key(menu_keys::end);
        OA_CHECK(map() != first && map() != second);
        play.key(menu_keys::home);
        OA_CHECK(map() == first && first_row() == 0);
    }
}

/// The help line names the list of maps under the pointer in both places.
void the_map_list_has_its_help() {
    for (const bool network : {false, true}) {
        Menus play(network);
        if (network) {
            play.open_network_room();
            play.click(141, 434);
            play.send({MenuEvent::Kind::move, 200, 150});
        } else {
            play.click(121, 298);
            play.send({MenuEvent::Kind::move, 300, 330});
        }
        OA_CHECK(play.run.menu->help_text() == "Select map");
    }
}

/// With the caret in the name of a new campaign's player, neither the wheel over the
/// campaigns nor Up and Down choose another campaign.
void the_name_box_keeps_its_campaign() {
    Menus play;
    play.open_story();
    play.type("ann");
    OA_CHECK(play.run.story != nullptr);
    if (!play.run.story)
        return;
    const auto& choice = play.run.story->journal.choice;
    OA_CHECK(choice.player == "ann");
    const auto book = choice.file;
    for (const float notches : {-1.0F, 1.0F, -1.0F}) {
        MenuEvent wheel{MenuEvent::Kind::wheel, 380, 240};
        wheel.notches = notches;
        play.send(wheel);
        OA_CHECK(choice.file == book);
    }
    for (const int32_t arrow : {menu_keys::down, menu_keys::down, menu_keys::up}) {
        play.key(arrow);
        OA_CHECK(choice.file == book && choice.player == "ann");
    }
}

/// Right turns no page of the campaign book to a chapter that is not open.
void a_closed_chapter_stays_closed() {
    Menus play;
    play.open_story();
    play.type("ann");
    play.click(501, 374);
    OA_CHECK(play.run.story != nullptr);
    if (!play.run.story)
        return;
    const auto& journal = play.run.story->journal;
    OA_CHECK(journal.page() == 1 && journal.playable());
    for (const int32_t key : {menu_keys::right, menu_keys::page_down, menu_keys::down}) {
        play.key(key);
        OA_CHECK(journal.page() == 1 && journal.playable());
    }
}

/// Delete takes away the letter after the caret, and Control with a letter types nothing.
void lines_take_delete_and_no_commands() {
    const auto edit = [](Menus& play, std::string_view line) {
        play.type("abc");
        play.command('d');
        play.command('A');
        OA_CHECK(play.typed(line) == "abc");
        play.key(menu_keys::home);
        play.key(menu_keys::del);
        OA_CHECK(play.typed(line) == "bc");
        play.key(menu_keys::right);
        play.key(menu_keys::del);
        play.key(menu_keys::del);
        OA_CHECK(play.typed(line) == "b");
    };
    {
        Menus play;
        play.open_story();
        edit(play, "PlayerEditName");
    }
    {
        Menus play;
        play.open_connection();
        play.click(495, 435);
        for (const auto* line : {"GameName", "GamePassword", "PlayerName"}) {
            edit(play, line);
            play.key(menu_keys::tab);
        }
    }
    {
        Menus play;
        play.open_connection();
        play.click(128, 420);
        play.type("1.2");
        play.command('3');
        play.key(menu_keys::home);
        play.key(menu_keys::del);
        OA_CHECK(play.typed("TCPIPAddress") == ".2");
    }
}

} // namespace

int main() {
    the_right_button_presses_buttons();
    keys_choose_maps();
    the_map_list_has_its_help();
    the_name_box_keeps_its_campaign();
    a_closed_chapter_stays_closed();
    lines_take_delete_and_no_commands();
    return oa::test::check_exit_status();
}
