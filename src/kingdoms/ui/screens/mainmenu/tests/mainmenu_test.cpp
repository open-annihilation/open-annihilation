// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Main menu choices, pointer rectangles, and the first visit to the book.
#include "oa/kingdoms/ui/screens_mainmenu.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/test/blank_movie.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <fstream>
#include "oa/kingdoms/ui/screens_mainmenu/menu_movie.hpp"
#include "oa/kingdoms/present/palette.hpp"

#include <cstring>
#include <tuple>

namespace {
using namespace oa::kingdoms::ui::screens_mainmenu;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::oa_ref32;

// Reference cases, generated: set gpvzkxwtkp, 14 cases. Do not edit by hand.
enum MenuClickBuffer : int8_t {
    menu_click_panel,
    menu_click_event,
    menu_click_button,
    menu_click_label,
    menu_click_session,
    menu_click_next
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MenuClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MenuClickCase {
    const char* name{};
    MenuClickRef owner{};
    MenuClickRef click{};
    uint8_t panel_closed{};
    MenuClickRef event_source{};
    MenuClickRef button_caption{};
    uint8_t label_text[16]{};
    MenuClickRef game{};
    uint8_t story{};
    uint32_t played{};
    bool story_written{};
    uint8_t story_after{};
    bool played_written{};
    uint32_t played_after{};
    /// Index into menu_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into menu_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MenuClickCase menu_click_cases[] = {
    {"PlayStory",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {80u, 108u, 97u, 121u, 83u, 116u, 111u, 114u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     true,
     0u,
     true,
     1u,
     0,
     1,
     0,
     6},
    {"again",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {80u, 108u, 97u, 121u, 83u, 116u, 111u, 114u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     1u,
     true,
     0u,
     false,
     0,
     1,
     1,
     6,
     3},
    {"PlayStory full",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {80u, 108u, 97u, 121u, 83u, 116u, 111u, 114u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     true,
     0u,
     true,
     1u,
     2,
     1,
     9,
     5},
    {"PlayPlayer",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {80u, 108u, 97u, 121u, 80u, 108u, 97u, 121u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     3,
     1,
     14,
     2},
    {"PlayPlayer full",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {80u, 108u, 97u, 121u, 80u, 108u, 97u, 121u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     4,
     1,
     16,
     1},
    {"PlayComputer",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {80u, 108u, 97u, 121u, 67u, 111u, 109u, 112u, 117u, 116u, 101u, 114u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     5,
     1,
     17,
     2},
    {"PlayComputer full",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {80u, 108u, 97u, 121u, 67u, 111u, 109u, 112u, 117u, 116u, 101u, 114u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     6,
     1,
     19,
     1},
    {"Options",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {79u, 112u, 116u, 105u, 111u, 110u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     7,
     0,
     20,
     2},
    {"Options full",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {79u, 112u, 116u, 105u, 111u, 110u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     7,
     0,
     22,
     1},
    {"Credits",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {67u, 114u, 101u, 100u, 105u, 116u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     7,
     0,
     23,
     3},
    {"Exit",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {69u, 120u, 105u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     7,
     1,
     26,
     1},
    {"Version",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {86u, 101u, 114u, 115u, 105u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     8,
     0,
     27,
     0},
    {"HelpText",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {72u, 101u, 108u, 112u, 84u, 101u, 120u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     8,
     0,
     27,
     0},
    {"exit",
     {menu_click_panel, 0},
     {menu_click_event, 0},
     0u,
     {menu_click_button, 0},
     {menu_click_label, 0},
     {101u, 120u, 105u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {menu_click_session, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     8,
     0,
     27,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MenuClickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MenuClickChange menu_click_changes[] = {
    {menu_click_panel, 23, 0x01},
    {menu_click_panel, 23, 0x01},
    {menu_click_panel, 23, 0x01},
    {menu_click_panel, 23, 0x01},
    {menu_click_panel, 23, 0x01},
    {menu_click_panel, 23, 0x01},
    {menu_click_panel, 23, 0x01},
    {menu_click_panel, 23, 0x01},
};

enum MenuClickCalled : uint8_t {
    menu_click_calls_prepare,
    menu_click_calls_allocate,
    menu_click_calls_adventure,
    menu_click_calls_pause,
    menu_click_calls_play,
    menu_click_calls_opponent,
    menu_click_calls_machine,
    menu_click_calls_options,
    menu_click_calls_exit_game
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MenuClickCall {
    MenuClickCalled called{};
    uint8_t argument_count{};
    MenuClickRef arguments[3]{};
    MenuClickRef result{};
};

inline constexpr MenuClickCall menu_click_calls[] = {
    {menu_click_calls_prepare, 0, {}, {-1, 1}},
    {menu_click_calls_allocate, 1, {{-1, 158}}, {menu_click_next, 0}},
    {menu_click_calls_adventure, 2, {{menu_click_next, 0}, {-1, 0}}, {-1, 0}},
    {menu_click_calls_pause, 2, {{-1, 0}, {-1, 1}}, {-1, 0}},
    {menu_click_calls_play, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {menu_click_calls_pause, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {menu_click_calls_prepare, 0, {}, {-1, 1}},
    {menu_click_calls_allocate, 1, {{-1, 158}}, {menu_click_next, 0}},
    {menu_click_calls_adventure, 2, {{menu_click_next, 0}, {-1, 0}}, {-1, 0}},
    {menu_click_calls_prepare, 0, {}, {-1, 1}},
    {menu_click_calls_allocate, 1, {{-1, 158}}, {-1, 0}},
    {menu_click_calls_pause, 2, {{-1, 0}, {-1, 1}}, {-1, 0}},
    {menu_click_calls_play, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {menu_click_calls_pause, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {menu_click_calls_allocate, 1, {{-1, 333}}, {menu_click_next, 0}},
    {menu_click_calls_opponent, 1, {{menu_click_next, 0}}, {-1, 0}},
    {menu_click_calls_allocate, 1, {{-1, 333}}, {-1, 0}},
    {menu_click_calls_allocate, 1, {{-1, 436}}, {menu_click_next, 0}},
    {menu_click_calls_machine, 3, {{menu_click_next, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {menu_click_calls_allocate, 1, {{-1, 436}}, {-1, 0}},
    {menu_click_calls_allocate, 1, {{-1, 193}}, {menu_click_next, 0}},
    {menu_click_calls_options, 1, {{menu_click_next, 0}}, {-1, 0}},
    {menu_click_calls_allocate, 1, {{-1, 193}}, {-1, 0}},
    {menu_click_calls_pause, 2, {{-1, 0}, {-1, 1}}, {-1, 0}},
    {menu_click_calls_play, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {menu_click_calls_pause, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {menu_click_calls_exit_game, 0, {}, {-1, 0}},
};
// End of reference cases gpvzkxwtkp.

/// Compares each dispatch as it happens, including what a constructor can
/// see before the old panel is closed and what a movie sees while paused.
struct RecordedMenu final : MenuSession {
    const MenuClickCase& item;
    const KingdomsWindow& panel;
    mutable uint32_t cursor{};
    unsigned char object{};

    RecordedMenu(const MenuClickCase& input, const KingdomsWindow& window)
        : item(input), panel(window) {
        story = item.story;
        played = item.played;
    }

    MenuClickRef call(MenuClickCalled name, std::initializer_list<MenuClickRef> arguments) const {
        OA_CHECK(cursor < item.call_count);
        if (cursor >= item.call_count)
            return {};
        const auto& recorded = menu_click_calls[item.first_call + cursor++];
        OA_CHECK(recorded.called == name);
        OA_CHECK(recorded.argument_count == arguments.size());
        std::size_t i = 0;
        for (const auto& value : arguments) {
            OA_CHECK(recorded.arguments[i].buffer == value.buffer);
            OA_CHECK(recorded.arguments[i].offset == value.offset);
            ++i;
        }
        OA_CHECK(played == item.played);
        return recorded.result;
    }

    uint8_t campaign() const override {
        OA_CHECK(story == item.story);
        return static_cast<uint8_t>(call(menu_click_calls_prepare, {}).offset);
    }

    void* reserve(uint32_t bytes) override {
        OA_CHECK(story == (item.story_written ? item.story_after : item.story));
        const auto slot = call(menu_click_calls_allocate, {{-1, bytes}});
        return slot.buffer == menu_click_next ? &object : nullptr;
    }

    void open(Destination target, void* storage, int32_t mode, uint32_t service) override {
        OA_CHECK(storage == &object);
        OA_CHECK(panel.close == item.panel_closed);
        constexpr MenuClickRef record{menu_click_next, 0};
        switch (target) {
        case Destination::book:
            call(menu_click_calls_adventure, {record, {-1, mode}});
            break;
        case Destination::opponent:
            call(menu_click_calls_opponent, {record});
            break;
        case Destination::machine:
            call(menu_click_calls_machine, {record, {-1, mode}, {-1, service}});
            break;
        case Destination::options:
            call(menu_click_calls_options, {record});
            break;
        default:
            OA_CHECK(false);
        }
        MenuSession::open(target, storage, mode, service);
    }

    void pause(int32_t value) override {
        OA_CHECK(paused == (value == 0));
        call(menu_click_calls_pause, {{-1, 0}, {-1, value}});
        MenuSession::pause(value);
    }

    bool play(std::string_view file) override {
        OA_CHECK(paused);
        OA_CHECK(panel.close == (item.story_written ? 1 : item.panel_closed));
        OA_CHECK(file == (item.story_written ? "Movies\\intro.bik" : "Movies\\Credits.bik"));
        call(menu_click_calls_play, {{-1, 0}, {-3, 0}});
        return false;
    }

    void exit_front() override {
        call(menu_click_calls_exit_game, {});
        MenuSession::exit_front();
    }
};

void activations() {
    for (const auto& item : menu_click_cases) {
        KingdomsWindow panel{};
        panel.close = item.panel_closed;
        KingdomsWindow expected = panel;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto& change = menu_click_changes[item.first_change + i];
            OA_CHECK(change.buffer == menu_click_panel);
            OA_CHECK(change.offset == offsetof(KingdomsWindow, close));
            expected.close = change.value;
        }
        KingdomsWindow source{};
        source.name = 1;
        char label[16]{};
        std::memcpy(label, item.label_text, sizeof label);
        oa::kingdoms::ui::gui::DesktopRecords desktop{};
        desktop.store.context = label;
        desktop.store.name_text = [](void* context, oa_ref32 name) {
            OA_CHECK(name == 1);
            return static_cast<char*>(context);
        };
        RecordedMenu host(item, panel);
        video_play_menu_movie(panel, source, desktop, host);
        OA_CHECK(std::memcmp(&panel, &expected, sizeof panel) == 0);
        OA_CHECK(host.cursor == item.call_count);
        OA_CHECK(host.story == (item.story_written ? item.story_after : item.story));
        OA_CHECK(host.played == (item.played_written ? item.played_after : item.played));
        OA_CHECK(!host.paused);
        const auto choice = host.take();
        OA_CHECK(
            choice.quit == (item.call_count &&
                            menu_click_calls[item.first_call].called == menu_click_calls_exit_game)
        );
        OA_CHECK(choice.movie.empty());
        if (item.call_count && menu_click_calls[item.first_call].called == menu_click_calls_prepare)
            OA_CHECK(
                choice.panel.empty() ==
                (menu_click_calls[item.first_call + 1].result.buffer != menu_click_next)
            );
    }
}

void controls() {
    HitBox box;
    for (const auto& [name, x, y, w, h] :
         {std::tuple{"PlayStory", 289, 217, 62, 168},
          std::tuple{"PlayPlayer", 487, 216, 63, 157},
          std::tuple{"PlayComputer", 71, 219, 101, 158},
          std::tuple{"Credits", 124, 42, 71, 130}}) {
        OA_CHECK(control_role(name, box) == Role::movie_button);
        OA_CHECK(box.x == x && box.y == y && box.width == w && box.height == h);
    }
    for (auto name :
         {"Exit",         "Options",       "GameInfo",          "Resume",   "Ok",
          "Cancel",       "Previous",      "MainMenu",          "Proceed",  "Play",
          "LoadSkirmish", "PlayerSide",    "ChangeUser",        "NextPage", "PreviousPage",
          "HostGame",     "Join",          "EnterTCPIPAddress", "Update",   "LoadGame",
          "SaveGame",     "ExitToWindows", "ExitToMainMenu",    "Restart",  "Map",
          "ViewMap"})
        OA_CHECK(control_role(name, box) == Role::plain_button);
    for (auto name : {"HelpText", "Version", "PlayStory2", ""})
        OA_CHECK(control_role(name, box) == Role::other);
    OA_CHECK(same_name("aZ09", "Az09"));
    OA_CHECK(!same_name("@[", "`{"));
    OA_CHECK(!same_name("A", "B"));
    OA_CHECK(version_text == "v4.0BB");
    OA_CHECK(oa::kingdoms::ui::frontend::version_number == "4.0BB");
    OA_CHECK(version_state == 1);
    OA_CHECK(version_control == "Version");
}

/// Watch the game's own requests, including files it did not find.
void check_buttons(oa::AssetStore& store, MenuFigures& figures) {
    oa::formats::gui::Widget menu;
    for (const char* name : {"Credits", "PlayComputer", "Options", "PlayPlayer", "PlayStory"}) {
        auto& button = menu.children.emplace_back();
        button.name.text = name;
        button.x = 3;
        button.y = 2;
    }
    std::vector<std::string> paths;
    store.observe_lookups({&paths, [](void* p, std::string_view path) {
                               static_cast<std::vector<std::string>*>(p)->emplace_back(path);
                           }});
    figures.open(store, menu);
    store.observe_lookups({});
    std::vector<std::string> expected;
    for (const char* prefix :
         {"Movies\\gui\\girl", "Movies\\gui\\knight", "Movies\\gui\\machine", "Movies\\gui\\snort"})
        for (const char* tail : {"4.bik", "5.bik", "6.bik", "7.bik"})
            expected.push_back(std::string(prefix) + tail);
    OA_CHECK(paths == expected);
}

/// Vary the width so the rendered edge identifies each animation.
void figure_slots() {
    const auto folder = oa::test::make_scratch_directory("kingdoms-figures");
    const auto gui = folder / "Movies" / "Gui";
    std::filesystem::create_directories(gui);
    const auto write = [&](const char* name, char width) {
        const auto& raw = oa::test::blank_movie;
        std::string bytes(raw, sizeof(raw));
        bytes[20] = width;
        std::ofstream(gui / name, std::ios::binary).write(bytes.data(), sizeof(raw));
    };
    write("girl4.bik", 2);
    write("girl5.bik", 8);
    write("girl6.bik", 6);
    write("girl7.bik", 4);
    write("knight6.bik", 7);
    write("machine5.bik", 5);
    write("snort7.bik", 3);
    std::ofstream(gui / "snort6.bik", std::ios::binary)
        .write(oa::test::blank_movie, sizeof(oa::test::blank_movie) - 1);
    std::ofstream(gui / "knight4.bik", std::ios::binary) << "short";
    // Invalid rates do not block the later slots on that button.
    const auto& raw = oa::test::blank_movie;
    std::string bad_rate(raw, sizeof(raw));
    bad_rate[28] = 0;
    std::ofstream(gui / "knight5.bik", std::ios::binary).write(bad_rate.data(), sizeof(raw));
    bad_rate[28] = 1;
    bad_rate[32] = 0;
    std::ofstream(gui / "snort5.bik", std::ios::binary).write(bad_rate.data(), sizeof(raw));
    {
        oa::AssetStore store(folder);
        MenuFigures figures;
        check_buttons(store, figures);
        OA_CHECK(!figures.active());
        const auto check = [&](std::string_view name, uint32_t now, int width) {
            oa::kingdoms::present::surface::Frame target(15, 13, 17);
            figures.draw(target, name, now);
            bool match = true;
            for (int y = 0; y < 13; ++y)
                for (int x = 0; x < 17; ++x) {
                    const bool inside = x >= 3 && x < 3 + width && y >= 2 && y < 10;
                    match &= target.pixels()[y * 17 + x] == (inside ? 0x8260 : 0);
                }
            OA_CHECK(match);
        };
        check("", 0, 0);
        check("PlayStory", UINT32_MAX - 499, 0);
        OA_CHECK(figures.active());
        check("PlayStory", 499, 8);
        check("PlayStory", 500, 6);
        check("PlayStory", 1500, 6);
        check("Options", 1501, 4);
        check("", 2500, 4);
        check("", 2501, 0);
        OA_CHECK(!figures.active());
        // Leaving on the next frame, before the figure appears, draws nothing.
        check("PlayStory", 2550, 0);
        check("", 2551, 0);
        OA_CHECK(!figures.active());
        check("PlayStory", 2600, 0);
        check("PlayStory", 2601, 8);
        check("", 2602, 4);
        check("PlayStory", 2603, 0);
        check("PlayStory", 2604, 8);
        figures.reset();
        OA_CHECK(!figures.active());
        check("", 2605, 0);
        check("playplayer", 3000, 0);
        check("PlayPlayer", 3001, 7);
        check("PlayComputer", 3002, 0);
        check("PlayComputer", 3003, 5);
        check("PlayComputer", 4002, 0);
        OA_CHECK(!figures.active());
        check("", 4003, 0);
        OA_CHECK(!figures.active());
        check("Credits", 4004, 0);
        check("Credits", 4005, 0);
        OA_CHECK(!figures.active());
        check("", 4006, 3);
        check_buttons(store, figures);
        OA_CHECK(!figures.active());
        check("", 4007, 0);

        oa::formats::gui::Widget edge;
        auto& button = edge.children.emplace_back();
        button.name.text = "PlayStory";
        button.x = -2;
        button.y = -3;
        figures.open(store, edge);
        oa::kingdoms::present::surface::Frame clipped(7, 6, 9);
        figures.draw(clipped, "PlayStory", 0);
        figures.draw(clipped, "PlayStory", 1);
        for (int y = 0; y < 6; ++y)
            for (int x = 0; x < 9; ++x)
                OA_CHECK(clipped.pixels()[y * 9 + x] == (x < 6 && y < 5 ? 0x8260 : 0));
        button.x = 7;
        button.y = 2;
        figures.open(store, edge);
        clipped.fill(0);
        figures.draw(clipped, "PlayStory", 0);
        figures.draw(clipped, "PlayStory", 1);
        for (int i = 0; i < clipped.pixel_count(); ++i)
            OA_CHECK(clipped.pixels()[i] == 0);
    }
    std::filesystem::remove_all(folder);
}

void movies() {
    if (oa::test::kingdoms_game_directory().empty() && !oa::test::kingdoms_game_data_required())
        return;
    const auto folder = oa::test::require_kingdoms_game_directory("the main menu movies");
    oa::AssetStore store(folder);
    using oa::kingdoms::present::surface::Frame;
    Frame target(640, 480);
    MenuFigures figures;
    check_buttons(store, figures);

    struct Control {
        const char* name;
        const char* stem;
        uint32_t over;
    };

    for (const auto& control :
         {Control{"PlayStory", "girl", 1000},
          {"PlayPlayer", "knight", 1500},
          {"PlayComputer", "machine", 1367},
          {"Credits", "snort", 900}}) {
        figures.draw(target, control.name, 0);
        for (const int state : {4, 5, 6, 7}) {
            const auto path =
                std::string("Movies/Gui/") + control.stem + std::to_string(state) + ".bik";
            const auto bytes = store.read_if_present(path, oa::LoosePolicy::prefer_loose);
            OA_CHECK(bytes.has_value());
            if (!bytes)
                continue;
            oa::formats::bink::Reader reader;
            OA_CHECK(
                oa::formats::bink::Reader::open(bytes->bytes, reader) ==
                oa::formats::bink::Error::none
            );
            oa::formats::bink::Frame decoded;
            OA_CHECK(reader.decode(0, decoded) == oa::formats::bink::Error::none);
            if (state == 4)
                continue;
            Frame actual(640, 480);
            figures.draw(actual, state == 7 ? "" : control.name, state == 5 ? 1u : control.over);
            bool same = !decoded.pixels.empty();
            for (uint32_t y = 0; y < decoded.height; ++y)
                for (uint32_t x = 0; x < decoded.width; ++x) {
                    const auto* bgr = decoded.pixels.data() + y * decoded.stride + 4 * x;
                    const auto pixel =
                        oa::kingdoms::present::palette::pack_opaque(bgr[2], bgr[1], bgr[0]);
                    same &= actual.pixels()[(2 + y) * 640 + 3 + x] == pixel;
                }
            OA_CHECK(same);
        }
        figures.draw(target, "", 3600000);
        OA_CHECK(!figures.active());
    }
}
} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        movies();
    figure_slots();
    activations();
    controls();
    return oa::test::check_exit_status();
}
