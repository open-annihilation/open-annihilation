// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The parts installed panels share. The slider is the connection screen's,
// with its places and thirteen steps; multiplayer_test.cpp states the same
// thumb places on the installed screen.

#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace oa::kingdoms::ui::gui;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
using oa::kingdoms::oa_ref32;
using panel::ScrollBar;

constexpr int pressed = 1, raised = 2, disabled = 0;

/// A control of the panel.
Widget control(Kind kind, const char* name, int y, int height) {
    Widget w;
    w.kind = kind;
    w.name.text = name;
    w.x = 360;
    w.y = y;
    w.width = 16;
    w.height = height;
    w.state = raised;
    w.state_count = 3;
    return w;
}

/// A label, then the list's slider with its upper button raising the value, then another label.
Widget panel_with_slider() {
    Widget root;
    root.children.push_back(control(Kind::static_widget, "Title", 0, 20));
    root.children.push_back(control(Kind::slider, "slider", 124, 245));
    root.children.back().step = 1;
    root.children.push_back(control(Kind::scroll_button, "incbutton", 124, 23));
    root.children.push_back(control(Kind::scroll_button, "decbutton", 346, 23));
    root.children.push_back(control(Kind::scroll_button, "sbutton", 147, 22));
    root.children.push_back(control(Kind::static_widget, "Help", 400, 20));
    // One sound for each moment: refused, pressed, let go.
    for (std::size_t i = 2; i < 5; ++i)
        for (const auto* moment : {"-off.wav", ".wav", "-up.wav"})
            root.children[i].sounds.emplace_back().name.text = root.children[i].name.text + moment;
    return root;
}

void check_captions() {
    Widget w;
    w.state = 2;
    panel::caption(w, "Join");
    OA_CHECK(w.texts.size() == 3 && w.texts[2].text.text == "Join" && w.texts[2].text.length == 4);
    Widget odd;
    for (const int state : {-1, static_cast<int>(oa::formats::gui::limit::states)}) {
        odd.state = state;
        panel::caption(odd, "Join");
        OA_CHECK(odd.texts.empty());
    }
    panel::caption(w, "Leave", 1);
    OA_CHECK(w.texts[2].text.text == "Leave" && w.texts[2].alignment == 1);
    w.texts[2].kind = 2;
    panel::caption_existing(w, "Ready");
    OA_CHECK(w.texts[2].text.text == "Ready" && w.texts[2].text.length == 5);
    OA_CHECK(w.texts[2].kind == 2 && w.texts[2].alignment == 1);
    panel::caption_existing(w, "Go", 0);
    OA_CHECK(w.texts[2].text.text == "Go" && w.texts[2].alignment == 0);
    for (const int state : {-1, 3}) {
        w.state = state;
        panel::caption_existing(w, "Wait");
        OA_CHECK(
            w.texts.size() == 3 && w.texts[0].text.text.empty() && w.texts[2].text.text == "Go"
        );
    }
    odd.state = 0;
    panel::caption_existing(odd, "Wait");
    OA_CHECK(odd.texts.empty());
}

void check_order() {
    Widget inner = control(Kind::group_box, "Inner", 0, 9);
    inner.children.push_back(control(Kind::button, "Leaf", 0, 9));
    Widget outer = control(Kind::group_box, "Outer", 0, 9);
    outer.children.push_back(inner);
    outer.children.push_back(control(Kind::button, "Last", 0, 9));
    Widget root;
    OA_CHECK(panel::find_deep(outer, "Outer") == &outer);
    OA_CHECK(panel::find_deep(outer, "Leaf") == &outer.children[0].children[0]);
    OA_CHECK(panel::find_deep(outer, "Absent") == nullptr);
    Widget duplicate = outer;
    duplicate.children[1].name.text = "Leaf";
    OA_CHECK(panel::find_deep(duplicate, "Leaf") == &duplicate.children[0].children[0]);

    panel::append(root, outer);
    std::string names;
    for (const auto& w : root.children) {
        OA_CHECK(w.children.empty());
        names += w.name.text + " ";
    }
    OA_CHECK(names == "Outer Inner Leaf Last ");
    OA_CHECK(panel::find(root, "Leaf") == &root.children[2]);
    OA_CHECK(panel::find(root, "Absent") == nullptr);

    Widget nested;
    nested.children.push_back(outer);
    panel::flatten(nested);
    OA_CHECK(nested.children.size() == 4 && nested.children[2].name.text == "Leaf");
    panel::offset(nested, 3, -2);
    for (const auto& w : nested.children)
        OA_CHECK(w.x == 363 && w.y == -2);
}

