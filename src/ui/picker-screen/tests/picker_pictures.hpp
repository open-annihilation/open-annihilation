// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pictures of both pickers' draw tests: the installed game's fonts, a
// picture with a margin round the window, and the checks each one is held to.
#pragma once

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/png.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/present/game_text.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_assets.hpp"
#include "oa/test/game_data.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/picker_screen/window.hpp"
#include "picker_checks.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <ios>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace picker_pictures {

namespace kit = oa::ui::kit;
namespace picker_screen = oa::ui::picker_screen;
namespace library = oa::ui::library;
namespace languages = oa::data::languages;
namespace renderer = oa::ui::frontend_renderer;
namespace png = oa::formats::png;
namespace text_font = oa::platform::text_font;
using picker_checks::outside_window;
using picker_checks::texts_not_fitting;

/// Lays a picker out for a frame, measured in the given fonts.
using Layout = std::function<kit::DisplayList(const kit::Frame&, const kit::Fonts&)>;

/// One picture.
struct Scene {
    const char* name{};     ///< the file's name after the picker's
    kit::Viewport window{}; ///< the window it is laid out for
    Layout layout{};        ///< what it shows
};

/// The pictures of one picker.
struct Album {
    const char* picker{};        ///< the picker, as its test and its files are named
    const char* reason{};        ///< what the installed game's files are needed for
    std::vector<Scene> scenes{}; ///< the pictures
    /// More checks in the game's fonts, after the pictures.
    std::function<void(const kit::Fonts&)> more{};
};

/// The catalogue the languages are read from. Null shows English.
inline const languages::InterfaceText* catalogue = nullptr;

/// The points of margin drawn round the window, which nothing may touch.
inline constexpr int32_t margin_points = 4;
/// The colour the picture starts as. Only this test names it; the screen uses kit tokens.
inline constexpr oa::ui::paint::Rgba untouched{0x12, 0x34, 0x56, 0xff};

/// Draws a line in the modern fonts, as the game does for the characters its
/// fonts lack.
///
/// @param context the font stack
/// @param text the line, in UTF-8
/// @param face the game font it stands in for
/// @param scale screen pixels to a game pixel
/// @param size the text size, in percent
/// @return the line's mask; null when the fonts cannot draw it
inline std::shared_ptr<const oa::present::TextMask> draw_modern(
    void* context, std::string_view text, oa::present::TextFace face, int32_t scale, int32_t size
) {
    auto& stack = *static_cast<text_font::FontStack*>(context);
    if (text.empty() || text.size() > text_font::max_text_bytes)
        return nullptr;
    const bool label = face == oa::present::TextFace::label;
    const int32_t face_pixels =
        face == oa::present::TextFace::message  ? text_font::message_log_pixel_size
        : face == oa::present::TextFace::status ? text_font::status_readout_pixel_size
                                                : text_font::label_pixel_size;
    text_font::Style style;
    style.pixel_size = std::clamp(
        oa::present::face_pixel_size(face_pixels, scale, size),
        int32_t{1},
        text_font::max_pixel_size
    );
    style.weight = label ? text_font::Weight::regular : text_font::Weight::bold;
    style.rendering = text_font::Rendering::mono;
    const auto drawn = stack.draw(text, style);
    const auto placements = stack.layout(text, style);
    const auto characters = text_font::decode_utf8(text);
    if (!drawn || !placements || !characters)
        return nullptr;
    auto mask = std::make_shared<oa::present::TextMask>();
    mask->width = drawn->width;
    mask->height = drawn->height;
    mask->baseline = drawn->baseline;
    mask->origin = drawn->origin;
    mask->advance = drawn->advance;
    mask->alpha = drawn->alpha;
    std::size_t placed = 0;
    int32_t pen = 0;
    for (const char32_t character : *characters) {
        if (!text_font::is_invisible(character) && placed < placements->size()) {
            const auto& placement = (*placements)[placed++];
            pen = placement.pen + placement.advance;
        }
        mask->character_ends.push_back(pen);
    }
    return mask;
}

/// Looks a word up in the installed interface catalogue.
///
/// @param context unused
/// @param english the English word
/// @return the catalogue's text; the view stays valid until the language changes
inline std::string_view catalogue_shown(void* /*context*/, std::string_view english) {
    return languages::interface_text(english);
}

