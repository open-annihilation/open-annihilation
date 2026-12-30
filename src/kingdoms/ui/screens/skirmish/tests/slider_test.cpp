// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Horizontal unit limit and vertical list scrolling.
#include "../src/slider.hpp"
#include "../src/window_store.hpp"

#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>

namespace {

using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
using oa::kingdoms::KingdomsListBox;
using oa::kingdoms::KingdomsSlider;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::ui::screens_skirmish::Slider;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/screens/skirmish/tests/cases/slider_test.txt"
};

enum BarPositionBuffer : int8_t {
    bar_position_box,
    bar_position_list,
    bar_position_thumb,
    bar_position_inc,
    bar_position_dec,
    bar_position_names,
    bar_position_msg
};

struct BarPositionCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t value{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    /// Index into bar_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bar_position_cases = reference_file.cases<BarPositionCase, 8>("bar_position");
inline const auto& bar_position_changes = reference_file.changes<17>("bar_position");

enum BarPageBuffer : int8_t {
    bar_page_box,
    bar_page_list,
    bar_page_thumb,
    bar_page_inc,
    bar_page_dec,
    bar_page_names,
    bar_page_msg
};

struct BarPageCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    uint8_t result{};
    /// Index into bar_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bar_page_cases = reference_file.cases<BarPageCase, 18>("bar_page");
inline const auto& bar_page_changes = reference_file.changes<92>("bar_page");

enum BarArrowBuffer : int8_t {
    bar_arrow_box,
    bar_arrow_list,
    bar_arrow_thumb,
    bar_arrow_inc,
    bar_arrow_dec,
    bar_arrow_names,
    bar_arrow_msg,
    bar_arrow_note
};

struct BarArrowCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    int32_t note_code{};
    oa::test::Ref note_source{};
    /// Index into bar_arrow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bar_arrow_cases = reference_file.cases<BarArrowCase, 10>("bar_arrow");
inline const auto& bar_arrow_changes = reference_file.changes<23>("bar_arrow");

enum BarDragBuffer : int8_t {
    bar_drag_box,
    bar_drag_list,
    bar_drag_thumb,
    bar_drag_inc,
    bar_drag_dec,
    bar_drag_names,
    bar_drag_msg,
    bar_drag_desk
};

struct BarDragCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into bar_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bar_drag_cases = reference_file.cases<BarDragCase, 12>("bar_drag");
inline const auto& bar_drag_changes = reference_file.changes<40>("bar_drag");

enum BarTrackBuffer : int8_t {
    bar_track_box,
    bar_track_list,
    bar_track_thumb,
    bar_track_inc,
    bar_track_dec,
    bar_track_names,
    bar_track_msg,
    bar_track_desk
};

struct BarTrackCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t box_press[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into bar_track_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bar_track_cases = reference_file.cases<BarTrackCase, 6>("bar_track");
inline const auto& bar_track_changes = reference_file.changes<9>("bar_track");

enum BarUpBuffer : int8_t {
    bar_up_box,
    bar_up_list,
    bar_up_thumb,
    bar_up_inc,
    bar_up_dec,
    bar_up_names,
    bar_up_msg,
    bar_up_desk
};

struct BarUpCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into bar_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bar_up_cases = reference_file.cases<BarUpCase, 1>("bar_up");
inline const auto& bar_up_changes = reference_file.changes<3>("bar_up");

enum BarLiftBuffer : int8_t {
    bar_lift_box,
    bar_lift_list,
    bar_lift_thumb,
    bar_lift_inc,
    bar_lift_dec,
    bar_lift_names,
    bar_lift_msg,
    bar_lift_desk
};

struct BarLiftCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into bar_lift_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bar_lift_cases = reference_file.cases<BarLiftCase, 1>("bar_lift");
inline const auto& bar_lift_changes = reference_file.changes<4>("bar_lift");

enum BarKeyBuffer : int8_t {
    bar_key_box,
    bar_key_list,
    bar_key_thumb,
    bar_key_inc,
    bar_key_dec,
    bar_key_names,
    bar_key_msg
};

struct BarKeyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    uint8_t result{};
    /// Index into bar_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bar_key_cases = reference_file.cases<BarKeyCase, 6>("bar_key");
inline const auto& bar_key_changes = reference_file.changes<12>("bar_key");

enum BarLayoutBuffer : int8_t {
    bar_layout_box,
    bar_layout_list,
    bar_layout_thumb,
    bar_layout_inc,
    bar_layout_dec,
    bar_layout_names,
    bar_layout_msg,
    bar_layout_owner,
    bar_layout_rows,
    bar_layout_first,
    bar_layout_second,
    bar_layout_third,
    bar_layout_fourth,
    bar_layout_fifth,
    bar_layout_sixth,
    bar_layout_seventh,
    bar_layout_eighth
};

struct BarLayoutCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    int32_t owner_height{};
    int32_t owner_items{};
    int32_t owner_width{};
    int32_t owner_left{};
    int32_t owner_top{};
    int32_t owner_start{};
    int32_t owner_last{};
    uint8_t owner_bottom{};
    uint8_t owner_shown{};
    uint8_t owner_hide_bar{};
    uint8_t first_shown{};
    int32_t first_height{};
    int32_t first_top{};
    int32_t first_left{};
    uint8_t second_shown{};
    int32_t second_height{};
    int32_t second_top{};
    int32_t second_left{};
    uint8_t third_shown{};
    int32_t third_height{};
    int32_t third_top{};
    int32_t third_left{};
    uint8_t fourth_shown{};
    int32_t fourth_height{};
    int32_t fourth_top{};
    int32_t fourth_left{};
    uint8_t fifth_shown{};
    int32_t fifth_height{};
    int32_t fifth_top{};
    int32_t fifth_left{};
    uint8_t sixth_shown{};
    int32_t sixth_height{};
    int32_t sixth_top{};
    int32_t sixth_left{};
    uint8_t seventh_shown{};
    int32_t seventh_height{};
    int32_t seventh_top{};
    int32_t seventh_left{};
    uint8_t eighth_shown{};
    int32_t eighth_height{};
    int32_t eighth_top{};
    int32_t eighth_left{};
    /// Index into bar_layout_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bar_layout_cases = reference_file.cases<BarLayoutCase, 18>("bar_layout");
inline const auto& bar_layout_changes = reference_file.changes<336>("bar_layout");

enum DialogShiftBuffer : int8_t {
    dialog_shift_box,
    dialog_shift_list,
    dialog_shift_thumb,
    dialog_shift_inc,
    dialog_shift_dec,
    dialog_shift_owner
};

struct DialogShiftCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t dx{};
    int32_t dy{};
    int32_t box_bounds[4]{};
    int32_t thumb_bounds[4]{};
    int32_t inc_bounds[4]{};
    int32_t dec_bounds[4]{};
    int32_t owner_height{};
    int32_t owner_width{};
    int32_t owner_left{};
    int32_t owner_top{};
    /// Index into dialog_shift_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& dialog_shift_cases = reference_file.cases<DialogShiftCase, 2>("dialog_shift");
inline const auto& dialog_shift_changes = reference_file.changes<8>("dialog_shift");

Widget button(const char* name, const int32_t* bounds, const int32_t* face) {
    Widget child{};
    child.name.text = name;
    child.kind = Kind::scroll_button;
    child.x = bounds[0];
    child.y = bounds[1];
    child.width = bounds[2];
    child.height = bounds[3];
    child.enabled = 1;
    child.state = face[0];
    child.state_count = face[1];
    return child;
}

/// A list and its slider can have different installed heights. Moving the
/// parent moves every button by the displacement the track actually took.
void replay_shift(const DialogShiftCase& c) {
    Widget list{};
    list.x = c.owner_left;
    list.y = c.owner_top;
    list.width = c.owner_width;
    list.height = c.owner_height;
    std::array<KingdomsWindow, 4> expected{};
    const auto make = [&](int8_t id, const int32_t* bounds) {
        auto& window = expected[id == dialog_shift_box ? 0 : id - dialog_shift_thumb + 1];
        Widget item{};
        item.x = window.left = bounds[0];
        item.y = window.top = bounds[1];
        item.width = window.width = bounds[2];
        item.height = window.height = bounds[3];
        return item;
    };
    auto& slider = list.children.emplace_back(make(dialog_shift_box, c.box_bounds));
    slider.children.push_back(make(dialog_shift_thumb, c.thumb_bounds));
    slider.children.push_back(make(dialog_shift_inc, c.inc_bounds));
    slider.children.push_back(make(dialog_shift_dec, c.dec_bounds));
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = dialog_shift_changes[i];
        const auto id = change.buffer;
        auto& window = expected[id == dialog_shift_box ? 0 : id - dialog_shift_thumb + 1];
        reinterpret_cast<uint8_t*>(&window)[change.offset] = change.value;
    }
    oa::kingdoms::ui::screens_skirmish::move_children(list, c.dx, c.dy);
    for (size_t i = 0; i < expected.size(); ++i) {
        const auto& item = i == 0 ? slider : slider.children[i - 1];
        OA_CHECK(item.x == expected[i].left);
        OA_CHECK(item.y == expected[i].top);
        OA_CHECK(item.width == expected[i].width);
        OA_CHECK(item.height == expected[i].height);
    }
}

/// The list includes slots outside the active range. Neither their geometry
/// nor their shown flags should change when the active rows are laid out.
void replay_layout(Slider& slider, const BarLayoutCase& c) {
    KingdomsListBox list{};
    list.window.left = c.owner_left;
    list.window.top = c.owner_top;
    list.window.width = c.owner_width;
    list.window.height = c.owner_height;
    list.window.enabled = c.owner_shown;
    list.item_count = c.owner_items;
    list.first_visible = c.owner_start;
    list.last_visible = c.owner_last;
    list.rows_at_bottom = c.owner_bottom;
    list.hide_slider_only = c.owner_hide_bar;
    const auto row = [&](int32_t x, int32_t y, int32_t height, uint8_t shown) {
        KingdomsWindow item{};
        item.parent = oa::kingdoms::ui::screens_skirmish::window_reference(list, &list.window);
        item.left = x;
        item.top = y;
        item.height = height;
        item.enabled = shown;
        return item;
    };
    std::array rows{
        row(c.first_left, c.first_top, c.first_height, c.first_shown),
        row(c.second_left, c.second_top, c.second_height, c.second_shown),
        row(c.third_left, c.third_top, c.third_height, c.third_shown),
        row(c.fourth_left, c.fourth_top, c.fourth_height, c.fourth_shown),
        row(c.fifth_left, c.fifth_top, c.fifth_height, c.fifth_shown),
        row(c.sixth_left, c.sixth_top, c.sixth_height, c.sixth_shown),
        row(c.seventh_left, c.seventh_top, c.seventh_height, c.seventh_shown),
        row(c.eighth_left, c.eighth_top, c.eighth_height, c.eighth_shown),
    };
    auto expected_list = list;
    auto expected_rows = rows;
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = bar_layout_changes[i];
        if (change.buffer == bar_layout_owner) {
            reinterpret_cast<uint8_t*>(&expected_list)[change.offset] = change.value;
        } else if (change.buffer >= bar_layout_first && change.buffer <= bar_layout_eighth) {
            auto& item = expected_rows[change.buffer - bar_layout_first];
            reinterpret_cast<uint8_t*>(&item)[change.offset] = change.value;
        }
    }
    slider.layout(list, std::span(rows).first(static_cast<size_t>(list.item_count)));
    OA_CHECK(std::memcmp(&list, &expected_list, sizeof list) == 0);
    for (size_t i = 0; i < rows.size(); ++i)
        OA_CHECK(std::memcmp(&rows[i], &expected_rows[i], sizeof(KingdomsWindow)) == 0);
}

