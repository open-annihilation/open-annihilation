// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The kit's text area: reading a text into lines and writing it back, the
// shown columns of tabs, typing, pasting, breaking and joining lines, the
// caret's moves across lines, scrolling to the caret, and finding words.

#include "oa/test/check.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/text_area.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace {

namespace kit = oa::ui::kit;

/// Tells whether an area's caret is at a place.
///
/// @param area the area
/// @param line the line
/// @param column the byte
/// @return true when it is
bool caret_at(const kit::TextArea& area, std::size_t line, std::size_t column) {
    return area.caret.line == line && area.caret.column == column;
}

/// A text reads into its lines and writes back as it was, \r\n kept.
void a_text_reads_into_lines_and_back() {
    const kit::TextArea empty = kit::text_area("");
    OA_CHECK(empty.lines.size() == 1 && empty.lines[0].empty());
    OA_CHECK(kit::area_text(empty).empty());

    const kit::TextArea plain = kit::text_area("local a = 1\n\tprint(a)\n");
    OA_CHECK(plain.lines.size() == 3);
    OA_CHECK(plain.lines[0] == "local a = 1" && plain.lines[1] == "\tprint(a)");
    OA_CHECK(plain.lines[2].empty() && !plain.crlf);
    OA_CHECK(kit::area_text(plain) == "local a = 1\n\tprint(a)\n");
    OA_CHECK(caret_at(plain, 0, 0));

    const kit::TextArea windows = kit::text_area("one\r\ntwo\r\nthree");
    OA_CHECK(windows.crlf && windows.lines.size() == 3 && windows.lines[1] == "two");
    OA_CHECK(kit::area_text(windows) == "one\r\ntwo\r\nthree");
}

/// A tab shows as the spaces to the next stop, and a shown column finds
/// its byte back.
void tabs_show_to_the_next_stop() {
    OA_CHECK(kit::shown_line("\tx") == "    x");
    OA_CHECK(kit::shown_line("ab\tc") == "ab  c");
    OA_CHECK(kit::shown_column("ab\tc", 3) == 4);
    OA_CHECK(kit::shown_column("ab\tc", 99) == 5);
    // "é" is two bytes and one column.
    OA_CHECK(kit::shown_column("\xc3\xa9x", 2) == 1);
    OA_CHECK(kit::column_at("ab\tc", 3) == 2);
    OA_CHECK(kit::column_at("ab\tc", 4) == 3);
    OA_CHECK(kit::column_at("\xc3\xa9x", 1) == 2);
    OA_CHECK(kit::column_at("ab", 9) == 2);
}

/// Typing goes in at the caret, and what a field refuses the area refuses.
void typing_goes_in_at_the_caret() {
    kit::TextArea area = kit::text_area("ab\ncd");
    kit::area_place(area, {1, 1});
    OA_CHECK(kit::area_type(area, "x"));
    OA_CHECK(area.lines[1] == "cxd" && caret_at(area, 1, 2));
    OA_CHECK(!kit::area_type(area, "a\nb"));
    OA_CHECK(!kit::area_type(area, "\t"));
    OA_CHECK(area.lines[1] == "cxd");
    kit::area_tab(area);
    OA_CHECK(area.lines[1] == "cx  d" && caret_at(area, 1, 4));
    // A place past the text is held to it.
    kit::area_place(area, {9, 9});
    OA_CHECK(caret_at(area, 1, 5));
    kit::area_place(area, {0, 1});
    kit::TextArea wide = kit::text_area("\xc3\xa9");
    kit::area_place(wide, {0, 1});
    OA_CHECK(caret_at(wide, 0, 0));
}

/// Enter breaks a line and keeps its indent; Backspace and Delete join.
void lines_break_and_join() {
    kit::TextArea area = kit::text_area("  if x then y end");
    kit::area_place(area, {0, 12});
    kit::area_break(area);
    OA_CHECK(area.lines.size() == 2);
    OA_CHECK(area.lines[0] == "  if x then " && area.lines[1] == "  y end");
    OA_CHECK(caret_at(area, 1, 2));
    // At a line's start, Backspace joins the line to the one above.
    OA_CHECK(kit::area_edit(area, kit::Key::home, 0));
    OA_CHECK(kit::area_edit(area, kit::Key::backspace, 0));
    OA_CHECK(area.lines.size() == 1 && area.lines[0] == "  if x then   y end");
    OA_CHECK(caret_at(area, 0, 12));
    kit::area_place(area, {0, area.lines[0].size()});
    OA_CHECK(!kit::area_edit(area, kit::Key::delete_forward, 0));
    kit::area_break(area);
    OA_CHECK(area.lines.size() == 2 && area.lines[1] == "  ");
    kit::area_place(area, {0, area.lines[0].size()});
    OA_CHECK(kit::area_edit(area, kit::Key::delete_forward, 0));
    OA_CHECK(area.lines.size() == 1 && area.lines[0] == "  if x then   y end  ");
    // Inside a line the keys take whole characters, as a field's do.
    kit::TextArea accented = kit::text_area("a\xc3\xa9");
    kit::area_end(accented, true);
    OA_CHECK(kit::area_edit(accented, kit::Key::backspace, 0));
    OA_CHECK(accented.lines[0] == "a");
}

