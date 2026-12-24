// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How a battle looks under its boxes: the leader board's rows, the dimmed
// battle behind a menu, where the boxes stand, and the unit card under a typed line.
#include "leader_board.hpp"
#include "match_display.hpp"
#include "match_radar.hpp"
#include "menu_controls.hpp"
#include "menu_play.hpp"
#include "skirmish.hpp"

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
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
    OA_CHECK(!play.run.chooser && battle_menu_open(*play.run.battle));

    // The battle comes back as bright as it was.
    play.key(menu_keys::f1);
    play.steps(2);
    OA_CHECK(!battle_menu_open(*play.run.battle));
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

} // namespace

int main() {
    leader_board_rows();
    boxes_stand_beside_the_panel_over_a_dimmed_battle();
    a_typed_line_empties_the_unit_card();
    return oa::test::check_exit_status();
}
