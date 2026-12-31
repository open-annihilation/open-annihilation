// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ui.whiteboard's marks, records and batches: each edit applied here and
// queued, the batches taken (texts alone, others up to the byte limit), a
// received batch applied and echoed, the erase squares and marker hits, and
// what each button of the pointer does.
#include "oa/ui/whiteboard.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

using namespace oa::ui::whiteboard;

namespace {

void records() {
    Whiteboard board;
    whiteboard_draw_line(board, 300, 0x1234, 310, 20, 212);
    OA_CHECK(board.lines.size() == 1 && board.outgoing.size() == 1);
    const std::vector<uint8_t> line{1, 0, 0x2c, 0x01, 0x34, 0x12, 212, 0, 0x36, 0x01, 20, 0};
    OA_CHECK(board.outgoing[0] == line);
    whiteboard_place_marker(board, 5, 6, 80, "go");
    const std::vector<uint8_t> marker{3, 0, 5, 0, 6, 0, 80, 'g', 'o', 0};
    OA_CHECK(board.outgoing[1] == marker);
    OA_CHECK(whiteboard_edit_marker(board, 5, 6, "hi"));
    OA_CHECK(!whiteboard_edit_marker(board, 7, 6, "no"));
    const std::vector<uint8_t> edit{5, 0, 5, 0, 6, 0, 'h', 'i', 0};
    OA_CHECK(board.outgoing[2] == edit && board.markers[0].text == "hi");
    OA_CHECK(whiteboard_move_marker(board, 5, 6, 40, 41));
    const std::vector<uint8_t> move{6, 0, 5, 0, 6, 0, 80, 0, 40, 0, 41, 0};
    OA_CHECK(board.outgoing[3] == move && board.markers[0].x == 40);
    whiteboard_spot_erase(board, 100, 200);
    const std::vector<uint8_t> spot{10, 0, 100, 0, 200, 0};
    OA_CHECK(board.outgoing[4] == spot);
}

void batches() {
    Whiteboard board;
    // A line, then a marker: the line goes first, then the marker alone.
    whiteboard_draw_line(board, 0, 0, 1, 1, 1);
    whiteboard_place_marker(board, 2, 2, 1, "");
    whiteboard_draw_line(board, 0, 0, 1, 1, 1);
    auto batch = whiteboard_take_batch(board);
    OA_CHECK(batch.size() == 13 && batch[0] == 1 && batch[1] == 1);
    batch = whiteboard_take_batch(board);
    OA_CHECK(batch.size() == 1 + 8 && batch[0] == 1 && batch[1] == 3);
    batch = whiteboard_take_batch(board);
    OA_CHECK(batch[0] == 1 && board.outgoing.empty());
    OA_CHECK(whiteboard_take_batch(board).empty());
    // Lines fill a batch while 12 more bytes stay under 99: eight of them.
    for (int i = 0; i < 10; ++i)
        whiteboard_draw_line(board, i, 0, i, 1, 1);
    batch = whiteboard_take_batch(board);
    OA_CHECK(batch[0] == 8 && batch.size() == 97 && board.outgoing.size() == 2);
}

void receiving() {
    Whiteboard sent;
    whiteboard_place_marker(sent, 70, 80, 80, "attack here");
    whiteboard_draw_line(sent, 1, 2, 3, 4, 80);
    Whiteboard board;
    std::vector<std::string> echoed;
    WhiteboardEcho echo{};
    echo.user = &echoed;
    echo.marker = [](void* user, uint8_t, const char* text) {
        static_cast<std::vector<std::string>*>(user)->emplace_back(text);
    };
    auto batch = whiteboard_take_batch(sent);
    OA_CHECK(whiteboard_apply_batch(board, batch, echo) == 1);
    OA_CHECK(board.markers.size() == 1 && board.markers[0].text == "attack here");
    OA_CHECK(board.received_marker && board.received_x == 70 && board.received_y == 80);
    OA_CHECK(echoed.size() == 1 && echoed[0] == "attack here");
    batch = whiteboard_take_batch(sent);
    OA_CHECK(whiteboard_apply_batch(board, batch, echo) == 1 && board.lines.size() == 1);
    // A batch cut short applies its whole records only.
    whiteboard_draw_line(sent, 9, 9, 9, 9, 1);
    whiteboard_draw_line(sent, 8, 8, 8, 8, 1);
    batch = whiteboard_take_batch(sent);
    batch.resize(batch.size() - 3);
    OA_CHECK(whiteboard_apply_batch(board, batch, echo) == 1 && board.lines.size() == 2);
    OA_CHECK(whiteboard_echo("Ann", "attack here") == "*Ann: attack here");
    OA_CHECK(whiteboard_echo("Ann", "") == "*Ann added a new marker");
}

void erasing() {
    Whiteboard board;
    whiteboard_draw_line(board, 100, 100, 400, 400, 1); // anchored at its first end
    whiteboard_draw_line(board, 400, 400, 100, 100, 1);
    whiteboard_place_marker(board, 109, 100, 1, "");
    whiteboard_place_marker(board, 110, 100, 1, "");
    OA_CHECK(whiteboard_marker_at(board, 100, 100) == 0);
    OA_CHECK(whiteboard_marker_at(board, 105, 100) == 1);
    whiteboard_spot_erase(board, 100, 100);
    // The marker at 110 is past the square's far edge.
    OA_CHECK(board.lines.size() == 1 && board.markers.size() == 1 && board.markers[0].x == 110);
    whiteboard_area_erase(board, 360, 360);
    OA_CHECK(board.lines.empty());
}

void strokes() {
    Whiteboard board;
    WhiteboardInput input;
    WhiteboardButton left{};
    left.line = left.move = true;
    // A drag draws a line to each place the pointer comes to.
    OA_CHECK(whiteboard_press(board, input, left, 10, 10) && whiteboard_busy(input));
    whiteboard_follow(board, input, 20, 10, 1);
    whiteboard_follow(board, input, 20, 10, 1);
    whiteboard_follow(board, input, 20, 30, 1);
    OA_CHECK(whiteboard_release(board, input, left, 20, 30, 1) && !whiteboard_busy(input));
    OA_CHECK(board.lines.size() == 2 && board.lines[1].x1 == 20 && board.lines[1].y2 == 30);
    // The dot comes as its button does, and a press on it carries it.
    WhiteboardButton middle{};
    middle.dot = true;
    OA_CHECK(whiteboard_press(board, input, middle, 100, 100) && board.markers.empty());
    OA_CHECK(whiteboard_release(board, input, middle, 100, 100, 1) && board.markers.size() == 1);
    OA_CHECK(whiteboard_press(board, input, left, 104, 100) && !input.drawing);
    OA_CHECK(whiteboard_release(board, input, left, 150, 160, 1) && board.markers[0].x == 150);
    // A double-click writes on it, and beside it places another.
    WhiteboardButton text{};
    text.text = true;
    OA_CHECK(whiteboard_press(board, input, text, 150, 160) && input.editing_marker);
    whiteboard_close_editor(board, input, "here", 1);
    OA_CHECK(!input.editing && board.markers.size() == 1 && board.markers[0].text == "here");
    OA_CHECK(whiteboard_press(board, input, text, 300, 300) && !input.editing_marker);
    whiteboard_close_editor(board, input, "there", 1);
    OA_CHECK(board.markers.size() == 2 && board.markers[1].text == "there");
    // Wiping goes on along the path, and a double-click erases what is near.
    WhiteboardButton right{};
    right.wipe = true;
    OA_CHECK(whiteboard_press(board, input, right, 600, 600));
    whiteboard_follow(board, input, 290, 290, 1);
    OA_CHECK(board.markers.size() == 1 && whiteboard_release(board, input, right, 290, 290, 1));
    WhiteboardButton erase{};
    erase.erase = true;
    OA_CHECK(whiteboard_press(board, input, erase, 150, 160) && board.markers.empty());
    OA_CHECK(!whiteboard_press(board, input, {}, 0, 0));
}

void line_pixels() {
    std::vector<std::pair<int, int>> pixels;
    whiteboard_line_pixels(3, 1, 0, 0, [&](int x, int y) { pixels.emplace_back(x, y); });
    OA_CHECK(
        pixels.size() == 4 && pixels.front() == std::pair(3, 1) && pixels.back() == std::pair(0, 0)
    );
}

} // namespace

int main() {
    records();
    batches();
    receiving();
    erasing();
    strokes();
    line_pixels();
    std::puts("ui-whiteboard-test: ok");
    return oa::test::check_exit_status();
}