template <class Case, class Change>
void replay(const Case& c, const Change* changes) {
    auto face = button("slider", c.box_bounds, c.box_face);
    face.kind = Kind::slider;
    face.maximum = c.box_maximum;
    face.step = c.box_page;
    face.value = c.box_index;
    face.children.push_back(button("sbutton", c.thumb_bounds, c.thumb_face));
    face.children.push_back(button("incbutton", c.inc_bounds, c.inc_face));
    face.children.push_back(button("decbutton", c.dec_bounds, c.dec_face));
    auto& thumb = face.children.front();
    Slider slider{};
    if (!slider.bind(face)) {
        OA_CHECK(false);
        return;
    }
    slider.units.repeat_count = c.box_repeats;
    OA_CHECK(slider.units.repeat_delay == c.box_delay);
    OA_CHECK(slider.units.window.left == c.box_bounds[0]);
    OA_CHECK(slider.units.window.top == c.box_bounds[1]);
    OA_CHECK(slider.units.window.width == c.box_bounds[2]);
    OA_CHECK(slider.units.window.height == c.box_bounds[3]);
    OA_CHECK(slider.units.window.state_index == c.box_face[0]);
    OA_CHECK(slider.units.window.state_count == c.box_face[1]);
    OA_CHECK(slider.units.value == c.box_index);
    OA_CHECK(slider.units.maximum == c.box_maximum);
    OA_CHECK(slider.units.step == c.box_page);
    auto expected = slider.units;
    if constexpr (std::is_same_v<Case, BarTrackCase>) {
        expected.track_start = c.box_press[0];
        expected.track_end = c.box_press[1];
    }
    KingdomsWindow expected_inc{};
    KingdomsWindow expected_dec{};
    expected_inc.state_index = c.inc_face[0];
    expected_dec.state_index = c.dec_face[0];
    KingdomsWindow expected_thumb{};
    expected_thumb.left = c.thumb_bounds[0];
    expected_thumb.top = c.thumb_bounds[1];
    expected_thumb.state_index = c.thumb_face[0];
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        if (change.buffer == bar_page_box) {
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        } else if (change.buffer == bar_page_thumb) {
            reinterpret_cast<uint8_t*>(&expected_thumb)[change.offset] = change.value;
        } else if (change.buffer == bar_layout_inc) {
            reinterpret_cast<uint8_t*>(&expected_inc)[change.offset] = change.value;
        } else if (change.buffer == bar_layout_dec) {
            reinterpret_cast<uint8_t*>(&expected_dec)[change.offset] = change.value;
        } else if constexpr (std::is_same_v<Case, BarLayoutCase>) {
            OA_CHECK(
                change.buffer == bar_layout_owner ||
                (change.buffer >= bar_layout_first && change.buffer <= bar_layout_eighth)
            );
        } else {
            // The desktop drops its capture. Its old reference belongs to a
            // different store, so verify the release by attempting a move.
            OA_CHECK(change.buffer == bar_up_desk && change.value == 0);
        }
    }
    const bool horizontal = face.width > face.height;
    const auto along = horizontal ? c.msg_data[2] : c.msg_data[3];
    const auto across = horizontal ? c.msg_data[3] : c.msg_data[2];
    if constexpr (std::is_same_v<Case, BarTrackCase>) {
        OA_CHECK(slider.press(face, c.box_press[0], c.box_press[1]));
        OA_CHECK(slider.move(along, across) == (c.result != 0));
    } else if constexpr (std::is_same_v<Case, BarLayoutCase>) {
        replay_layout(slider, c);
        OA_CHECK(face.enabled == expected.window.enabled);
        OA_CHECK(face.children[1].state == expected_inc.state_index);
        OA_CHECK(face.children[2].state == expected_dec.state_index);
        if (!expected.window.enabled || !expected.window.state_index) {
            OA_CHECK(!slider.press(thumb, thumb.y));
            for (const auto& key : bar_key_cases)
                OA_CHECK(!slider.key(key.msg_data[1]));
        }
    } else if constexpr (std::is_same_v<Case, BarPositionCase>) {
        slider.position(c.value);
    } else if constexpr (std::is_same_v<Case, BarPageCase>) {
        OA_CHECK(slider.press(face, along, across) == (c.result != 0));
    } else if constexpr (std::is_same_v<Case, BarArrowCase>) {
        auto& arrow = face.children[c.note_source.buffer == bar_arrow_inc ? 1 : 2];
        OA_CHECK(slider.press(arrow, arrow.x, arrow.y));
    } else if constexpr (std::is_same_v<Case, BarDragCase>) {
        OA_CHECK(slider.press(thumb, horizontal ? thumb.x : thumb.y));
        OA_CHECK(slider.move(along, across) == (c.result != 0));
    } else if constexpr (std::is_same_v<Case, BarKeyCase>) {
        // SDL sends Page Up, Page Down, Left, Up, Right and Down in this order.
        constexpr uint32_t device[] = {
            0x4000004b, 0x4000004e, 0x40000050, 0x40000052, 0x4000004f, 0x40000051
        };
        const auto index = c.msg_data[1] - 401;
        OA_CHECK(index >= 0 && index < 6);
        if (index < 0 || index >= 6)
            return;
        namespace app = oa::kingdoms::app;
        const auto code = app::setup_key(app::menu_key(device[index]));
        OA_CHECK(code == c.msg_data[1]);
        OA_CHECK(slider.key(code) == (c.result != 0));
    } else {
        if constexpr (std::is_same_v<Case, BarUpCase>) {
            OA_CHECK(slider.press(face, along, across));
            expected.track_start = c.msg_data[2];
            expected.track_end = c.msg_data[3];
        } else {
            OA_CHECK(slider.press(thumb, along, across));
        }
        OA_CHECK(slider.release() == (c.result != 0));
        OA_CHECK(!slider.move(along, across));
        OA_CHECK(!slider.release());
    }
    OA_CHECK(std::memcmp(&slider.units, &expected, sizeof(KingdomsSlider)) == 0);
    OA_CHECK(face.state == expected.window.state_index);
    OA_CHECK(face.value == expected.value);
    OA_CHECK(face.maximum == expected.maximum);
    OA_CHECK(thumb.x == expected_thumb.left);
    OA_CHECK(thumb.y == expected_thumb.top);
    OA_CHECK(thumb.state == expected_thumb.state_index);
}

