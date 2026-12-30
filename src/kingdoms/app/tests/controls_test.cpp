// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu font loading, frame limits and control names.
#include "run_frames.hpp"
#include "menu_controls.hpp"
#include "stand_in_menu.hpp"

#include "oa/formats/png.hpp"
#include "oa/present/game_text.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

/// Writes a complete menu resource to a temporary installation.
void write_resource(const std::filesystem::path& path, const std::vector<uint8_t>& bytes) {
    std::ofstream file(path, std::ios::binary);
    file.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    OA_CHECK(file.good());
}

/// Exercises the help style through the menu with raw origins, tracking and a nonzero key.
void help_uses_the_fonts_pictures() {
    using namespace oa::kingdoms::app;
    using stand_in::GafFrame;
    const auto folder = oa::test::make_scratch_directory("kingdoms-help");
    const auto fonts = folder / "fonts";
    std::filesystem::create_directory(fonts);
    std::vector<GafFrame> glyphs(256, GafFrame{3, 1, 0, 0, 9, {9, 9, 9}});
    glyphs['I'] = {1, 7, 0, 7, 9, std::vector<uint8_t>(7, 1)};
    glyphs['A'] = {4, 5, -2, 2, 9, std::vector<uint8_t>(20, 1)};
    glyphs['A'].pixels[1] = 9;
    glyphs['B'] = {3, 6, 0, -1, 9, std::vector<uint8_t>(18, 1)};
    write_resource(fonts / "help.gaf", stand_in::gaf_file("Help", glyphs));
    std::ofstream(fonts / "help.tdf") << "[Kerning Table]\n{\n Tracking = -1;\n}\n";
    write_resource(fonts / "help.pcx", stand_in::palette_picture({{1, 248, 248, 248}}));
    oa::formats::gui::Widget root;
    auto& help = root.children.emplace_back();
    help.kind = oa::formats::gui::Kind::static_widget;
    help.name.text = "HelpText";
    help.font.name.text = "help.gaf";
    help.x = 13;
    help.y = 21;
    help.width = 11;
    help.height = 31;
    help.state = 0;
    auto& caption = help.texts.emplace_back();
    caption.alignment = 0x05;
    set_hover_text(caption, "A AB");
    OA_CHECK(caption.alignment == 0x10);
    OA_CHECK(caption.text.length == 4);
    OA_CHECK(caption.text.text == "A AB");
    oa::kingdoms::present::surface::Frame frame(40, 60);
    {
        oa::AssetStore store(folder);
        PictureCache cache;
        std::filesystem::create_directory(folder / "empty");
        oa::AssetStore empty(folder / "empty");
        OA_CHECK(
            draw_controls(empty, root, frame, cache).problem ==
            "The font fonts/help.gaf is not in this installation."
        );
        std::string orders = "A AB";
        wrap_briefing(empty, frame, cache, help, orders);
        OA_CHECK(orders == "A AB");
        wrap_briefing(store, frame, cache, help, orders);
        OA_CHECK(orders == "A\nAB");
        const auto result = draw_controls(store, root, frame, cache);
        OA_CHECK(result.problem.empty());
        OA_CHECK(result.lines.size() == 1);
        // The three pens are (16,33), (15,43), (20,43). Subtract the signed
        // origins to find the first pixel. The second pixel of A is keyed.
        const auto pixel = [&](int x, int y) { return frame.pixels()[y * frame.stride() + x]; };
        OA_CHECK(pixel(18, 31) == 0xffff);
        OA_CHECK(pixel(19, 31) == 0);
        OA_CHECK(pixel(21, 35) == 0xffff);
        OA_CHECK(pixel(17, 41) == 0xffff);
        OA_CHECK(pixel(18, 41) == 0);
        OA_CHECK(pixel(22, 49) == 0xffff);
        OA_CHECK(pixel(22, 50) == 0);
        // A later frame uses the same font and tracking, with a new destination.
        oa::kingdoms::present::surface::Frame next(40, 60);
        // A failed cursor lookup must not poison the next drawing.
        OA_CHECK(
            draw_cursor(empty, next, 1, 2, cache) ==
            "The picture anims/cursors.gaf is not in this installation."
        );
        OA_CHECK(draw_controls(empty, root, next, cache).problem.empty());
        OA_CHECK(std::equal(frame.pixels(), frame.pixels() + frame.pixel_count(), next.pixels()));
    }
    std::filesystem::remove(fonts / "help.pcx");
    {
        oa::AssetStore store(folder);
        OA_CHECK(
            draw_controls(store, root, frame).problem ==
            "The font fonts/help.gaf has no colours in this installation."
        );
    }
    std::filesystem::remove_all(folder);
}

