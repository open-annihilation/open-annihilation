// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How a battle looks under its boxes: the leader board's rows, the dimmed
// battle behind a menu, where the boxes stand, and the unit card and the mana
// under a typed line. On a wide screen the bottom bar reaches the side panel, with the unit's
// card in its middle, and every box stands in the middle of the battlefield.
// Escape in a box of a chapter closes the box and never leaves the chapter. The boxes
// of the battle's menu go back to the battle, and Options to the menu.
#include "leader_board.hpp"
#include "match_display.hpp"
#include "match_radar.hpp"
#include "menu_controls.hpp"
#include "menu_play.hpp"
#include "runtime_calls.hpp"
#include "skirmish.hpp"

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using present::surface::Frame;

struct Area {
    int32_t x{}, y{}, width{}, height{};
};

std::vector<uint16_t> part_of(const Frame& frame, const Area& area) {
    std::vector<uint16_t> pixels;
    for (int32_t y = area.y; y < area.y + area.height; ++y) {
        const auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        pixels.insert(pixels.end(), row + area.x, row + area.x + area.width);
    }
    return pixels;
}

/// The sum of the green levels, of which there are 32.
int64_t brightness(const std::vector<uint16_t>& pixels) {
    int64_t sum = 0;
    for (const auto pixel : pixels)
        sum += (pixel >> 5) & 0x1f;
    return sum;
}

/// Two seats of a skirmish, as the leader board asks for them.
struct Seats {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsPlayerInfo, 2> infos{};

    Seats() {
        constexpr uint16_t scorecard = 0x8;
        game->link_flags = scorecard;
        std::strcpy(game->sides[0].nameprefix, "ARA");
        std::strcpy(game->sides[1].nameprefix, "TAR");
        for (uint8_t seat = 0; seat < infos.size(); ++seat) {
            auto& player = game->players[seat];
            player.occupied = 1;
            player.status = 1;
            player.index = seat;
            player.unit_limit = 150;
            player.player_info = seat;
            std::strcpy(player.name, seat == 0 ? "Ann" : "Bea");
            infos.at(seat).side = seat;
            infos.at(seat).colour = static_cast<uint8_t>(3 * seat);
        }
    }

    ui::ingame_menus::LeaderBoardHooks hooks() {
        ui::ingame_menus::LeaderBoardHooks calls{};
        calls.context = this;
        calls.player_reference = [](void*, uint8_t seat) { return oa_ref32{seat} + 1; };
        calls.player = [](void* p, oa_ref32 row) -> const KingdomsPlayer& {
            return static_cast<Seats*>(p)->game->players[row - 1];
        };
        calls.info = [](void* p, oa_ref32 info) -> const KingdomsPlayerInfo& {
            return static_cast<Seats*>(p)->infos.at(info);
        };
        calls.mission_kind = [](void*, oa_ref32) { return 2; };
        calls.lookup = [](void*, const char* key) { return key; };
        calls.announce = [](void*, const char*) {};
        return calls;
    }
};

