// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which sounds the installed menus and their boxes make, press by press. The
// expected files were heard from the original game at the same presses.
#include "battle_message.hpp"
#include "control_box.hpp"
#include "game_sound.hpp"
#include "lan.hpp"
#include "match_setup.hpp"
#include "menu_controls.hpp"
#include "menu_play.hpp"
#include "network_box.hpp"
#include "runtime_calls.hpp"
#include "skirmish.hpp"
#include "sound_requests.hpp"

#include "oa/base/text.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms::app;
using oa::formats::gui::Widget;

constexpr std::string_view menu_button = "sounds\\menubutton.wav";
constexpr std::string_view ok = "sounds\\ok.wav";
constexpr std::string_view cancel = "sounds\\cancel.wav";
constexpr std::string_view reset = "sounds\\reset.wav";
constexpr std::string_view scroll_up = "sounds\\scrollup.wav";
constexpr std::string_view scroll_down = "sounds\\scrolldown.wav";
constexpr std::string_view silence{};

/// What a running game keeps pointers to, so it has to outlive the game.
struct Lent {
    std::filesystem::path scratch{oa::test::make_scratch_directory("oa-menu-sounds")};
    Requests waves{};
    std::ostringstream log{};
};

/// The menus with a sound device, a folder of players and one of saved games.
struct Heard : Lent, MenuPlay {

    /// @param room whether the test puts a network room together, as a scripted match has it
    explicit Heard(bool room = false) {
        run.cinema.muted = false;
        run.profiles = scratch / "players";
        run.preferences_file = scratch / "menus.conf";
        if (room)
            run.match_ticks = 1;
        OA_CHECK(hooks.create(&run));
        bind_lan(run);
        OA_CHECK(run.sound && run.sound->mixer.device_open);
        waves.listen(run.sound->mixer);
        // Presses come faster than their sounds end. Let the oldest give way,
        // so each request reaches the device.
        run.sound->mixer.voice_rules.drop_unless_lower_priority = false;
    }

    Heard(const Heard&) = delete;
    Heard& operator=(const Heard&) = delete;

    ~Heard() {
        hooks.shutdown(&run);
        std::error_code ignored;
        std::filesystem::remove_all(scratch, ignored);
    }

    /// Checks the sounds since the last look, and forgets them.
    void expect(const std::string& press, std::string_view file) {
        std::string made;
        for (const auto& wave : waves.requests)
            made += (made.empty() ? "" : " ") + wave.file;
        waves.requests.clear();
        if (made != file)
            std::cerr << press << ": heard \"" << made << "\", not \"" << file << "\"\n";
        OA_CHECK(made == file);
    }

    /// The control's middle on the screen that takes input.
    bool find(const Widget& root, std::string_view name, int& x, int& y) const {
        for (const auto& child : root.children) {
            if (child.name.text == name && child.width > 0) {
                x = child.x + child.width / 2;
                y = child.y + child.height / 2;
                return true;
            }
            if (find(child, name, x, y))
                return true;
        }
        return false;
    }

    /// Clicks a control by its name and checks what is heard.
    void press(std::string_view name, std::string_view file) {
        press_on(runtime_calls::shown_panels(run).panels, name, file);
    }

    /// Clicks a control of one of these panels by its name and checks what is heard.
    void press_on(const std::vector<Widget>& panels, std::string_view name, std::string_view file) {
        int x = 0, y = 0;
        const bool there =
            std::ranges::any_of(panels, [&](const auto& panel) { return find(panel, name, x, y); });
        if (!there)
            std::cerr << "No control " << name << '\n';
        OA_CHECK(there);
        waves.requests.clear();
        click(x, y);
        expect(std::string(name), file);
    }

    /// Clicks a point and checks what is heard.
    void press_at(int x, int y, std::string_view file) {
        waves.requests.clear();
        click(x, y);
        expect(std::to_string(x) + "," + std::to_string(y), file);
    }

    /// Presses a key and checks what is heard.
    void press_key(int code, std::string_view file) {
        waves.requests.clear();
        key(code);
        if (run.failed)
            std::cerr << "The game stopped at key " << code << '\n';
        expect("key " + std::to_string(code), file);
    }

    void type(std::string_view letters) {
        for (const char letter : letters)
            key(letter);
    }

    /// Presses a letter with Control held, lets go of both, and checks what is heard.
    void command(char letter) {
        waves.requests.clear();
        key(menu_keys::left_ctrl);
        key(letter);
        for (const int code : {static_cast<int>(letter), menu_keys::left_ctrl})
            run.cinema.input.push_back({MenuEvent::Kind::key_up, 0, 0, code});
        OA_CHECK(hooks.receive_input(&run));
        expect(std::string("Ctrl+") + letter, silence);
    }

    /// Starts a battle of two seats and lets its opening calls pass.
    bool begin_battle() {
        click(121, 298);
        const bool showing = run.in_setup && begin();
        OA_CHECK(showing);
        if (showing)
            steps(2);
        return showing;
    }

