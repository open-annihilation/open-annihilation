// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The whiteboard's marks over a battlefield: where each lands, in which
// colour, and what an empty board submits.
#include "oa/kingdoms/ui/hud/whiteboard.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

namespace board = oa::ui::whiteboard;
namespace hud = oa::kingdoms::ui::hud;
using oa::oa_ref32;
using oa::kingdoms::KingdomsDrawHolder;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::present::core::HandlerVertex;

/// What one drawing asked of the display.
struct Drawn {
    KingdomsDrawHolder holder{};
    int32_t submissions{};
    std::vector<HandlerVertex> vertices{};
    std::vector<std::string> texts{};
    std::vector<std::array<int32_t, 2>> pens{};
};

hud::MarkView view_onto(const KingdomsGame& game, Drawn& drawn) {
    hud::MarkView view{game};
    view.clip = {64, 32, 639, 383};
    auto& hooks = view.hooks;
    hooks.context = &drawn;
    hooks.draw.context = &drawn;
    hooks.draw.holder = [](void* context) -> KingdomsDrawHolder& {
        return static_cast<Drawn*>(context)->holder;
    };
    hooks.draw.acquire = [](void*, KingdomsDrawHolder&) -> oa_ref32 { return 1; };
    hooks.draw.leave = [](void*, KingdomsDrawHolder&) {};
    hooks.state = [](void*, oa_ref32, uint32_t, uint32_t) {};
    hooks.submit = [](void* context, oa_ref32, uint32_t, std::span<const HandlerVertex> vertices) {
        auto& out = *static_cast<Drawn*>(context);
        ++out.submissions;
        out.vertices.assign(vertices.begin(), vertices.end());
    };
    hooks.label = [](void* context, int32_t x, int32_t y, const char* text, int32_t, int32_t) {
        auto& out = *static_cast<Drawn*>(context);
        out.texts.emplace_back(text);
        out.pens.push_back({x, y});
    };
    return view;
}

} // namespace

int main() {
    const auto game = std::make_unique<KingdomsGame>();
    const std::array<uint32_t, 2> colours{0xff0000ff, 0xffff0000};
    const hud::OrderFrame frame{{}, 1000, 2000};
    board::Whiteboard marks;
    board::WhiteboardInput input;
    std::string edited;
    Drawn drawn;
    const auto view = view_onto(*game, drawn);
    const auto draw = [&] {
        drawn = {};
        hud::draw_whiteboard(view, frame, {marks, input, colours, colours[0], edited});
    };

    draw();
    OA_CHECK(drawn.submissions == 0 && drawn.texts.empty());

    // A line in the view, one far off and one in a colour nobody has.
    marks.lines = {
        {1100, 2100, 1140, 2120, 1}, {9000, 9000, 9100, 9100, 1}, {1200, 2200, 1201, 2200, 9}
    };
    draw();
    OA_CHECK(drawn.submissions == 1);
    OA_CHECK(drawn.vertices.size() == 4);
    OA_CHECK(drawn.vertices[0].x == 100.0f && drawn.vertices[0].y == 100.0f);
    OA_CHECK(drawn.vertices[1].x == 140.0f && drawn.vertices[1].y == 120.0f);
    OA_CHECK(drawn.vertices[0].colour == colours[1]);
    OA_CHECK(drawn.vertices[2].colour == 0xffffffff);

    // A marker is a filled dot with its text beside it.
    marks.lines.clear();
    marks.markers = {{1200, 2200, 0, "Here"}};
    draw();
    OA_CHECK(drawn.vertices.size() == 2 * std::size_t{board::kWhiteboardDotSide});
    OA_CHECK(drawn.vertices.front().x == 195.0f && drawn.vertices.front().y == 195.0f);
    OA_CHECK(drawn.vertices.back().x == 205.0f && drawn.vertices.back().y == 204.0f);
    OA_CHECK(drawn.texts == std::vector<std::string>{"Here"});
    OA_CHECK(drawn.pens.front() == (std::array<int32_t, 2>{207, 195}));

    // The editor shows its text in the marker's place, or where it was opened.
    input.editing = input.editing_marker = true;
    input.edit_x = 1200;
    input.edit_y = 2200;
    edited = "There_";
    draw();
    OA_CHECK(drawn.texts == std::vector<std::string>{"There_"});
    input.editing_marker = false;
    input.edit_x = 1300;
    draw();
    OA_CHECK((drawn.texts == std::vector<std::string>{"Here", "There_"}));
    OA_CHECK(drawn.pens.back() == (std::array<int32_t, 2>{300, 200}));
    std::puts("kingdoms-ui-hud-whiteboard-test: ok");
    return oa::test::check_exit_status();
}