/// Reads a file whole.
///
/// @param path the file
/// @return its bytes; empty when it cannot be read
inline std::string read_file(const char* path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

/// A drawing of a scene.
struct Drawing {
    renderer::Surface surface{}; ///< the picture, the margin round the window
    int32_t scale{1};            ///< pixels a point
    kit::Point window{};         ///< the window's size, in points
    kit::DisplayList list{};     ///< what was drawn
};

/// Draws a scene once.
///
/// @param scene the scene
/// @param measured the fonts
/// @return the drawing
inline Drawing draw_scene(const Scene& scene, const kit::Fonts& measured) {
    const kit::Frame frame = kit::frame_of(scene.window);
    Drawing drawing;
    drawing.scale = frame.scale_percent / 100;
    drawing.window = picker_screen::window_size(frame);
    drawing.list = scene.layout(frame, measured);
    const int32_t width = (drawing.window.x + 2 * margin_points) * drawing.scale;
    const int32_t height = (drawing.window.y + 2 * margin_points) * drawing.scale;
    drawing.surface.width = static_cast<uint32_t>(width);
    drawing.surface.height = static_cast<uint32_t>(height);
    drawing.surface.rgb.resize(
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3
    );
    for (std::size_t at = 0; at < drawing.surface.rgb.size(); at += 3) {
        drawing.surface.rgb[at] = untouched.r;
        drawing.surface.rgb[at + 1] = untouched.g;
        drawing.surface.rgb[at + 2] = untouched.b;
    }
    kit::Canvas canvas{.tones = &kit::olive_tones};
    canvas.surface = &drawing.surface;
    canvas.placement = {
        margin_points * drawing.scale, margin_points * drawing.scale, drawing.scale, {}
    };
    canvas.fonts = &measured;
    picker_screen::draw_picker(canvas, drawing.list, drawing.window);
    return drawing;
}

/// Tells whether a pixel keeps the colour it started as.
///
/// @param drawing the drawing
/// @param x the column, in pixels
/// @param y the row, in pixels
/// @return true when nothing drew there
inline bool kept(const Drawing& drawing, int32_t x, int32_t y) {
    const std::size_t at =
        (static_cast<std::size_t>(y) * drawing.surface.width + static_cast<std::size_t>(x)) * 3;
    return drawing.surface.rgb[at] == untouched.r && drawing.surface.rgb[at + 1] == untouched.g &&
           drawing.surface.rgb[at + 2] == untouched.b;
}

/// Checks that the margin keeps its colour and that every pixel of the window was drawn.
///
/// @param scene the scene
/// @param drawing its drawing
inline void check_edges(const Scene& scene, const Drawing& drawing) {
    const int32_t column = margin_points * drawing.scale;
    const int32_t right = column + drawing.window.x * drawing.scale;
    const int32_t top = margin_points * drawing.scale;
    const int32_t bottom = top + drawing.window.y * drawing.scale;
    std::size_t outside = 0;
    std::size_t blank = 0;
    for (int32_t y = 0; y < static_cast<int32_t>(drawing.surface.height); ++y) {
        for (int32_t x = 0; x < static_cast<int32_t>(drawing.surface.width); ++x) {
            const bool in_window = x >= column && x < right && y >= top && y < bottom;
            const bool untouched_here = kept(drawing, x, y);
            if (!in_window && !untouched_here)
                ++outside;
            if (in_window && untouched_here)
                ++blank;
        }
    }
    if (outside != 0)
        std::fprintf(stderr, "%s: %zu pixels drawn outside the window\n", scene.name, outside);
    if (blank != 0)
        std::fprintf(stderr, "%s: %zu pixels of the window not drawn\n", scene.name, blank);
    OA_CHECK(outside == 0);
    OA_CHECK(blank == 0);
}

/// Writes a drawing's window as a PNG file.
///
/// @param drawing the drawing
/// @param path the file
/// @return true when it was written
inline bool write_window(const Drawing& drawing, const std::filesystem::path& path) {
    const auto width = static_cast<std::size_t>(drawing.window.x * drawing.scale);
    const auto height = static_cast<std::size_t>(drawing.window.y * drawing.scale);
    const auto margin = static_cast<std::size_t>(margin_points * drawing.scale);
    std::vector<uint8_t> rows;
    rows.reserve(width * height * 3);
    for (std::size_t y = 0; y < height; ++y) {
        const std::size_t start = ((y + margin) * drawing.surface.width + margin) * 3;
        rows.insert(
            rows.end(),
            drawing.surface.rgb.begin() + static_cast<std::ptrdiff_t>(start),
            drawing.surface.rgb.begin() + static_cast<std::ptrdiff_t>(start + width * 3)
        );
    }
    png::Header header;
    header.width = static_cast<uint32_t>(width);
    header.height = static_cast<uint32_t>(height);
    header.bit_depth = 8;
    header.color_type = png::ColorType::rgb;
    std::vector<uint8_t> file;
    if (!png::write(png::Image{header, {}, rows}, &file))
        return false;
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(
        reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size())
    );
    return static_cast<bool>(output);
}

