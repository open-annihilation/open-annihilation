// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's pointer and keys over its window records. The menu here
// has the main menu's controls, rectangles, states, sounds and help captions.
// The pointer hovers each control and the help line names it; Options and
// Exit show themselves pressed while held over them and act only when let go
// over them; the movie buttons act when pressed inside their hit boxes;
// Escape does what the menu's help text says. The input file's steps are
// read and refused as they should be.

#include "input_script.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "prepare_seat.hpp"

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"
#include "oa/test/check.hpp"

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/ui/settings/settings.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace gui = oa::formats::gui;
using oa::kingdoms::app::MenuAction;
using oa::kingdoms::app::MenuEvent;
using oa::kingdoms::app::MenuInput;

/// The controls' places among the root's children, in the file's order.
enum Child : std::size_t {
    version,
    play_computer,
    play_story,
    options,
    play_player,
    help_text,
    exit_button,
    credits,
};

gui::TextSpan span(std::string_view text) {
    gui::TextSpan made;
    made.length = static_cast<int32_t>(text.size());
    made.text = std::string(text);
    return made;
}

gui::Widget control(
    gui::Kind kind,
    std::string_view name,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    int32_t state,
    int32_t states,
    std::vector<std::string_view> sounds,
    std::string_view help
) {
    gui::Widget made;
    made.kind = kind;
    made.x = x;
    made.y = y;
    made.width = width;
    made.height = height;
    made.enabled = 1;
    made.name = span(name);
    made.state = state;
    made.state_count = states;
    for (const auto sound : sounds) {
        gui::Named named;
        named.kind = 1;
        named.name = span(sound);
        made.sounds.push_back(named);
    }
    made.help.kind = 2;
    made.help.text = span(help);
    return made;
}

