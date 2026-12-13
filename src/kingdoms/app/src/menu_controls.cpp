// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's controls as they rest, drawn over its background: their
// pictures from the installation's picture files and a static control's
// text in its font, through the interface expand and a keyed copy.

#include "menu_controls.hpp"

#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/present/drawing/copy.hpp"

#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <iterator>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

namespace gaf = oa::formats::gaf;
namespace gui = oa::formats::gui;
namespace fnt = oa::formats::fnt;
namespace palette = oa::kingdoms::present::palette;
using oa::kingdoms::present::surface::Frame;

/// The folder a control's picture file is read from.
constexpr std::string_view kPictureFolder = "anims/";

/// The folder a control's font is read from.
constexpr std::string_view kFontFolder = "fonts/";

/// The bytes a caption is drawn from, its end included: a longer caption is
/// cut.
constexpr std::size_t kCaptionBytes = 0x300;

/// The main menu's movie buttons. They carry no picture of their own and
/// show a movie of the menu's when the pointer is over them.
constexpr std::string_view kMovieButtons[] = {
    "PlayStory",
    "PlayPlayer",
    "PlayComputer",
    "Credits",
};

/// The word a control's kind is described by.
std::string_view kind_word(gui::Kind kind) noexcept {
    switch (kind) {
    case gui::Kind::window:
        return "window";
    case gui::Kind::dialog:
        return "dialog";
    case gui::Kind::panel:
        return "panel";
    case gui::Kind::gadget:
        return "gadget";
    case gui::Kind::button:
        return "button";
    case gui::Kind::check_box:
        return "check box";
    case gui::Kind::dock_bar:
        return "dock bar";
    case gui::Kind::edit_box:
        return "edit box";
    case gui::Kind::grid_box:
        return "grid box";
    case gui::Kind::group_box:
        return "group box";
    case gui::Kind::framed_window:
        return "framed window";
    case gui::Kind::drag_window:
        return "drag window";
    case gui::Kind::slider:
        return "slider";
    case gui::Kind::plain_button:
        return "plain button";
    case gui::Kind::scroll_button:
        return "scroll button";
    case gui::Kind::list_box:
        return "list box";
    case gui::Kind::progress:
        return "progress bar";
    case gui::Kind::radio_button:
        return "radio button";
    case gui::Kind::stage_button:
        return "stage button";
    case gui::Kind::static_widget:
        return "static";
    case gui::Kind::page_control:
        return "page control";
    case gui::Kind::single_edit:
        return "single edit";
    }
    return "control";
}

/// A picture file, read once, with its colours.
struct PictureFile {
    gaf::Archive archive;
    oa::formats::palette_sets::Palette colours{};
    bool coloured{false};
};

} // namespace

/// The picture files and fonts read so far, each read once.
struct PictureCache::Parts {
    std::map<std::string, std::unique_ptr<PictureFile>> pictures;
    std::map<std::string, std::unique_ptr<fnt::Font>> fonts;
};

namespace {

/// One drawing into a frame, with the files read so far.
struct Drawing {
    Drawing(oa::AssetStore& files, Frame& target, PictureCache::Parts& read)
        : store(files), frame(target), pictures(read.pictures), fonts(read.fonts) {}

