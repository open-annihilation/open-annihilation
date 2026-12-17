// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu font loading, frame limits and control names.
#include "run_frames.hpp"
#include "menu_controls.hpp"
#include "stand_in_menu.hpp"

#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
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
    a_run_draws_the_frames_it_is_given();
    names_are_compared_ignoring_case();
    return oa::test::check_exit_status();
}