/// A menu opens at the pointer or at the screen's edge, its lines are words
/// without pictures, and the line under the pointer is shaded.
void check_menu() {
    const std::vector<std::string> words{"View Profile", "Boot Member", "Not a line"};

    const struct {
        int32_t x, y, left, top;
    } places[] = {{100, 90, 100, 90}, {630, 470, 640 - 130, 480 - 40}};

    for (const auto& place : places) {
        Widget root;
        root.width = 130;
        root.height = 40;
        for (const char* name : {"1", "2"}) {
            Widget& line = root.children.emplace_back(control(Kind::button, name, 0, 20));
            line.x = 0;
            line.y = 20 * (name[0] - '1');
            line.width = 120;
            line.frames.resize(3);
        }
        panel::fill_menu(root, place.x, place.y, words);
        OA_CHECK(root.x == place.left && root.y == place.top);
        // The shade lies under the lines, and each line's words over it.
        OA_CHECK(root.children.size() == 5 && root.children[0].kind == Kind::framed_window);
        for (std::size_t line = 0; line < 2; ++line) {
            const Widget& pressed = root.children[1 + line];
            const Widget& shown = root.children[3 + line];
            OA_CHECK(pressed.frames.empty() && shown.kind == Kind::static_widget);
            OA_CHECK(shown.texts.front().text.text == words[line]);
            OA_CHECK(shown.x == place.left && shown.y == place.top + 20 * int32_t(line));
        }
        const Widget& shade = root.children[0];
        OA_CHECK(shade.height == 0);
        panel::point_at_line(root, "2");
        OA_CHECK(shade.y == place.top + 20 && shade.width == 120 && shade.height == 20);
        panel::point_at_line(root, "");
        OA_CHECK(shade.width == 0 && shade.height == 0);
    }
}

/// Keys edit at the caret, stop at the limit, and start at the end of a text set elsewhere.
void check_typing() {
    Widget entry = control(Kind::edit_box, "Name", 0, 20);
    panel::Caret caret;
    const auto typed = [&](std::initializer_list<int> keys) {
        for (const int key : keys)
            panel::type(entry, key, 5, caret);
        return std::string_view(entry.edit_text.text);
    };
    constexpr auto keys = toolkit_rules::keys();
    OA_CHECK(typed({'K', 'i', 'g'}) == "Kig" && entry.edit_text.length == 3);
    OA_CHECK(typed({keys.left, 'n'}) == "King");
    OA_CHECK(typed({keys.right, 's', 'x'}) == "Kings");
    OA_CHECK(typed({keys.backspace}) == "King");
    entry.edit_text = {7, "Taros 1"};
    OA_CHECK(typed({'x'}) == "Taros 1");
    OA_CHECK(typed({keys.backspace, keys.backspace, keys.backspace, 'a'}) == "Taroa");
}

/// One button of a group is down at a time; another group keeps its own.
void check_radio() {
    Widget root;
    for (const char* name : {"", "Novice", "Seasoned", "Expert", "", "Two", "Three"})
        root.children.push_back(control(*name ? Kind::radio_button : Kind::group_box, name, 0, 13));
    const auto states = [&] {
        std::string all;
        for (const auto& w : root.children)
            all += w.kind == Kind::radio_button ? char('0' + w.state) : ' ';
        return all;
    };
    panel::choose_radio(root, 2);
    OA_CHECK(states() == " 212 22");
    panel::choose_radio(root, 6);
    OA_CHECK(states() == " 212 21");
    panel::choose_radio(root, 3);
    panel::choose_radio(root, 3);
    OA_CHECK(states() == " 221 21");
    panel::choose_radio(root, "Novice");
    panel::choose_radio(root, "Absent");
    OA_CHECK(states() == " 122 21");
}

/// The last shown control that holds a point is the one under it.
void check_point() {
    Widget root;
    root.x = 300;
    root.width = 200;
    root.height = 300;
    root.enabled = 1;
    root.children.push_back(control(Kind::static_widget, "Upper", 100, 32));
    root.children.push_back(control(Kind::static_widget, "Lower", 132, 32));
    root.children.push_back(control(Kind::static_widget, "Hidden", 100, 32));
    for (std::size_t i = 0; i < 2; ++i)
        root.children[i].enabled = 1;
    const auto under = [&](int x, int y) {
        const Widget* w = panel::control_at(root, x, y);
        return w != nullptr ? w->name.text : std::string("none");
    };
    OA_CHECK(under(360, 100) == "Upper" && under(376, 131) == "Upper");
    // The far edge of one is the near edge of the next, which comes later.
    OA_CHECK(under(360, 132) == "Lower" && under(376, 164) == "Lower");
    OA_CHECK(under(359, 100) == "none" && under(377, 100) == "none" && under(360, 165) == "none");
    // Outside the panel, or in one out of sight, nothing is found.
    root.children[0].x = 290;
    OA_CHECK(under(299, 100) == "none" && under(300, 100) == "Upper");
    root.enabled = 0;
    OA_CHECK(under(300, 100) == "none");
}