    oa::AssetStore& store;
    Frame& frame;
    std::map<std::string, std::unique_ptr<PictureFile>>& pictures;
    std::map<std::string, std::unique_ptr<fnt::Font>>& fonts;
    std::string problem;
};

/// Stores an indexed picture as an interface picture and copies it into the
/// frame with its first pixel at (x, y), leaving out its keyed samples.
void draw_indexed(
    Frame& frame,
    std::span<const uint8_t> indices,
    int32_t width,
    int32_t height,
    uint8_t key,
    std::span<const uint8_t> colours,
    int32_t x,
    int32_t y
) {
    std::vector<uint8_t> copy(indices.begin(), indices.end());
    palette::IndexedPicture source{};
    source.width = width;
    source.height = height;
    source.key = key;
    source.indices = copy.data();
    source.bytes = static_cast<int32_t>(copy.size());
    Frame picture(width, height);
    palette::expand_interface(source, colours, picture, 0, 0, nullptr);
    oa::present::drawing::copy_surface_keyed(
        oa::kingdoms::present::output::FrameAccess{},
        frame,
        picture,
        x,
        y,
        palette::transparent_sample
    );
}

/// Reads a picture file, once, with its colours.
const PictureFile* picture_file(Drawing& drawing, const std::string& file) {
    auto& slot = drawing.pictures[file];
    if (slot)
        return slot.get();
    const auto bytes = drawing.store.read_if_present(file);
    if (!bytes) {
        drawing.problem = "The picture " + file + " is not in this installation.";
        return nullptr;
    }
    auto parsed =
        gaf::parse(bytes->bytes, gaf::PixelData::decoded, UINT16_MAX, gaf::Game::kingdoms);
    if (!parsed.ok()) {
        drawing.problem = "The picture " + file + " could not be read.";
        return nullptr;
    }
    auto loaded = std::make_unique<PictureFile>();
    loaded->archive = std::move(*parsed.archive);
    if (const auto colours = fnt::picture_palette(drawing.store, file)) {
        loaded->colours = *colours;
        loaded->coloured = true;
    }
    slot = std::move(loaded);
    return slot.get();
}

/// Draws the frame a control names with its origin at (x, y).
bool draw_named(Drawing& drawing, const gui::Frame& named, int32_t x, int32_t y) {
    const std::string file = std::string(kPictureFolder) + named.gaf.text;
    const PictureFile* picture = picture_file(drawing, file);
    if (picture == nullptr)
        return false;
    if (named.sequence.text.empty()) {
        drawing.problem =
            "The picture " + file + " is named without a sequence, which is not implemented.";
        return false;
    }
    const auto sequence = std::find_if(
        picture->archive.sequences.begin(),
        picture->archive.sequences.end(),
        [&](const gaf::Sequence& each) { return same_name(each.name, named.sequence.text); }
    );
    const gaf::Frame* chosen = sequence == picture->archive.sequences.end()
                                   ? nullptr
                                   : gaf::frame_at(&*sequence, named.frame);
    if (chosen == nullptr) {
        drawing.problem = "The picture " + file + " has no frame " + std::to_string(named.frame) +
                          " of " + named.sequence.text + ".";
        return false;
    }
    const auto rendered = gaf::render_normal(*chosen);
    if (!rendered.ok()) {
        drawing.problem = "The picture " + file + " could not be drawn.";
        return false;
    }
    if (!picture->coloured) {
        drawing.problem = "The picture " + file + " has no colours in this installation.";
        return false;
    }
    const auto& drawn = *rendered.frame;
    draw_indexed(
        drawing.frame,
        drawn.pixels,
        drawn.width,
        drawn.height,
        drawn.transparency_index,
        picture->colours,
        x - drawn.origin_x,
        y - drawn.origin_y
    );
    return true;
}

/// Reads a font, once, with its kerning and colours.
const fnt::Font* font_file(Drawing& drawing, std::string_view name) {
    const std::string file = std::string(kFontFolder) + std::string(name);
    auto& slot = drawing.fonts[file];
    if (slot)
        return slot.get();
    if (!drawing.store.read_if_present(file)) {
        drawing.problem = "The font " + file + " is not in this installation.";
        return nullptr;
    }
    auto loaded = fnt::load_text_font(drawing.store, file);
    if (!loaded.ok()) {
        drawing.problem = "The font " + file + " could not be read.";
        return nullptr;
    }
    slot = std::make_unique<fnt::Font>(std::move(*loaded.value));
    return slot.get();
}

/// The frame a control names for the state it opens in, if it names one.
const gui::Frame* state_frame(const gui::Widget& control) noexcept {
    if (control.state < 0 || static_cast<std::size_t>(control.state) >= control.frames.size())
        return nullptr;
    const gui::Frame& named = control.frames[static_cast<std::size_t>(control.state)];
    return named.gaf.text.empty() ? nullptr : &named;
}

/// The caption a control shows for the state it opens in, and its style.
std::pair<std::string, int32_t> state_caption(const gui::Widget& control) {
    if (same_name(control.name.text, version_control) && control.state == version_state)
        return {std::string(version_text), 0};
    if (control.state < 0 || static_cast<std::size_t>(control.state) >= control.texts.size())
        return {};
    const gui::Caption& caption = control.texts[static_cast<std::size_t>(control.state)];
    return {caption.text.text, caption.alignment};
}

/// Draws one control and returns its line, or an empty line with the
/// drawing's problem set.
std::string draw_control(Drawing& drawing, const gui::Widget& control) {
    std::string line = "Control " + control.name.text + ": " +
                       std::string(kind_word(control.kind)) + " at " + std::to_string(control.x) +
                       "," + std::to_string(control.y) + ", " + std::to_string(control.width) +
                       "x" + std::to_string(control.height) + ", state " +
                       std::to_string(control.state) + " of " + std::to_string(control.state_count);
    const gui::Frame* named = state_frame(control);
    if (named != nullptr)
        line += ", picture " + named->gaf.text + " " + named->sequence.text + " frame " +
                std::to_string(named->frame);
    else
        line += ", no picture";
    const bool movie =
        std::any_of(std::begin(kMovieButtons), std::end(kMovieButtons), [&](auto name) {
            return same_name(control.name.text, name);
        });
    if (movie)
        return line + ": the main menu makes it a movie button, which draws nothing at rest.";

    const bool is_static = control.kind == gui::Kind::static_widget;
    const bool drawable =
        is_static || control.kind == gui::Kind::button || control.kind == gui::Kind::window;
    const auto [text, style] = state_caption(control);
    if (is_static) {
        line += ", font " + (control.font.name.text.empty() ? "none" : control.font.name.text);
        line += text.empty() ? ", no text" : ", text \"" + text + "\"";
    }
    if (!drawable)
        return line + ": " + std::string(kind_word(control.kind)) + " controls are not drawn.";

    bool picture_drawn = false;
    if (named != nullptr) {
        if (!draw_named(drawing, *named, control.x, control.y))
            return {};
        picture_drawn = true;
    }
    bool text_drawn = false;
    if (is_static && !text.empty()) {
        if (control.font.name.text.empty()) {
            drawing.problem = "The control " + control.name.text + " has text and no font.";
            return {};
        }
        const fnt::Font* font = font_file(drawing, control.font.name.text);
        if (font == nullptr)
            return {};
        if (!draw_caption(
                drawing.frame,
                *font,
                control.x,
                control.y,
                control.width,
                control.height,
                text,
                style
            )) {
            drawing.problem =
                "The font of " + control.name.text + " has no colours in this installation.";
            return {};
        }
        text_drawn = true;
    }
    if (picture_drawn && text_drawn)
        line += ": its picture and text are drawn";
    else if (picture_drawn)
        line += ": its picture is drawn";
    else if (text_drawn)
        line += ": its text is drawn";
    else
        line += ": nothing is drawn";
    if (!control.children.empty())
        line += "; the controls inside it are not drawn";
    return line + ".";
}

/// The step a character's glyph advances the pen: its width, the size of
/// its x origin and the font's tracking (numeral tracking for a digit); 0
/// for a byte without a glyph.
int32_t glyph_advance(const fnt::Font& font, unsigned char c) {
    const auto& glyph = font.glyphs[c];
    if (!glyph)
        return 0;
    int32_t origin = glyph->origin_x;
    if (origin < 0)
        origin = -origin;
    int32_t step = static_cast<int32_t>(glyph->width) + origin;
    if (font.kerning.present)
        step += c >= '0' && c <= '9' ? font.kerning.numeral_tracking : font.kerning.tracking;
    return step;
}

/// The kerning pair two bytes form; 0 without a kerning table.
int32_t pair_adjust(const fnt::Font& font, unsigned char first, unsigned char second) {
    if (!font.kerning.present)
        return 0;
    const auto found = font.kerning.pairs.find(
        static_cast<uint16_t>((static_cast<uint16_t>(first) << 8U) | second)
    );
    return found == font.kerning.pairs.end() ? 0 : found->second;
}

} // namespace