/// Exercises both sides of the menu's font file and glyph count limits.
void font_limits() {
    using namespace oa::kingdoms::app;
    using stand_in::GafFrame;
    const auto folder = oa::test::make_scratch_directory("kingdoms-fonts");
    const auto fonts = folder / "fonts";
    std::filesystem::create_directory(fonts);
    write_resource(fonts / "edge.pcx", stand_in::palette_picture({{1, 248, 248, 248}}));
    oa::formats::gui::Widget root;
    auto& label = root.children.emplace_back();
    label.kind = oa::formats::gui::Kind::static_widget;
    label.name.text = "Label";
    label.state = 0;
    label.width = 8;
    label.height = 8;
    label.texts.emplace_back().text.text = "I";
    oa::kingdoms::present::surface::Frame frame(8, 8);
    const auto draw = [&]() {
        oa::AssetStore store(folder);
        return draw_controls(store, root, frame).problem;
    };
    OA_CHECK(draw() == "The control Label has text and no font.");
    label.font.name.text = "edge.gaf";
    constexpr auto unreadable = "The font fonts/edge.gaf could not be read.";
    OA_CHECK(draw() == "The font fonts/edge.gaf is not in this installation.");
    write_resource(fonts / "edge.gaf", {0});
    OA_CHECK(draw() == unreadable);
    // With no sequences there is no first frame to load.
    auto empty = stand_in::gaf_file("Edge", {});
    stand_in::put_u32(empty, 4, 0);
    write_resource(fonts / "edge.gaf", empty);
    OA_CHECK(draw() == unreadable);
    // Reject the missing palette before trying to read any glyphs.
    std::filesystem::remove(fonts / "edge.pcx");
    write_resource(fonts / "edge.gaf", stand_in::gaf_file("Edge", {}));
    OA_CHECK(draw() == "The font fonts/edge.gaf has no colours in this installation.");
    write_resource(fonts / "edge.pcx", stand_in::palette_picture({{1, 248, 248, 248}}));
    // Each frame is one pixel. The first uses the second as a layer, so
    // the rendered glyph also spans the distance between the origins.
    const auto layered = [&](int16_t x, int16_t y) {
        auto bytes =
            stand_in::gaf_file("Edge", {{1, 1, 0, 0, 9, {0, 0, 0, 0}}, {1, 1, x, y, 9, {1}}});
        constexpr size_t first = 16 + 40 + 2 * 8;
        constexpr size_t second = first + 24;
        bytes[first + 10] = 1;
        stand_in::put_u32(bytes, second + 24, second);
        write_resource(fonts / "edge.gaf", bytes);
        return draw();
    };
    OA_CHECK(layered(-2047, 0).empty());
    OA_CHECK(layered(0, -2047).empty());
    OA_CHECK(layered(-2048, 0) == unreadable);
    OA_CHECK(layered(0, -2048) == unreadable);
    // A 16-bit picture has no palette indices for a glyph.
    write_resource(fonts / "edge.gaf", stand_in::gaf_file("Edge", {{1, 1, 0, 0, 0, {1, 2}}}, 4));
    OA_CHECK(draw() == unreadable);
    std::vector<GafFrame> glyphs(257, GafFrame{1, 1, 0, 1, 9, {1}});
    write_resource(fonts / "edge.gaf", stand_in::gaf_file("Edge", glyphs));
    OA_CHECK(draw() == unreadable);
    glyphs.resize(256);
    glyphs['A'] = {2048, 1, 0, 0, 9, std::vector<uint8_t>(2048, 1)};
    glyphs['B'] = {1, 2048, 0, 0, 9, std::vector<uint8_t>(2048, 1)};
    auto data = stand_in::gaf_file("Edge", glyphs);
    data.resize(4194304);
    write_resource(fonts / "edge.gaf", data);
    OA_CHECK(draw().empty());
    data.push_back(0);
    write_resource(fonts / "edge.gaf", data);
    OA_CHECK(draw() == unreadable);
    glyphs.resize(74);
    write_resource(fonts / "edge.gaf", stand_in::gaf_file("Edge", glyphs));
    label.texts.front().text.text = "Iz";
    OA_CHECK(draw().empty());
    const auto copy = label;
    for (int i = 1; i <= 12; ++i) {
        const auto name = std::to_string(i);
        std::filesystem::copy_file(fonts / "edge.gaf", fonts / (name + ".gaf"));
        std::filesystem::copy_file(fonts / "edge.pcx", fonts / (name + ".pcx"));
        root.children.push_back(copy);
        root.children.back().font.name.text = name + ".gaf";
    }
    OA_CHECK(draw() == "No font slot is available for 12.gaf.");
    std::filesystem::remove_all(folder);
}