/// Every row shows its own player's arms, on a band half as bright as the battle.
void leader_board_rows() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("battle boxes"));
    store.discover(oa::kingdoms_discovery_plan());
    MatchRadar pictures;
    MatchSoftware screen(640, 480, pictures.access());
    constexpr uint16_t white = 0xffff;
    std::fill_n(screen.frame.pixels(), screen.frame.pixel_count(), white);
    Seats seats;
    LeaderBoardScreen board;
    PictureCache cache;
    const auto problem =
        draw_leader_board(board, *seats.game, false, seats.hooks(), store, screen, cache);
    OA_CHECK(problem.empty());
    OA_CHECK(board.news == "Leader board at 250,0: [Ann 0 0 0] [Bea 0 0 0]");

    // The rows stand under a header line, which keeps the battle's brightness.
    constexpr Area rows[]{{253, 24, 256, 20}, {253, 43, 256, 20}};
    const auto pixel = [&](const Frame& frame, int32_t x, int32_t y) {
        return frame.pixels()[static_cast<std::ptrdiff_t>(y) * frame.stride() + x];
    };
    constexpr uint16_t half_white = 0xbdef;
    OA_CHECK(pixel(screen.frame, 255, 22) == white);
    OA_CHECK(pixel(screen.frame, 252, 30) == white);
    for (std::size_t seat = 0; seat < std::size(rows); ++seat) {
        const auto& row = rows[seat];
        // Between the losses and the score, where nothing is written.
        OA_CHECK(pixel(screen.frame, row.x + 200, row.y + 4) == half_white);

        // The same arms on the same band, straight from the list of pictures:
        // the first is grey, and the second stands for no player.
        constexpr int32_t first_arms = 2;
        const Area arms{row.x + 1, row.y + 2, 17, 17};
        oa::formats::gui::Widget root;
        auto& crest = root.children.emplace_back();
        crest.kind = oa::formats::gui::Kind::group_box;
        crest.x = arms.x;
        crest.y = arms.y;
        crest.width = arms.width;
        crest.height = arms.height;
        auto& picture = crest.frames.emplace_back();
        picture.kind = 1;
        picture.gaf.text = "teamlogos.gaf";
        picture.sequence.text = seat == 0 ? "ARAteam" : "TARteam";
        picture.frame = first_arms + seats.infos.at(seat).colour;
        picture.flag = 9;
        Frame expected(640, 480);
        std::fill_n(expected.pixels(), expected.pixel_count(), half_white);
        OA_CHECK(draw_controls(store, root, expected, cache).problem.empty());
        const auto shown = part_of(screen.frame, arms);
        OA_CHECK(shown == part_of(expected, arms));
        OA_CHECK(std::count(shown.begin(), shown.end(), half_white) < std::ssize(shown) / 2);
    }
}

/// The battlefield above a box, and the side panel's stone beside it.
constexpr Area above_boxes{100, 0, 320, 40};
constexpr Area side_panel{513, 130, 126, 260};

/// The menu, its options and the save box each stand beside the side panel over
/// a battle dimmed once.
void boxes_stand_beside_the_panel_over_a_dimmed_battle() {
    MenuPlay play;
    OA_CHECK(play.start());
    if (!play.run.showing_battle || !play.run.frame)
        return;
    play.steps(2);
    const auto lit = brightness(part_of(*play.run.frame, above_boxes));
    const auto lit_panel = brightness(part_of(*play.run.frame, side_panel));
    OA_CHECK(lit > 0 && lit_panel > 0);
    const auto dimmed_once = [&](int64_t now, int64_t before) {
        // Halving drops the odd half step of each level.
        return now > before * 2 / 5 && now <= before / 2;
    };

    play.key(menu_keys::f1);
    play.steps(2);
    OA_CHECK(play.run.battle && battle_menu_open(*play.run.battle));
    if (!play.run.battle || !battle_menu_open(*play.run.battle))
        return;
    OA_CHECK(dimmed_once(brightness(part_of(*play.run.frame, above_boxes)), lit));
    const auto panel = part_of(*play.run.frame, side_panel);
    OA_CHECK(dimmed_once(brightness(panel), lit_panel));
    const auto menu = part_of(*play.run.frame, above_boxes);

    const auto [dx, dy] = battle_menu_shift(*play.run.battle);
    // The settings square starts immediately below Options. Its hint
    // belongs in the same strip as the five installed buttons' hints.
    const auto& marks = play.run.oa_screens->marks;
    const auto square = marks.place(oa::ui::game_switch::Action::open_settings);
    constexpr Area strip{137, 279, 238, 35};
    OA_CHECK(square.y == dy + 111 + 56);
    const auto blank = part_of(*play.run.frame, strip);
    play.run.cinema.input.push_back({MenuEvent::Kind::move, 76, 255});
    OA_CHECK(play.hooks.receive_input(&play.run));
    play.steps(2);
    OA_CHECK(marks.help_text({}) == "Open Annihilation settings");
    OA_CHECK(brightness(part_of(*play.run.frame, strip)) > brightness(blank));
    // The stone beside the help strip has no button, even on its first row.
    play.run.cinema.input.push_back({MenuEvent::Kind::move, 76, strip.y});
    OA_CHECK(play.hooks.receive_input(&play.run));
    play.steps(2);
    OA_CHECK(part_of(*play.run.frame, strip) == blank);

    play.click(106 + dx, 139 + dy);
    play.steps(2);
    OA_CHECK(play.run.options_dialog != nullptr);
    OA_CHECK(part_of(*play.run.frame, side_panel) == panel);
    OA_CHECK(part_of(*play.run.frame, above_boxes) == menu);
    // Cancel stands in the box's lower left corner.
    play.click(76, 350);
    play.steps(2);
    OA_CHECK(!play.run.options_dialog && battle_menu_open(*play.run.battle));

    play.click(442 + dx, 139 + dy);
    play.steps(2);
    OA_CHECK(play.run.chooser != nullptr);
    OA_CHECK(part_of(*play.run.frame, side_panel) == panel);
    OA_CHECK(part_of(*play.run.frame, above_boxes) == menu);
    play.click(76, 350);
    play.steps(2);
    // The battle comes back as bright as it was.
    OA_CHECK(!play.run.chooser && !battle_menu_open(*play.run.battle));
    OA_CHECK(brightness(part_of(*play.run.frame, side_panel)) == lit_panel);
}