    Setup& match() { return *run.battle->state; }
};

/// A key that closes a box is heard only when the screen beneath names its sound.
void keys_in_the_options_box() {
    Heard play;
    play.press("Options", menu_button);
    play.press_key(menu_keys::escape, silence);
    play.press("Options", menu_button);
    play.press_key(menu_keys::enter, silence);
    play.press("Options", menu_button);
    play.press("Cancel", cancel);
    OA_CHECK(!play.run.options_dialog);

    play.click(121, 298);
    OA_CHECK(play.run.in_setup);
    play.press("Options", menu_button);
    // The room's Previous names the same file.
    play.press_key(menu_keys::escape, cancel);
    play.press("Options", menu_button);
    play.press_key(menu_keys::enter, silence);
    OA_CHECK(play.run.in_setup && !play.run.options_dialog);
}

/// The room's message boxes are silent at Enter and Escape, and heard at their button.
void keys_in_the_room_messages() {
    Heard play;
    play.click(121, 298);
    OA_CHECK(play.run.in_setup);
    play.press("LoadSkirmish", menu_button);
    OA_CHECK(play.run.requester);
    play.press_key(menu_keys::enter, silence);
    OA_CHECK(!play.run.requester);
    play.press("LoadSkirmish", menu_button);
    play.press_key(menu_keys::escape, silence);
    OA_CHECK(!play.run.requester);
    play.press("LoadSkirmish", menu_button);
    play.press("Ok", ok);
    OA_CHECK(!play.run.requester);
}

/// The book's Change User is silent until it was pressed once, and the name box over it
/// is heard at Escape, at its arrows and at its buttons.
void change_user_and_its_box() {
    Heard play;
    play.click(320, 300);
    OA_CHECK(play.run.story != nullptr);
    play.type("ann");
    play.key(menu_keys::enter);
    if (!play.run.story)
        return;
    using oa::kingdoms::ui::screens_campaign::Screen;
    const auto& journal = play.run.story->journal;
    OA_CHECK(journal.screen == Screen::book);
    play.press("ChangeUser", silence);
    OA_CHECK(journal.screen == Screen::choice);
    play.press_key(menu_keys::escape, cancel);
    OA_CHECK(journal.screen == Screen::book);
    play.press("ChangeUser", menu_button);
    play.press("Cancel", cancel);
    play.press("ChangeUser", menu_button);
    play.press_key(menu_keys::escape, cancel);
    play.press_key(menu_keys::escape, cancel);
    OA_CHECK(!play.run.story);

    // A book opened again starts anew.
    play.click(320, 300);
    play.key(menu_keys::enter);
    OA_CHECK(play.run.story && play.run.story->journal.screen == Screen::book);
    play.press("ChangeUser", silence);
}

/// The host's box of maps is heard at its arrows and at Escape, which the room's Previous
/// names too.
void the_box_of_maps() {
    Heard play(true);
    play.click(518, 300);
    play.run.room_maps =
        oa::kingdoms::ui::screens_skirmish::map_names(*play.run.store, false, nullptr);
    play.run.lan = std::make_unique<LanRoom>(true, play.log);
    LoadProbe::arm(*play.run.lan, 1, 2);
    for (uint8_t seat = 0; seat < 2; ++seat) {
        auto& info = LoadProbe::info(*play.run.lan, seat);
        info.host = seat == 0;
        info.side = info.colour = seat;
        oa::base::text::copy_terminated(info.map_name, "Abnar's Terrace");
    }
    OA_CHECK(runtime_calls::open_room(play.run));
    play.press("Map", menu_button);
    play.press_at(321, 105, scroll_up);
    play.press_at(321, 213, scroll_down);
    play.press_key(menu_keys::escape, cancel);
}

/// The battle's menu names no sound but its exit's, so the keys that close it, and the
/// boxes over it, are silent. The menu under Options outlasts Enter there.
void keys_in_the_battle_boxes() {
    Heard play;
    if (!play.begin_battle())
        return;
    const auto menu_open = [&] { return battle_menu_open(*play.run.battle); };
    const auto menu = [&](std::string_view name) {
        play.press_on({play.match().pause_root}, name, silence);
    };
    for (const int code : {menu_keys::escape, menu_keys::enter}) {
        play.press_key(menu_keys::f1, silence);
        OA_CHECK(menu_open());
        play.press_key(code, silence);
        OA_CHECK(!menu_open());
        play.command('l');
        OA_CHECK(play.run.requester);
        play.press_key(code, silence);
        OA_CHECK(!play.run.requester);
    }
    play.press_key(menu_keys::f1, silence);
    menu("Options");
    OA_CHECK(play.run.options_dialog);
    play.press_key(menu_keys::escape, silence);
    menu("Options");
    play.press_key(menu_keys::enter, ok);
    menu("Options");
    play.press("Cancel", cancel);
    menu("LoadGame");
    OA_CHECK(play.run.requester);
    play.press_key(menu_keys::escape, ok);
    play.press_key(menu_keys::escape, silence);
    OA_CHECK(!menu_open() && play.run.showing_battle);
}

