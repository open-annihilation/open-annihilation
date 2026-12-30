// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the list of games looks: the hint beside the Boneyards button, once; the
// olive band of the chosen game with its values beside their headings; and the
// boxes over it, which dim it once and hide nothing.
#include "loopback_address.hpp"
#include "menu_controls.hpp"
#include "menu_play.hpp"
#include "runtime_calls.hpp"

#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using present::surface::Frame;

struct Area {
    int32_t x{}, y{}, width{}, height{};

    bool holds(int32_t column, int32_t row) const {
        return column >= x && column < x + width && row >= y && row < y + height;
    }
};

/// The menu as it is composed, without the pointer.
Frame picture(MenuPlay& play) {
    OA_CHECK(runtime_calls::compose_menu(play.run));
    return *play.run.composed;
}

uint16_t at(const Frame& frame, int32_t x, int32_t y) {
    const auto pixel = frame.pixels()[static_cast<std::ptrdiff_t>(y) * frame.stride() + x];
    return static_cast<uint16_t>(pixel & 0x7fff);
}

/// Counts the pixels in one area, and outside the others, that are not what
/// the first picture's become.
template <class Change>
int differing(
    const Frame& now,
    const Frame& before,
    const Area& in,
    std::initializer_list<Area> leave_out,
    Change change
) {
    int count = 0;
    for (int32_t y = in.y; y < in.y + in.height; ++y)
        for (int32_t x = in.x; x < in.x + in.width; ++x) {
            const auto holds = [&](const Area& area) { return area.holds(x, y); };
            if (std::ranges::none_of(leave_out, holds))
                count += at(now, x, y) != change(at(before, x, y));
        }
    return count;
}

/// Everything above the help line.
constexpr Area above_help{0, 0, 640, 440};
/// The hint's patch with its edge, from a picture of the original.
constexpr Area hint_patch{249, 7, 176, 78};

uint16_t same(uint16_t pixel) {
    return pixel;
}

/// Opens the list of games, in a game that never showed it before.
bool open_connection(MenuPlay& play) {
    if (!play.hooks.create(&play.run))
        return false;
    play.click(518, 300);
    return play.run.opponents && play.run.opponents->current() == "selectgame";
}

/// The hint lies on its patch until a press, and is not said again.
void the_hint_shows_once() {
    MenuPlay play;
    OA_CHECK(open_connection(play));
    if (!play.run.opponents)
        return;
    OA_CHECK(play.run.opponents->hint() != nullptr);
    const Frame hinted = picture(play);
    play.key('a');
    play.key(8);
    OA_CHECK(play.run.opponents->hint() == nullptr);
    const Frame plain = picture(play);
    OA_CHECK(differing(hinted, plain, above_help, {hint_patch}, same) == 0);
    // Between the words and the patch's edge, where only its own shade lies.
    constexpr Area under_words{251, 80, 170, 3};
    OA_CHECK(differing(hinted, plain, under_words, {}, [](uint16_t pixel) {
                 const auto channel = [&](int shift) {
                     return ((pixel >> shift) & 31) * 7 / 32 << shift;
                 };
                 return static_cast<uint16_t>(channel(10) | channel(5) | channel(0));
             }) == 0);
    int pale = 0;
    for (int32_t y = 9; y < 80; ++y)
        for (int32_t x = 251; x < 420; ++x)
            pale += ((at(hinted, x, y) >> 10) & 31) > 24;
    // Four lines of small letters.
    OA_CHECK(pale > 300 && pale < 1200);

    OA_CHECK(play.run.options.text("Boneyards", "BYHighlightBY") == "1");
    play.key(menu_keys::escape);
    OA_CHECK(!play.run.opponents);
    play.click(518, 300);
    OA_CHECK(play.run.opponents && play.run.opponents->hint() == nullptr);
}

/// What one of the open box's entries holds.
std::string entry_text(const MenuPlay& play, std::string_view name) {
    const auto controls = play.run.opponents->controls();
    const auto entry = std::ranges::find_if(controls, [&](const auto& control) {
        return control.name.text == name;
    });
    OA_CHECK(entry != controls.end());
    return entry == controls.end() ? std::string{} : entry->edit_text.text;
}