/// The typed line is drawn where the unit card is, so the card holds no unit under it.
void a_typed_line_empties_the_unit_card() {
    MenuPlay play;
    OA_CHECK(play.start());
    if (!play.run.showing_battle || !play.run.frame)
        return;
    // Right of the line's own caret, up to the side panel.
    constexpr Area card{50, 436, 440, 42};
    play.steps(2);
    play.key(menu_keys::enter);
    play.steps(2);
    const auto empty = part_of(*play.run.frame, card);
    play.key(menu_keys::enter);
    play.steps(2);
    const auto unselected = part_of(*play.run.frame, card);

    play.click(256, 185);
    play.steps(2);
    const auto selected = part_of(*play.run.frame, card);
    OA_CHECK(selected != unselected);
    play.key(menu_keys::enter);
    play.steps(2);
    OA_CHECK(part_of(*play.run.frame, card) == empty);
    play.key(menu_keys::enter);
    play.steps(2);
    OA_CHECK(part_of(*play.run.frame, card) == selected);
}

/// The side panel's width, and the height the bottom bar takes from the battlefield.
constexpr int32_t panel_width = 128, bar_height = 48;

/// A battle in a picture of this size, with a folder of its own for saved games.
struct SizedPlay : MenuPlay {
    int32_t width, height;
    std::filesystem::path folder = oa::test::make_scratch_directory("battle-boxes");
    ui::screens_loadsave::SaveSession session{};

    SizedPlay(int32_t wide, int32_t high) : width(wide), height(high) {
        oa::ui::game_switch::switch_hooks().viewport = {width, height};
        session.folder = folder;
        session.accept = [](const auto&) {};
        run.saves = &session;
    }

    ~SizedPlay() {
        oa::ui::game_switch::switch_hooks().viewport = {};
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
    }

    /// Plays the side reached by this many clicks on the first seat's side.
    /// Returns whether the battle is showing in a picture of the size asked for.
    bool start_as(int clicks = 0) {
        if (!open_room())
            return false;
        for (int click_index = 0; click_index < clicks; ++click_index)
            click(231, 70);
        if (!begin())
            return false;
        // The first picture of the battle takes the size.
        steps(2);
        return run.frame && run.frame->width() == width && run.frame->height() == height;
    }

    /// Lets go of one key.
    void let_go(int code) {
        run.cinema.input.push_back({MenuEvent::Kind::key_up, 0, 0, code});
        OA_CHECK(hooks.receive_input(&run));
    }

    /// Presses a letter with Control held, and lets go of both afterwards, when
    /// what the keys opened has the keyboard.
    void control(char letter) {
        key(menu_keys::left_ctrl);
        key(letter);
        steps(2);
        let_go(letter);
        let_go(menu_keys::left_ctrl);
    }