/// A face goes to the control named, and only another one counts as a change.
void check_faces() {
    Widget root;
    for (const char* name : {"Okay", "Cancel"})
        root.children.push_back(control(Kind::button, name, 0, 13));
    root.children[0].state = root.children[1].state = 2;
    OA_CHECK(panel::set_face(root, "Okay", 0));
    OA_CHECK(root.children[0].state == 0 && root.children[1].state == 2);
    OA_CHECK(!panel::set_face(root, "Okay", 0) && !panel::set_face(root, "Absent", 1));
}

/// The Back button turns through its frames 3 to 21, one every 33 ms, while an
/// answer is awaited, and then shows the picture it was loaded with again.
void check_way_out() {
    constexpr int resting = 1, first = 3, last = 21, frame_ms = 33;
    Widget root;
    root.children.push_back(control(Kind::button, "Back", 0, 57));
    root.children[0].frames.resize(3);
    int& picture = root.children[0].frames[raised].frame;
    picture = resting;
    panel::WayOut way_out;
    way_out.opened(root);
    OA_CHECK(!way_out.show(root, false, 0) && picture == resting);
    for (int frame = first; frame <= last; ++frame) {
        const auto clock = static_cast<unsigned>((frame - first) * frame_ms);
        OA_CHECK(way_out.show(root, true, clock) && picture == frame);
        OA_CHECK(!way_out.show(root, true, clock + frame_ms - 1));
    }
    OA_CHECK(way_out.show(root, true, (last - first + 1) * frame_ms) && picture == first);
    OA_CHECK(way_out.show(root, false, 700) && picture == resting);

    // A panel without the button, or without its picture, is left alone.
    root.children[0].frames.clear();
    way_out.opened(root);
    OA_CHECK(!way_out.show(root, true, 0));
    Widget other = panel_with_slider();
    OA_CHECK(!way_out.show(other, true, 0));
}

/// The strip starts with the first picture, keeps it for two turns, and then
/// goes round the first four.
void check_ad_banner() {
    constexpr unsigned turn_ms = 30'000, began = 5'000;
    Widget root;
    root.children.push_back(control(Kind::static_widget, "AdBanner", 0, 26));
    panel::AdBanner banner;
    OA_CHECK(!banner.show(root, 0, began) && root.children[0].frames.empty());
    const auto shown = [&] {
        const auto& strip = root.children[0];
        return strip.frames.at(static_cast<std::size_t>(strip.state));
    };
    OA_CHECK(banner.show(root, 4, began));
    OA_CHECK(shown().gaf.text == "png banners/BYAdBanners.tsf");
    OA_CHECK(shown().sequence.text == "BYAdBanners" && shown().frame == 0);
    const int pictures[] = {0, 0, 1, 2, 3, 0, 1};
    for (unsigned turn = 1; turn < std::size(pictures); ++turn) {
        const bool changes = pictures[turn] != pictures[turn - 1];
        OA_CHECK(!banner.show(root, 4, began + turn * turn_ms - 1));
        OA_CHECK(banner.show(root, 4, began + turn * turn_ms) == changes);
        OA_CHECK(shown().frame == pictures[turn]);
    }
    // Another console shows the picture whose turn it is.
    Widget next;
    next.children.push_back(control(Kind::static_widget, "AdBanner", 0, 26));
    OA_CHECK(banner.show(next, 4, began + 3 * turn_ms));
    OA_CHECK(next.children[0].frames.at(raised).frame == 2);
    Widget other = panel_with_slider();
    OA_CHECK(!banner.show(other, 4, began));
}

/// A tick's words stand beside it, and a press on the tick still finds the tick.
void check_tick_label() {
    Widget root;
    Widget tick = control(Kind::check_box, "DontShow", 171, 171);
    tick.width = 215;
    tick.height = 20;
    tick.font.name.text = "lombardic (cd).gaf";
    root.children.push_back(tick);
    panel::label_tick(root, tick, "Words", "Don't show me this again.");
    const Widget& words = root.children.at(1);
    OA_CHECK(words.kind == Kind::static_widget && words.name.text == "Words");
    OA_CHECK(words.x == tick.x + 19 && words.y == 171 && words.width == 215 && words.height == 20);
    OA_CHECK(words.font.name.text == "lombardic (cd).gaf");
    OA_CHECK(words.texts.at(0).text.text == "Don't show me this again.");
    OA_CHECK(words.texts.at(0).alignment == 1);
}