/// Checks that button pictures share the glyph copy, including both signed offsets.
void button_picture() {
    using namespace oa::kingdoms::app;
    const auto folder = oa::test::make_scratch_directory("kingdoms-button");
    std::filesystem::create_directory(folder / "anims");
    write_resource(folder / "anims/key.pcx", stand_in::palette_picture({{1, 248, 248, 248}}));
    write_resource(folder / "anims/key.gaf", stand_in::gaf_file("Key", {{2, 1, 1, -2, 9, {1, 9}}}));
    oa::formats::gui::Widget root;
    auto& button = root.children.emplace_back();
    button.kind = oa::formats::gui::Kind::button;
    button.state = 0;
    button.x = 5;
    button.y = 1;
    auto& picture = button.frames.emplace_back();
    picture.gaf.text = "key.gaf";
    picture.sequence.text = "Key";
    oa::kingdoms::present::surface::Frame frame(8, 8);
    oa::AssetStore store(folder);
    OA_CHECK(draw_controls(store, root, frame).problem.empty());
    OA_CHECK(frame.pixels()[3 * frame.stride() + 4] == 0xffff);
    OA_CHECK(frame.pixels()[3 * frame.stride() + 5] == 0);
    using oa::formats::gui::Kind;
    for (auto kind :
         {Kind::window,
          Kind::dialog,
          Kind::radio_button,
          Kind::check_box,
          Kind::scroll_button,
          Kind::slider,
          Kind::panel,
          Kind::group_box}) {
        button.kind = kind;
        frame.pixels()[3 * frame.stride() + 4] = 0;
        OA_CHECK(draw_controls(store, root, frame).problem.empty());
        OA_CHECK(frame.pixels()[3 * frame.stride() + 4] == 0xffff);
    }
    button.kind = Kind::list_box;
    frame.pixels()[3 * frame.stride() + 4] = 0;
    OA_CHECK(draw_controls(store, root, frame).problem.empty());
    OA_CHECK(frame.pixels()[3 * frame.stride() + 4] == 0);
    button.kind = Kind::button;
    picture.sequence.text.clear();
    OA_CHECK(
        draw_controls(store, root, frame).problem ==
        "The picture anims/key.gaf is named without a sequence, which is not implemented."
    );
    picture.sequence.text = "Key";
    picture.frame = 1;
    OA_CHECK(
        draw_controls(store, root, frame).problem ==
        "The picture anims/key.gaf has no frame 1 of Key."
    );
    picture.frame = 0;
    std::filesystem::remove(folder / "anims/key.pcx");
    oa::AssetStore uncoloured(folder);
    OA_CHECK(
        draw_controls(uncoloured, root, frame).problem ==
        "The picture anims/key.gaf has no colours in this installation."
    );
    write_resource(
        folder / "anims/key.gaf", stand_in::gaf_file("Key", {{1, 1, 0, 0, 0, {1, 2}}}, 4)
    );
    oa::AssetStore direct_colour(folder);
    OA_CHECK(
        draw_controls(direct_colour, root, frame).problem ==
        "The picture anims/key.gaf could not be drawn."
    );
    std::filesystem::remove_all(folder);
}