    /// Where the middle of the battlefield puts the left edge of a box.
    int32_t left_of(int32_t box) const { return (width - panel_width - box) / 2; }

    int32_t top_of(int32_t box) const { return (height - bar_height - box) / 2; }
};

constexpr std::pair<int32_t, int32_t> sizes[]{{640, 480}, {1024, 768}, {1920, 1080}, {2560, 1080}};

/// The side panel has the last 128 columns. The bar's own picture, from the
/// installed files, fills the columns up to it, repeated from the right.
void bottom_bar_reaches_the_side_panel() {
    // The unit's card: its portrait, name and action, 453 pixels wide.
    constexpr int32_t bar_rows = 49, end_cap = 64, card_width = 453, tile_width = 512;
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("battle boxes"));
    store.discover(oa::kingdoms_discovery_plan());
    // In the order a click on the room's side goes through them.
    constexpr const char* sides[]{"araingame", "taringame", "veringame", "zoningame", "creingame"};
    for (int side = 0; side < static_cast<int>(std::size(sides)); ++side) {
        oa::formats::gui::Widget root;
        OA_CHECK(read_panel(store, sides[side], root).empty());
        const auto* bar = ui::gui::panel::find(root, "BottomBar");
        OA_CHECK(bar != nullptr && bar->frames.size() > 1);
        if (bar == nullptr || bar->frames.size() < 2)
            continue;
        PictureCache cache;
        Frame tile(tile_width, bar_rows);
        OA_CHECK(
            draw_picture(store, cache, bar->frames[1], tile, 0, 0, tile_width, bar_rows).empty()
        );
        for (const auto& [width, height] : sizes) {
            // Every side at one wide size, and every size for one side.
            if (width != 1920 && side != 0)
                continue;
            SizedPlay play(width, height);
            OA_CHECK(play.start_as(side));
            if (!play.run.showing_battle || !play.run.frame)
                continue;
            OA_CHECK(same_name(battle_faction_screen(*play.run.battle), sides[side]));
            play.steps(2);
            const int32_t bar_width = width - panel_width;
            const int32_t card = std::max((bar_width - card_width) / 2, int32_t{59});
            const auto& shown = *play.run.frame;
            int32_t wrong = 0;
            for (int32_t y = 0; y < bar_rows; ++y) {
                const auto* row =
                    shown.pixels() +
                    static_cast<std::ptrdiff_t>(height - bar_rows + y) * shown.stride();
                const auto* expected =
                    tile.pixels() + static_cast<std::ptrdiff_t>(y) * tile.stride();
                for (int32_t x = end_cap; x < bar_width; ++x) {
                    if (x >= card && x < card + card_width)
                        continue;
                    const int32_t column = tile_width - 1 - (bar_width - 1 - x) % tile_width;
                    wrong += row[x] != expected[column];
                }
            }
            OA_CHECK(wrong == 0);
        }
    }
}