/// Returns a window's viewport at a scale.
///
/// @param width the canvas's width, in pixels
/// @param height the canvas's height, in pixels
/// @param percent the scale, as a percentage
/// @return the viewport
[[nodiscard]] inline kit::Viewport window_of(int32_t width, int32_t height, int32_t percent) {
    kit::Viewport viewport;
    viewport.width = width;
    viewport.height = height;
    viewport.scale_percent = percent;
    return viewport;
}

/// Changes the interface to a language of the catalogue.
///
/// @param tag the language's tag
/// @return the lookup of its texts; it shows the English when there is no
///     such language or no catalogue is read
[[nodiscard]] inline library::TextHooks texts_in(const char* tag) {
    library::TextHooks text;
    const languages::Language* language = languages::find_by_tag(tag);
    if (language != nullptr && catalogue != nullptr) {
        languages::set_interface_language(catalogue, *language);
        text.shown = catalogue_shown;
    }
    return text;
}

/// Runs a draw test: reads its arguments, draws each picture twice, checks
/// that the two are the same, that nothing lies outside the window, that all
/// of the window is drawn and that the texts fit, and writes the pictures
/// when `--frames DIR` asks for them.
///
/// @param argc the number of arguments
/// @param argv the arguments: `--data INTERFACE_TDF [--frames DIR]`
/// @param album the pictures
/// @return the test's exit status
[[nodiscard]] inline int run(int argc, char** argv, const Album& album) {
    std::optional<std::filesystem::path> frames;
    std::optional<std::filesystem::path> catalogue_path;
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument = argv[index];
        if (argument == "--frames" && index + 1 < argc)
            frames = std::filesystem::path(argv[++index]);
        else if (argument == oa::test::kGameDataSwitch)
            continue;
        else if (!argument.empty() && argument.front() != '-')
            catalogue_path = std::filesystem::path(argv[index]);
        else {
            std::fprintf(stderr, "draw: unexpected argument %s\n", argv[index]);
            return 2;
        }
    }
    if (!catalogue_path) {
        std::fprintf(
            stderr, "usage: oa-ui-%s-draw-test --data INTERFACE_TDF [--frames DIR]\n", album.picker
        );
        return 2;
    }
    languages::InterfaceText loaded;
    std::string error;
    const bool read = loaded.add(read_file(catalogue_path->string().c_str()), &error);
    if (!read)
        std::fprintf(stderr, "%s: %s\n", catalogue_path->string().c_str(), error.c_str());
    OA_CHECK(read);
    if (!read)
        return oa::test::check_exit_status();
    catalogue = &loaded;
    oa::AssetStore assets = oa::test::require_game_assets(album.reason);
    const kit::Fonts measured = kit::load_game_fonts(assets);
    const std::unique_ptr<text_font::FontStack> modern =
        text_font::FontStack::open(text_font::bundled_font_directory());
    if (modern) {
        oa::present::GameTextHooks hooks;
        hooks.context = modern.get();
        hooks.draw = draw_modern;
        oa::present::set_game_text_hooks(hooks);
    } else {
        std::printf(
            "draw: no modern fonts beside the test; the characters the game's fonts lack are not "
            "drawn\n"
        );
    }
    if (frames) {
        std::error_code directory_error;
        std::filesystem::create_directories(*frames, directory_error);
        if (directory_error) {
            std::fprintf(stderr, "draw: cannot make %s\n", frames->string().c_str());
            return 1;
        }
    }

    for (const Scene& scene : album.scenes) {
        const Drawing first = draw_scene(scene, measured);
        const Drawing second = draw_scene(scene, measured);
        if (first.surface.rgb != second.surface.rgb)
            std::fprintf(stderr, "%s: two drawings differ\n", scene.name);
        OA_CHECK(first.surface.rgb == second.surface.rgb);
        check_edges(scene, first);
        for (const std::string& problem : outside_window(first.list, first.window)) {
            std::fprintf(stderr, "%s: %s lies outside the window\n", scene.name, problem.c_str());
            ++oa::test::failed_checks();
        }
        for (const std::string& problem : texts_not_fitting(first.list, measured)) {
            std::fprintf(stderr, "%s: %s does not fit\n", scene.name, problem.c_str());
            ++oa::test::failed_checks();
        }
        if (frames) {
            const std::filesystem::path path =
                *frames / (std::string(album.picker) + "-" + scene.name + ".png");
            const bool written = write_window(first, path);
            if (!written)
                std::fprintf(stderr, "draw: cannot write %s\n", path.string().c_str());
            OA_CHECK(written);
        }
    }
    if (album.more)
        album.more(measured);
    oa::present::set_game_text_hooks({});
    languages::set_interface_language(nullptr, languages::english());
    return oa::test::check_exit_status();
}

} // namespace picker_pictures