/// A row's logo is its side's, in the player's colour. Without a colour it is the first.
void check_logo() {
    Widget cell = control(Kind::stage_button, "PlayerColor", 290, 61);
    const int states[][2] = {{0, 2}, {9, 11}, {10, 2}, {255, 2}};
    for (const auto& [colour, state] : states) {
        panel::show_logo(cell, "tar", colour);
        const auto& frame = cell.frames.at(static_cast<std::size_t>(state));
        OA_CHECK(cell.state == state && frame.frame == state);
        OA_CHECK(frame.gaf.text == "teamlogos.gaf" && frame.sequence.text == "tarteam");
    }
}

/// Reference 0 names nothing, a text has a byte before it and a zero after it, and every byte
/// can be used.
void check_records() {
    panel::Records records;
    OA_CHECK(records.text("ab") == 2);
    OA_CHECK(std::memcmp(panel::Records::at(&records, 1), "\0ab\0", 4) == 0);
    OA_CHECK(panel::Records::allocate(&records, 1) == 5);
    const auto rest = static_cast<uint32_t>(records.bytes.size()) - 6;
    OA_CHECK(panel::Records::allocate(&records, rest) == 6);
}

void check_slider_lookup() {
    Widget root = panel_with_slider();
    for (std::size_t i = 1; i < 5; ++i) {
        const auto items = panel::slider_at(root, i);
        OA_CHECK(items.size() == 4 && items.data() == &root.children[1]);
    }
    OA_CHECK(panel::slider_at(root, 0).empty());
    OA_CHECK(panel::slider_at(root, 5).empty());
    // A slider without all its parts is none.
    root.children.resize(4);
    OA_CHECK(panel::slider_at(root, 1).empty());
    root.children.resize(1);
    OA_CHECK(panel::slider_at(root, 0).empty());
}

void check_placing() {
    Widget root = panel_with_slider();
    const Widget& track = root.children[1];
    const Widget& thumb = root.children[4];
    const auto place = [&](int maximum, int position, bool enabled) {
        panel::place_slider(root, maximum, position, "slider", enabled);
    };
    const int places[][2] = {{0, 147}, {1, 160}, {2, 174}, {6, 228}, {13, 324}};
    for (const auto& [position, y] : places) {
        place(13, position, true);
        OA_CHECK(track.value == 13 - position && thumb.y == y);
        for (std::size_t i = 1; i < 5; ++i)
            OA_CHECK(root.children[i].state == raised);
    }
    place(13, 6, false);
    OA_CHECK(track.state == disabled && thumb.y == 228);
    place(0, 0, true);
    OA_CHECK(track.state == disabled && track.value == 0 && thumb.y == 147);
    OA_CHECK(root.children[0].y == 0 && root.children[5].y == 400);
}

/// The slider under a held pointer.
struct Held {
    Widget root = panel_with_slider();
    std::vector<std::string> sounds{};
    ScrollBar bar;

    Held() : bar((panel::place_slider(root, 13, 0, "slider", true), panel::slider_at(root, 1))) {
        bar.sound_context = this;
        bar.sound = [](void* context, std::string_view name) {
            static_cast<Held*>(context)->sounds.emplace_back(name);
        };
    }

    /// The first row the list would show.
    [[nodiscard]] int row() const { return bar.slider.maximum - bar.slider.value; }

    [[nodiscard]] int state(std::size_t part) {
        bar.display();
        return root.children[part + 1].state;
    }
};

/// The track pages towards the pointer, waits, and pages on while the pointer is on it.
void check_track() {
    Held held;
    held.bar.press(0, 367, 280);
    OA_CHECK(held.state(0) == pressed && held.row() == 1);
    OA_CHECK(held.root.children[4].y == 160);
    for (int i = 0; i < 31; ++i)
        held.bar.pulse();
    OA_CHECK(held.row() == 1);
    // Beside it, then under it.
    for (const auto& [x, y] : {std::pair{100, 280}, std::pair{367, 400}}) {
        held.bar.move(x, y);
        OA_CHECK(held.state(0) == raised);
        held.bar.pulse();
        OA_CHECK(held.row() == 1);
    }
    held.bar.move(367, 280);
    OA_CHECK(held.state(0) == pressed);
    held.bar.pulse();
    OA_CHECK(held.row() == 2 && held.state(0) == pressed);
    held.bar.release();
    OA_CHECK(held.root.children[1].state == raised);
    held.bar.pulse();
    OA_CHECK(held.row() == 2);
    OA_CHECK(held.sounds.empty());
}