/// A list row: a translucent mark, a picture from a picture list, and names in their own colour.
void list_rows_show_colour_icons_and_other_scripts() {
    using namespace oa::kingdoms::app;
    using oa::formats::gui::Kind;
    using stand_in::GafFrame;
    const auto folder = oa::test::make_scratch_directory("kingdoms-rows");
    std::filesystem::create_directories(folder / "fonts");
    std::filesystem::create_directories(folder / "anims/ranks");
    std::vector<GafFrame> glyphs(256, GafFrame{1, 1, 0, 0, 9, {9}});
    // The capital I sets the line height.
    glyphs['I'] = {1, 11, 0, 11, 9, std::vector<uint8_t>(11, 9)};
    glyphs['A'].pixels = {255};
    glyphs[0xe9].pixels = {255};
    write_resource(folder / "fonts/row.gaf", stand_in::gaf_file("Row", glyphs));
    write_resource(folder / "fonts/row.pcx", stand_in::palette_picture({{255, 248, 248, 248}}));
    for (const char* file : {"row.gaf", "row.pcx"})
        std::filesystem::copy_file(
            folder / "fonts" / file, folder / "fonts" / ("b_" + std::string(file))
        );
    std::ofstream(folder / "anims/ranks/icons.tsf")
        << "[Icons]\n{\n[Frame0]\n{\n[Layer0]\n{\nXColor = 9;\nFilename = one.png;\n}\n}\n}\n";
    // Two by two in eight-bit colours: entry 1 red, 2 blue, and 9 the key.
    write_resource(
        folder / "anims/ranks/one.png",
        {0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44,
         0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x08, 0x03, 0x00, 0x00, 0x00, 0x45,
         0x68, 0xfd, 0x16, 0x00, 0x00, 0x00, 0x1e, 0x50, 0x4c, 0x54, 0x45, 0x00, 0x00, 0x00, 0xf8,
         0x00, 0x00, 0x00, 0x00, 0xf8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xb6, 0x2a, 0x23, 0xeb,
         0x00, 0x00, 0x00, 0x0e, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0x60, 0xe4, 0x64, 0x60,
         0x62, 0x04, 0x00, 0x00, 0x34, 0x00, 0x0e, 0x7b, 0xde, 0x1e, 0xcd, 0x00, 0x00, 0x00, 0x00,
         0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82}
    );
    oa::formats::gui::Widget root;
    auto& mark = root.children.emplace_back();
    mark.kind = Kind::framed_window;
    mark.fill_client = 1;
    mark.x = 1;
    mark.y = 1;
    mark.width = 2;
    mark.height = 1;
    mark.colour = {3, {248, 0, 0, 128}};
    auto& icon = root.children.emplace_back();
    icon.kind = Kind::window;
    icon.x = 4;
    icon.y = 2;
    auto& picture = icon.frames.emplace_back();
    picture.gaf.text = "ranks/icons.tsf";
    picture.sequence.text = "icons";
    auto& name = root.children.emplace_back();
    name.kind = Kind::static_widget;
    name.name.text = "Name";
    name.font.name.text = "row.gaf";
    name.x = 8;
    name.y = 3;
    name.width = 24;
    name.height = 24;
    name.text_colour = {3, {0, 248, 0, 255}};
    auto& caption = name.texts.emplace_back();
    caption.alignment = 5;
    caption.text.text = "A";

    oa::AssetStore store(folder);
    PictureCache cache;
    const auto draw = [&] {
        oa::kingdoms::present::surface::Frame frame(40, 40);
        OA_CHECK(draw_controls(store, root, frame, cache).problem.empty());
        return frame;
    };
    const auto at = [](const auto& frame, int x, int y) {
        return frame.pixels()[y * frame.stride() + x];
    };
    const auto red = draw();
    OA_CHECK(at(red, 0, 1) == 0);
    OA_CHECK(at(red, 1, 1) == 0xc000);
    OA_CHECK(at(red, 2, 1) == 0xc000);
    OA_CHECK(at(red, 3, 1) == 0);
    OA_CHECK(at(red, 1, 2) == 0);
    OA_CHECK(at(red, 4, 2) == 0xfc00);
    OA_CHECK(at(red, 5, 2) == 0);
    OA_CHECK(at(red, 4, 3) == 0x801f);
    OA_CHECK(at(red, 5, 3) == 0xfc00);
    OA_CHECK(at(red, 8, 14) == 0x83e0);
    OA_CHECK(picture_count(store, cache, picture) == 1);

    // Another player's accented letter reaches the installed font's own glyph.
    caption.text.text = "\xc3\xa9";
    OA_CHECK(at(draw(), 8, 14) == 0x83e0);
    name.text_colour = {};
    OA_CHECK(at(draw(), 8, 14) == 0xffff);

    // The installed font has no Cyrillic, so the bundled fonts draw the whole name.
    const auto lit = [&](const auto& frame) {
        int count = 0;
        for (int y = name.y; y < name.y + name.height; ++y)
            for (int x = name.x; x < name.x + name.width; ++x)
                count += (at(frame, x, y) & 0x7fff) != 0;
        return count;
    };
    caption.text.text = "\xd0\x96";
    OA_CHECK(lit(draw()) > 12);
    oa::kingdoms::present::surface::Frame screen(8, 8);
    const auto width = [&](const char* text) {
        return cache.text_width(store, screen, "row.gaf", text);
    };
    OA_CHECK(width("AA") == 2);
    OA_CHECK(width("\xc3\xa9") == 1);
    OA_CHECK(width("\xd0\x96") > 4);
    OA_CHECK(width("\xd0\x96\xd0\x96") == 2 * width("\xd0\x96"));
    // A plain letter beside it keeps its own shape, and a bold font's stand-in is bold.
    OA_CHECK(width("W\xd0\x96") > width("?\xd0\x96"));
    OA_CHECK(cache.text_width(store, screen, "b_row.gaf", "\xd0\x96") > width("\xd0\x96"));
    OA_CHECK(cache.text_width(store, screen, "absent.gaf", "A") == 0);

    // A name at the screen's edge is cut there.
    const auto line_lit = [&](const auto& frame, int y) {
        int count = 0;
        for (int x = 0; x < frame.width(); ++x)
            count += (at(frame, x, y) & 0x7fff) != 0;
        return count;
    };
    const auto whole = draw();
    const int top = name.y;
    for (const int moved : {-8, 26}) {
        name.y = top + moved;
        const auto cut = draw();
        // The first and the last row of the screen; the mark and the icon stay above row 5.
        const int row = moved < 0 ? 0 : 39;
        OA_CHECK(line_lit(cut, row) == line_lit(whole, row - moved));
        OA_CHECK(line_lit(cut, row) > 0);
    }
    name.y = top;
    const auto column_lit = [&](const auto& frame, int x) {
        int count = 0;
        for (int y = 5; y < frame.height(); ++y)
            count += (at(frame, x, y) & 0x7fff) != 0;
        return count;
    };
    const int side = name.x;
    for (const int moved : {-12, 26}) {
        name.x = side + moved;
        const auto cut = draw();
        const int column = moved < 0 ? 0 : 39;
        OA_CHECK(column_lit(cut, column) == column_lit(whole, column - moved));
        OA_CHECK(column_lit(cut, column) > 0);
        // Nothing comes back in on the other side.
        OA_CHECK(column_lit(cut, 39 - column) == 0);
    }
    name.x = side;

    // Only a framed window is filled, and only when it asks for it.
    name.fill_client = 1;
    name.colour = {3, {248, 0, 0, 255}};
    root.children[0].fill_client = 0;
    caption.text.text = "A";
    const auto plain = draw();
    OA_CHECK(at(plain, 8, 14) == 0xffff);
    OA_CHECK(at(plain, 20, 20) == 0);
    OA_CHECK(at(plain, 1, 1) == 0);

    picture.sequence.text = "absent";
    OA_CHECK(picture_count(store, cache, picture) == 0);
    {
        oa::kingdoms::present::surface::Frame refused(40, 40);
        OA_CHECK(
            draw_controls(store, root, refused, cache).problem ==
            "The picture anims/ranks/icons.tsf has no frame 0 of absent."
        );
    }
    picture.sequence.text = "icons";

    picture.frame = 1;
    oa::kingdoms::present::surface::Frame frame(40, 40);
    OA_CHECK(
        draw_controls(store, root, frame, cache).problem ==
        "The picture anims/ranks/icons.tsf has no frame 1 of icons."
    );
    // A released list is read again.
    const char* layer = "[Layer0]\n{\nXColor = 9;\nFilename = one.png;\n}\n";
    std::ofstream(folder / "anims/ranks/icons.tsf") << "[Icons]\n{\n[Frame0]\n{\n"
                                                    << layer << "}\n[Frame1]\n{\n"
                                                    << layer << "}\n}\n";
    OA_CHECK(picture_count(store, cache, picture) == 1);
    cache.release_pictures();
    OA_CHECK(picture_count(store, cache, picture) == 2);
    std::filesystem::remove_all(folder);
}

