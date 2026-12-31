// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ui.whiteboard's chat line, which names the player whose colour a marker
// has, and the colour a marker is sent and drawn in.
#include "oa/ui/hud/whiteboard.hpp"

#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/ui/hud/shared_views.hpp"

#include "check.hpp"
#include "fixtures.hpp"

using namespace oa;
using namespace oa::ui::hud;

namespace {

void echo_names() {
    hud_test::TestWorld w;
    w.add_player(1, 2);
    w.world->player_info[1].color = 2;
    CHECK(
        whiteboard_echo_line(*w.world, kPlayerDotColors[2], "attack here") ==
        "*Player 1: attack here"
    );
    CHECK(
        whiteboard_echo_line(*w.world, kPlayerDotColors[2], "") == "*Player 1 added a new marker"
    );
    CHECK(whiteboard_echo_line(*w.world, 3, "x").empty());
}

void recorded_stock_colour() {
    namespace vision = oa::present::colour_vision;
    hud_test::TestWorld w;
    w.add_player(0, 0);
    w.world->player_info[0].color = 0;
    vision::set_active(vision::Mode::protanopia, false);
    Whiteboard sent;
    whiteboard_place_marker(sent, 4, 5, stock_dot_color(*w.world, 0), "");
    const auto batch = whiteboard_take_batch(sent);
    // Count, then the marker: type, pad, x, y, the recorded colour, no text.
    CHECK(batch.size() == 1 + 8 && batch[7] == 227);
    CHECK(whiteboard_echo_line(*w.world, 227, "mark") == "*Player 0: mark");
    CHECK(drawn_dot_color(227) == vision::player_dot(0));
    CHECK(drawn_dot_color(1) == 1);
    vision::set_active(vision::Mode::off, false);
    CHECK(drawn_dot_color(227) == 227);
}

} // namespace

int main() {
    echo_names();
    recorded_stock_colour();
    std::puts("ui-hud-whiteboard-test: ok");
    return 0;
}