/// A button steps at once with its sound, waits, and steps on while the pointer is on it.
void check_button() {
    Held held;
    held.bar.press(2, 367, 356);
    OA_CHECK(held.row() == 1 && held.state(2) == pressed && held.state(0) == raised);
    OA_CHECK(held.sounds == std::vector<std::string>({"decbutton.wav", "decbutton-up.wav"}));
    for (int i = 0; i < 30; ++i)
        held.bar.pulse();
    OA_CHECK(held.row() == 1);
    held.bar.pulse();
    OA_CHECK(held.row() == 2);
    held.bar.move(100, 356);
    OA_CHECK(held.state(2) == raised);
    held.bar.pulse();
    OA_CHECK(held.row() == 2);
    held.bar.move(367, 356);
    OA_CHECK(held.state(2) == pressed);
    held.bar.release();
    OA_CHECK(held.root.children[3].state == raised && held.row() == 2);
}

/// The thumb follows the pointer.
void check_thumb() {
    Held held;
    held.bar.press(3, 367, 158);
    OA_CHECK(held.state(3) == pressed);
    const int places[][2] = {{171, 0}, {172, 1}, {247, 6}, {335, 13}, {422, 13}, {90, 0}};
    for (const auto& [y, row] : places) {
        held.bar.move(100, y);
        OA_CHECK(held.row() == row);
    }
    held.bar.release();
    OA_CHECK(held.root.children[4].state == raised);
    held.bar.move(100, 335);
    OA_CHECK(held.row() == 0);
}