/// Tab goes down the box for hosting a game one entry at a time, however long
/// it is held.
void a_held_tab_goes_one_entry_on() {
    MenuPlay play;
    OA_CHECK(open_connection(play));
    if (!play.run.opponents)
        return;
    play.key(menu_keys::escape);
    play.click(495, 435);
    OA_CHECK(play.run.opponents->current() == "hostgame");
    MenuEvent tab{MenuEvent::Kind::key, 0, 0, menu_keys::tab};
    for (const char letter : {'a', 'b', 'c'}) {
        play.key(letter);
        for (const bool repeat : {false, true, true}) {
            tab.repeat = repeat;
            play.run.cinema.input.push_back(tab);
        }
        OA_CHECK(play.hooks.receive_input(&play.run));
    }
    OA_CHECK(entry_text(play, "GameName") == "a");
    OA_CHECK(entry_text(play, "GamePassword") == "b");
    OA_CHECK(entry_text(play, "PlayerName") == "c");
}

#if defined(__linux__)
/// A host who leaves the room finds no name in the list of games. The box for hosting
/// another has the last game's name and password, now and after a visit to the main menu.
/// All of it as the original showed it.
void a_left_room_leaves_the_games_name() {
    ::setenv("OA_KINGDOMS_BIND_ADDRESS", tests::loopback_address(98).c_str(), 1);
    MenuPlay play;
    auto& run = play.run;
    OA_CHECK(open_connection(play));
    if (!run.opponents)
        return;
    bind_lan(run);
    // Escape closes the hint first, then the list, which opens again with the run's own services.
    play.key(menu_keys::escape);
    play.key(menu_keys::escape);
    OA_CHECK(!run.opponents);
    play.click(518, 300);
    // Tab goes from the game's name to its password and on to the player's name.
    const auto host_box = [&] {
        play.click(495, 435);
        OA_CHECK(run.opponents->current() == "hostgame");
    };
    OA_CHECK(run.opponents && run.opponents->current() == "selectgame");
    host_box();
    for (const char letter : std::string_view("isles\tpw\tada\r"))
        play.key(letter);
    for (int frame = 0; frame < 100 && !run.room_open(); ++frame)
        OA_CHECK(play.hooks.receive_input(&run));
    OA_CHECK(run.room_open());
    if (!run.room_open())
        return;
    // Previous.
    play.click(77, 435);
    OA_CHECK(!run.in_room && run.opponents && run.opponents->current() == "selectgame");
    for (int visit = 0; visit < 2 && run.opponents; ++visit) {
        OA_CHECK(entry_text(play, "Name").empty());
        host_box();
        OA_CHECK(entry_text(play, "PlayerName").empty());
        OA_CHECK(entry_text(play, "GameName") == "isles");
        OA_CHECK(entry_text(play, "GamePassword") == "pw");
        play.key(menu_keys::escape);
        play.key(menu_keys::escape);
        OA_CHECK(!run.opponents);
        play.click(518, 300);
    }
    // A name given in the list is there again after the main menu, and in the Host box.
    if (run.opponents) {
        for (const char letter : std::string_view("eve"))
            play.key(letter);
        play.key(menu_keys::escape);
        OA_CHECK(!run.opponents);
        play.click(518, 300);
        OA_CHECK(run.opponents && entry_text(play, "Name") == "eve");
        host_box();
        OA_CHECK(entry_text(play, "PlayerName") == "eve");
    }
    ::unsetenv("OA_KINGDOMS_BIND_ADDRESS");
}
#endif

/// Typed text begins at its box's left edge and stays there as it grows.
void typed_text_begins_at_the_left() {
    MenuPlay play;
    OA_CHECK(open_connection(play));
    if (!play.run.opponents)
        return;
    play.key(menu_keys::escape);
    play.click(495, 435);
    const auto controls = play.run.opponents->controls();
    const auto entry = std::ranges::find_if(controls, [](const auto& control) {
        return control.name.text == "GameName";
    });
    OA_CHECK(entry != controls.end());
    if (entry == controls.end())
        return;
    const Area line{entry->x, entry->y, entry->width, entry->height};
    // The caret waits in another entry while the pictures are taken.
    const auto shown = [&](std::string_view letters) {
        for (const char letter : letters)
            play.key(letter);
        play.key(menu_keys::tab);
        Frame frame = picture(play);
        play.key(menu_keys::tab);
        play.key(menu_keys::tab);
        return frame;
    };
    const Frame empty = shown("");
    const auto first_column = [&](const Frame& frame) {
        for (int32_t x = line.x; x < line.x + line.width; ++x)
            for (int32_t y = line.y; y < line.y + line.height; ++y)
                if (at(frame, x, y) != at(empty, x, y))
                    return x - line.x;
        return -1;
    };
    const auto one = first_column(shown("m"));
    OA_CHECK(one >= 0 && one <= 12);
    OA_CHECK(first_column(shown("mmmmm")) == one);
}