bool same_name(std::string_view left, std::string_view right) noexcept {
    const auto lower = [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    };
    return std::equal(left.begin(), left.end(), right.begin(), right.end(), [&](char a, char b) {
        return lower(a) == lower(b);
    });
}

PictureCache::PictureCache() : parts(std::make_unique<Parts>()) {
}

PictureCache::~PictureCache() = default;

int32_t wrap_caption(std::string& text, int32_t width, const fnt::Font& font) {
    const auto advance = [&](unsigned char c) { return glyph_advance(font, c); };
    const auto pair = [&](unsigned char first, unsigned char second) {
        return pair_adjust(font, first, second);
    };
    if (width < 1)
        return 0;
    if (text.empty())
        return 1;
    const auto byte_at = [&](std::size_t at) -> unsigned char {
        return at < text.size() ? static_cast<unsigned char>(text[at]) : 0;
    };
    int32_t breaks = 0;
    int32_t used = 0;
    std::size_t line_start = 0;
    std::size_t last_space = 0;
    std::size_t at = 0;
    do {
        const unsigned char c = byte_at(at);
        used += advance(c) + pair(c, byte_at(at + 1));
        if (used < width) {
            if (c == '\n') {
                used = 0;
                ++breaks;
            } else if (c == ' ') {
                last_space = at;
            }
        } else {
            if (last_space == line_start)
                return 0;
            used = 0;
            ++breaks;
            text[last_space] = '\n';
            at = last_space;
            line_start = last_space;
        }
        ++at;
    } while (byte_at(at) != 0);
    return breaks + 1;
}

