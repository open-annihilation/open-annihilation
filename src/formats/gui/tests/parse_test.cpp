// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/gui.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace {

using oa::base::bytes::DecodeCode;
using oa::formats::gui::Document;
using oa::formats::gui::Fault;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
using oa::formats::gui::parse;
using oa::formats::gui::to_json;
using oa::formats::gui::tokens;

constexpr char kTail[] = "2 0 0 4 4 1 1 0 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 0 0 0 2 0 0 0";

std::string join(const std::vector<std::string>& parts) {
    std::string text;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        if (index != 0)
            text.push_back(' ');
        text += parts[index];
    }
    return text;
}

const Widget* only(const Document& document) {
    if (document.roots.size() != 1 || !document.roots[0].children.empty())
        return nullptr;
    return &document.roots[0];
}

void round_trip(std::string_view text) {
    const auto decoded = parse(text);
    OA_CHECK(decoded.ok());
    if (!decoded.ok())
        return;
    const auto emitted = tokens(*decoded.value);
    const auto again = parse(join(emitted));
    OA_CHECK(again.ok());
    if (!again.ok())
        return;
    OA_CHECK(to_json(*again.value) == to_json(*decoded.value));
    OA_CHECK(tokens(*again.value) == emitted);
}

void expect_fault(std::string_view text, DecodeCode code, Fault fault) {
    const auto decoded = parse(text);
    OA_CHECK(!decoded.ok());
    if (decoded.ok())
        return;
    OA_CHECK(decoded.error.code == code);
    OA_CHECK(decoded.error.detail == static_cast<uint16_t>(fault));
}

void expect_fault_at(std::string_view text, DecodeCode code, Fault fault, uint64_t offset) {
    const auto decoded = parse(text);
    OA_CHECK(!decoded.ok());
    if (decoded.ok())
        return;
    OA_CHECK(decoded.error.code == code);
    OA_CHECK(decoded.error.detail == static_cast<uint16_t>(fault));
    OA_CHECK(decoded.error.offset == offset);
}

std::string chain(int levels) {
    std::string text;
    for (int level = 1; level < levels; ++level)
        text += "0 2 0 0 1 1 1 1 1 0 3 0 0 0 0 1 0 0 1 0 1 A 0 1 0 0 0 2 0 0 1 ";
    text += "0 2 0 0 1 1 1 1 1 0 3 0 0 0 0 1 0 0 1 0 1 A 0 1 0 0 0 2 0 0 0";
    return text;
}

} // namespace