/// Each button and arrow of the box of saved games is heard as its layout names it.
void the_box_of_saved_games() {
    Heard play;
    if (!play.begin_battle())
        return;
    for (const char letter : {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k'}) {
        play.command('s');
        OA_CHECK(play.run.chooser != nullptr);
        play.key(letter);
        play.key(menu_keys::enter);
        OA_CHECK(!play.run.chooser);
    }
    play.command('s');
    play.press_at(256, 288, scroll_down);
    play.press_at(256, 180, scroll_up);
    play.press_key(menu_keys::escape, silence);
    play.command('s');
    play.press("Cancel", cancel);
    play.command('s');
    play.press("DeleteGame", reset);
    play.press_key(menu_keys::escape, silence);
    play.press_key(menu_keys::escape, silence);
    OA_CHECK(!play.run.chooser);
}

/// The boxes of a network battle are heard at their buttons.
void the_network_boxes() {
    Heard play;
    if (!play.begin_battle())
        return;
    auto& match = play.match();
    const auto kind = match.hooks.session_kind;
    const auto open = [&] {
        match.hooks.session_kind = [](void*, oa::kingdoms::oa_ref32) -> int32_t { return 3; };
        play.key(installed_key_for_command(*play.run.battle, "DiplomacyMenu"));
        match.hooks.session_kind = kind;
        OA_CHECK(match.diplomacy != nullptr);
    };
    Widget box;
    OA_CHECK(read_network_box(*play.run.store, "diplomacy", 640, 480, box).empty());
    for (const auto& [name, file] : {std::pair{"Ok", ok}, std::pair{"Cancel", cancel}}) {
        open();
        play.press_on({box}, name, file);
        OA_CHECK(!match.diplomacy);
    }
    open();
    play.press_key(menu_keys::escape, silence);
    OA_CHECK(!match.diplomacy);

    // The host's Control, over a screen that names Ok's sound and not Cancel's.
    LanRoom room(true, play.log);
    LoadProbe::arm(room, 1, 2);
    const PlayerInfoSource players{
        &room, [](void* owner, oa::kingdoms::oa_ref32) -> oa::kingdoms::KingdomsPlayerInfo& {
            return LoadProbe::info(*static_cast<LanRoom*>(owner), 0);
        }
    };

    struct Answer {
        int32_t key;
        std::string_view button, sound;
    };

    for (const auto& answer :
         {Answer{0, "Ok", ok},
          {0, "Cancel", cancel},
          {menu_keys::enter, "Ok", ok},
          {menu_keys::escape, "Cancel", silence}}) {
        std::string problem;
        const auto control =
            ControlScreen::open(*play.run.store, 640, 480, room.session(), players, problem);
        OA_CHECK(control != nullptr && problem.empty());
        if (!control)
            return;
        control->sound_through(play.run.sound.get(), {"ok.wav"});
        play.waves.requests.clear();
        MenuEvent event{MenuEvent::Kind::key, 0, 0, answer.key};
        if (!answer.key) {
            OA_CHECK(
                read_network_box(*play.run.store, "multiplayercontrol", 640, 480, box).empty()
            );
            event.kind = MenuEvent::Kind::press;
            OA_CHECK(play.find(box, answer.button, event.x, event.y));
        }
        OA_CHECK(control->take(event) == answer.button && control->closed());
        play.expect("Control key " + std::to_string(answer.key), answer.sound);
    }

    // A message over the battle, as the question whether to watch it.
    struct Question {
        bool by_key;
        std::vector<std::string> beneath;
        std::string_view sound;
    };

    for (const auto& asked :
         {Question{false, {}, ok}, {true, {}, silence}, {true, {"ok.wav"}, ok}}) {
        BattleMessage message(
            *play.run.store,
            "Text",
            BattleMessage::ok,
            640,
            480,
            play.run.sound.get(),
            asked.beneath
        );
        play.waves.requests.clear();
        MenuEvent event{MenuEvent::Kind::key, 0, 0, menu_keys::enter};
        if (!asked.by_key) {
            event.kind = MenuEvent::Kind::press;
            OA_CHECK(play.find(message.root(), "Ok", event.x, event.y));
        }
        auto answer = message.take(event);
        if (!asked.by_key) {
            event.kind = MenuEvent::Kind::release;
            answer = message.take(event);
        }
        OA_CHECK(answer == BattleMessage::ok);
        play.expect(asked.by_key ? "message key" : "message press", asked.sound);
    }
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IOLBF, BUFSIZ);
    (void)oa::test::require_kingdoms_game_directory("Kingdoms menu sounds");
    keys_in_the_options_box();
    keys_in_the_room_messages();
    change_user_and_its_box();
    the_box_of_maps();
    keys_in_the_battle_boxes();
    the_box_of_saved_games();
    the_network_boxes();
    return oa::test::check_exit_status();
}