/// The main menu's screen: its panel and its eight controls.
gui::Widget main_menu(std::string_view escape = "") {
    gui::Widget root = control(gui::Kind::window, "MainMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.escape_key = std::string(escape);
    const auto button = gui::Kind::button;
    const auto text = gui::Kind::static_widget;
    root.children = {
        control(text, "Version", 174, 408, 295, 14, 1, 2, {}, ""),
        control(
            button,
            "PlayComputer",
            40,
            192,
            149,
            188,
            2,
            3,
            {"Default", "skirmish.wav", "Default"},
            "Play the Machine"
        ),
        control(
            button,
            "PlayStory",
            242,
            202,
            148,
            192,
            2,
            3,
            {"", "single.wav", ""},
            "Play the Adventure"
        ),
        control(button, "Options", 524, 406, 58, 56, 2, 3, {"", "menubutton.wav", ""}, "Options"),
        control(
            button,
            "PlayPlayer",
            419,
            136,
            161,
            243,
            2,
            3,
            {"Default", "multi.wav", "Default"},
            "Play an Opponent"
        ),
        control(text, "HelpText", 172, 441, 296, 31, 1, 2, {}, ""),
        control(
            button,
            "Exit",
            68,
            407,
            39,
            51,
            2,
            3,
            {"Default", "previous.wav", "Default"},
            "Exit to Windows"
        ),
        control(button, "Credits", 67, 20, 143, 156, 2, 3, {"", "", ""}, ""),
        // A control with no name, away from the others.
        control(text, "", 600, 0, 20, 20, 1, 2, {}, ""),
    };
    return root;
}

MenuEvent move(int32_t x, int32_t y) {
    return MenuEvent{MenuEvent::Kind::move, x, y, 0};
}

MenuEvent press(int32_t x, int32_t y) {
    return MenuEvent{MenuEvent::Kind::press, x, y, 0};
}

MenuEvent release(int32_t x, int32_t y) {
    return MenuEvent{MenuEvent::Kind::release, x, y, 0};
}

MenuEvent key(int32_t code) {
    return MenuEvent{MenuEvent::Kind::key, 0, 0, code};
}

void the_help_line_names_the_control_under_the_pointer() {
    MenuInput menu(main_menu());
    OA_CHECK(menu.help_text().empty());
    OA_CHECK(menu.help_line() == help_text);

    OA_CHECK(menu.handle(move(553, 434)));
    OA_CHECK(menu.hover_name() == "Options");
    OA_CHECK(menu.help_text() == "Options");
    OA_CHECK(menu.pointer_x() == 553 && menu.pointer_y() == 434);

    // The game's "Exit to Windows" reads "Exit to the system".
    OA_CHECK(menu.handle(move(87, 432)));
    OA_CHECK(menu.hover_name() == "Exit");
    OA_CHECK(menu.help_text() == "Exit to the system");

    // A movie button takes the pointer inside its hit box only.
    OA_CHECK(menu.handle(move(121, 298)));
    OA_CHECK(menu.hover_name() == "PlayComputer");
    OA_CHECK(menu.help_text() == "Play the Machine");
    OA_CHECK(menu.handle(move(45, 195)));
    OA_CHECK(menu.hover_name() == "MainMenu");
    OA_CHECK(menu.help_text().empty());

    OA_CHECK(menu.handle(move(320, 300)));
    OA_CHECK(menu.help_text() == "Play the Adventure");
    OA_CHECK(menu.handle(move(518, 300)));
    OA_CHECK(menu.help_text() == "Play an Opponent");

    // Moving within the same control changes nothing.
    OA_CHECK(!menu.handle(move(519, 301)));

    // Controls without a help caption leave the line empty.
    OA_CHECK(menu.handle(move(159, 107)));
    OA_CHECK(menu.hover_name() == "Credits");
    OA_CHECK(menu.help_text().empty());
    OA_CHECK(!menu.handle(move(300, 455)));
    OA_CHECK(menu.hover_name() == "HelpText");
    OA_CHECK(!menu.handle(move(300, 412)));
    OA_CHECK(menu.hover_name() == "Version");

    // A control without a name is hovered as one.
    (void)menu.handle(move(610, 10));
    OA_CHECK(menu.hover_name().empty());
    OA_CHECK(menu.help_text().empty());

    // Hovering presses nothing and plays nothing.
    for (std::size_t child = 0; child <= credits; ++child)
        OA_CHECK(menu.state(child) == main_menu().children[child].state);
    OA_CHECK(menu.sounds().empty());
    OA_CHECK(!menu.quit());
}

/// Checks the names shown in HelpText and the handoff back to Exit.
void the_menu_marks_share_the_help_line() {
    namespace settings = oa::ui::settings;
    settings::set_switch_hooks({{.both_installed = true}});
    settings::Overlay overlay;
    overlay.open_menu("mainmenu1");
    MenuInput menu(main_menu());
    const auto hover = [&](int x, int y) {
        (void)menu.handle(move(x, y));
        (void)overlay.hover(x, y);
        return overlay.help_text(menu.help_text());
    };
    OA_CHECK(hover(28, 406) == "Total Annihilation");
    OA_CHECK(hover(49, 383).empty());
    OA_CHECK(hover(564, 82) == "Library");
    OA_CHECK(hover(588, 82).empty());
    OA_CHECK(hover(612, 82) == "Settings");
    OA_CHECK(hover(87, 432) == "Exit to the system");
    settings::set_switch_hooks({});
}

void the_hit_boxes_take_their_far_edges() {
    MenuInput menu(main_menu());
    // PlayStory's box is 289,217 62x168.
    (void)menu.handle(move(289, 217));
    OA_CHECK(menu.hover_name() == "PlayStory");
    (void)menu.handle(move(351, 385));
    OA_CHECK(menu.hover_name() == "PlayStory");
    (void)menu.handle(move(352, 385));
    OA_CHECK(menu.hover_name() == "MainMenu");
    (void)menu.handle(move(288, 217));
    OA_CHECK(menu.hover_name() == "MainMenu");
    (void)menu.handle(move(289, 216));
    OA_CHECK(menu.hover_name() == "MainMenu");
    // PlayPlayer 487,216 63x157; Credits 124,42 71x130.
    (void)menu.handle(move(550, 373));
    OA_CHECK(menu.hover_name() == "PlayPlayer");
    (void)menu.handle(move(551, 373));
    OA_CHECK(menu.hover_name() == "MainMenu");
    (void)menu.handle(move(124, 42));
    OA_CHECK(menu.hover_name() == "Credits");
    (void)menu.handle(move(123, 42));
    OA_CHECK(menu.hover_name() == "MainMenu");
    // Exit's rectangle is 68,407 39x51.
    (void)menu.handle(move(107, 458));
    OA_CHECK(menu.hover_name() == "Exit");
    (void)menu.handle(move(108, 458));
    OA_CHECK(menu.hover_name() == "MainMenu");
    (void)menu.handle(move(67, 407));
    OA_CHECK(menu.hover_name() == "MainMenu");
}

void exit_is_pressed_while_held_and_ends_the_game_when_let_go_over_it() {
    MenuInput menu(main_menu());
    (void)menu.handle(move(87, 432));
    OA_CHECK(menu.handle(press(87, 432)));
    OA_CHECK(menu.state(exit_button) == 1);
    OA_CHECK(menu.sounds() == std::vector<std::string>{"previous.wav"});
    OA_CHECK(!menu.quit());
    // Dragged off, it shows itself resting; back over it, pressed again.
    OA_CHECK(menu.handle(move(300, 300)));
    OA_CHECK(menu.state(exit_button) == 2);
    OA_CHECK(menu.handle(move(70, 409)));
    OA_CHECK(menu.state(exit_button) == 1);
    // The help line stays while the button holds the pointer.
    OA_CHECK(menu.help_text() == "Exit to the system");
    OA_CHECK(menu.handle(release(70, 409)));
    OA_CHECK(menu.state(exit_button) == 2);
    OA_CHECK(menu.quit());
    OA_CHECK(menu.take_reports() == std::vector<std::string>{"Exit was clicked: the game ends."});
    OA_CHECK(menu.take_reports().empty());
    OA_CHECK((menu.sounds() == std::vector<std::string>{"previous.wav", "Default"}));
}

/// Checks the disabled click, repeated presses, drag and release with unchanged faces.
void plain_buttons_repaint_only_when_the_face_or_help_changes() {
    gui::Widget root = main_menu();
    // A disabled click still uses the first sound when there are no faces.
    root.children[exit_button].state = 0;
    root.children[exit_button].state_count = 0;
    MenuInput menu(root);
    OA_CHECK(menu.handle(move(87, 432)));
    OA_CHECK(!menu.handle(press(87, 432)));
    OA_CHECK(menu.state(exit_button) == 0);
    OA_CHECK(menu.sounds() == std::vector<std::string>{"Default"});

    // A disabled press leaves the pointer free to hover Options while held.
    OA_CHECK(menu.handle(move(553, 434)));
    OA_CHECK(menu.hover_name() == "Options");
    OA_CHECK(menu.state(options) == 2);
    OA_CHECK(!menu.handle(release(553, 434)));
    OA_CHECK(!menu.quit());

    OA_CHECK(menu.handle(press(553, 434)));
    OA_CHECK(!menu.handle(press(553, 434)));
    OA_CHECK(!menu.handle(move(554, 434)));
    OA_CHECK(menu.state(options) == 1);
    OA_CHECK((menu.sounds() == std::vector<std::string>{"Default", "menubutton.wav"}));

    // Dragging outside leaves the help alone until capture is released.
    OA_CHECK(menu.handle(move(87, 432)));
    OA_CHECK(menu.state(options) == 2);
    OA_CHECK(!menu.handle(move(88, 432)));
    OA_CHECK(menu.hover_name() == "Options");
    OA_CHECK(!menu.handle(release(88, 432)));
    OA_CHECK(menu.take_reports().empty());
    OA_CHECK(menu.handle(move(88, 432)));
    OA_CHECK(menu.hover_name() == "Exit");
    OA_CHECK(menu.sounds().size() == 2);
}

/// A short row cannot borrow the next control's data as a sound handle.
void missing_button_sounds_are_silent() {
    gui::Widget root = main_menu();
    root.children[exit_button].sounds.resize(1);
    MenuInput menu(root);
    OA_CHECK(menu.handle(press(87, 432)));
    OA_CHECK(menu.state(exit_button) == 1);
    OA_CHECK(menu.sounds().empty());
    OA_CHECK(menu.handle(release(87, 432)));
    OA_CHECK(menu.quit() && menu.sounds().empty());
}

void resume_returns_from_pause_only_on_release() {
    auto root = main_menu();
    root.name = span("F2Menu");
    root.children[options].name = span("Resume");
    MenuInput menu(root);
    (void)menu.handle(move(553, 434));
    OA_CHECK(menu.handle(press(553, 434)));
    OA_CHECK(menu.take_action() == MenuAction::none);
    OA_CHECK(menu.handle(release(553, 434)));
    OA_CHECK(menu.take_action() == MenuAction::previous);
    OA_CHECK(menu.take_action() == MenuAction::none);
    OA_CHECK(!menu.quit());
    OA_CHECK(menu.take_reports().empty());
}

void a_button_let_go_off_it_does_nothing() {
    MenuInput menu(main_menu());
    (void)menu.handle(move(553, 434));
    (void)menu.handle(press(553, 434));
    OA_CHECK(menu.state(options) == 1);
    (void)menu.handle(move(10, 10));
    OA_CHECK(menu.state(options) == 2);
    (void)menu.handle(release(10, 10));
    OA_CHECK(menu.state(options) == 2);
    OA_CHECK(menu.take_reports().empty());
    OA_CHECK(!menu.quit());
    OA_CHECK(menu.sounds() == std::vector<std::string>{"menubutton.wav"});
    // Exit let go off it does not end the game either.
    (void)menu.handle(press(87, 432));
    (void)menu.handle(release(200, 432));
    OA_CHECK(!menu.quit());
    OA_CHECK(menu.state(exit_button) == 2);
    // A release with nothing pressed does nothing.
    OA_CHECK(!menu.handle(release(87, 432)));
    OA_CHECK(!menu.quit());
}

// Setup arrows and thumbs take capture on the down event. A neighbouring
// command button still waits for release.
void setup_buttons() {
    auto root = main_menu();
    root.children.clear();
    for (auto name : {"incbutton", "decbutton", "sbutton", "Cancel"}) {
        auto button = control(gui::Kind::button, name, 10, 10, 21, 22, 2, 3, {}, "");
        button.hittable = 1;
        root.children = {button};
        MenuInput menu(root, nullptr, nullptr, false, {}, {}, true);
        (void)menu.handle(press(18, 18));
        const auto down = menu.take_setup_child();
        (void)menu.handle(release(18, 18));
        const auto up = menu.take_setup_child();
        if (std::string_view(name) == "Cancel")
            OA_CHECK(!down && up == 0);
        else
            OA_CHECK(down == 0 && !up);
    }
}

/// Only an installed dialog can be requested, and a request is consumed once.
void information_request() {
    auto root = main_menu();
    root.children[options].name = span("GameInfo");
    MenuInput menu(root);
    (void)menu.handle(press(553, 434));
    (void)menu.handle(release(553, 434));
    OA_CHECK(!menu.take_information());
    menu.enable_options();
    (void)menu.handle(press(553, 434));
    OA_CHECK(!menu.take_information());
    (void)menu.handle(release(553, 434));
    OA_CHECK(!menu.take_options());
    OA_CHECK(menu.take_information());
    OA_CHECK(!menu.take_information());
    menu.point(150, 267);
    OA_CHECK(menu.pointer_x() == 150 && menu.pointer_y() == 267);
}

void the_screen_receives_the_other_controls() {
    MenuInput menu(main_menu());
    (void)menu.handle(press(553, 434));
    (void)menu.handle(release(553, 434));
    OA_CHECK(menu.take_choice() == "Options");
    // A movie button acts when pressed inside its hit box, before the release.
    (void)menu.handle(press(320, 300));
    OA_CHECK(menu.take_action() == MenuAction::story);
    OA_CHECK(menu.take_action() == MenuAction::none);
    OA_CHECK(!menu.handle(release(320, 300)));
    OA_CHECK(menu.take_choice().empty());
    OA_CHECK(menu.state(play_story) == 4);
    // Inside its rectangle but outside its box, a press reaches no button.
    (void)menu.handle(press(250, 210));
    (void)menu.handle(release(250, 210));
    OA_CHECK(menu.take_choice().empty());
    OA_CHECK(menu.take_reports().empty());
    (void)menu.handle(press(121, 298));
    OA_CHECK(menu.take_action() == MenuAction::setup);
    (void)menu.handle(release(121, 298));
    OA_CHECK(menu.take_action() == MenuAction::none);
    OA_CHECK(menu.take_reports().empty());
    (void)menu.handle(press(518, 300));
    OA_CHECK(menu.take_action() == MenuAction::multiplayer);
    (void)menu.handle(release(518, 300));
    OA_CHECK(menu.take_action() == MenuAction::none);
    OA_CHECK(menu.take_reports().empty());
    (void)menu.handle(press(159, 107));
    OA_CHECK(menu.take_choice() == "Credits");
    OA_CHECK(menu.take_choice().empty());
    (void)menu.handle(release(159, 107));
    OA_CHECK(menu.take_reports().empty());
    OA_CHECK(!menu.quit());
    OA_CHECK(
        (menu.sounds() ==
         std::vector<std::string>{
             "menubutton.wav", "single.wav", "skirmish.wav", "Default", "multi.wav", "Default"
         })
    );
}

// Reference cases, generated: set zysmpnzrkz, 2 cases. Do not edit by hand.
enum StartRuleBuffer : int8_t {
    start_rule_controls,
    start_rule_owner,
    start_rule_game,
    start_rule_notice,
    start_rule_box,
    start_rule_rules
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartRuleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartRuleCase {
    const char* name{};
    StartRuleRef self{};
    uint32_t panel{};
    StartRuleRef notification{};
    int32_t box_face{};
    uint8_t rules_random{};
    StartRuleRef options{};
    StartRuleRef match{};
    uint32_t locked{};
    /// Index into start_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StartRuleCase start_rule_cases[] = {
    {"choose fixed",
     {start_rule_controls, 0},
     0u,
     {start_rule_notice, 0},
     3,
     1u,
     {start_rule_owner, 0},
     {start_rule_game, 0},
     0u,
     0,
     1},
    {"choose random",
     {start_rule_controls, 0},
     0u,
     {start_rule_notice, 0},
     4,
     0u,
     {start_rule_owner, 0},
     {start_rule_game, 0},
     0u,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartRuleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartRuleChange start_rule_changes[] = {
    {start_rule_rules, 20, 0x00},
    {start_rule_rules, 20, 0x01},
};
// End of reference cases zysmpnzrkz.

void start_locations_change_only_on_release_over_the_box() {
    using oa::kingdoms::KingdomsMatchSettings;
    auto root = control(gui::Kind::panel, "BattleMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.children.push_back(
        control(gui::Kind::check_box, "StartLocations", 556, 130, 16, 16, 4, 5, {}, "")
    );
    KingdomsMatchSettings rules{};
    rules.random_start_locations = 1;
    MenuInput menu(root);
    menu.bind_skirmish(rules);
    (void)menu.handle(press(564, 138));
    OA_CHECK(menu.state(0) == 2);
    OA_CHECK(rules.random_start_locations == 1);
    (void)menu.handle(move(500, 138));
    OA_CHECK(menu.state(0) == 4);
    (void)menu.handle(release(500, 138));
    OA_CHECK(rules.random_start_locations == 1);

    for (const auto& choice : start_rule_cases) {
        OA_CHECK(rules.random_start_locations == choice.rules_random);
        auto expected = rules;
        for (uint32_t i = 0; i < choice.change_count; ++i) {
            const auto& change = start_rule_changes[choice.first_change + i];
            OA_CHECK(change.buffer == start_rule_rules);
            OA_CHECK(change.offset == offsetof(KingdomsMatchSettings, random_start_locations));
            expected.random_start_locations = change.value;
        }
        (void)menu.handle(press(564, 138));
        OA_CHECK(menu.state(0) == (choice.rules_random ? 2 : 1));
        OA_CHECK(rules.random_start_locations == choice.rules_random);
        (void)menu.handle(release(564, 138));
        OA_CHECK(menu.state(0) == choice.box_face);
        OA_CHECK(std::memcmp(&rules, &expected, sizeof rules) == 0);
    }
}

// clang-format off
// Reference cases, generated: set mtqxghnxxr, 4 cases. Do not edit by hand.
enum VisibilityRuleBuffer : int8_t { visibility_rule_controls, visibility_rule_owner, visibility_rule_game, visibility_rule_notice, visibility_rule_box, visibility_rule_rules };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VisibilityRuleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VisibilityRuleCase {
    const char* name{};
    VisibilityRuleRef self{};
    uint32_t panel{};
    VisibilityRuleRef notification{};
    int32_t box_face{};
    uint8_t rules_sight{};
    uint8_t rules_mapping{};
    VisibilityRuleRef options{};
    VisibilityRuleRef match{};
    uint32_t locked{};
    /// Index into visibility_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr VisibilityRuleCase visibility_rule_cases[] = {
    {"LineOfSight", {visibility_rule_controls, 0}, 0u, {visibility_rule_notice, 0}, 3, 1u, 1u, {visibility_rule_owner, 0}, {visibility_rule_game, 0}, 0u, 0, 1},
    {"Mapping", {visibility_rule_controls, 0}, 0u, {visibility_rule_notice, 0}, 4, 0u, 1u, {visibility_rule_owner, 0}, {visibility_rule_game, 0}, 0u, 1, 1},
    {"LineOfSight", {visibility_rule_controls, 0}, 0u, {visibility_rule_notice, 0}, 4, 0u, 0u, {visibility_rule_owner, 0}, {visibility_rule_game, 0}, 0u, 2, 1},
    {"Mapping", {visibility_rule_controls, 0}, 0u, {visibility_rule_notice, 0}, 3, 1u, 0u, {visibility_rule_owner, 0}, {visibility_rule_game, 0}, 0u, 3, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VisibilityRuleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr VisibilityRuleChange visibility_rule_changes[] = {
    {visibility_rule_rules, 21, 0x00},
    {visibility_rule_rules, 22, 0x00},
    {visibility_rule_rules, 21, 0x01},
    {visibility_rule_rules, 22, 0x01},
};
// End of reference cases mtqxghnxxr.
// clang-format on

/// Checks that each visibility choice changes only its own rule.
void solo_visibility_choices() {
    using oa::kingdoms::KingdomsMatchSettings;
    auto root = control(gui::Kind::panel, "BattleMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.children = {
        control(gui::Kind::check_box, "LineOfSight", 558, 65, 13, 13, 4, 5, {}, ""),
        control(gui::Kind::check_box, "Mapping", 558, 87, 13, 13, 3, 5, {}, ""),
        control(gui::Kind::check_box, "StartLocations", 558, 131, 13, 13, 4, 5, {}, "")
    };
    KingdomsMatchSettings rules{};
    rules.los_on = 1;
    rules.mapping_on = 1;
    rules.random_start_locations = 1;
    MenuInput menu(root);
    menu.bind_skirmish(rules);
    (void)menu.handle(press(564, 71));
    (void)menu.handle(move(564, 93));
    (void)menu.handle(release(564, 93));
    OA_CHECK(menu.state(0) == 4 && menu.state(1) == 3);
    for (const auto& choice : visibility_rule_cases) {
        const bool sight = std::string_view(choice.name) == "LineOfSight";
        const int y = sight ? 71 : 93;
        OA_CHECK(rules.los_on == choice.rules_sight);
        OA_CHECK(rules.mapping_on == choice.rules_mapping);
        auto expected = rules;
        for (uint32_t i = 0; i < choice.change_count; ++i) {
            const auto& change = visibility_rule_changes[choice.first_change + i];
            OA_CHECK(change.buffer == visibility_rule_rules);
            if (sight) {
                OA_CHECK(change.offset == offsetof(KingdomsMatchSettings, los_on));
                expected.los_on = change.value;
            } else {
                OA_CHECK(change.offset == offsetof(KingdomsMatchSettings, mapping_on));
                expected.mapping_on = change.value;
            }
        }
        OA_CHECK(menu.handle(press(564, y)));
        OA_CHECK(rules.los_on == choice.rules_sight);
        OA_CHECK(rules.mapping_on == choice.rules_mapping);
        OA_CHECK(menu.handle(release(564, y)));
        OA_CHECK(menu.state(sight ? 0 : 1) == choice.box_face);
        OA_CHECK(menu.state(2) == 4);
        OA_CHECK(std::memcmp(&rules, &expected, sizeof rules) == 0);
    }
}

// clang-format off
// Reference cases, generated: set wpjmyzhkzh, 2 cases. Do not edit by hand.
enum MonarchRuleBuffer : int8_t { monarch_rule_controls, monarch_rule_owner, monarch_rule_game, monarch_rule_notice, monarch_rule_box, monarch_rule_rules };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MonarchRuleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MonarchRuleCase {
    const char* name{};
    MonarchRuleRef self{};
    uint32_t panel{};
    MonarchRuleRef notification{};
    int32_t box_face{};
    int32_t rules_death{};
    MonarchRuleRef options{};
    MonarchRuleRef match{};
    uint32_t locked{};
    /// Index into monarch_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MonarchRuleCase monarch_rule_cases[] = {
    {"Monarch Expendable", {monarch_rule_controls, 0}, 0u, {monarch_rule_notice, 0}, 4, 1, {monarch_rule_owner, 0}, {monarch_rule_game, 0}, 0u, 0, 1},
    {"Monarch required", {monarch_rule_controls, 0}, 0u, {monarch_rule_notice, 0}, 3, 0, {monarch_rule_owner, 0}, {monarch_rule_game, 0}, 0u, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MonarchRuleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MonarchRuleChange monarch_rule_changes[] = {
    {monarch_rule_rules, 8, 0x00},
    {monarch_rule_rules, 8, 0x01},
};
// End of reference cases wpjmyzhkzh.
// clang-format on

/// Checks the inverse of the rule on the Monarch Expendable box.
void solo_monarch_choice() {
    using oa::kingdoms::KingdomsMatchSettings;
    auto root = control(gui::Kind::panel, "BattleMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.children = {
        control(gui::Kind::check_box, "MonarchDeath", 558, 109, 13, 13, 3, 5, {}, ""),
        control(gui::Kind::check_box, "CheatCodes", 558, 153, 13, 13, 3, 5, {}, "")
    };
    KingdomsMatchSettings rules{};
    rules.monarch_death = 1;
    MenuInput menu(root);
    menu.bind_skirmish(rules);
    for (const auto& choice : monarch_rule_cases) {
        OA_CHECK(rules.monarch_death == choice.rules_death);
        auto expected = rules;
        for (uint32_t i = 0; i < choice.change_count; ++i) {
            const auto& change = monarch_rule_changes[choice.first_change + i];
            OA_CHECK(change.buffer == monarch_rule_rules);
            OA_CHECK(change.offset == offsetof(KingdomsMatchSettings, monarch_death));
            expected.monarch_death = change.value;
        }
        OA_CHECK(menu.handle(press(564, 115)));
        OA_CHECK(rules.monarch_death == choice.rules_death);
        OA_CHECK(menu.handle(release(564, 115)));
        OA_CHECK(menu.state(0) == choice.box_face);
        OA_CHECK(menu.state(1) == 3);
        OA_CHECK(std::memcmp(&rules, &expected, sizeof rules) == 0);
    }
}

// clang-format off
// Reference cases, generated: set smjmhwtyph, 2 cases. Do not edit by hand.
enum BalanceRuleBuffer : int8_t { balance_rule_controls, balance_rule_owner, balance_rule_game, balance_rule_notice, balance_rule_box, balance_rule_rules, balance_rule_info };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BalanceRuleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BalanceRuleCase {
    const char* name{};
    BalanceRuleRef self{};
    uint32_t panel{};
    BalanceRuleRef notification{};
    int32_t box_face{};
    uint8_t rules_balance{};
    uint8_t info_flags{};
    BalanceRuleRef options{};
    BalanceRuleRef match{};
    uint32_t locked{};
    /// Index into balance_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr BalanceRuleCase balance_rule_cases[] = {
    {"Crusades Balance", {balance_rule_controls, 0}, 0u, {balance_rule_notice, 0}, 4, 0u, 130u, {balance_rule_owner, 0}, {balance_rule_game, 0}, 0u, 0, 2},
    {"Standard balance", {balance_rule_controls, 0}, 0u, {balance_rule_notice, 0}, 3, 1u, 146u, {balance_rule_owner, 0}, {balance_rule_game, 0}, 0u, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BalanceRuleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BalanceRuleChange balance_rule_changes[] = {
    {balance_rule_rules, 28, 0x01},
    {balance_rule_info, 155, 0x92},
    {balance_rule_rules, 28, 0x00},
    {balance_rule_info, 155, 0x82},
};
// End of reference cases smjmhwtyph.
// clang-format on

/// The solo room holds the choice until Play creates the local player's seat.
void solo_balance_choice() {
    using namespace oa::kingdoms;
    auto root = control(gui::Kind::panel, "BattleMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.children = {
        control(gui::Kind::check_box, "CrusadesBalance", 558, 175, 13, 13, 3, 5, {}, "")
    };
    KingdomsMatchSettings rules{};
    KingdomsPlayerInfo info{};
    info.flags_hi = balance_rule_cases[0].info_flags;
    MenuInput menu(root);
    menu.bind_skirmish(rules);
    for (const auto& choice : balance_rule_cases) {
        OA_CHECK(rules.crusades_balance == choice.rules_balance);
        OA_CHECK(info.flags_hi == choice.info_flags);
        auto expected_rules = rules;
        auto expected_info = info;
        for (uint32_t i = 0; i < choice.change_count; ++i) {
            const auto& change = balance_rule_changes[choice.first_change + i];
            if (change.buffer == balance_rule_rules) {
                OA_CHECK(change.offset == offsetof(KingdomsMatchSettings, crusades_balance));
                expected_rules.crusades_balance = change.value;
            } else {
                OA_CHECK(change.buffer == balance_rule_info);
                OA_CHECK(change.offset == offsetof(KingdomsPlayerInfo, flags_hi));
                expected_info.flags_hi = change.value;
            }
        }
        OA_CHECK(menu.handle(press(564, 181)));
        OA_CHECK(rules.crusades_balance == choice.rules_balance);
        OA_CHECK(menu.handle(release(564, 181)));
        OA_CHECK(menu.state(0) == choice.box_face);
        OA_CHECK(std::memcmp(&rules, &expected_rules, sizeof rules) == 0);
        app::set_solo_balance(info, rules);
        OA_CHECK(std::memcmp(&info, &expected_info, sizeof info) == 0);
    }
}

void play_accepts_enter_or_release_over_the_button() {
    auto root = control(gui::Kind::panel, "BattleMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.enter_key = "Play";
    root.children.push_back(
        control(gui::Kind::button, "Play", 544, 407, 39, 51, 2, 3, {"", "", ""}, "Start Game")
    );
    MenuInput menu(root);
    (void)menu.handle(key(oa::kingdoms::app::menu_keys::enter));
    OA_CHECK(menu.take_action() == MenuAction::play);
    (void)menu.handle(press(563, 432));
    OA_CHECK(menu.take_action() == MenuAction::none);
    (void)menu.handle(release(500, 432));
    OA_CHECK(menu.take_action() == MenuAction::none);
    (void)menu.handle(press(563, 432));
    (void)menu.handle(release(563, 432));
    OA_CHECK(menu.take_action() == MenuAction::play);
}

void escape_clicks_what_the_help_text_names() {
    {
        // The main menu's help text names no control for Escape or Enter.
        MenuInput menu(main_menu());
        // A press on the panel gives it the keys.
        (void)menu.handle(press(1, 1));
        (void)menu.handle(release(1, 1));
        (void)menu.handle(move(87, 432));
        OA_CHECK(!menu.handle(key(oa::kingdoms::app::menu_keys::escape)));
        OA_CHECK(!menu.handle(key(oa::kingdoms::app::menu_keys::enter)));
        OA_CHECK(!menu.quit());
        OA_CHECK(menu.take_reports().empty());
        OA_CHECK(menu.state(exit_button) == 2);
    }
    {
        // A menu whose help text names Exit for Escape clicks it.
        MenuInput menu(main_menu("Exit"));
        (void)menu.handle(press(1, 1));
        OA_CHECK(!menu.quit());
        (void)menu.handle(key(oa::kingdoms::app::menu_keys::escape));
        OA_CHECK(menu.quit());
        OA_CHECK(
            menu.take_reports() == std::vector<std::string>{"Exit was clicked: the game ends."}
        );
    }
    {
        // A key leaves the pointer where it is.
        MenuInput menu(main_menu("Exit"));
        (void)menu.handle(move(553, 434));
        (void)menu.handle(key(oa::kingdoms::app::menu_keys::enter));
        OA_CHECK(menu.pointer_x() == 553 && menu.pointer_y() == 434);
        OA_CHECK(menu.help_text() == "Options");
    }
    {
        // A control that takes the focus passes a key it does not use to the
        // menu's panel, which clicks what Escape names.
        gui::Widget root = main_menu("Exit");
        root.children[options].hittable = 1;
        MenuInput menu(root);
        (void)menu.handle(press(553, 434));
        (void)menu.handle(release(10, 10));
        OA_CHECK(menu.take_reports().empty());
        (void)menu.handle(key(oa::kingdoms::app::menu_keys::escape));
        OA_CHECK(menu.quit());
    }
}

/// The name editor keeps the original case when revisiting the chooser.
void player_names_follow_the_edit_control() {
    auto root = control(gui::Kind::panel, "PlayerDialogue", 77, 68, 486, 344, 1, 2, {}, "");
    root.enter_key = "OK";
    root.children.push_back(
        control(gui::Kind::button, "OK", 482, 349, 39, 51, 0, 3, {"", "", ""}, "")
    );
    root.children.push_back(
        control(gui::Kind::single_edit, "PlayerEditName", 129, 126, 141, 24, 1, 2, {}, "")
    );
    MenuInput menu(root);
    OA_CHECK(menu.edit_text().empty());
    OA_CHECK(menu.state(0) == 0);
    (void)menu.handle(key(0x400000e1));
    (void)menu.handle(key('w'));
    (void)menu.handle({MenuEvent::Kind::key_up, 0, 0, 0x400000e1});
    for (char c : std::string_view("alk"))
        (void)menu.handle(key(c));
    OA_CHECK(menu.edit_text() == "Walk");
    OA_CHECK(menu.state(0) == 2);
    (void)menu.handle(key(13));
    OA_CHECK(menu.take_action() == MenuAction::accept);
    for (int i = 0; i < 4; ++i)
        (void)menu.handle(key(8));
    OA_CHECK(menu.edit_text().empty());
    OA_CHECK(menu.state(0) == 0);
    root.children.back().edit_text.text = "Walk";
    MenuInput again(root);
    OA_CHECK(again.edit_text() == "Walk");
    OA_CHECK(again.state(0) == 2);
    (void)again.handle(key(0x400000e5));
    (void)again.handle(key('z'));
    OA_CHECK(again.edit_text() == "WalkZ");
    (void)again.handle({MenuEvent::Kind::key_up, 0, 0, 0x400000e5});
    for (char c : std::string_view(" a09"))
        (void)again.handle(key(c));
    OA_CHECK(again.edit_text() == "WalkZ a09");

    // Correct a character without losing the suffix or accepting the dialog.
    (void)again.handle(key(0x40000050));
    (void)again.handle(key(0x40000050));
    (void)again.handle(key(0x7f));
    OA_CHECK(again.edit_text() == "WalkZ a9");
    (void)again.handle(key('8'));
    OA_CHECK(again.edit_text() == "WalkZ a89");
    (void)again.handle(key(0x4000004f));
    (void)again.handle(key(0x7f));
    OA_CHECK(again.edit_text() == "WalkZ a89");
    (void)again.handle(key(8));
    OA_CHECK(again.edit_text() == "WalkZ a8");
    OA_CHECK(again.take_action() == MenuAction::none);

    (void)again.handle(key(0x400000e1));
    for (int i = 0; i < 4; ++i)
        (void)again.handle(key(0x40000050));
    (void)again.handle(key(0x4000004f));
    (void)again.handle({MenuEvent::Kind::key_up, 0, 0, 0x400000e1});
    OA_CHECK(again.handle(key('!')));
    OA_CHECK(again.edit_text() == "WalkZ!");
    (void)again.handle(key(0x400000e5));
    (void)again.handle(key(0x40000050));
    (void)again.handle({MenuEvent::Kind::key_up, 0, 0, 0x400000e5});
    OA_CHECK(again.handle(key('9')));
    OA_CHECK(again.edit_text() == "WalkZ9");

    // Replacing a selected line with a shorter saved value resets the selection
    // and terminates the new text before the old suffix.
    namespace widgets = oa::kingdoms::ui::gui;
    auto* edit = again.single_edit(1);
    const auto desk = again.desktop_records();
    const widgets::ToolkitAccess access(desk.store, desk.hooks, desk.desktop);
    OA_CHECK(access.is_class(&edit->window, "SingleEdit"));
    auto* panel = access.resolve<oa::kingdoms::KingdomsWindow>(edit->window.parent);
    OA_CHECK(!access.is_class(access.child_at(panel, 0), "SingleEdit"));
    (void)again.handle(key(0x400000e1));
    (void)again.handle(key(0x40000050));
    (void)again.handle({MenuEvent::Kind::key_up, 0, 0, 0x400000e1});
    OA_CHECK(edit->selection_start != edit->selection_end);
    widgets::set_edit_line(*edit, "Ada", desk.store);
    auto* bytes = access.resolve<char>(edit->text.characters);
    OA_CHECK(edit->selection_start == edit->selection_end);
    OA_CHECK(std::string_view(bytes, 4) == std::string_view("Ada\0", 4));
    OA_CHECK(edit->caret == 3 && edit->visible_end == 3);

    // An insertion at the caret leaves the unused part of the buffer untouched.
    bytes[5] = '!';
    (void)again.handle(key(0x40000050));
    (void)again.handle(key('r'));
    OA_CHECK(again.edit_text() == "Adra");
    OA_CHECK(bytes[4] == 0 && bytes[5] == '!');

    widgets::WindowMessage message{};
    bool dragging{};
    OA_CHECK(oa::kingdoms::app::chooser_message(key(0x40000050), dragging, message));
    OA_CHECK(message.key == widgets::toolkit_rules::keys().left);

    // A seat has 32 bytes, including the terminator. Backspace must still work at capacity.
    root.children.back().edit_text.text.clear();
    MenuInput full(root);
    const std::string name = "abcdefghijklmnopqrstuvwxyz01234";
    root.children.back().edit_text.text = name + "X";
    MenuInput clipped(root);
    OA_CHECK(clipped.edit_text() == name);
    root.children.back().name = span("AnotherEdit");
    MenuInput unbound(root);
    OA_CHECK(unbound.single_edit(1) == nullptr);
    OA_CHECK(unbound.edit_text().empty());
    for (char c : name)
        (void)full.handle(key(c));
    OA_CHECK(full.edit_text() == name);
    (void)full.handle(key('5'));
    OA_CHECK(full.edit_text() == name);
    (void)full.handle(key(8));
    (void)full.handle(key('6'));
    OA_CHECK(full.edit_text() == "abcdefghijklmnopqrstuvwxyz01236");
}

void captions_and_keys_are_translated() {
    using oa::kingdoms::app::cross_platform_caption;
    using oa::kingdoms::app::menu_key;
    OA_CHECK(cross_platform_caption("Exit to Windows") == "Exit to the system");
    OA_CHECK(
        cross_platform_caption("Back to Windows, to Windows") == "Back to the system, to the system"
    );
    OA_CHECK(cross_platform_caption("Play the Machine") == "Play the Machine");
    OA_CHECK(cross_platform_caption("") == "");
    OA_CHECK(menu_key(0x0d) == 0x0d);
    OA_CHECK(menu_key(0x1b) == 0x1b);
    OA_CHECK(menu_key('a') == 'a');
    OA_CHECK(menu_key('z') == 'z');
    OA_CHECK(menu_key('0') == '0');
    OA_CHECK(menu_key('9') == '9');
    OA_CHECK(menu_key(' ') == ' ');
    OA_CHECK(menu_key(',') == ',');
    OA_CHECK(menu_key('A') == 0);
    OA_CHECK(menu_key('{') == 0);
    OA_CHECK(menu_key(8) == 8);
    OA_CHECK(menu_key(0x400000e1) == 0x400000e1);
    OA_CHECK(menu_key(0x400000e5) == 0x400000e5);
    OA_CHECK(menu_key(9) == 9);
    OA_CHECK(menu_key(0x4000003b) == 0x4000003b);
    OA_CHECK(menu_key(0x4000004f) == 0x4000004f);
    OA_CHECK(menu_key(0x40000050) == 0x40000050);
    OA_CHECK(menu_key(0x40000051) == 0x40000051);
    OA_CHECK(menu_key(0x40000052) == 0x40000052);
    OA_CHECK(menu_key(0x40000053) == 0);
    OA_CHECK(menu_key(0x400000e0) == 0x400000e0);
    OA_CHECK(menu_key(0x400000e1) == 0x400000e1);
    OA_CHECK(menu_key(0x400000e4) == 0x400000e4);
    OA_CHECK(menu_key(0x400000e5) == 0x400000e5);
    oa::kingdoms::app::HitBox box;
    OA_CHECK(oa::kingdoms::app::movie_hit_box("playstory", box));
    OA_CHECK(box.x == 289 && box.y == 217 && box.width == 62 && box.height == 168);
    OA_CHECK(!oa::kingdoms::app::movie_hit_box("Options", box));
}

/// A result panel has no initial HelpText faces. Its owner takes the
/// notification once, after release, even over a former main menu button.
void result_help_and_activation_follow_the_pointer() {
    auto root = main_menu();
    auto& button = root.children[exit_button];
    button.name = span("Proceed");
    button.x = 533;
    button.help.text = span("Skirmish Battle Room");
    MenuInput menu(root);
    menu.install(root, menu.panel());
    // A dialog button follows the release rule even at a movie button's position.
    menu.handle(press(320, 300));
    OA_CHECK(!menu.take_activation());
    menu.handle(release(320, 300));
    OA_CHECK(menu.take_activation().has_value());
    const auto desk = menu.desktop_records();
    oa::kingdoms::ui::gui::WindowNotify other{-1, 0, 0};
    desk.hooks.notify(
        desk.hooks.context, desk.store.reference_of(desk.store.context, &menu.panel()), &other
    );
    OA_CHECK(!menu.take_activation());
    root.children[help_text].texts.resize(1);
    menu.move_pointer(487, 421);
    OA_CHECK(menu.pointer_x() == 487 && menu.pointer_y() == 421);
    menu.handle(move(552, 432));
    OA_CHECK(menu.hover_name() == "Proceed");
    menu.update(root, {});
    const auto& line = root.children.at(help_text);
    OA_CHECK(line.state == 1);
    OA_CHECK(line.texts.size() == 2);
    if (line.texts.size() == 2) {
        OA_CHECK(line.texts[0].text.text.empty());
        OA_CHECK(line.texts[1].text.text == "Skirmish Battle Room");
    }
    menu.handle(press(552, 432));
    OA_CHECK(!menu.take_activation());
    menu.handle(release(552, 432));
    const auto note = menu.take_activation();
    OA_CHECK(note && note->source != 0);
    OA_CHECK(!menu.take_activation());
}

/// The finish wait accepts two independently observed rows or no standings.
void skirmish_results_are_read_without_filling_in_statistics() {
    using oa::kingdoms::app::read_input_script;
    const std::string start =
        R"({"steps":[],"skirmish":{"side":"Ara","localUnits":0,"enemyUnits":1)";
    OA_CHECK(
        !read_input_script(R"({"steps":[],"skirmish":{"side":"","localUnits":0,"enemyUnits":1}})")
             .problem.empty()
    );
    const auto armies = [](std::string_view numbers) {
        return read_input_script(
            std::string(R"({"steps":[],"skirmish":{"side":"Ara",)") + std::string(numbers) + "}}"
        );
    };
    const auto enemy = armies(R"("localUnits":0,"enemyUnits":65535)");
    OA_CHECK(enemy.problem.empty() && enemy.skirmish && enemy.skirmish->enemy_units == 65535);
    const auto local = armies(R"("localUnits":65535,"enemyUnits":0)");
    OA_CHECK(local.problem.empty() && local.skirmish && local.skirmish->local_units == 65535);
    for (const auto* numbers :
         {R"("localUnits":0,"enemyUnits":65536)",
          R"("localUnits":65536,"enemyUnits":0)",
          R"("localUnits":0,"enemyUnits":-1)",
          R"("localUnits":-1,"enemyUnits":0)",
          R"("localUnits":0,"enemyUnits":0)",
          R"("localUnits":1,"enemyUnits":1)"})
        OA_CHECK(!armies(numbers).problem.empty());
    const auto last = read_input_script(start + R"(,"tick":4294967295}})");
    OA_CHECK(last.problem.empty() && last.skirmish && last.skirmish->tick == 4294967295u);
    const auto counts = read_input_script(start + "}}");
    OA_CHECK(counts.problem.empty() && counts.skirmish && !counts.skirmish->players);
    const auto zero = read_input_script(start + R"(,"tick":0}})");
    OA_CHECK(zero.problem.empty() && zero.skirmish && zero.skirmish->tick == 0);
    OA_CHECK(!read_input_script(start + R"(,"tick":-1}})").problem.empty());
    OA_CHECK(!read_input_script(start + R"(,"tick":4294967296}})").problem.empty());
    const std::string rows = start + R"(,"tick":1320,"players":[)";
    const std::string player =
        R"({"name":"Player","side":"Ara","colour":0,"built":1,"kills":0,"losses":1,"ticks":1170,"score":0})";
    const std::string other =
        R"({"name":"AI Stephen","side":"Tar","colour":1,"built":3,"kills":0,"losses":0,"ticks":1320,"score":0})";
    const std::string no_colour =
        R"({"name":"AI Stephen","side":"Tar","built":3,"kills":0,"losses":0,"ticks":1320,"score":0})";
    OA_CHECK(!read_input_script(rows + player + "," + no_colour + "]}}").problem.empty());
    const auto match = read_input_script(rows + player + "," + other + "]}}");
    OA_CHECK(match.problem.empty() && match.skirmish && match.skirmish->players);
    if (match.skirmish && match.skirmish->players) {
        const auto& seats = *match.skirmish->players;
        OA_CHECK(seats.size() == 2 && match.skirmish->tick == 1320);
        OA_CHECK(seats.at(0).name == "Player" && seats.at(0).ticks == 1170);
        OA_CHECK(seats.at(1).name == "AI Stephen" && seats.at(1).built == 3);
    }
    OA_CHECK(!read_input_script(rows + player + "]}}").problem.empty());
    OA_CHECK(
        !read_input_script(rows + player + "," + other + "," + player + "]}}").problem.empty()
    );
    OA_CHECK(!read_input_script(rows + player + R"(,{"name":"East"}]}})").problem.empty());
}

void the_input_file_is_read_step_by_step() {
    using oa::kingdoms::app::read_input_script;
    namespace automation = oa::app::automation;
    const auto script = read_input_script(
        R"({"steps": [{"frame": 2, "events": [{"kind": "pointer_move", "x": 1, "y": 1}]},)"
        R"( {"frame": 5, "events": [{"kind": "button_down", "x": 87, "y": 432},)"
        R"( {"kind": "button_up"}]}]})"
    );
    OA_CHECK(script.problem.empty());
    OA_CHECK(script.steps.size() == 2);
    if (script.steps.size() == 2) {
        OA_CHECK(script.steps[0].frame == 2);
        OA_CHECK(script.steps[0].events.size() == 1);
        OA_CHECK(script.steps[0].events[0].kind == automation::InputKind::pointer_move);
        OA_CHECK(script.steps[0].events[0].x == 1 && script.steps[0].events[0].y == 1);
        OA_CHECK(script.steps[1].frame == 5);
        OA_CHECK(script.steps[1].events.size() == 2);
        OA_CHECK(script.steps[1].events[1].kind == automation::InputKind::button_up);
        OA_CHECK(!script.steps[1].events[1].has_point);
    }
    const auto remove =
        read_input_script(R"({"steps":[],"moves":[{"tick":50,"slot":8,"self_destruct":true}]})");
    OA_CHECK(remove.problem.empty() && remove.moves.size() == 1 && remove.moves[0].self_destruct);
    const auto moves = read_input_script(
        R"({"steps":[],"moves":[{"tick":1,"slot":5,"x":42,"z":18},{"tick":29,"slot":7,"x":0,"z":4,"build":"ARAWALL"}]})"
    );
    OA_CHECK(moves.problem.empty() && moves.moves.size() == 2);
    if (moves.moves.size() == 2) {
        OA_CHECK(moves.moves[0].tick == 1 && moves.moves[0].slot == 5);
        OA_CHECK(moves.moves[0].x == 42 && moves.moves[0].z == 18);
        OA_CHECK(moves.moves[0].build.empty() && moves.moves[1].build == "ARAWALL");
        OA_CHECK(moves.moves[1].tick == 29 && moves.moves[1].x == 0);
    }
    for (const auto* bad :
         {R"({})",
          R"([{"tick":1,"slot":1,"self_destruct":1}])",
          R"([{"tick":1,"slot":1,"self_destruct":true,"build":"ARAAT"}])",
          R"([{"tick":1,"slot":1,"x":0,"z":1,"build":""}])",
          R"([{"tick":1,"slot":1,"x":0,"z":1,"build":12}])",
          R"([{"tick":1,"slot":0,"x":0,"z":1}])",
          R"([{"tick":2,"slot":1,"x":2,"z":3},{"tick":1,"slot":1,"x":2,"z":3}])",
          R"([{"tick":1,"slot":1,"x":-1,"z":3}])",
          R"([{"tick":1,"slot":1,"x":4}])",
          R"([{"tick":4294967296,"slot":1,"x":4,"z":3}])"})
        OA_CHECK(
            !read_input_script(std::string(R"({"steps":[],"moves":)") + bad + "}").problem.empty()
        );
    OA_CHECK(read_input_script(R"({"steps": []})").problem.empty());
    OA_CHECK(!read_input_script(R"({"steps":[]})").sides);
    const auto sides =
        read_input_script(R"({"steps":[],"sides":{"player":"Veruna","computer":"Zhon"}})");
    OA_CHECK(sides.problem.empty());
    OA_CHECK(sides.sides && sides.sides->player == "Veruna" && sides.sides->computer == "Zhon");
    for (const auto* bad :
         {"null",
          "[]",
          "{}",
          R"({"player":"Taros"})",
          R"({"player":true,"computer":"Zhon"})",
          R"({"player":"Zhon","computer":""})"})
        OA_CHECK(
            !read_input_script(std::string(R"({"steps":[],"sides":)") + bad + "}").problem.empty()
        );
    OA_CHECK(!read_input_script(R"({"steps":[]})").random_start_locations);
    const auto fixed = read_input_script(R"({"steps":[],"random_start_locations":false})");
    OA_CHECK(fixed.problem.empty() && fixed.random_start_locations == false);
    const auto shuffled = read_input_script(R"({"steps":[],"random_start_locations":true})");
    OA_CHECK(shuffled.problem.empty() && shuffled.random_start_locations == true);
    OA_CHECK(!read_input_script(R"({"steps":[],"random_start_locations":0})").problem.empty());
    const auto visible = read_input_script(R"({"select_visible":true,"steps":[]})");
    OA_CHECK(visible.problem.empty() && visible.select_visible);
    OA_CHECK(!read_input_script(R"({"select_visible":"yes","steps":[]})").problem.empty());
    const auto bars = read_input_script(R"({"show_damage":true,"steps":[]})");
    OA_CHECK(bars.problem.empty() && bars.show_damage);
    OA_CHECK(!read_input_script(R"({"show_damage":1,"steps":[]})").problem.empty());
    const auto camera = read_input_script(R"({"view_unit":235,"steps":[]})");
    OA_CHECK(camera.problem.empty() && camera.view_unit == 235);
    OA_CHECK(!read_input_script(R"({"view_unit":0,"steps":[]})").problem.empty());
    OA_CHECK(!read_input_script(R"({"view_unit":65536,"steps":[]})").problem.empty());
    OA_CHECK(!read_input_script(R"({"view_unit":"54","steps":[]})").problem.empty());
    OA_CHECK(!read_input_script("steps").problem.empty());
    OA_CHECK(
        read_input_script(
            R"({"steps":[{"frame":1,"events":[{"kind":"key_down","scancode":511,"keycode":44}]}]})"
        )
            .problem.empty()
    );
    OA_CHECK(
        !read_input_script(
             R"({"steps":[{"frame":1,"events":[{"kind":"key_down","scancode":512,"keycode":44}]}]})"
        )
             .problem.empty()
    );
    OA_CHECK(
        read_input_script(R"({"step": []})").problem == "The input file has no list of steps."
    );
    const std::string late =
        "Step 2 of the input file needs a frame from 1, after the step before it.";
    OA_CHECK(
        read_input_script(R"({"steps": [{"frame": 3, "events": []}, {"frame": 3, "events": []}]})")
            .problem == late
    );
    OA_CHECK(
        read_input_script(R"({"steps": [{"frame": "two", "events": []}]})").problem ==
        "Step 1 of the input file needs a frame from 1, after the step before it."
    );
    OA_CHECK(
        read_input_script(R"({"steps": [{"events": []}]})").problem ==
        "Step 1 of the input file needs a frame from 1, after the step before it."
    );
    OA_CHECK(
        read_input_script(R"({"steps": [{"frame": 0, "events": []}]})").problem ==
        "Step 1 of the input file needs a frame from 1, after the step before it."
    );
    const auto touch = read_input_script(
        R"({"menu":"mainmenu","steps":[{"frame":1,"events":[{"kind":"finger_down","x":1,"y":1}]}]})"
    );
    OA_CHECK(touch.problem.empty() && touch.earlier_menu);
    OA_CHECK(
        touch.steps.size() == 1 && touch.steps[0].events.size() == 1 &&
        touch.steps[0].events[0].kind == automation::InputKind::finger_down
    );
    OA_CHECK(!script.earlier_menu);
    const auto title = read_input_script(R"({"menu":"mainmenu1","steps":[]})");
    OA_CHECK(title.problem.empty() && !title.earlier_menu);
    const auto setup = read_input_script(R"({"menu":"choosemap","view_unit":7,"steps":[]})");
    OA_CHECK(setup.problem.empty() && setup.setup == "choosemap" && setup.view_unit == 7);
    OA_CHECK(
        read_input_script(R"({"menu":"other","steps":[]})").problem ==
        "The input file names an unavailable menu."
    );
    OA_CHECK(
        read_input_script(R"({"menu":1,"steps":[]})").problem ==
        "The input file's menu must be a name."
    );
    OA_CHECK(read_input_script(R"({"steps": [{"frame": 1, "events": [{"kind": "fly"}]}]})")
                 .problem.starts_with("Step 1 of the input file: "));
}

/// An ordinary menu replaces help that is already written. Setup menus keep a filled line.
void filled_help_is_replaced_on_an_ordinary_menu() {
    auto root = main_menu();
    auto& line = root.children[help_text];
    line.texts.resize(2);
    line.texts[1].text = span("Old help");
    MenuInput menu(root);
    menu.apply_help(root, "New help");
    OA_CHECK(root.children[help_text].texts[1].text.text == "New help");
    OA_CHECK(oa::kingdoms::app::menu_keys::right_command == 0x400000e7);
}

} // namespace

int main() {
    the_help_line_names_the_control_under_the_pointer();
    the_menu_marks_share_the_help_line();
    the_hit_boxes_take_their_far_edges();
    exit_is_pressed_while_held_and_ends_the_game_when_let_go_over_it();
    plain_buttons_repaint_only_when_the_face_or_help_changes();
    missing_button_sounds_are_silent();
    resume_returns_from_pause_only_on_release();
    a_button_let_go_off_it_does_nothing();
    setup_buttons();
    the_screen_receives_the_other_controls();
    start_locations_change_only_on_release_over_the_box();
    solo_visibility_choices();
    solo_monarch_choice();
    solo_balance_choice();
    play_accepts_enter_or_release_over_the_button();
    information_request();
    escape_clicks_what_the_help_text_names();
    player_names_follow_the_edit_control();
    captions_and_keys_are_translated();
    the_input_file_is_read_step_by_step();
    result_help_and_activation_follow_the_pointer();
    skirmish_results_are_read_without_filling_in_statistics();
    filled_help_is_replaced_on_an_ordinary_menu();
    return oa::test::check_exit_status();
}