/// The unit's card is the same at every size, in the middle of the bar, and
/// the side panel's texts and presses are where the panel is.
void card_and_presses_follow_the_bar() {
    constexpr Area portrait{59, 440, 48, 36}, health{115, 461, 97, 2}, mana{115, 469, 97, 2};
    // The side panel's picture for the text under the pointer, and its Move button.
    constexpr Area help{526, 398, 104, 32}, move{530, 153, 28, 28};
    std::vector<uint16_t> pictures[5];
    for (const auto& [width, height] : sizes) {
        SizedPlay play(width, height);
        OA_CHECK(play.open_room() && play.begin());
        if (!play.run.showing_battle || !play.run.frame)
            return;
        play.steps(1);
        const auto& frame = *play.run.frame;
        OA_CHECK(frame.width() == width && frame.height() == height);
        if (frame.width() != width || frame.height() != height)
            return;
        const auto place = [&](Area area, int32_t dx) {
            return part_of(
                *play.run.frame, {area.x + dx, area.y + height - 480, area.width, area.height}
            );
        };
        const int32_t card = std::max((width - panel_width - 453) / 2, int32_t{59}) - 59;
        const int32_t panel = width - 640;
        const auto mana_box = [&] {
            OA_CHECK(brightness(place({534, 400, 88, 13}, panel)) > 0);
            OA_CHECK(brightness(place({534, 414, 88, 14}, panel)) > 0);
        };
        const auto blank_box = [&] { OA_CHECK(brightness(place({534, 400, 88, 28}, panel)) == 0); };
        const auto point = [&](int32_t x, int32_t y) {
            play.run.cinema.input.push_back({MenuEvent::Kind::move, x, y});
            OA_CHECK(play.hooks.receive_input(&play.run));
            play.steps(2);
        };
        // Play leaves the pointer just above the gem at 640, over the field elsewhere.
        OA_CHECK(play.run.battle_x == 563 && play.run.battle_y == 432);
        if (width == 640)
            blank_box();
        else
            mana_box();
        point(100, 200);
        mana_box();
        point(panel + 551, 40);
        mana_box();
        point(panel + 581, height - 179);
        blank_box();

        const auto empty = place(portrait, card);
        // Ctrl+A selects the monarch, who stands elsewhere at each size.
        play.control('a');
        play.steps(2);
        OA_CHECK(place(portrait, card) != empty);
        const auto quiet = place(help, panel);
        play.run.cinema.input.push_back(
            {MenuEvent::Kind::move, move.x + panel + 14, move.y + height - 480 + 14}
        );
        OA_CHECK(play.hooks.receive_input(&play.run));
        play.steps(2);
        OA_CHECK(place(help, panel) != quiet);
        const std::vector<uint16_t> now[]{
            place(portrait, card),
            place(health, card),
            place(mana, card),
            place(help, panel),
            place(move, panel)
        };
        for (std::size_t i = 0; i < std::size(now); ++i) {
            if (width == 640)
                pictures[i] = now[i];
            OA_CHECK(now[i] == pictures[i]);
        }
        // A press on the bar beside the card is no press on the ground behind it.
        play.click(width - panel_width - 8, height - 20);
        play.steps(2);
        OA_CHECK(place(portrait, card) == pictures[0]);
    }
}

/// F1 opens the menu after each box, closed with its key or its button, though
/// the keys that opened the box came up while it was open.
void menu_opens_after_every_box() {
    SizedPlay play(640, 480);
    OA_CHECK(play.start_as());
    if (!play.run.showing_battle)
        return;
    const auto expect_menu = [&] {
        play.steps(2);
        OA_CHECK(play.run.showing_battle && !battle_menu_open(*play.run.battle));
        play.key(menu_keys::f1);
        play.let_go(menu_keys::f1);
        play.steps(2);
        OA_CHECK(play.run.showing_battle && battle_menu_open(*play.run.battle));
        play.key(menu_keys::escape);
        play.let_go(menu_keys::escape);
        play.steps(2);
    };
    for (const bool button : {false, true}) {
        // Ctrl+L finds no saved games. The sword stands at the box's lower right.
        play.control('l');
        OA_CHECK(!play.run.showing_battle && play.run.requester);
        if (button)
            play.click(425, 285);
        else {
            play.key(menu_keys::escape);
            play.let_go(menu_keys::escape);
        }
        expect_menu();
        // Ctrl+S opens the save box, whose axe stands at the lower left.
        play.control('s');
        OA_CHECK(play.run.chooser != nullptr);
        if (button)
            play.click(76, 350);
        else {
            play.key(menu_keys::escape);
            play.let_go(menu_keys::escape);
        }
        expect_menu();
        // F2 opens Game Information, with its sword at the lower right.
        play.key(menu_keys::f2);
        play.let_go(menu_keys::f2);
        OA_CHECK(play.run.options_dialog != nullptr);
        if (button)
            play.click(436, 350);
        else {
            play.key(menu_keys::escape);
            play.let_go(menu_keys::escape);
        }
        expect_menu();
    }
}