// Reference cases, generated: set yksszgnxnq, 6 cases. Do not edit by hand.
enum CrestArrowBuffer : int8_t {
    crest_arrow_slider,
    crest_arrow_notice,
    crest_arrow_decrement,
    crest_arrow_increment,
    crest_arrow_dialogue
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CrestArrowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CrestArrowCase {
    CrestArrowRef track{};
    CrestArrowRef event{};
    int32_t slider_state{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    CrestArrowRef notice_button{};
    /// Index into crest_arrow_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CrestArrowCase crest_arrow_cases[] = {
    {{crest_arrow_slider, 0}, {crest_arrow_notice, 0}, 2, 14, 0, {crest_arrow_decrement, 0}, 0, 2},
    {{crest_arrow_slider, 0}, {crest_arrow_notice, 0}, 2, 14, 14, {crest_arrow_increment, 0}, 2, 2},
    {{crest_arrow_slider, 0}, {crest_arrow_notice, 0}, 2, 14, 14, {crest_arrow_decrement, 0}, 4, 2},
    {{crest_arrow_slider, 0}, {crest_arrow_notice, 0}, 2, 14, 0, {crest_arrow_increment, 0}, 6, 2},
    {{crest_arrow_slider, 0}, {crest_arrow_notice, 0}, 0, 14, 0, {crest_arrow_decrement, 0}, 8, 0},
    {{crest_arrow_slider, 0}, {crest_arrow_notice, 0}, 0, 14, 14, {crest_arrow_increment, 0}, 8, 0},
};

enum CrestArrowCalled : uint8_t { crest_arrow_calls_set_value, crest_arrow_calls_slid };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CrestArrowCall {
    CrestArrowCalled called{};
    uint8_t argument_count{};
    CrestArrowRef arguments[2]{};
    CrestArrowRef result{};
};

inline constexpr CrestArrowCall crest_arrow_calls[] = {
    {crest_arrow_calls_set_value, 2, {{crest_arrow_slider, 0}, {-1, 14}}, {-1, 0}},
    {crest_arrow_calls_slid, 2, {{crest_arrow_dialogue, 0}, {crest_arrow_notice, 0}}, {-1, 0}},
    {crest_arrow_calls_set_value, 2, {{crest_arrow_slider, 0}, {-1, 0}}, {-1, 0}},
    {crest_arrow_calls_slid, 2, {{crest_arrow_dialogue, 0}, {crest_arrow_notice, 0}}, {-1, 0}},
    {crest_arrow_calls_set_value, 2, {{crest_arrow_slider, 0}, {-1, 13}}, {-1, 0}},
    {crest_arrow_calls_slid, 2, {{crest_arrow_dialogue, 0}, {crest_arrow_notice, 0}}, {-1, 0}},
    {crest_arrow_calls_set_value, 2, {{crest_arrow_slider, 0}, {-1, 1}}, {-1, 0}},
    {crest_arrow_calls_slid, 2, {{crest_arrow_dialogue, 0}, {crest_arrow_notice, 0}}, {-1, 0}},
};
// End of reference cases yksszgnxnq.

/// A step changes the value before the parent hears about it. A locked slider stays grey.
void check_crest_arrows() {
    struct ObservedBar final : ScrollBar {
        using ScrollBar::ScrollBar;
        oa_ref32 parent = form.button("Panel");
        std::vector<int> reported{};

        /// Records what the panel saw for each step.
        void notify(oa_ref32 window, const WindowNotify& note) override {
            if (window != parent)
                return ScrollBar::notify(window, note);
            OA_CHECK(note.source == bar && note.code == rules.activated);
            reported.push_back(int(slider.value));
        }
    };

    for (const auto& c : crest_arrow_cases) {
        Widget root = panel_with_slider();
        const bool increment = c.notice_button.buffer == crest_arrow_increment;
        panel::place_slider(
            root,
            c.slider_maximum,
            c.slider_maximum - c.slider_value,
            "slider",
            c.slider_state != disabled
        );
        ObservedBar held(panel::slider_at(root, 1));
        held.slider.window.parent = held.parent;
        held.press(increment ? 1 : 2, 367, increment ? 134 : 356, true);
        held.release();
        const auto& track = held.widgets.front();
        if (c.call_count == 0) {
            OA_CHECK(held.reported.empty() && track.value == c.slider_value);
            for (const auto& part : held.widgets)
                OA_CHECK(part.state == disabled);
        } else {
            const auto calls = std::span(crest_arrow_calls).subspan(c.first_call, c.call_count);
            const int value = static_cast<int>(calls.front().arguments[1].offset);
            OA_CHECK(track.value == value);
            OA_CHECK(held.reported == std::vector<int>{value});
        }
    }
}

/// Only arrows can cross an end, including when a held arrow reaches it on the first step.
void check_slider_ends() {
    for (bool wrap : {false, true}) {
        for (bool up : {false, true}) {
            const int end = up ? 13 : 0;
            const int other = up ? 0 : 13;
            const int y = up ? 134 : 356;
            Held held;
            auto& bar = held.bar;
            bar.press(3, 367, 158, wrap);
            bar.move(367, up ? 422 : 90);
            OA_CHECK(bar.slider.value == other);
            bar.move(367, up ? 90 : 422);
            bar.release();
            OA_CHECK(bar.widgets.front().value == end);
            for (int rows : {-1, 1}) {
                OA_CHECK(!panel::wheel(held.root, 367, y, rows));
                OA_CHECK(bar.widgets.front().value == end);
            }
            bar.press(up ? 1 : 2, 367, y, wrap);
            bar.release();
            OA_CHECK(bar.widgets.front().value == (wrap ? other : end));

            // One step short of the end, then hold through the repeat delay.
            const int near_end = up ? 12 : 1;
            panel::place_slider(held.root, 13, 13 - near_end);
            ScrollBar repeat(panel::slider_at(held.root, 1));
            repeat.press(up ? 1 : 2, 367, y, wrap);
            OA_CHECK(repeat.slider.value == end);
            for (int i = 0; i < 30; ++i)
                repeat.pulse();
            OA_CHECK(repeat.slider.value == end);
            repeat.pulse();
            repeat.release();
            OA_CHECK(repeat.widgets.front().value == (wrap ? other : end));
        }
    }
}

/// The installed game type list: three 20-pixel rows fit in its 65 pixels.
Widget panel_with_list() {
    Widget root = panel_with_slider();
    Widget list = control(Kind::list_box, "GameType", 257, 65);
    list.x = 131;
    list.width = 204;
    root.children.insert(root.children.begin() + 1, list);
    return root;
}

/// What a list shows: its first row, its selection and the shown cells' words.
std::string shown(const Widget& list) {
    std::string all = std::to_string(list.first_row) + "/" + std::to_string(list.selection);
    for (const auto& cell : list.children)
        if (cell.enabled)
            all += " " + cell.texts[0].text.text + "@" + std::to_string(cell.y - list.y);
    return all;
}

/// A cell with words.
Widget cell(const char* words, int height) {
    Widget w = control(Kind::static_widget, "", 0, height);
    w.state = 0;
    panel::caption(w, words);
    return w;
}

void check_list() {
    Widget root = panel_with_list();
    Widget& list = root.children[1];
    const auto change = [&](auto&& act, std::size_t more = 0, int limit = 500) {
        panel::RowList rows(root, 1, more, limit);
        act(rows);
        rows.display();
        return shown(list);
    };
    // Lines added follow the newest one; rows added leave the view alone.
    OA_CHECK(
        change(
            [](auto& rows) {
                Widget line;
                for (const char* words : {"a", "b", "c", "d", "e"})
                    rows.add_line(line, words);
            },
            5
        ) == "2/4 c@0 d@20 e@40"
    );
    OA_CHECK(list.item_count == 5 && list.children[4].width == 204 && list.children[4].x == 131);
    OA_CHECK(root.children[2].state == raised && root.children[2].maximum == 2);
    OA_CHECK(change([](auto& rows) { rows.insert({cell("f", 20)}); }, 1) == "2/4 c@0 d@20 e@40");

    // The wheel over the list moves its first row and stops at either end.
    OA_CHECK(panel::wheel(root, 140, 260, -4) && list.first_row == 0);
    OA_CHECK(panel::wheel(root, 140, 260, 4) && list.first_row == 3);

    // Keys and clicks move the selection and bring it into view.
    constexpr auto keys = toolkit_rules::keys();
    OA_CHECK(change([&](auto& rows) { rows.key(keys.home); }) == "0/0 a@0 b@20 c@40");
    OA_CHECK(change([&](auto& rows) { rows.key(keys.down); }) == "0/1 a@0 b@20 c@40");
    OA_CHECK(change([&](auto& rows) { rows.key(keys.end); }) == "3/5 d@0 e@20 f@40");
    OA_CHECK(change([&](auto& rows) {
                 OA_CHECK(rows.row_at(140, 257 + 25) == 4 && rows.row_at(100, 257 + 25) == -1);
                 OA_CHECK(rows.row_at(367, 280) == -1);
                 rows.click(4);
             }) == "3/4 d@0 e@20 f@40");
    OA_CHECK(change([](auto& rows) { rows.show_from(1); }) == "1/4 b@0 c@20 d@40");

    OA_CHECK(change([&](auto& rows) { rows.key(keys.page_up); }) == "1/1 b@0 c@20 d@40");
    OA_CHECK(change([&](auto& rows) { rows.key(keys.page_down); }) == "3/4 d@0 e@20 f@40");
    OA_CHECK(change([](auto& rows) { rows.show_from(1); }) == "1/4 b@0 c@20 d@40");

    // The slider's button moves the rows while it is held.
    {
        panel::RowList rows(root, 1);
        rows.press(1, 367, 130);
        rows.display();
        OA_CHECK(rows.moves_rows() && shown(list) == "0/4 a@0 b@20 c@40");
        rows.release();
    }

    // A full list drops its oldest row.
    OA_CHECK(change([](auto& rows) { rows.insert({cell("g", 20)}); }, 1, 6) == "0/4 b@0 c@20 d@40");
    OA_CHECK(list.item_count == 6 && list.children.size() == 6);

    // A row may have two cells, which move together.
    OA_CHECK(
        change(
            [](auto& rows) {
                rows.clear();
                rows.insert({cell("Hall", 17), cell("3", 17)});
                rows.insert({cell("Inn", 17), cell("0", 17)});
            },
            2
        ) == "0/0 Hall@0 3@0 Inn@17 0@17"
    );
    OA_CHECK(root.children[2].state == disabled);
    OA_CHECK(change([](auto& rows) { rows.click(1); }) == "0/1 Hall@0 3@0 Inn@17 0@17");

    // A cell below the top of its row keeps its distance.
    OA_CHECK(
        change(
            [&](auto& rows) {
                rows.clear();
                for (const char* words : {"a", "b", "c", "d"}) {
                    Widget picture = cell("*", 12);
                    picture.y += 3;
                    rows.insert({cell(words, 20), picture});
                }
                rows.show_from(1);
            },
            2
        ) == "1/0 b@0 *@3 c@20 *@23 d@40 *@43"
    );

    // A row is found where it was put before the list is next read.
    OA_CHECK(
        change(
            [](auto& rows) {
                rows.clear();
                rows.insert({cell("a", 20)});
                rows.show_from(0);
                OA_CHECK(rows.row_at(140, 257 + 5) == 0);
            },
            1
        ) == "0/0 a@0"
    );

    // Rows that all fit leave the slider idle, also when the end is asked for.
    OA_CHECK(
        change(
            [](auto& rows) {
                rows.clear();
                rows.insert({cell("a", 20)});
                rows.insert({cell("b", 20)});
                rows.show_from(2);
            },
            2
        ) == "0/0 a@0 b@20"
    );
    OA_CHECK(root.children[2].state == disabled);
    OA_CHECK(change([](auto& rows) { rows.clear(); }) == "0/0" && list.children.empty());

    // A row as tall as the list is shown alone, the last one too.
    OA_CHECK(
        change(
            [](auto& rows) {
                for (const char* words : {"a", "b", "c"})
                    rows.insert({cell(words, 60)});
                rows.show_from(3);
            },
            3
        ) == "2/0 c@0"
    );

    // One row is in view wherever the list is asked to start.
    OA_CHECK(
        change(
            [](auto& rows) {
                rows.clear();
                rows.insert({cell("a", 20)});
                rows.show_from(1);
            },
            1
        ) == "0/0 a@0"
    );

    // An empty list stays at its start.
    {
        panel::RowList rows(root, 1);
        rows.clear();
        rows.show_from(1);
        rows.display();
    }
    OA_CHECK(root.children[1].first_row == 0 && root.children[1].children.empty());

    // A list keeps 500 rows.
    constexpr std::size_t many = 501;
    change(
        [](auto& rows) {
            rows.clear();
            for (std::size_t i = 0; i < many; ++i)
                rows.insert({cell("x", 20)});
        },
        many
    );
    OA_CHECK(list.item_count == 500 && list.children.size() == 500);
}

/// Every face gets its words and keeps its place, inner controls included.
void check_words() {
    Widget root;
    root.children.push_back(control(Kind::group_box, "Row", 0, 40));
    auto& row = root.children.front();
    row.children.push_back(control(Kind::static_widget, "Label", 4, 20));
    auto& label = row.children.front();
    label.texts.resize(3);
    label.texts[1].text.text = "Kills";
    label.texts[1].alignment = 2;
    label.texts[2].text.text = "Ada";
    panel::word_captions(root, [](const char* id) {
        return std::strcmp(id, "Kills") == 0 ? "Treffer" : id;
    });
    const auto& worded = root.children.front().children.front();
    OA_CHECK(worded.texts[0].text.text.empty());
    OA_CHECK(worded.texts[1].text.text == "Treffer" && worded.texts[1].text.length == 7);
    OA_CHECK(worded.texts[1].alignment == 2);
    OA_CHECK(worded.texts[2].text.text == "Ada");
}

/// The last control under the point speaks. One that is off or has no help is passed over.
void check_help() {
    std::vector<Widget> controls{
        control(Kind::button, "Under", 100, 20),
        control(Kind::button, "Over", 110, 20),
        control(Kind::static_widget, "Silent", 100, 40),
        control(Kind::button, "Off", 100, 40)
    };
    for (auto& w : controls)
        w.enabled = 1;
    controls[0].help.text.text = "first";
    controls[1].help.text.text = "second";
    controls[3].help.text.text = "never";
    controls[3].enabled = 0;
    OA_CHECK(panel::help_at(controls, 360, 100) == "first");
    OA_CHECK(panel::help_at(controls, 375, 110) == "second");
    OA_CHECK(panel::help_at(controls, 376, 110).empty());
    OA_CHECK(panel::help_at(controls, 360, 99).empty());
    OA_CHECK(panel::help_at(controls, 360, 130).empty());
}

} // namespace

/// A line gives up the letters at its end until some room is left.
void check_shortened_line() {
    auto edit = control(Kind::single_edit, "Name", 0, 20);
    edit.width = 50;
    edit.inset = 5;
    const panel::TextMeasure ten = [](const Widget&, const std::string& text) {
        return static_cast<int32_t>(text.size()) * 10;
    };
    OA_CHECK(panel::line_room(edit, "abc", ten) == 10);
    OA_CHECK(panel::shortened_line(edit, "abc", ten) == "abc");
    // Four letters fill the forty pixels between the insets, which leaves none.
    OA_CHECK(panel::shortened_line(edit, "abcd", ten) == "abc");
    OA_CHECK(panel::shortened_line(edit, "abcdefgh", ten) == "abc");
    OA_CHECK(panel::shortened_line(edit, "", ten).empty());
    OA_CHECK(panel::shortened_line(edit, "abcdefgh", {}) == "abcdefgh");
    // A letter of two bytes goes whole.
    OA_CHECK(panel::shortened_line(edit, "ab\xc3\xa9", ten) == "ab");
}

int main() {
    check_captions();
    check_words();
    check_help();
    check_order();
    check_menu();
    check_typing();
    check_radio();
    check_point();
    check_faces();
    check_way_out();
    check_ad_banner();
    check_tick_label();
    check_logo();
    check_records();
    check_slider_lookup();
    check_placing();
    check_track();
    check_button();
    check_thumb();
    check_crest_arrows();
    check_slider_ends();
    check_list();
    check_shortened_line();
    return oa::test::check_exit_status();
}