int main() {
    const auto empty = parse("");
    OA_CHECK(empty.ok());
    if (empty.ok()) {
        OA_CHECK(empty.value->roots.empty());
        OA_CHECK(to_json(*empty.value) == "{\"roots\":[]}");
    }
    const auto blank = parse(" \t\r\n");
    OA_CHECK(blank.ok());
    if (blank.ok())
        OA_CHECK(blank.value->roots.empty());

    const char* window = "0 2 0 0 10 10 1 1 0 0 3 0 0 0 0 1 0 0 1 0 4 Name 0 1 0 0 0 2 0 0 0";
    const auto opened = parse(window);
    OA_CHECK(opened.ok());
    if (opened.ok()) {
        const Widget* root = only(*opened.value);
        OA_CHECK(root != nullptr);
        if (root != nullptr) {
            OA_CHECK(root->kind == Kind::window);
            OA_CHECK(root->prefix.empty());
            OA_CHECK(root->name.text == "Name");
            OA_CHECK(root->width == 10);
            OA_CHECK(root->help.kind == 2);
            OA_CHECK(root->enter_key.empty());
        }
        OA_CHECK(
            to_json(*opened.value) ==
            "{\"roots\":[{\"code\":0,\"type\":\"window\",\"prefix\":[],\"record_version\":2,"
            "\"x\":0,\"y\":0,\"width\":10,\"height\":10,\"enabled\":1,\"hittable\":1,\"active\":0,"
            "\"close\":0,\"colour\":{\"kind\":3,\"components\":[0,0,0,0]},\"cursor\":{\"kind\":1,"
            "\"gaf\":\"\",\"sequence\":\"\"},\"font\":{\"kind\":1,\"name\":\"\"},\"name\":\"Name\","
            "\"state\":0,\"states\":1,\"frames\":[],\"texts\":[],\"sounds\":[],\"help\":{\"kind\":"
            "2,"
            "\"align\":0,\"text\":\"\"},\"enter\":\"\",\"escape\":\"\",\"children\":[]}]}"
        );
    }
    round_trip(window);

    const auto old = parse("0 1 0 0 10 10 1 1 0 0 3 0 0 0 0 1 0 0 1 0 4 Name 0 1 0 0 0 0");
    OA_CHECK(old.ok());
    if (old.ok() && !old.value->roots.empty()) {
        OA_CHECK(old.value->roots[0].record_version == 1);
        OA_CHECK(old.value->roots[0].help.kind == -1);
        OA_CHECK(to_json(*old.value).find("\"help\":null") != std::string::npos);
    }

    struct Sample {
        const char* prefix;
        Kind kind;
        int32_t format_version;
    };

    const Sample samples[] = {
        {"1 1 ", Kind::dialog, 1},
        {"2 1 ", Kind::panel, 1},
        {"3 1 ", Kind::gadget, 1},
        {"4 1 1 ", Kind::button, 1},
        {"5 1 6 1 ", Kind::check_box, 1},
        {"9 1 1 ", Kind::group_box, 1},
        {"12 1 100 0 1 0 0 1 ", Kind::slider, 1},
        {"13 1 1 1 ", Kind::plain_button, 1},
        {"14 1 1 1 1 ", Kind::scroll_button, 1},
        {"16 2 50 1 100 0 1 ", Kind::progress, 2},
        {"17 1 1 ", Kind::radio_button, 1},
        {"18 1 2 -1 1 ", Kind::stage_button, 1},
        {"19 1 1 ", Kind::static_widget, 1},
    };
    for (const Sample& sample : samples) {
        const std::string text = std::string(sample.prefix) + kTail;
        const auto decoded = parse(text);
        OA_CHECK(decoded.ok());
        if (!decoded.ok() || decoded.value->roots.size() != 1)
            continue;
        const Widget& root = decoded.value->roots[0];
        OA_CHECK(root.kind == sample.kind);
        OA_CHECK(root.format_version == sample.format_version);
        round_trip(text);
    }

    const auto box = parse(std::string("5 1 6 1 ") + kTail);
    OA_CHECK(box.ok() && box.value->roots[0].caption_inset == 6);
    const auto slider = parse(std::string("12 1 100 0 1 0 0 1 ") + kTail);
    OA_CHECK(slider.ok() && slider.value->roots[0].maximum == 100);
    OA_CHECK(slider.ok() && slider.value->roots[0].step == 1);
    const auto stage = parse(std::string("18 1 2 -1 1 ") + kTail);
    OA_CHECK(stage.ok() && stage.value->roots[0].latched_state == 2);
    OA_CHECK(stage.ok() && stage.value->roots[0].latched_text == -1);
    const auto bar = parse(std::string("16 2 50 1 100 0 1 ") + kTail);
    OA_CHECK(bar.ok() && bar.value->roots[0].value == 50);
    OA_CHECK(bar.ok() && bar.value->roots[0].range == 100);
    OA_CHECK(bar.ok() && bar.value->roots[0].reverse == 0);
    OA_CHECK(bar.ok() && bar.value->roots[0].prefix.size() == 6);
    const auto early_bar = parse(std::string("16 1 50 1 100 1 ") + kTail);
    OA_CHECK(early_bar.ok() && early_bar.value->roots[0].reverse == 0);
    OA_CHECK(early_bar.ok() && early_bar.value->roots[0].prefix.size() == 5);

    const auto list = parse(std::string("15 2 3 255 0 0 255 0 0 0 0 1 ") + kTail);
    OA_CHECK(list.ok());
    if (list.ok()) {
        const Widget& root = list.value->roots[0];
        OA_CHECK(root.kind == Kind::list_box);
        OA_CHECK(root.selected_colour.kind == 3);
        OA_CHECK(root.selected_colour.component[0] == 255);
        OA_CHECK(root.selected_colour.component[1] == 0);
        OA_CHECK(root.selected_colour.component[2] == 0);
        OA_CHECK(root.selected_colour.component[3] == 255);
        OA_CHECK(root.prefix.size() == 11);
    }
    round_trip(std::string("15 2 3 255 0 0 255 0 0 0 0 1 ") + kTail);
    const auto early_list = parse(std::string("15 1 0 0 0 0 1 ") + kTail);
    OA_CHECK(early_list.ok() && early_list.value->roots[0].selected_colour.kind == 0);
    OA_CHECK(
        early_list.ok() &&
        to_json(*early_list.value).find("\"selected_colour\":null") != std::string::npos
    );

    const auto edit = parse(std::string("7 1 0 0 0 12 6 1 ") + kTail);
    OA_CHECK(edit.ok());
    if (edit.ok()) {
        const Widget& root = edit.value->roots[0];
        OA_CHECK(root.edit_text.text.empty());
        OA_CHECK(root.edit_text.length == 0);
        OA_CHECK(root.measured == 12);
        OA_CHECK(root.inset == 6);
        OA_CHECK(root.prefix.size() == 7);
    }
    round_trip(std::string("7 1 0 0 0 12 6 1 ") + kTail);

    const auto line = parse(
        std::string(
            "21 3 18 256 0 0 0 0 0 5 16 1 1 0 0 3 255 192 192 192 "
            "3 255 128 128 128 1 "
        ) +
        kTail
    );
    OA_CHECK(line.ok());
    if (line.ok()) {
        const Widget& root = line.value->roots[0];
        OA_CHECK(root.kind == Kind::single_edit);
        OA_CHECK(root.text_width == 18);
        OA_CHECK(root.kept_width == 256);
        OA_CHECK(root.edit_text.text.empty());
        OA_CHECK(root.repeat_period == 16);
        OA_CHECK(root.inset == 5);
        OA_CHECK(root.text_colour.component[0] == 255);
        OA_CHECK(root.edge_colour.component[1] == 128);
        OA_CHECK(root.prefix.size() == 25);
    }
    round_trip(
        std::string("21 3 18 256 0 0 0 0 0 5 16 1 1 0 0 3 255 192 192 192 3 255 128 128 128 1 ") +
        kTail
    );
    const auto early_line =
        parse(std::string("21 1 0 0 0 0 0 5 16 1 1 0 0 3 1 2 3 4 3 5 6 7 8 1 ") + kTail);
    OA_CHECK(early_line.ok() && early_line.value->roots[0].text_width == -1);
    OA_CHECK(early_line.ok() && early_line.value->roots[0].kept_width == 0);

    const auto dock = parse(std::string("6 1 2 3 4 1 5 6 7 8 9 10 11 12 13 14 15 1 ") + kTail);
    OA_CHECK(dock.ok());
    if (dock.ok()) {
        const Widget& root = dock.value->roots[0];
        OA_CHECK(root.kind == Kind::dock_bar);
        OA_CHECK(root.shows_band == 1);
        OA_CHECK(root.band_width == 7);
        OA_CHECK(root.saved_after_band[3] == 12);
        OA_CHECK(root.anchor_x == 13);
        OA_CHECK(root.panel_version == 1);
        OA_CHECK(root.prefix.size() == 17);
    }
    round_trip(std::string("6 1 2 3 4 1 5 6 7 8 9 10 11 12 13 14 15 1 ") + kTail);

    const auto framed = parse(std::string("10 1 1 2 3 4 5 6 7 8 1 ") + kTail);
    OA_CHECK(framed.ok() && framed.value->roots[0].fill_client == 1);
    OA_CHECK(framed.ok() && framed.value->roots[0].frame_value[7] == 8);
    OA_CHECK(framed.ok() && framed.value->roots[0].prefix.size() == 10);
    round_trip(std::string("10 1 1 2 3 4 5 6 7 8 1 ") + kTail);

    const auto drag = parse(std::string("11 1 1 2 3 4 5 6 7 8 9 10 11 12 1 ") + kTail);
    OA_CHECK(drag.ok() && drag.value->roots[0].dragged == 1);
    OA_CHECK(drag.ok() && drag.value->roots[0].frame_version == 4);
    OA_CHECK(drag.ok() && drag.value->roots[0].prefix.size() == 14);
    round_trip(std::string("11 1 1 2 3 4 5 6 7 8 9 10 11 12 1 ") + kTail);

    const auto page = parse(std::string("20 7 -1 1 3 4 1 ") + kTail);
    OA_CHECK(page.ok());
    if (page.ok()) {
        const Widget& root = page.value->roots[0];
        OA_CHECK(root.spare == 7);
        OA_CHECK(root.page == -1);
        OA_CHECK(root.links.size() == 1);
        OA_CHECK(root.links[0].first == 3);
        OA_CHECK(root.links[0].second == 4);
        OA_CHECK(root.panel_version == 1);
    }
    round_trip(std::string("20 7 -1 1 3 4 1 ") + kTail);
    round_trip(std::string("20 0 -1 0 1 ") + kTail);

    const auto grid = parse(
        std::string(
            "8 1 10 12 1 2 Ab 9 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 2 3 4 "
            "1 0 0 0 0 1 0 1 0 1 0 1 "
        ) +
        kTail
    );
    OA_CHECK(grid.ok());
    if (grid.ok()) {
        const Widget& root = grid.value->roots[0];
        OA_CHECK(root.cells.size() == 1);
        OA_CHECK(root.cells[0].label.text == "Ab");
        OA_CHECK(root.cells[0].value == 9);
        OA_CHECK(root.row_count == 2);
        OA_CHECK(root.column_count == 3);
        OA_CHECK(root.grid_sound[2].kind == 1);
    }
    round_trip(
        std::string(
            "8 1 10 12 1 2 Ab 9 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 2 3 4 1 0 0 0 0 1 0 1 0 1 0 1 "
        ) +
        kTail
    );
    round_trip(std::string("8 1 8 8 0 1 1 0 1 0 0 0 0 1 0 1 0 1 0 1 ") + kTail);

    const auto keys = parse(
        "0 2 0 0 1 1 1 1 0 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 0 0 0 2 0 24 #Enter#Play#Esc#Previous 0"
    );
    OA_CHECK(keys.ok());
    if (keys.ok()) {
        OA_CHECK(keys.value->roots[0].enter_key == "Play");
        OA_CHECK(keys.value->roots[0].escape_key == "Previous");
    }
    const auto lower =
        parse("0 2 0 0 1 1 1 1 0 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 0 0 0 2 0 16 #enter#OK#esc#OK 0");
    OA_CHECK(lower.ok() && lower.value->roots[0].enter_key == "OK");
    OA_CHECK(lower.ok() && lower.value->roots[0].escape_key == "OK");
    const auto first = parse(
        "0 2 0 0 1 1 1 1 0 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 0 0 0 2 0 20 #Enter#One#Enter#Two 0"
    );
    OA_CHECK(first.ok() && first.value->roots[0].enter_key == "One");
    const std::string kept =
        std::string("0 2 0 0 1 1 1 1 0 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 0 0 0 2 0 13 ") +
        "#Esc#Cancel\r\n 0";
    const auto exact = parse(kept);
    OA_CHECK(exact.ok() && exact.value->roots[0].escape_key == "Cancel\r\n");
    OA_CHECK(exact.ok() && to_json(*exact.value).find("Cancel\\r\\n") != std::string::npos);

    const auto blanks =
        parse("0 2 0 0 1 1 1 1 0 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 0 0 0 2 0 16 #Enter##Esc#Stop 0");
    OA_CHECK(blanks.ok() && blanks.value->roots[0].enter_key.empty());
    OA_CHECK(blanks.ok() && blanks.value->roots[0].escape_key == "Stop");

    std::string late(127, 'a');
    late += "#Enter#Late";
    OA_CHECK(late.size() == 138);
    const auto past =
        parse("0 2 0 0 1 1 1 1 0 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 0 0 0 2 0 138 " + late + " 0");
    OA_CHECK(past.ok() && past.value->roots[0].enter_key == "Late");

    const auto named = parse("0 2 0 0 4 4 1 1 0 0 3 0 0 0 0 1 0 0 1 0 4\n Name 0 1 0 0 0 2 0 0 0");
    OA_CHECK(named.ok() && named.value->roots[0].name.text == "Name");
    OA_CHECK(named.ok() && named.value->roots[0].name.length == 4);

    const auto cursor = parse("0 2 0 0 4 4 1 1 0 0 3 0 0 0 0 1 0\n2 0 1 0 1 N 0 1 0 0 0 2 0 0 0");
    OA_CHECK(cursor.ok() && cursor.value->roots[0].cursor.gaf.text.empty());
    OA_CHECK(cursor.ok() && cursor.value->roots[0].cursor.gaf.length == 0);
    OA_CHECK(cursor.ok() && cursor.value->roots[0].cursor.sequence.length == 0);
    OA_CHECK(cursor.ok() && cursor.value->roots[0].cursor.sequence.text.empty());
    OA_CHECK(cursor.ok() && cursor.value->roots[0].name.text == "N");

    const auto bare_name = parse("0 2 0 0 4 4 1 1 0 0 3 0 0 0 0 1 0 0 1 0 0\n0 1 0 0 0 2 0 0 0");
    OA_CHECK(bare_name.ok() && bare_name.value->roots[0].name.text.empty());
    OA_CHECK(bare_name.ok() && bare_name.value->roots[0].state == 0);
    OA_CHECK(bare_name.ok() && bare_name.value->roots[0].state_count == 1);

    const auto flagged =
        parse("0 2 0 0 10 10 2 1 0 0 3 0 0 0 0 1 0 0 1 0 4 Name 0 1 0 0 0 2 0 0 0");
    OA_CHECK(flagged.ok() && flagged.value->roots[0].enabled == 2);

    const auto two = parse(std::string(window) + " " + window);
    OA_CHECK(two.ok() && two.value->roots.size() == 2);

    // A length one too long takes the space after its text as well.
    const auto long_name =
        parse("0 2 0 0 10 10 2 1 0 0 3 0 0 0 0 1 0 0 1 0 5 Name 0 1 0 0 0 2 0 0 0");
    OA_CHECK(long_name.ok() && long_name.value->roots[0].name.text == "Name ");

    const char* cut =
        "0 2 0 0 1 1 1 1 0 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 1 1 23 BYHouseTerrorConsole.gaf 0 0 1 0 0 "
        "2 0 0 0";
    expect_fault_at(cut, DecodeCode::malformed, Fault::mid_token, 78);

    expect_fault("zz", DecodeCode::malformed, Fault::not_integer);
    expect_fault("0", DecodeCode::truncated, Fault::not_integer);
    expect_fault("99", DecodeCode::out_of_range, Fault::unknown_type);
    expect_fault("0 2 0 0 1 1 1 1 1 0 4", DecodeCode::malformed, Fault::colour_kind);
    expect_fault(
        std::string("0 ") + "2 0 0 1 1 1 1 1 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 65",
        DecodeCode::limit_exceeded,
        Fault::frame_limit
    );
    expect_fault(
        "0 2 0 0 1 1 1 1 1 0 3 0 0 0 0 1 0 0 1 0 5 Name",
        DecodeCode::truncated,
        Fault::string_truncated
    );
    expect_fault(
        "0 2 0 0 1 1 1 1 1 0 3 0 0 0 0 1 0 0 1 0 -1",
        DecodeCode::out_of_range,
        Fault::negative_length
    );
    expect_fault(
        "0 2 0 0 1 1 1 1 1 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 0 0 0 2 0 0 501",
        DecodeCode::limit_exceeded,
        Fault::child_limit
    );
    expect_fault(
        "0 2 0 0 1 1 1 1 1 0 3 0 0 0 0 1 0 0 1 0 1 N 0 1 0 0 0 2 0 0 -1",
        DecodeCode::out_of_range,
        Fault::child_limit
    );
    expect_fault(
        std::string(oa::formats::gui::limit::input_bytes + 1, ' '),
        DecodeCode::limit_exceeded,
        Fault::input_limit
    );
    const auto deep = parse(chain(32));
    OA_CHECK(deep.ok());
    expect_fault(chain(33), DecodeCode::limit_exceeded, Fault::depth_limit);
    expect_fault(
        "0 2 0 0 1 1 1 1 1 0 3 0 0 0 0 1 0 0 1 0 65537",
        DecodeCode::limit_exceeded,
        Fault::string_limit
    );
    expect_fault("2147483648", DecodeCode::out_of_range, Fault::not_integer);

    return oa::test::check_exit_status();
}