/// Each box stands in the middle of the battlefield. Over the open menu the
/// battle behind the message is dimmed once, not twice.
void boxes_stand_in_the_middle_of_the_battlefield() {
    for (const auto& [width, height] : sizes) {
        SizedPlay play(width, height);
        OA_CHECK(play.start_as());
        if (!play.run.showing_battle || !play.run.frame)
            continue;
        play.steps(2);
        play.control('l');
        OA_CHECK(!play.run.showing_battle && play.run.requester);
        const auto& message = play.run.message_box.root;
        OA_CHECK(message.x == play.left_of(486) && message.y == play.top_of(209));
        const Area panel{width - 126, height - 350, 124, 200};
        const auto dimmed = brightness(part_of(*play.run.frame, panel));
        play.key(menu_keys::escape);
        play.steps(2);

        play.key(menu_keys::f1);
        play.steps(2);
        const auto [dx, dy] = battle_menu_shift(*play.run.battle);
        play.click(358 + dx, 139 + dy);
        OA_CHECK(!play.run.showing_battle && play.run.requester);
        OA_CHECK(message.x == play.left_of(486) && message.y == play.top_of(209));
        OA_CHECK(brightness(part_of(*play.run.frame, panel)) == dimmed);
        play.key(menu_keys::escape);
        play.steps(2);
        OA_CHECK(play.run.showing_battle && battle_menu_open(*play.run.battle));
        play.key(menu_keys::escape);
        play.steps(2);

        play.control('s');
        OA_CHECK(play.run.chooser != nullptr);
        if (play.run.chooser) {
            const auto box = play.run.chooser->panel();
            OA_CHECK(box.width == 486 && box.x == play.left_of(486));
            OA_CHECK(box.y == play.top_of(box.height));
        }
        play.key(menu_keys::escape);
        play.steps(2);

        play.key(menu_keys::f2);
        OA_CHECK(play.run.options_dialog != nullptr);
        if (play.run.options_dialog) {
            const auto page = runtime_calls::shown_options(play.run);
            const auto& box = page.children.front();
            OA_CHECK(box.x == play.left_of(box.width) && box.y == play.top_of(box.height));
        }
    }
}

/// The keys pressed over Game Information move the choice in its list, and the lines
/// follow it as they do in the original. The page has six lines.
void keys_move_the_list_of_game_information() {
    SizedPlay play(640, 480);
    OA_CHECK(play.start_as());
    play.steps(2);
    play.key(menu_keys::f2);
    play.let_go(menu_keys::f2);
    OA_CHECK(play.run.options_dialog != nullptr);
    std::array<ui::screens_options::Row, 12> rows;
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i] = {std::to_string(i), "value"};
    play.run.options_dialog = std::make_unique<ui::screens_options::Screen>(*play.run.store, rows);
    const auto first_line = [&]() -> std::string {
        for (const auto& child : play.run.options_dialog->drawing().children)
            if (child.name.text == "Attribute")
                return child.texts.at(static_cast<size_t>(child.state)).text.text;
        return {};
    };

    struct Press {
        int32_t key;
        const char* first;
    };

    constexpr std::array presses{
        Press{menu_keys::down, "0"},
        Press{menu_keys::end, "6"},
        Press{menu_keys::up, "6"},
        Press{menu_keys::home, "0"},
        Press{menu_keys::page_down, "6"},
        Press{menu_keys::page_up, "0"},
        Press{menu_keys::right, "0"},
        Press{menu_keys::left, "0"},
    };
    OA_CHECK(first_line() == "0");
    for (const auto& [key, first] : presses) {
        play.key(key);
        play.let_go(key);
        OA_CHECK(first_line() == first);
    }
}

