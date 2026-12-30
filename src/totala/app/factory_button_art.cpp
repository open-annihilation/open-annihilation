// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "factory_button_art.hpp"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace gaf = formats::gaf;

/// The Cloak button's pictures.
enum CloakPicture : std::size_t { visible, cloaked, mixed, blank, cloak_pictures };

/// Columns of the dark rim round a lamp, on its left.
constexpr int32_t lamp_rim = 2;
/// Rows of the letters on the game's order buttons.
constexpr std::size_t button_letter_rows = 9;
/// Columns between those letters beyond the font's own.
constexpr std::size_t extra_letter_gap = 1;
/// The first character code that is not ASCII.
constexpr uint8_t first_non_ascii = 0x80;

/// The columns a two-lamp button is made of.
struct Lamps {
    int32_t first{};  ///< the first lamp's left column, its rim included
    int32_t second{}; ///< the second lamp's, one past the first's right column
    int32_t end{};    ///< one past the second lamp's right column
};

/// Finds the two lamps: the columns right of the word whose light differs
/// between the pictures that light one each.
std::optional<Lamps>
find_lamps(const gaf::RenderedFrame& left_lit, const gaf::RenderedFrame& right_lit) {
    const int32_t width = left_lit.width;
    std::vector<int32_t> starts;
    bool inside = false;
    for (int32_t x = width * 2 / 3; x < width; ++x) {
        // A lamp differs down most of its rows. The art has a stray pixel or
        // two beside it.
        int32_t changed = 0;
        for (int32_t y = 0; y < left_lit.height; ++y) {
            const auto at = static_cast<std::size_t>(y) * width + x;
            changed += left_lit.pixels[at] != right_lit.pixels[at] ? 1 : 0;
        }
        const bool differs = changed * 2 > left_lit.height;
        if (differs && !inside)
            starts.push_back(x);
        inside = differs;
    }
    if (starts.size() != 2)
        return std::nullopt;
    const Lamps lamps{
        starts[0] - lamp_rim, starts[1] - lamp_rim, 2 * starts[1] - starts[0] - lamp_rim
    };
    return lamps.end <= width ? std::optional(lamps) : std::nullopt;
}

} // namespace

std::size_t factory_button_picture(std::size_t state, bool held, std::size_t pictures) noexcept {
    const std::size_t twin = state * 2 + (held ? 1U : 0U);
    if (twin < pictures)
        return twin;
    return state < pictures ? state : 0;
}

std::optional<gaf::Sequence> make_factory_button(
    std::string name,
    const gaf::Sequence& cloak,
    std::span<const uint8_t> palette,
    uint16_t width,
    std::string_view word,
    const present::CaptionDraw& draw
) {
    if (cloak.frames.size() < cloak_pictures || !draw)
        return std::nullopt;
    std::array<gaf::RenderedFrame, cloak_pictures> shown;
    for (std::size_t i = 0; i < cloak_pictures; ++i) {
        auto drawn = gaf::render_normal(cloak.frames[i]);
        if (!drawn.ok() || drawn.frame->width != cloak.frames[0].width ||
            drawn.frame->height != cloak.frames[0].height || drawn.frame->width < width)
            return std::nullopt;
        shown[i] = std::move(*drawn.frame);
    }
    const auto lamps = find_lamps(shown[visible], shown[cloaked]);
    if (!lamps)
        return std::nullopt;
    const int32_t from_width = shown[blank].width;
    const int32_t height = shown[blank].height;
    const int32_t lamp = lamps->second - lamps->first;
    const int32_t edge = from_width - lamps->end;
    const int32_t face = width - lamp - edge;
    if (face <= 0 || face > lamps->first)
        return std::nullopt;

    const auto pictured = [](auto& frame) {
        return present::IndexedPicture{
            frame.width, frame.height, frame.pixels, frame.coverage, frame.transparency_index
        };
    };
    const present::CaptionArea words{
        present::default_caption_border, 0, lamps->first - present::default_caption_border, height
    };
    const auto ink = present::word_index(pictured(shown[visible]), palette, words);
    if (!ink)
        return std::nullopt;

    gaf::Sequence made;
    made.name = std::move(name);
    for (const auto lit : {cloaked, visible, mixed}) {
        gaf::Frame frame;
        frame.width = width;
        frame.height = static_cast<uint16_t>(height);
        frame.transparency_index = shown[blank].transparency_index;
        frame.pixels.resize(static_cast<std::size_t>(width) * height);
        frame.coverage.resize(frame.pixels.size());
        for (int32_t y = 0; y < height; ++y)
            for (int32_t x = 0; x < width; ++x) {
                const bool on_face = x < face;
                const bool on_lamp = !on_face && x < face + lamp;
                const int32_t column = on_face   ? x
                                       : on_lamp ? lamps->first + x - face
                                                 : lamps->end + x - face - lamp;
                const auto& source = on_lamp ? shown[lit] : shown[blank];
                const auto to = static_cast<std::size_t>(y) * width + x;
                const auto from = static_cast<std::size_t>(y) * from_width + column;
                frame.pixels[to] = source.pixels[from];
                frame.coverage[to] = source.coverage[from];
            }
        const auto picture = pictured(frame);
        const present::CaptionArea spot{
            present::default_caption_border, 1, face - present::default_caption_border, height - 2
        };
        present::draw_caption(
            picture,
            word,
            spot,
            present::CaptionAlign::centre,
            {*ink, present::outline_index(picture, palette)},
            draw
        );
        made.frames.push_back(frame);
        made.frames.push_back(std::move(frame));
    }
    return made;
}

std::optional<present::CaptionLine>
button_line(const formats::fnt::Font& font, std::string_view word) {
    std::vector<std::vector<uint8_t>> rows;
    for (const char letter : word) {
        // The slots past ASCII hold other characters in each language's font.
        const auto code = static_cast<uint8_t>(letter);
        const auto& glyph = font.glyphs[code];
        if (code >= first_non_ascii || !glyph)
            return std::nullopt;
        rows.resize(std::max<std::size_t>(rows.size(), glyph->height));
    }
    for (const char letter : word) {
        const auto& glyph = *font.glyphs[static_cast<uint8_t>(letter)];
        for (std::size_t y = 0; y < rows.size(); ++y) {
            for (std::size_t x = 0; x < glyph.width; ++x)
                rows[y].push_back(y < glyph.height ? glyph.coverage[y * glyph.width + x] : 0);
            rows[y].insert(rows[y].end(), extra_letter_gap, 0);
        }
    }
    std::erase_if(rows, [](const auto& row) {
        return std::all_of(row.begin(), row.end(), [](uint8_t covered) { return covered == 0; });
    });
    // A row the same as the one above it is a stretch of the letters' stems.
    while (rows.size() > button_letter_rows) {
        const auto repeated = std::adjacent_find(rows.begin(), rows.end());
        if (repeated == rows.end())
            break;
        rows.erase(repeated);
    }
    if (rows.empty())
        return std::nullopt;
    present::CaptionLine line;
    line.width = static_cast<int32_t>(rows.front().size());
    line.height = static_cast<int32_t>(rows.size());
    for (const auto& row : rows)
        line.alpha.insert(line.alpha.end(), row.begin(), row.end());
    return line;
}

} // namespace oa::app