/// A list's pictures may decode to 64 MiB together, and a list past that is refused.
void a_list_holds_a_bounded_number_of_pixels() {
    using namespace oa::kingdoms::app;
    namespace png = oa::formats::png;
    constexpr uint32_t width = 8192, height = 4096;
    const auto folder = oa::test::make_scratch_directory("kingdoms-list-limit");
    std::filesystem::create_directories(folder / "anims");
    const auto save = [&](const char* name, uint32_t wide, uint32_t high) {
        const std::vector<uint8_t> rows(std::size_t{wide} * high);
        const std::vector<png::Rgb> palette(png::k_max_palette_entries);
        png::Image image{};
        image.header.width = wide;
        image.header.height = high;
        image.header.bit_depth = 8;
        image.header.color_type = png::ColorType::palette;
        image.palette = palette;
        image.rows = rows;
        std::vector<uint8_t> bytes;
        OA_CHECK(png::write(image, &bytes));
        write_resource(folder / "anims" / name, bytes);
    };
    save("half.png", width, height);
    save("dot.png", 1, 1);
    const auto list = [&](const char* name, std::initializer_list<const char*> pictures) {
        std::ofstream out(folder / "anims" / name);
        out << "[Shown]\n{\n[Frame0]\n{\n";
        int layer = 0;
        for (const char* picture : pictures)
            out << "[Layer" << layer++ << "]\n{\nFilename = " << picture << ";\n}\n";
        out << "}\n}\n";
    };
    list("full.tsf", {"half.png", "half.png"});
    list("over.tsf", {"half.png", "half.png", "dot.png"});
    oa::AssetStore store(folder);
    oa::formats::gui::Widget root;
    auto& window = root.children.emplace_back();
    window.kind = oa::formats::gui::Kind::window;
    auto& picture = window.frames.emplace_back();
    picture.sequence.text = "Shown";
    oa::kingdoms::present::surface::Frame frame(4, 4);
    {
        PictureCache cache;
        picture.gaf.text = "full.tsf";
        OA_CHECK(draw_controls(store, root, frame, cache).problem.empty());
    }
    PictureCache cache;
    picture.gaf.text = "over.tsf";
    OA_CHECK(
        draw_controls(store, root, frame, cache).problem ==
        "The picture anims/dot.png could not be read."
    );
    std::filesystem::remove_all(folder);
}