/// Escape closes each box of a chapter, and the chapter is played on. The box
/// that asks before the game ends goes back to the menu it was asked from.
void escape_in_a_chapters_boxes_keeps_the_chapter() {
    MenuPlay play;
    auto& run = play.run;
    OA_CHECK(play.hooks.create(&run));
    play.click(320, 300);
    play.key('a');
    play.key(menu_keys::enter);
    // Escape leaves the chapter's film in the step that begins it.
    run.cinema.input.push_back({MenuEvent::Kind::key, 0, 0, menu_keys::enter});
    play.key(menu_keys::escape);
    play.steps(1);
    OA_CHECK(run.story && run.showing_battle && run.battle);
    if (!run.showing_battle || !run.battle)
        return;
    const auto* played = run.battle.get();
    const auto tap = [&](int code) {
        play.key(code);
        run.cinema.input.push_back({MenuEvent::Kind::key_up, 0, 0, code});
        OA_CHECK(play.hooks.receive_input(&run));
        play.steps(2);
    };
    const auto in_chapter = [&] {
        return run.story && run.showing_battle && run.battle.get() == played && !run.paused;
    };
    // The aims stand over the chapter as it opens.
    OA_CHECK(battle_aims_open(*run.battle));
    tap(menu_keys::escape);
    OA_CHECK(in_chapter() && !battle_aims_open(*run.battle));

    tap(menu_keys::f2);
    OA_CHECK(run.options_dialog != nullptr);
    tap(menu_keys::escape);
    OA_CHECK(in_chapter() && !run.options_dialog && !battle_menu_open(*run.battle));

    oa::AssetStore store(oa::test::require_kingdoms_game_directory("battle boxes"));
    store.discover(oa::kingdoms_discovery_plan());
    const auto press = [&](const char* panel, const char* button) {
        oa::formats::gui::Widget root;
        OA_CHECK(read_panel(store, panel, root).empty());
        const auto* control = ui::gui::panel::find(root, button);
        OA_CHECK(control != nullptr);
        if (control == nullptr)
            return;
        const auto [dx, dy] = battle_menu_shift(*run.battle);
        play.click(control->x + control->width / 2 + dx, control->y + control->height / 2 + dy);
        play.steps(2);
    };
    constexpr const char* menu = "f2menusingleplayer";
    constexpr const char* leave = "singleplayerexitmenu";
    const auto in_menu = [&] { return in_chapter() && battle_menu_open(*run.battle); };
    tap(menu_keys::f1);
    OA_CHECK(in_menu());
    press(menu, "Options");
    OA_CHECK(run.options_dialog != nullptr);
    tap(menu_keys::escape);
    OA_CHECK(in_menu() && !run.options_dialog);
    press(menu, "GameInfo");
    OA_CHECK(run.options_dialog != nullptr);
    tap(menu_keys::escape);
    OA_CHECK(in_chapter() && !battle_menu_open(*run.battle) && !run.options_dialog);
    tap(menu_keys::f1);
    press(menu, "SaveGame");
    OA_CHECK(run.chooser != nullptr);
    tap(menu_keys::escape);
    OA_CHECK(in_chapter() && !battle_menu_open(*run.battle) && !run.chooser);

    tap(menu_keys::f1);
    press(menu, "Exit");
    press(leave, "ExitToWindows");
    OA_CHECK(run.paused != nullptr);
    tap(menu_keys::escape);
    OA_CHECK(in_menu());
    tap(menu_keys::escape);
    OA_CHECK(in_chapter() && !battle_menu_open(*run.battle));
}