/// A paste breaks lines at its line breaks and refuses control characters.
void a_paste_breaks_lines() {
    kit::TextArea area = kit::text_area("ab");
    kit::area_place(area, {0, 1});
    OA_CHECK(kit::area_paste(area, "1\r\n2\n\t3"));
    OA_CHECK(area.lines.size() == 3);
    OA_CHECK(area.lines[0] == "a1" && area.lines[1] == "2" && area.lines[2] == "    3b");
    OA_CHECK(caret_at(area, 2, 5));
    OA_CHECK(!kit::area_paste(area, "bell\a"));
    OA_CHECK(!kit::area_paste(area, ""));
    OA_CHECK(area.lines.size() == 3);
}

/// The arrows cross line breaks; Up and Down keep the shown column.
void the_caret_moves_across_lines() {
    kit::TextArea area = kit::text_area("long line\nab\n\tlonger line");
    kit::area_place(area, {0, 6});
    OA_CHECK(kit::area_edit(area, kit::Key::down, 0));
    OA_CHECK(caret_at(area, 1, 2));
    OA_CHECK(kit::area_edit(area, kit::Key::down, 0));
    // Column 6 shown is byte 3 of "\tlonger line": the tab takes four.
    OA_CHECK(caret_at(area, 2, 3));
    OA_CHECK(!kit::area_edit(area, kit::Key::down, 0));
    OA_CHECK(kit::area_edit(area, kit::Key::page_up, 5));
    OA_CHECK(caret_at(area, 0, 6));
    kit::area_place(area, {1, 0});
    OA_CHECK(kit::area_edit(area, kit::Key::left, 0));
    OA_CHECK(caret_at(area, 0, 9));
    OA_CHECK(kit::area_edit(area, kit::Key::right, 0));
    OA_CHECK(caret_at(area, 1, 0));
    OA_CHECK(kit::area_edit(area, kit::Key::end, 0));
    OA_CHECK(caret_at(area, 1, 2));
    kit::area_end(area, true);
    OA_CHECK(caret_at(area, 2, 12));
    kit::area_end(area, false);
    OA_CHECK(caret_at(area, 0, 0));
    OA_CHECK(!kit::area_edit(area, kit::Key::left, 0));
}

/// The lines shown follow the caret.
void the_lines_shown_follow_the_caret() {
    kit::TextArea area = kit::text_area("0\n1\n2\n3\n4\n5\n6\n7\n8\n9");
    kit::area_place(area, {7, 0});
    kit::area_show(area, 3);
    OA_CHECK(area.top == 5);
    kit::area_place(area, {2, 0});
    kit::area_show(area, 3);
    OA_CHECK(area.top == 2);
    kit::area_show(area, 0);
    OA_CHECK(area.top == 2);
}

/// Words are found ignoring ASCII case, forward and back, round the ends.
void words_are_found_round_the_ends() {
    const kit::TextArea area = kit::text_area("Local unit\nlocal x\nprint(LOCAL)");
    std::optional<kit::AreaPlace> found = kit::area_find(area, "local", {0, 1}, true);
    OA_CHECK(found && found->line == 1 && found->column == 0);
    found = kit::area_find(area, "local", {1, 1}, true);
    OA_CHECK(found && found->line == 2 && found->column == 6);
    found = kit::area_find(area, "local", {2, 7}, true);
    OA_CHECK(found && found->line == 0 && found->column == 0);
    found = kit::area_find(area, "local", {1, 0}, false);
    OA_CHECK(found && found->line == 0 && found->column == 0);
    found = kit::area_find(area, "local", {0, 0}, false);
    OA_CHECK(found && found->line == 2 && found->column == 6);
    OA_CHECK(!kit::area_find(area, "absent", {0, 0}, true));
    OA_CHECK(!kit::area_find(area, "", {0, 0}, true));
    OA_CHECK(!kit::area_find(area, "unit\nlocal", {0, 0}, true));
}

} // namespace

int main() {
    a_text_reads_into_lines_and_back();
    tabs_show_to_the_next_stop();
    typing_goes_in_at_the_caret();
    lines_break_and_join();
    a_paste_breaks_lines();
    the_caret_moves_across_lines();
    the_lines_shown_follow_the_caret();
    words_are_found_round_the_ends();
    return oa::test::check_exit_status();
}