/// The columns from the first to the last that hold a colour, or -1 and -1.
std::pair<int32_t, int32_t>
columns_of(const oa::kingdoms::present::surface::Frame& frame, uint16_t colour) {
    std::pair<int32_t, int32_t> found{-1, -1};
    for (int32_t x = 0; x < frame.width(); ++x) {
        for (int32_t y = 0; y < frame.height(); ++y) {
            if (frame.pixels()[static_cast<std::ptrdiff_t>(y) * frame.stride() + x] != colour)
                continue;
            if (found.first < 0)
                found.first = x;
            found.second = x;
        }
    }
    return found;
}

/// A line to type in shows its text and, while it takes the keys, its caret.
void a_typed_line_shows_its_caret() {
    using namespace oa::kingdoms::app;
    using stand_in::GafFrame;
    using oa::kingdoms::present::surface::Frame;
    const auto folder = oa::test::make_scratch_directory("kingdoms-typed-line");
    std::filesystem::create_directory(folder / "fonts");
    // Every letter is a white block of four pixels by eight.
    const std::vector<GafFrame> glyphs(256, GafFrame{4, 8, 0, 8, 9, std::vector<uint8_t>(32, 1)});
    write_resource(folder / "fonts/line.gaf", stand_in::gaf_file("Line", glyphs));
    write_resource(folder / "fonts/line.pcx", stand_in::palette_picture({{1, 248, 248, 248}}));
    oa::AssetStore store(folder);
    PictureCache cache;
    oa::formats::gui::Widget root;
    auto& line = root.children.emplace_back();
    line.kind = oa::formats::gui::Kind::single_edit;
    line.font.name.text = "line.gaf";
    line.x = 10;
    line.y = 4;
    line.width = 60;
    line.height = 20;
    line.inset = 5;
    line.text_width = 16;
    line.text_colour.component[0] = 255;
    for (int channel = 1; channel <= 3; ++channel)
        line.text_colour.component[channel] = 192;
    // Five bits a channel. A picture's pixels also carry the mark that they are drawn. The
    // caret is one shade darker than its colour, as on the original's screens.
    constexpr uint16_t grey = 0x5ef7, white = 0xffff;
    const auto draw = [&](std::string_view text, int32_t caret, bool active) {
        line.edit_text.text = text;
        line.caret = caret;
        line.active = active;
        Frame frame(80, 32);
        std::fill_n(frame.pixels(), frame.pixel_count(), uint16_t{0});
        OA_CHECK(draw_controls(store, root, frame, cache).problem.empty());
        return frame;
    };
    const std::pair<int32_t, int32_t> nowhere{-1, -1};

    // An empty line that takes the keys shows a caret two pixels wide at its start.
    const auto start = columns_of(draw("", 0, true), grey);
    OA_CHECK(start.first >= line.x && start.second <= line.x + line.inset + 1);
    OA_CHECK(start.second - start.first == 1);
    OA_CHECK(columns_of(draw("", 0, false), grey) == nowhere);

    // The caret stands where the next letter goes.
    const auto written = draw("abcd", 4, true);
    const auto letters = columns_of(written, white);
    const auto end = columns_of(written, grey);
    OA_CHECK(letters.first >= line.x && letters.second > letters.first);
    OA_CHECK(end.second - end.first == 1 && end.first >= letters.second - 1);
    OA_CHECK(columns_of(draw("abcd", 0, true), grey) == start);
    const auto middle = columns_of(draw("abcd", 2, true), grey);
    OA_CHECK(middle.first > start.first && middle.first < end.first);
    OA_CHECK(columns_of(draw("abcd", 4, false), grey) == nowhere);

    // A text wider than the line keeps its caret and stays inside.
    const std::string wide(40, 'a');
    for (const int32_t caret : {0, 20, 40}) {
        const auto frame = draw(wide, caret, true);
        const auto shown = columns_of(frame, white);
        const auto mark = columns_of(frame, grey);
        OA_CHECK(mark != nowhere);
        OA_CHECK(shown.first >= line.x && shown.second < line.x + line.width);
        OA_CHECK(mark.first >= line.x && mark.second < line.x + line.width);
    }
    std::filesystem::remove_all(folder);
}