/// The load box and Options each dim the skirmish room behind them once, with its Mutators
/// button in the picture, which takes no press until the box closes.
void boxes_dim_the_room_and_its_buttons() {
    namespace prefs = oa::platform::preferences;
    const auto root = oa::test::make_scratch_directory("battle-boxes-load");
    prefs::use_location_roots(
        prefs::LocationLayout::linux, {.config_home = root / "config", .home = root}
    );
    {
        // The box opens only when there is a game to load.
        MenuPlay play;
        OA_CHECK(play.start());
        if (play.run.showing_battle) {
            play.steps(2);
            play.key(menu_keys::f1);
            play.steps(2);
            const auto [dx, dy] = battle_menu_shift(*play.run.battle);
            play.click(442 + dx, 139 + dy);
            play.key('r');
            play.key(menu_keys::enter);
        }
    }
    MenuPlay play;
    OA_CHECK(play.open_room());
    play.steps(2);
    const auto buttons = runtime_calls::setup_buttons(play.run);
    OA_CHECK(
        buttons.size() == 2 && buttons.front().name == "oa.more-maps" &&
        buttons.back().name == "oa.mutators"
    );
    if (buttons.size() != 2)
        return;
    const auto& place = buttons.back();
    const Area mutators{place.x, place.y, place.width, place.height};
    OA_CHECK(runtime_calls::compose_menu(play.run));
    const Frame room = *play.run.composed;
    auto panel = play.run.skirmish->panel();
    const auto* options = ui::gui::panel::find_deep(panel, "Options");
    OA_CHECK(options != nullptr);
    if (options == nullptr)
        return;
    const std::pair<int32_t, int32_t> openers[]{
        {143, 434}, {options->x + options->width / 2, options->y + options->height / 2}
    };
    for (const auto& [x, y] : openers) {
        play.click(x, y);
        OA_CHECK(play.run.chooser || play.run.options_dialog);
        play.steps(2);
        OA_CHECK(runtime_calls::compose_menu(play.run));
        // The button, and left of the box and right of it, clear of the help line.
        for (const Area& beside : {mutators, Area{0, 40, 70, 350}, Area{570, 40, 70, 350}}) {
            auto expected = part_of(room, beside);
            std::ranges::transform(expected, expected.begin(), dimmed);
            auto now = part_of(*play.run.composed, beside);
            for (auto& pixel : now)
                pixel &= 0x7fff;
            OA_CHECK(brightness(expected) > 0 && now == expected);
        }
        OA_CHECK(runtime_calls::setup_buttons(play.run).empty());
        play.click(mutators.x + mutators.width / 2, mutators.y + mutators.height / 2);
        play.steps(1);
        OA_CHECK(!play.run.oa_screens->modal());
        play.key(menu_keys::escape);
        play.steps(2);
        OA_CHECK(!play.run.chooser && !play.run.options_dialog);
        OA_CHECK(runtime_calls::setup_buttons(play.run).size() == 2);
    }
    prefs::use_location_roots(prefs::LocationLayout::host);
}

/// The mana stays in the side panel while a line is typed, dimmed with the
/// panel. The battle's menu blanks it.
void a_typed_line_keeps_the_mana() {
    MenuPlay play;
    OA_CHECK(play.start());
    if (!play.run.showing_battle || !play.run.frame)
        return;
    constexpr Area mana{534, 400, 88, 28};
    play.steps(2);
    play.run.cinema.input.push_back({MenuEvent::Kind::move, 100, 200});
    OA_CHECK(play.hooks.receive_input(&play.run));
    play.steps(2);
    const auto before = brightness(part_of(*play.run.frame, mana));
    OA_CHECK(before > 0);

    play.key(menu_keys::enter);
    play.steps(2);
    // Half as bright, but for the figures: mana goes on being earned.
    const auto typing = brightness(part_of(*play.run.frame, mana));
    OA_CHECK(typing > before * 2 / 5 && typing < before * 3 / 5);
    play.key(menu_keys::escape);
    play.steps(2);
    OA_CHECK(brightness(part_of(*play.run.frame, mana)) > before * 4 / 5);

    play.key(menu_keys::f1);
    play.steps(2);
    OA_CHECK(brightness(part_of(*play.run.frame, mana)) == 0);
}

} // namespace

int main() {
    leader_board_rows();
    boxes_stand_beside_the_panel_over_a_dimmed_battle();
    a_typed_line_empties_the_unit_card();
    a_typed_line_keeps_the_mana();
    bottom_bar_reaches_the_side_panel();
    card_and_presses_follow_the_bar();
    menu_opens_after_every_box();
    boxes_stand_in_the_middle_of_the_battlefield();
    keys_move_the_list_of_game_information();
    escape_in_a_chapters_boxes_keeps_the_chapter();
    boxes_dim_the_room_and_its_buttons();
    return oa::test::check_exit_status();
}
