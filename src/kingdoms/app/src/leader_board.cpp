// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "leader_board.hpp"

#include "campaign.hpp"
#include "match_display.hpp"
#include "widget_desk.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {
namespace gui = ui::gui;
using formats::gui::Kind;
using formats::gui::Widget;

/// Tells whether a control of the board is a player's row that is shown.
bool shown_row(const Widget& item) {
    return item.enabled && item.name.text.size() == 1 && item.kind == Kind::group_box;
}

/// Darkens the picture behind each shown row by half, for its words to stand on.
void shade_rows(const Widget& root, MatchSoftware& software) {
    constexpr uint8_t half = 128;
    for (const auto& row : root.children)
        if (shown_row(row))
            software.shade({row.x, row.y, row.width, row.height, {}, half});
}

/// Keeps the players' names whole: the widest are wider than their cells.
void keep_names_whole(Widget& root) {
    for (auto& row : root.children)
        for (auto& child : row.children)
            if (child.name.text == "Player")
                for (auto& line : child.texts)
                    line.alignment |= ui::text::fonts::caption_whole;
}

/// One line naming the position and every shown row.
std::string describe(const Widget& root) {
    std::ostringstream line;
    line << "Leader board at " << root.x << ',' << root.y << ':';
    for (const auto& item : root.children) {
        if (!shown_row(item))
            continue;
        line << " [";
        const char* separator = "";
        for (const auto& child : item.children) {
            const std::string_view field(child.name.text);
            if (field != "Player" && field != "Kills" && field != "Losses" && field != "Score")
                continue;
            const auto state = static_cast<size_t>(child.state);
            line << separator << (state < child.texts.size() ? child.texts[state].text.text : "");
            separator = " ";
        }
        line << ']';
    }
    return line.str();
}
} // namespace

std::string draw_leader_board(
    LeaderBoardScreen& screen,
    const KingdomsGame& game,
    bool clock_shown,
    const ui::ingame_menus::LeaderBoardHooks& hooks,
    AssetStore& store,
    MatchSoftware& software,
    PictureCache& cache
) {
    auto& frame = software.frame;
    // With the scorecard off the fill only hides the board, so nothing is read.
    constexpr uint16_t scorecard_shown = 0x8;
    if ((game.link_flags & scorecard_shown) == 0) {
        screen.described.clear();
        screen.bottom = 0;
        return {};
    }
    if (!screen.file) {
        Widget file{};
        if (auto problem = read_panel(store, "leaderboard", file); !problem.empty())
            return problem;
        screen.file = std::move(file);
    }
    Widget root = *screen.file;
    WidgetDesk board(root, frame.width(), frame.height());
    screen.board.root = board.root();

    // The fill loads each logo into its window; the widget draws that frame.
    struct Fill {
        WidgetDesk& board;
        const ui::ingame_menus::LeaderBoardHooks& match;
    } fill{board, hooks};

    auto own = hooks;
    own.context = &fill;
    own.player_reference = [](void* p, uint8_t seat) {
        const auto& m = static_cast<Fill*>(p)->match;
        return m.player_reference(m.context, seat);
    };
    own.player = [](void* p, oa_ref32 row) -> const KingdomsPlayer& {
        const auto& m = static_cast<Fill*>(p)->match;
        return m.player(m.context, row);
    };
    own.info = [](void* p, oa_ref32 info) -> const KingdomsPlayerInfo& {
        const auto& m = static_cast<Fill*>(p)->match;
        return m.info(m.context, info);
    };
    own.mission_kind = [](void* p, oa_ref32 mission) {
        const auto& m = static_cast<Fill*>(p)->match;
        return m.mission_kind(m.context, mission);
    };
    own.lookup = [](void* p, const char* key) {
        const auto& m = static_cast<Fill*>(p)->match;
        return m.lookup(m.context, key);
    };
    own.announce = [](void* p, const char* line) {
        const auto& m = static_cast<Fill*>(p)->match;
        m.announce(m.context, line);
    };
    own.load_frame = [](void* p,
                        KingdomsWindow& window,
                        const char* file,
                        const char* sequence,
                        int32_t frame_index,
                        int32_t flags) {
        auto& board = static_cast<Fill*>(p)->board;
        auto* item = board.widget(board.reference(&window));
        if (!item)
            return;
        formats::gui::Frame picture{};
        picture.kind = 1;
        picture.gaf = {static_cast<int32_t>(std::strlen(file)), file};
        picture.sequence = {static_cast<int32_t>(std::strlen(sequence)), sequence};
        picture.flag = flags;
        // Each state of the window takes the next frame of the sequence.
        item->frames.assign(static_cast<size_t>(std::max(2, item->state_count)), picture);
        for (auto& shown : item->frames)
            shown.frame = frame_index++;
    };
    const auto records = board.records();
    ui::ingame_menus::ui_fill_leaderboard(
        screen.board, game, frame.width(), clock_shown, records, own
    );
    board.apply();
    if (!root.enabled) {
        screen.described.clear();
        screen.bottom = 0;
        return {};
    }
    screen.left = root.x;
    screen.top = root.y;
    screen.right = root.x + root.width;
    screen.bottom = root.y + root.height;
    auto line = describe(root);
    if (line != screen.described) {
        screen.news = line;
        screen.described = std::move(line);
    }
    shade_rows(root, software);
    keep_names_whole(root);
    Widget shown = root;
    shown.children.clear();
    WidgetDesk::flatten(shown, root);
    auto drawn = draw_controls(store, shown, frame, cache);
    return drawn.problem;
}

} // namespace oa::kingdoms::app