void a_run_draws_the_frames_it_is_given() {
    using oa::kingdoms::app::another_frame;
    const std::optional<std::size_t> none;
    for (const bool window : {false, true}) {
        OA_CHECK(another_frame(3, 0, window));
        OA_CHECK(another_frame(3, 2, window));
        OA_CHECK(!another_frame(3, 3, window));
        OA_CHECK(!another_frame(3, 4, window));
        OA_CHECK(another_frame(1, 0, window));
        OA_CHECK(!another_frame(1, 1, window));
    }
    // Without a limit, a run with no window draws one frame; a window's
    // events decide.
    OA_CHECK(another_frame(none, 0, false));
    OA_CHECK(!another_frame(none, 1, false));
    OA_CHECK(another_frame(none, 0, true));
    OA_CHECK(another_frame(none, 5, true));
}

int32_t covered_pixels(const oa::kingdoms::present::surface::Frame& frame) {
    int32_t covered = 0;
    for (int32_t y = 0; y < frame.height(); ++y) {
        const auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        for (int32_t x = 0; x < frame.width(); ++x)
            if (row[x] != 0)
                ++covered;
    }
    return covered;
}

/// Cursor size changes the cursor drawn in a menu, which a battle draws the same way.
void cursor_size_changes_the_pointer() {
    using namespace oa::kingdoms::app;
    using stand_in::GafFrame;
    const auto folder = oa::test::make_scratch_directory("kingdoms-cursor-size");
    const auto anims = folder / "anims";
    std::filesystem::create_directories(anims);
    GafFrame pointer{2, 2, 0, 0, 0, {1, 1, 1, 1}};
    write_resource(anims / "cursors.gaf", stand_in::gaf_file("cursornormal", {pointer}));
    write_resource(anims / "cursors.pcx", stand_in::palette_picture({{1, 255, 255, 255}}));
    oa::AssetStore store(folder);
    PictureCache cache;
    oa::kingdoms::present::surface::Frame small(16, 16);
    oa::present::set_drawn_cursor_percent(100);
    OA_CHECK(draw_cursor(store, small, 4, 4, cache).empty());
    const int32_t at_own_size = covered_pixels(small);
    oa::kingdoms::present::surface::Frame large(16, 16);
    oa::present::set_drawn_cursor_percent(200);
    OA_CHECK(draw_cursor(store, large, 4, 4, cache).empty());
    OA_CHECK(covered_pixels(large) > at_own_size);
    oa::present::set_drawn_cursor_percent(100);
}

void names_are_compared_ignoring_case() {
    using oa::kingdoms::app::same_name;
    OA_CHECK(same_name("PlayStory", "playstory"));
    OA_CHECK(same_name("", ""));
    OA_CHECK(same_name("AZ", "az"));
    OA_CHECK(!same_name("Z", "["));
    OA_CHECK(!same_name("PlayStory", "PlayStor"));
    OA_CHECK(!same_name("Exit", "Exiz"));
    OA_CHECK(!same_name("[", "{"));
}

} // namespace

int main() {
    help_uses_the_fonts_pictures();
    font_limits();
    button_picture();
    list_rows_show_colour_icons_and_other_scripts();
    a_list_holds_a_bounded_number_of_pixels();
    a_typed_line_shows_its_caret();
    a_run_draws_the_frames_it_is_given();
    names_are_compared_ignoring_case();
    cursor_size_changes_the_pointer();
    return oa::test::check_exit_status();
}
