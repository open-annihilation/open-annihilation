// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The message log's places: the game's own, each anchor, an offset past the
// battlefield's edge and the split.
#include "oa/test/check.hpp"
#include "oa/ui/message_log.hpp"

#include <cstdio>

namespace {

namespace message_log = oa::ui::message_log;
using oa::data::mod_profile::UiChatLayout;
using oa::data::mod_profile::UiChatLayoutAnchor;
using oa::ui::display_layout::Point;
using oa::ui::display_layout::Rect;

constexpr Rect area{100, 50, 400, 300};
constexpr Point corner{110, 70};

std::vector<message_log::MessageLogPlace> placed(const UiChatLayout& rule) {
    return message_log::message_log_places(rule, area, corner, 20, 2);
}

} // namespace

int main() {
    UiChatLayout rule;
    auto places = placed(rule);
    OA_CHECK(places.size() == 1 && places[0].corner.x == 110 && places[0].corner.y == 70);
    OA_CHECK(places[0].most_rows == 0 && !places[0].grow_up);

    rule.enabled = true;
    rule.rows = 4;
    rule.anchor = UiChatLayoutAnchor::top_center;
    places = placed(rule);
    OA_CHECK(places.size() == 1 && places[0].corner.x == 300 && places[0].corner.y == 70);
    OA_CHECK(places[0].most_rows == 4);

    // Four rows of 20 above the foot; growing up, the last row alone.
    rule.anchor = UiChatLayoutAnchor::bottom_center;
    OA_CHECK(placed(rule)[0].corner.y == 270);
    rule.grow_up = true;
    OA_CHECK(placed(rule)[0].corner.y == 330);

    // Two canvas pixels for one of the rule's, held to the battlefield.
    rule.offset_x = -10;
    rule.offset_y = 4000;
    OA_CHECK(placed(rule)[0].corner.x == 280 && placed(rule)[0].corner.y == 330);

    rule.split = true;
    rule.game_rows = 3;
    places = placed(rule);
    OA_CHECK(places.size() == 2);
    OA_CHECK(places[0].part == message_log::MessageLogPart::game && places[0].most_rows == 3);
    OA_CHECK(places[0].corner.x == 110 && places[1].part == message_log::MessageLogPart::chat);
    std::puts("ui-message-log-test: ok");
    return oa::test::check_exit_status();
}