// A malformed or incomplete panel must fail before it can take capture.
void invalid_tracks() {
    const auto& c = bar_page_cases[0];
    auto face = button("slider", c.box_bounds, c.box_face);
    face.kind = Kind::slider;
    face.maximum = c.box_maximum;
    face.step = c.box_page;
    face.value = c.box_index;
    face.children.push_back(button("sbutton", c.thumb_bounds, c.thumb_face));
    face.children.push_back(button("incbutton", c.inc_bounds, c.inc_face));
    face.children.push_back(button("decbutton", c.dec_bounds, c.dec_face));
    Slider slider{};
    OA_CHECK(!slider.press(face, face.x));
    OA_CHECK(!slider.move(face.x));
    OA_CHECK(!slider.release());
    for (const auto& key : bar_key_cases)
        OA_CHECK(!slider.key(key.msg_data[1]));
    for (const auto& part : face.children) {
        auto missing = face;
        std::erase_if(missing.children, [&](const Widget& w) {
            return w.name.text == part.name.text;
        });
        OA_CHECK(!slider.bind(missing));
    }
    auto disabled = face;
    disabled.state = 0;
    OA_CHECK(slider.bind(disabled));
    OA_CHECK(!slider.press(disabled.children[0], disabled.children[0].x));
    for (const auto& key : bar_key_cases)
        OA_CHECK(!slider.key(key.msg_data[1]));
    disabled = face;
    disabled.enabled = 0;
    OA_CHECK(slider.bind(disabled));
    for (const auto& key : bar_key_cases)
        OA_CHECK(!slider.key(key.msg_data[1]));
    OA_CHECK(!slider.press(disabled.children[0], disabled.children[0].x));
    auto no_range = face;
    no_range.maximum = 0;
    OA_CHECK(!slider.bind(no_range));
    for (const auto& key : bar_key_cases)
        OA_CHECK(!slider.key(key.msg_data[1]));
    auto bad = face;
    bad.children.front().x = -1;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children.front().width = -1;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children.front().height = -1;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children.front().y = -1;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children.front().y = INT32_MAX;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children.front().x = INT32_MAX;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children[1].x = bad.children[2].x;
    OA_CHECK(!slider.bind(bad));
    bad.children[1].x = bad.children[2].x + bad.children[2].width + bad.children[0].width;
    OA_CHECK(!slider.bind(bad));
    ++bad.children[1].x;
    OA_CHECK(slider.bind(bad));
    OA_CHECK(!slider.press(face.children[0], face.children[0].x));
    OA_CHECK(!slider.key(400));
    OA_CHECK(!slider.key(407));
    bad.children[0].enabled = 0;
    OA_CHECK(!slider.press(bad.children[0], bad.children[0].x));
    // A zero limit disables the bar. A negative limit is the only other empty range.
    auto ranged = face;
    ranged.state = 2;
    OA_CHECK(slider.bind(ranged));
    OA_CHECK(slider.units.window.state_index == 2);
    slider.range(0);
    OA_CHECK(slider.units.window.state_index == 0);
}

} // namespace

int main() {
    for (const auto& c : bar_position_cases)
        replay(c, bar_position_changes);
    for (const auto& c : bar_page_cases)
        replay(c, bar_page_changes);
    for (const auto& c : bar_arrow_cases)
        replay(c, bar_arrow_changes);
    for (const auto& c : bar_drag_cases)
        replay(c, bar_drag_changes);
    for (const auto& c : bar_key_cases)
        replay(c, bar_key_changes);
    for (const auto& c : bar_up_cases)
        replay(c, bar_up_changes);
    for (const auto& c : bar_lift_cases)
        replay(c, bar_lift_changes);
    for (const auto& c : bar_track_cases)
        replay(c, bar_track_changes);
    for (const auto& c : bar_layout_cases)
        replay(c, bar_layout_changes);
    for (const auto& c : dialog_shift_cases)
        replay_shift(c);
    invalid_tracks();
    return oa::test::check_exit_status();
}