DrawnControls draw_controls(oa::AssetStore& store, const gui::Widget& root, Frame& frame) {
    PictureCache cache;
    return draw_controls(store, root, frame, cache);
}

std::string
draw_cursor(oa::AssetStore& store, Frame& frame, int32_t x, int32_t y, PictureCache& cache) {
    Drawing drawing(store, frame, *cache.parts);
    gui::Frame named;
    named.gaf.text = std::string(cursor_file);
    named.sequence.text = std::string(cursor_sequence);
    if (!draw_named(drawing, named, x, y))
        return drawing.problem.empty() ? "The cursor could not be drawn." : drawing.problem;
    return {};
}

DrawnControls
draw_controls(oa::AssetStore& store, const gui::Widget& root, Frame& frame, PictureCache& cache) {
    Drawing drawing(store, frame, *cache.parts);
    DrawnControls drawn;
    for (const gui::Widget& control : root.children) {
        std::string line = draw_control(drawing, control);
        if (!drawing.problem.empty()) {
            DrawnControls refused;
            refused.problem = std::move(drawing.problem);
            return refused;
        }
        drawn.lines.push_back(std::move(line));
    }
    return drawn;
}

bool draw_caption(
    Frame& frame,
    const fnt::Font& font,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    std::string_view text,
    int32_t style
) {
    if (!font.palette)
        return false;
    // The caption is drawn from a copy of at most kCaptionBytes - 1 bytes,
    // which wrapping writes its line breaks into.
    std::string whole(text.substr(0, std::min({text.find('\0'), text.size(), kCaptionBytes - 1})));
    const auto byte_at = [&](std::size_t at) -> unsigned char {
        return at < whole.size() ? static_cast<unsigned char>(whole[at]) : 0;
    };
    const auto advance = [&](unsigned char c) { return glyph_advance(font, c); };
    const auto pair = [&](unsigned char first, unsigned char second) {
        return pair_adjust(font, first, second);
    };
    int32_t line_height = font.nominal_height;
    int32_t lines = 1;
    if ((style & caption_style::wrapped) != 0) {
        lines = wrap_caption(whole, width, font);
        if (lines == 0)
            return true;
        // Wrapped lines stand further apart: one and a half lines.
        if (lines > 1)
            line_height = font.nominal_height + font.nominal_height / 2;
    }
    int32_t row = y;
    if ((style & caption_style::top) == 0) {
        if ((style & caption_style::bottom) == 0)
            row = y + (height - lines * line_height) / 2;
        else
            row = y - lines * line_height + height;
    }
    if (whole.empty())
        return true;
    std::size_t start = 0;
    for (;;) {
        // Measure the line, counting the characters that fit the width.
        int32_t line_width = 0;
        std::size_t fitting = 0;
        std::size_t end = start;
        while (byte_at(end) != '\n' && byte_at(end) != 0) {
            const unsigned char c = byte_at(end);
            if (line_width < width)
                line_width += advance(c) + pair(c, byte_at(end + 1));
            ++end;
            if (line_width < width)
                ++fitting;
            else
                line_width = width;
        }
        int32_t pen = x;
        if ((style & caption_style::left) == 0) {
            if ((style & caption_style::right) == 0)
                pen = x + (width - line_width) / 2;
            else
                pen = x - line_width + width;
        }
        if (row >= y) {
            for (std::size_t at = start; at < start + fitting; ++at) {
                const unsigned char c = byte_at(at);
                const auto& glyph = font.glyphs[c];
                if (glyph && c != ' ' && c != '\n' && c != '\r')
                    draw_indexed(
                        frame,
                        glyph->pixels,
                        glyph->width,
                        glyph->height,
                        font.transparency_indices[c],
                        *font.palette,
                        pen - glyph->origin_x,
                        row - glyph->origin_y
                    );
                pen += advance(c) + pair(c, byte_at(at + 1));
            }
        }
        row += line_height;
        if (y + height < row + line_height)
            break;
        if (byte_at(end) == 0)
            break;
        start = end + 1;
    }
    return true;
}

} // namespace oa::kingdoms::app