/// The box for hosting a game and a message over it each leave the rest of the
/// picture at half its light, with the Recordings button in it.
void boxes_dim_the_list_once() {
    MenuPlay play;
    OA_CHECK(open_connection(play));
    if (!play.run.opponents)
        return;
    auto& screens = *play.run.opponents;
    OA_CHECK(screens.key(menu_keys::escape) == ui::screens_multiplayer::Action::none);
    const Frame plain = picture(play);
    const auto box_of = [&] {
        const auto& box = screens.panels().back();
        return Area{box.x, box.y, box.width, box.height};
    };
    constexpr Area recordings{515, 33, 55, 53};
    // The Name line's caret goes while a box has the keys.
    constexpr Area name_line{70, 48, 200, 32};
    for (const char* name :
         {"entertcpipaddress", "entergamepassword", "searchmessage", "hostgame"}) {
        OA_CHECK(screens.open(name));
        const Frame boxed = picture(play);
        OA_CHECK(differing(boxed, plain, above_help, {box_of(), name_line}, dimmed) == 0);
        OA_CHECK(differing(boxed, plain, recordings, {box_of(), name_line}, dimmed) == 0);
    }
    const Frame hosting = picture(play);
    const Area under = box_of();
    // No name is given yet, so Enter brings the message.
    OA_CHECK(screens.key(menu_keys::enter) == ui::screens_multiplayer::Action::none);
    OA_CHECK(screens.current() == "ok");
    const Frame told = picture(play);
    const Area message = box_of();
    // The box beneath keeps its place at half its light too, but for its carets.
    const Area typed{under.x + 20, under.y + 40, under.width - 40, under.height - 100};
    OA_CHECK(differing(told, plain, above_help, {message, under, name_line}, dimmed) == 0);
    OA_CHECK(differing(told, hosting, under, {message, typed}, dimmed) == 0);
}

/// The chosen game's row is an olive band, and its values start at the left.
void the_chosen_game_has_an_olive_band() {
    MenuPlay play;
    OA_CHECK(open_connection(play));
    if (!play.run.opponents)
        return;
    auto& screens = *play.run.opponents;
    (void)screens.key(menu_keys::escape);
    std::array<ui::frontend::messages::ListedGame, 1> games{};
    games[0].description.version = 17;
    games[0].description.stored_mark = 21;
    games[0].instance.words[0] = 1;
    std::snprintf(games[0].game, sizeof games[0].game, "%s", "Night");
    std::snprintf(games[0].host, sizeof games[0].host, "%s", "Bea");
    std::snprintf(games[0].map, sizeof games[0].map, "%s", "abnar's terrace");
    const Frame before = picture(play);
    screens.discovered(games);
    play.click(100, 135);
    const Frame chosen = picture(play);
    // Right of the host's name, where the row has no letters.
    constexpr Area band{300, 128, 50, 16};
    int olive = 0;
    for (int32_t y = band.y; y < band.y + band.height; ++y)
        for (int32_t x = band.x; x < band.x + band.width; ++x) {
            const auto pixel = at(chosen, x, y);
            const int red = pixel >> 10, green = (pixel >> 5) & 31, blue = pixel & 31;
            olive +=
                pixel != at(before, x, y) && red - green >= 0 && red - green <= 5 && green > blue;
        }
    OA_CHECK(olive == band.width * band.height);

    // Every value's first letter stands at the same column.
    const auto first_column = [&](const char* name) {
        const auto controls = screens.controls();
        const auto value =
            std::ranges::find_if(controls, [&](const auto& w) { return w.name.text == name; });
        OA_CHECK(value != controls.end());
        if (value == controls.end())
            return -1;
        for (int32_t x = value->x; x < value->x + value->width; ++x)
            for (int32_t y = value->y; y < value->y + value->height; ++y)
                if (at(chosen, x, y) != at(before, x, y))
                    return x - value->x;
        return -1;
    };
    for (const char* name : {"Game", "Host", "MapName", "LOS", "GameStatus", "ScriptedStatus"}) {
        const auto column = first_column(name);
        OA_CHECK(column >= 0 && column <= 4);
    }
}

} // namespace

int main() {
    the_hint_shows_once();
    a_held_tab_goes_one_entry_on();
    typed_text_begins_at_the_left();
#if defined(__linux__)
    a_left_room_leaves_the_games_name();
#else
    tests::leave_out_rooms("the game list after a room");
#endif
    boxes_dim_the_list_once();
    the_chosen_game_has_an_olive_band();
    return oa::test::check_exit_status();
}
