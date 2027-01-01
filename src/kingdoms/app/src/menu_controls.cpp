// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's controls as they rest, drawn over its background: their
// pictures from the installation's picture files and a static control's
// text in its font, through the interface expand and a keyed copy.

#include "menu_controls.hpp"

#include "language_fonts.hpp"
#include "text_report.hpp"
#include "loading.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <cstdint>

#include "oa/formats/fnt.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/jpeg.hpp"
#include "oa/formats/png.hpp"
#include "oa/formats/tsf.hpp"
#include "oa/kingdoms/present/core/picture_files.hpp"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/kingdoms/ui/text/modern_text.hpp"
#include "oa/base/text/line_break.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/present/drawing/copy.hpp"
#include "oa/present/drawing/cursor.hpp"
#include "oa/present/game_text.hpp"

#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <map>
#include <functional>
#include <memory>
#include <optional>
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
namespace fonts = oa::kingdoms::ui::text::fonts;
namespace palette = oa::kingdoms::present::palette;
namespace text_font = oa::platform::text_font;
using oa::kingdoms::present::surface::Frame;

/// The font entry that takes a control's own text colour. Entry zero is the letters' shadow.
constexpr uint8_t kLetterEntry = 255;

/// The folder a control's picture file is read from.
constexpr std::string_view kPictureFolder = "anims/";

/// Most bytes the pictures of one picture list may decode to together: as
/// many as one JPEG picture of a menu may.
constexpr uint64_t most_list_bytes = oa::formats::jpeg::max_pixel_bytes;

/// The folder a control's font is read from.
constexpr std::string_view kFontFolder = "fonts/";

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
    /// Read as a font: its glyphs point into it while the cache lives.
    bool font{false};
};

/// One of the font handler's picture ids, with its signed hotspot and palette.
struct GlyphPicture {
    gaf::RenderedFrame frame;
    const PictureFile* file{};
};

/// One indexed picture of a picture list, with its own colours and key.
struct ListLayer {
    std::vector<uint8_t> pixels;
    int32_t width{};
    int32_t height{};
    int32_t anchor_x{};
    int32_t anchor_y{};
    uint8_t key{};
    oa::formats::palette_sets::Palette colours{};
};

/// One sequence of a picture list: each frame is its layers, the lowest first.
struct ListSequence {
    std::string name;
    std::vector<std::vector<ListLayer>> frames;
};

/// A picture list, which names separate picture files, read with all of them.
using PictureList = std::vector<ListSequence>;

using Cache = PictureCache::Parts;

} // namespace

/// One reference per font, held until the menu closes.
struct PictureCache::Parts {
    Parts();

    /// The hook that releases a glyph still has access to its picture here.
    ~Parts() { fonts::destroy_font(handler, host); }

    std::map<std::string, std::unique_ptr<PictureFile>> pictures;
    std::map<std::string, std::unique_ptr<PictureList>> lists;
    std::map<std::string, int32_t> slots;
    std::vector<GlyphPicture> glyphs;
    alignas(fonts::FontHandlerWords) KingdomsFontHandler handler{};
    fonts::FontPictureHooks images{};
    fonts::FontTableHooks tables{};
    fonts::FontHostStore host{};
    // The current drawing lends the hooks its files and destination.
    oa::AssetStore* store{};
    Frame* frame{};
    std::string kerning;
    std::string problem;
    /// The archive a battle's panels are read from, when one side's pictures
    /// share a path with another's. Empty reads whichever archive is first.
    std::string side_archive;
    /// The colour of the letters being drawn, when the control names one.
    std::optional<palette::EntryColour> letters;
    /// Draws the texts the installed fonts cannot.
    ui::text::modern::Hooks modern{};
    /// The captions of the language shown that the pictures have.
    uint64_t captions{};
};

namespace {

/// Lets go of every picture file whose pictures no glyph points into.
void release_picture_files(Cache& cache) noexcept {
    cache.lists.clear();
    std::erase_if(cache.pictures, [&](const auto& read) {
        const auto* file = read.second.get();
        return !file || (!file->font && std::ranges::none_of(cache.glyphs, [&](const auto& glyph) {
            return glyph.file == file;
        }));
    });
}

/// Binds the cache's hooks to the files and destination of this drawing only.
struct Drawing {
    Drawing(oa::AssetStore& files, Frame& target, Cache& read) : cache(read) {
        cache.store = &files;
        cache.frame = &target;
        cache.modern.boxed = boxed_text_report();
        cache.problem.clear();
        // The pictures of another language have its captions, or none.
        if (const auto captions = language_pictures_generation(); cache.captions != captions) {
            release_picture_files(cache);
            cache.captions = captions;
        }
    }

    ~Drawing() {
        cache.store = nullptr;
        cache.frame = nullptr;
    }

    Cache& cache;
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
    int32_t y,
    const palette::EntryColour* replacement = nullptr
) {
    std::vector<uint8_t> copy(indices.begin(), indices.end());
    palette::IndexedPicture source{};
    source.width = width;
    source.height = height;
    source.key = key;
    source.indices = copy.data();
    source.bytes = static_cast<int32_t>(copy.size());
    Frame picture(width, height);
    palette::expand_interface(source, colours, picture, 0, 0, replacement);
    oa::present::drawing::copy_surface_keyed(
        oa::kingdoms::present::output::FrameAccess{},
        frame,
        picture,
        x,
        y,
        palette::transparent_sample
    );
}

/// The bytes of a picture file. A side's archive is read first when the cache
/// names one and that archive holds the file.
std::optional<std::vector<uint8_t>>
picture_bytes(AssetStore& store, const Cache& cache, const std::string& file) {
    if (!cache.side_archive.empty()) {
        const auto mounts = store.mount_paths();
        for (std::size_t index = 0; index < mounts.size(); ++index) {
            if (oa::platform::path_to_generic_utf8(mounts[index]) != cache.side_archive)
                continue;
            const auto& archive = store.mounted(index);
            if (!archive.lookup(file))
                break;
            auto decoded = archive.read(file);
            if (decoded.ok() && decoded.value)
                return std::move(*decoded.value);
            break;
        }
    }
    if (const auto bytes = store.read_if_present(file))
        return bytes->bytes;
    return std::nullopt;
}

/// Reads a picture file, once, with its colours.
const PictureFile*
picture_file(AssetStore& store, Cache& cache, const std::string& file, bool font = false) {
    auto& slot = cache.pictures[file];
    if (slot)
        return slot.get();
    const std::string label = (font ? "The font " : "The picture ") + file;
    const auto bytes = picture_bytes(store, cache, file);
    if (!bytes) {
        cache.problem = label + " is not in this installation.";
        return nullptr;
    }
    if (font && bytes->size() > fnt::limit::input_bytes) {
        cache.problem = label + " could not be read.";
        return nullptr;
    }
    auto parsed = gaf::parse(
        *bytes,
        gaf::PixelData::decoded,
        font ? fnt::limit::text_glyph_side : UINT16_MAX,
        gaf::Game::kingdoms
    );
    if (!parsed.ok()) {
        cache.problem = label + " could not be read.";
        return nullptr;
    }
    auto loaded = std::make_unique<PictureFile>();
    loaded->archive = std::move(*parsed.archive);
    loaded->font = font;
    if (const auto colours = fnt::picture_palette(store, file)) {
        loaded->colours = *colours;
        loaded->coloured = true;
        if (!font)
            caption_language_pictures(file, loaded->archive, loaded->colours);
    }
    slot = std::move(loaded);
    return slot.get();
}

/// Places a picture's origin at the requested point.
void draw_picture_frame(
    Frame& frame,
    const gaf::RenderedFrame& drawn,
    const PictureFile& picture,
    int32_t x,
    int32_t y,
    const palette::EntryColour* replacement = nullptr
) {
    draw_indexed(
        frame,
        drawn.pixels,
        drawn.width,
        drawn.height,
        drawn.transparency_index,
        picture.colours,
        x - drawn.origin_x,
        y - drawn.origin_y,
        replacement
    );
}

[[nodiscard]] bool jpeg_name(std::string_view name) noexcept {
    return name.size() >= 4 && same_name(name.substr(name.size() - 4), ".jpg");
}

[[nodiscard]] bool list_name(std::string_view name) noexcept {
    return name.size() >= 4 && same_name(name.substr(name.size() - 4), ".tsf");
}

/// Reads one picture of a list. Lists name eight-bit pictures with a colour map.
///
/// @param[in,out] store the installation's files
/// @param file the picture's path
/// @param[in,out] room pixels the list may still hold; a picture's header alone
///     sizes its rows, so one that needs more is refused before they are made
/// @param[out] layer receives the pixels and their colours
/// @return false when the picture is missing, of another kind, too large or damaged
bool read_layer(AssetStore& store, const std::string& file, uint64_t& room, ListLayer& layer) {
    namespace png = oa::formats::png;
    const auto bytes = store.read_if_present(file);
    png::Info info{};
    if (!bytes || !png::has_signature(bytes->bytes) || !png::read_info(bytes->bytes, {}, &info))
        return false;
    const auto header = png::header_of(info, {});
    if (header.bit_depth != 8 || header.color_type != png::ColorType::palette ||
        header.width > UINT16_MAX || header.height > UINT16_MAX)
        return false;
    layer.width = static_cast<int32_t>(header.width);
    layer.height = static_cast<int32_t>(header.height);
    const auto size = static_cast<uint64_t>(png::row_bytes(header, {})) * header.height;
    if (size > room)
        return false;
    room -= size;
    layer.pixels.resize(static_cast<std::size_t>(size));
    constexpr std::size_t colour_bytes = 4;
    const auto entries = std::min<std::size_t>(info.palette_entries, png::k_max_palette_entries);
    for (std::size_t i = 0; i < entries; ++i) {
        layer.colours[i * colour_bytes] = info.palette[i].r;
        layer.colours[i * colour_bytes + 1] = info.palette[i].g;
        layer.colours[i * colour_bytes + 2] = info.palette[i].b;
    }
    return png::read_image(bytes->bytes, info, {}, {}, layer.pixels) != png::Progress::none;
}

/// Reads a picture list, once, with the pictures beside it.
const PictureList* picture_list(AssetStore& store, Cache& cache, const std::string& file) {
    auto& slot = cache.lists[file];
    if (slot)
        return slot.get();
    const auto bytes = store.read_if_present(file);
    if (!bytes) {
        cache.problem = "The picture " + file + " is not in this installation.";
        return nullptr;
    }
    const auto parsed = oa::formats::tsf::parse(
        {reinterpret_cast<const char*>(bytes->bytes.data()), bytes->bytes.size()}
    );
    if (!parsed.ok()) {
        cache.problem = "The picture " + file + " could not be read.";
        return nullptr;
    }
    const auto folder = file.substr(0, file.find_last_of("/\\") + 1);
    auto list = std::make_unique<PictureList>();
    // Every layer keeps pixels of its own, even where several name one file.
    uint64_t room = most_list_bytes;
    for (const auto& sequence : parsed.sequences) {
        auto& made = list->emplace_back();
        made.name = sequence.name;
        for (const auto& frame : sequence.frames) {
            auto& layers = made.frames.emplace_back();
            for (const auto& named : frame.layers) {
                auto& layer = layers.emplace_back();
                layer.anchor_x = named.anchor_x;
                layer.anchor_y = named.anchor_y;
                layer.key = static_cast<uint8_t>(named.colour_key);
                if (!read_layer(store, folder + named.filename, room, layer)) {
                    cache.problem =
                        "The picture " + folder + named.filename + " could not be read.";
                    return nullptr;
                }
            }
        }
    }
    slot = std::move(list);
    return slot.get();
}

/// Finds a list's sequence by the name a control gives.
const ListSequence* list_sequence(AssetStore& store, Cache& cache, const gui::Frame& named) {
    const auto* list = picture_list(store, cache, std::string(kPictureFolder) + named.gaf.text);
    if (list)
        for (const auto& sequence : *list)
            if (same_name(sequence.name, named.sequence.text))
                return &sequence;
    return nullptr;
}

/// Finds the sequence named by a control.
const gaf::Sequence* sequence_of(const PictureFile& picture, const gui::Frame& named) {
    for (const auto& sequence : picture.archive.sequences)
        if (same_name(sequence.name, named.sequence.text))
            return &sequence;
    return nullptr;
}

/// Looks up metadata without borrowing a drawing target.
const gaf::Sequence* picture_sequence(AssetStore& store, Cache& cache, const gui::Frame& named) {
    const auto* picture = picture_file(store, cache, std::string(kPictureFolder) + named.gaf.text);
    return picture ? sequence_of(*picture, named) : nullptr;
}

/// Draws the frame a control names with its origin at (x, y).
bool draw_named(
    Cache& cache,
    const gui::Frame& named,
    int32_t x,
    int32_t y,
    int32_t width = 0,
    int32_t height = 0
) {
    const std::string file = std::string(kPictureFolder) + named.gaf.text;
    if (jpeg_name(file)) {
        cache.problem = draw_jpeg(*cache.store, file, *cache.frame, x, y, width, height);
        return cache.problem.empty();
    }
    if (list_name(file)) {
        const auto* sequence = list_sequence(*cache.store, cache, named);
        if (!cache.problem.empty())
            return false;
        if (!sequence || named.frame < 0 ||
            static_cast<std::size_t>(named.frame) >= sequence->frames.size()) {
            cache.problem = "The picture " + file + " has no frame " + std::to_string(named.frame) +
                            " of " + named.sequence.text + ".";
            return false;
        }
        for (const auto& layer : sequence->frames[static_cast<std::size_t>(named.frame)])
            draw_indexed(
                *cache.frame,
                layer.pixels,
                layer.width,
                layer.height,
                layer.key,
                layer.colours,
                x - layer.anchor_x,
                y - layer.anchor_y
            );
        return true;
    }
    const PictureFile* picture = picture_file(*cache.store, cache, file);
    if (picture == nullptr)
        return false;
    if (named.sequence.text.empty()) {
        cache.problem =
            "The picture " + file + " is named without a sequence, which is not implemented.";
        return false;
    }
    const auto* sequence = sequence_of(*picture, named);
    const gaf::Frame* chosen = sequence ? gaf::frame_at(sequence, named.frame) : nullptr;
    if (chosen == nullptr) {
        cache.problem = "The picture " + file + " has no frame " + std::to_string(named.frame) +
                        " of " + named.sequence.text + ".";
        return false;
    }
    const auto rendered = gaf::render_normal(*chosen);
    if (!rendered.ok()) {
        cache.problem = "The picture " + file + " could not be drawn.";
        return false;
    }
    if (!picture->coloured) {
        cache.problem = "The picture " + file + " has no colours in this installation.";
        return false;
    }
    const bool cursor = named.gaf.text == cursor_file;
    const int32_t percent = cursor ? oa::present::drawn_cursor_percent() : 100;
    if (!cursor || percent == 100) {
        draw_picture_frame(*cache.frame, *rendered.frame, *picture, x, y);
        return true;
    }
    const auto& drawn = *rendered.frame;
    const auto stamp_of = [](const gaf::RenderedFrame& frame, const void* source) {
        uint32_t stamp = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(source));
        stamp = stamp * 16777619u + frame.width;
        stamp = stamp * 16777619u + frame.height;
        const auto step = std::max<std::size_t>(frame.pixels.size() / 32, 1);
        for (std::size_t at = 0; at < frame.pixels.size(); at += step)
            stamp = stamp * 16777619u + frame.pixels[at];
        return stamp;
    };
    const uint32_t stamp = stamp_of(drawn, picture);

    struct ScaledCursor {
        int32_t percent{};
        uint32_t stamp{};
        gaf::RenderedFrame frame{};
    };

    static ScaledCursor kept;
    if (kept.percent != percent || kept.stamp != stamp) {
        const auto larger = [percent](int32_t pixels) { return pixels * percent / 100; };
        gaf::RenderedFrame scaled;
        scaled.width = static_cast<uint16_t>(std::max(larger(drawn.width), 1));
        scaled.height = static_cast<uint16_t>(std::max(larger(drawn.height), 1));
        scaled.origin_x = static_cast<int16_t>(larger(drawn.origin_x));
        scaled.origin_y = static_cast<int16_t>(larger(drawn.origin_y));
        scaled.transparency_index = drawn.transparency_index;
        scaled.pixels.assign(
            static_cast<std::size_t>(scaled.width) * static_cast<std::size_t>(scaled.height),
            drawn.transparency_index
        );
        for (int32_t row = 0; row < scaled.height; ++row) {
            const int32_t source_row = (2 * row + 1) * 100 / (2 * percent);
            if (source_row < 0 || source_row >= drawn.height)
                continue;
            for (int32_t column = 0; column < scaled.width; ++column) {
                const int32_t source_column = (2 * column + 1) * 100 / (2 * percent);
                if (source_column < 0 || source_column >= drawn.width)
                    continue;
                scaled.pixels[static_cast<std::size_t>(row * scaled.width + column)] =
                    drawn
                        .pixels[static_cast<std::size_t>(source_row * drawn.width + source_column)];
            }
        }
        kept = ScaledCursor{percent, stamp, std::move(scaled)};
    }
    draw_picture_frame(*cache.frame, kept.frame, *picture, x, y);
    return true;
}

/// Reads the table beside the font. Its text need only live until the next load.
const char* read_kerning_text(void* context, const char* directory, const char* name) {
    auto& cache = *static_cast<Cache*>(context);
    const std::string_view file(name);
    const std::string path =
        std::string(directory) + std::string(file.substr(0, file.rfind('.'))) + ".tdf";
    const auto data = cache.store->read_if_present(path);
    if (!data)
        return nullptr;
    cache.kerning.assign(data->bytes.begin(), data->bytes.end());
    return cache.kerning.c_str();
}

/// Opens the first sequence of a font and checks the number of glyph pictures.
int32_t count_frames(void* context, const char* path, char*, int32_t) {
    auto& cache = *static_cast<Cache*>(context);
    const auto* file = picture_file(*cache.store, cache, path, true);
    if (!file)
        return 0;
    const auto& sequences = file->archive.sequences;
    if (sequences.empty() || sequences.front().frames.size() > fnt::limit::glyph_count) {
        cache.problem = std::string("The font ") + path + " could not be read.";
        return 0;
    }
    if (!file->coloured) {
        cache.problem = std::string("The font ") + path + " has no colours in this installation.";
        return 0;
    }
    return static_cast<int32_t>(sequences.front().frames.size());
}

/// Keeps the raw origin so the pen and a control picture use the same keyed copy.
int32_t load_frame(void* context, const char* path, char*, int32_t index) {
    auto& cache = *static_cast<Cache*>(context);
    const auto id = static_cast<int32_t>(cache.glyphs.size());
    const auto* file = cache.pictures.at(path).get();
    auto rendered =
        gaf::render_normal(file->archive.sequences.front().frames.at(static_cast<size_t>(index)));
    if (!rendered.ok() || rendered.frame->width > fnt::limit::text_glyph_side ||
        rendered.frame->height > fnt::limit::text_glyph_side) {
        cache.problem = std::string("The font ") + path + " could not be read.";
        cache.glyphs.emplace_back();
    } else {
        cache.glyphs.push_back({std::move(*rendered.frame), file});
    }
    return id;
}

/// A repeated draw reuses its slot without adding another reference.
int32_t font_slot(Cache& cache, const std::string& name) {
    const auto found = cache.slots.find(name);
    if (found != cache.slots.end())
        return found->second;
    const int32_t slot = fonts::load_font(cache.handler, cache.host, name.c_str());
    if (slot < 0) {
        cache.problem = "No font slot is available for " + name + ".";
    } else if (!cache.problem.empty()) {
        fonts::release_font(cache.handler, cache.host, slot);
    } else {
        cache.slots.emplace(name, slot);
    }
    return slot;
}

/// Mixes one colour into a pixel of the frame.
uint16_t blend_pixel(uint16_t under, const int32_t (&colour)[3], int32_t alpha) {
    const auto mix = [&](int32_t channel, int32_t shift) {
        const int32_t dest = (under >> shift) & 31;
        const int32_t source = std::clamp(colour[channel] >> 3, 0, 31);
        return ((255 - alpha) * dest + alpha * source + 127) / 255;
    };
    return static_cast<uint16_t>(0x8000 | (mix(0, 10) << 10) | (mix(1, 5) << 5) | mix(2, 0));
}

/// Tells how light a colour looks, 0 for black and 255 for white.
int32_t lightness(int32_t red, int32_t green, int32_t blue) {
    constexpr int32_t of_red = 30, of_green = 59, of_blue = 11, whole = 100;
    return (red * of_red + green * of_green + blue * of_blue) / whole;
}

/// Finds the colour an installed font draws its letters in, from its capital I.
///
/// Its shadow is left out, and a quarter of the other pixels as the light of its edges.
palette::EntryColour letter_colour(const Cache& cache, int32_t slot) {
    const palette::EntryColour white{kLetterEntry, 255, 255, 255};
    const auto& capital =
        fonts::font_words(cache.handler).slots.at(static_cast<size_t>(slot)).glyphs['I'];
    if (capital.surface < 0)
        return white;
    const auto& glyph = cache.glyphs.at(static_cast<size_t>(capital.surface));
    constexpr int32_t darkest_letter = 24;
    std::vector<palette::EntryColour> pixels;
    for (const auto pixel : glyph.frame.pixels)
        if (pixel != glyph.frame.transparency_index) {
            const auto* entry = &glyph.file->colours[size_t{pixel} * 4];
            if (lightness(entry[0], entry[1], entry[2]) >= darkest_letter)
                pixels.push_back({kLetterEntry, entry[0], entry[1], entry[2]});
        }
    if (pixels.empty())
        return white;
    constexpr std::size_t lightest_share = 4;
    const auto chosen =
        pixels.begin() + static_cast<std::ptrdiff_t>(pixels.size() / lightest_share);
    std::ranges::nth_element(pixels, chosen, std::greater{}, [](const palette::EntryColour& of) {
        return lightness(of.red, of.green, of.blue);
    });
    return *chosen;
}

/// Paints a line of the modern fonts in the letters' colour, light letters with the
/// installed fonts' shadow.
void paint_modern(
    void* context, int32_t slot, int32_t x, int32_t baseline, const text_font::Coverage& line
) {
    const auto& cache = *static_cast<const Cache*>(context);
    constexpr int32_t shadow[3]{};
    const auto colour = cache.letters ? *cache.letters : letter_colour(cache, slot);
    const int32_t letters[3]{colour.red, colour.green, colour.blue};
    auto& frame = *cache.frame;
    const int32_t left = x - line.origin;
    const int32_t top = baseline - line.baseline;
    const auto paint = [&](int32_t offset, const int32_t (&ink)[3]) {
        const int32_t bottom = std::min(line.height, frame.height() - top - offset);
        const int32_t right = std::min(line.width, frame.width() - left - offset);
        for (int32_t row = std::max(0, -top - offset); row < bottom; ++row) {
            auto* pixels = frame.pixels() +
                           static_cast<std::ptrdiff_t>(top + row + offset) * frame.stride() + left +
                           offset;
            for (int32_t column = std::max(0, -left - offset); column < right; ++column)
                if (const auto cover =
                        line.alpha[static_cast<std::size_t>(row) * line.width + column])
                    pixels[column] = blend_pixel(pixels[column], ink, cover);
        }
    };
    const auto ink = ui::text::modern::drawn_ink();
    if (ink == ui::text::modern::DrawnInk::shade) {
        paint(0, shadow);
        return;
    }
    if (ink == ui::text::modern::DrawnInk::edge) {
        constexpr int32_t edge[3]{43, 43, 43};
        paint(0, edge);
        return;
    }
    const bool styled = oa::present::game_text_hooks().settings != nullptr &&
                        oa::present::game_text_settings().style.modern_fonts;
    constexpr int32_t light = 96;
    if (!styled && lightness(colour.red, colour.green, colour.blue) >= light)
        paint(1, shadow);
    paint(0, letters);
}

/// Draws a control's caption in its own colour, in a font that can spell it.
void draw_text_box(
    Cache& cache, const gui::Widget& control, const std::string& text, int32_t style, int32_t slot
) {
    const auto& colour = control.text_colour;
    if (control.kind == gui::Kind::static_widget && colour.kind == 3)
        cache.letters = palette::EntryColour{
            kLetterEntry,
            static_cast<uint8_t>(colour.component[0]),
            static_cast<uint8_t>(colour.component[1]),
            static_cast<uint8_t>(colour.component[2])
        };
    fonts::gui_draw_wrapped_text(
        cache.handler,
        cache.host,
        control.x,
        control.y,
        control.width,
        control.height,
        text.c_str(),
        style,
        slot
    );
    cache.letters.reset();
}

/// The frame a control names for the state it opens in, if it names one.
const gui::Frame* state_frame(const gui::Widget& control) noexcept {
    if (control.state < 0 || static_cast<std::size_t>(control.state) >= control.frames.size())
        return nullptr;
    const gui::Frame& named = control.frames[static_cast<std::size_t>(control.state)];
    return named.gaf.text.empty() ? nullptr : &named;
}

/// The caption a control shows for the state it opens in, and its style.
std::pair<std::string, int32_t>
state_caption(const gui::Widget& control, std::string_view version) {
    if (same_name(control.name.text, version_control) && control.state == version_state)
        return {std::string(version), 0};
    if (control.state < 0 || static_cast<std::size_t>(control.state) >= control.texts.size())
        return {};
    const gui::Caption& caption = control.texts[static_cast<std::size_t>(control.state)];
    return {caption.text.text, caption.alignment};
}

/// Measures one line in the font that can spell it.
int32_t line_width(Cache& cache, int32_t slot, const std::string& text) {
    int32_t width{}, height{};
    fonts::gui_measure_font_text(cache.handler, cache.host, width, height, slot, text.c_str());
    return width;
}

/// Shows as much of a line around its caret as the control has room for.
///
/// The text in front of the caret is cut at its start, and the rest at its end.
///
/// @param[in,out] edit the line
/// @param text all of its text
/// @param measure returns the width of a part of it in pixels
template <class Measure>
void show_around_caret(KingdomsSingleEdit& edit, std::string_view text, const Measure& measure) {
    const int32_t room = edit.window.width - 2 * edit.inset;
    const auto fits = [&](size_t first, size_t last) {
        return measure(std::string(text.substr(first, last - first))) <= room;
    };
    const auto next = [&](size_t at) {
        return at + oa::base::text::break_character(text.substr(at)).bytes;
    };
    size_t first = 0;
    size_t last = text.size();
    if (!fits(first, last)) {
        const int32_t typed_at = edit.caret;
        const auto caret = std::min(text.size(), static_cast<size_t>(std::max(0, typed_at)));
        while (first < caret && !fits(first, caret))
            first = next(first);
        last = caret;
        while (last < text.size() && fits(first, next(last)))
            last = next(last);
    }
    edit.visible_start = static_cast<int32_t>(first);
    edit.visible_end = static_cast<int32_t>(last);
}

/// Uses the control's font and the menu's frame for the edit's text, selection and caret.
void draw_edit(
    Cache& cache,
    const gui::Widget& control,
    KingdomsSingleEdit& edit,
    const ui::gui::DesktopRecords& desktop
) {
    struct Paint {
        Cache& cache;
        const std::string& font;
        /// The caret's opacity, red, green and blue.
        const int32_t (&colour)[4];
        ui::gui::ToolkitHooks hooks{};
        const ui::gui::DesktopRecords& desktop;

        ui::gui::ToolkitAccess access() const { return {desktop.store, hooks, desktop.desktop}; }
    } paint{cache, control.font.name.text, control.text_colour.component, {}, desktop};

    auto& hooks = paint.hooks;
    hooks.context = &paint;
    hooks.fill_color = [](void* p, int32_t x, int32_t y, int32_t w, int32_t h, int32_t colour) {
        fill_progress(*static_cast<Paint*>(p)->cache.frame, x, y, w, h, colour);
    };
    hooks.draw_string = [](void* p,
                           int32_t font,
                           int32_t x,
                           int32_t y,
                           int32_t w,
                           int32_t h,
                           const char* text,
                           int32_t style) {
        const auto& self = *static_cast<Paint*>(p);
        gui::Widget line;
        line.x = x;
        line.y = y;
        line.width = w;
        line.height = h;
        line.font.name.text = self.font;
        draw_text_box(self.cache, line, text, style, font);
    };
    hooks.text_width = [](void* p, int32_t font, const char* text) {
        const auto& self = *static_cast<Paint*>(p);
        return line_width(self.cache, font, text);
    };
    hooks.line_height = [](void* p, int32_t font) {
        return fonts::font_height(static_cast<Paint*>(p)->cache.handler, font);
    };
    hooks.draw_edit_caret = [](void* p, oa_ref32 slot) {
        auto& self = *static_cast<Paint*>(p);
        const auto access = self.access();
        auto* line = access.resolve<KingdomsSingleEdit>(slot);
        ui::gui::EditDrawHooks caret{};
        caret.context = p;
        caret.text_width = [](void* owner, const KingdomsSingleEdit& field) {
            const auto a = static_cast<Paint*>(owner)->access();
            return a.span_width(&field, field.visible_start, field.caret);
        };
        caret.font_line = self.hooks.line_height;
        caret.draw_run = [](void* owner, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t) {
            // The caret's brush lets a little of the line under it through.
            const auto& target = *static_cast<Paint*>(owner);
            const auto& [opacity, red, green, blue] = target.colour;
            fill_brush(*target.cache.frame, x, y, w, h, {red, green, blue, opacity});
        };
        ui::gui::gui_draw_inset_centered(*line, caret);
    };
    const auto access = paint.access();
    const char* text = access.resolve<char>(edit.text.characters);
    const std::string_view typed =
        text != nullptr ? std::string_view(text, edit.text.length) : std::string_view{};
    // The parts around the caret and the selection take the font of the whole line.
    std::string line(typed);
    cache.modern.whole_line = ui::text::modern::prepare(&cache.modern, line);
    show_around_caret(edit, typed, [&](const std::string& part) {
        return line_width(cache, edit.window.font_id, part);
    });
    (void)oa::ui::toolkit::ops::single_edit_draw(&edit, access);
    cache.modern.whole_line = false;
}

/// Draws a line whose text and caret its screen keeps in the control itself.
///
/// Such a screen is drawn when it changes and not on every frame, so the caret
/// does not blink.
void draw_typed_line(Cache& cache, const gui::Widget& control, int32_t slot) {
    struct Line {
        KingdomsSingleEdit edit{};
        std::string text{};
    } line;

    static constexpr oa_ref32 edit_place = 1;
    static constexpr oa_ref32 text_place = edit_place + sizeof(KingdomsSingleEdit);
    line.text = control.edit_text.text;
    const auto length = static_cast<int32_t>(line.text.size());
    auto& edit = line.edit;
    style_edit_line(edit, control);
    edit.repeat_gated = 0;
    edit.repeat_on = 1;
    edit.window.left = control.x;
    edit.window.top = control.y;
    edit.window.width = control.width;
    edit.window.height = control.height;
    edit.window.enabled = 1;
    edit.window.active = static_cast<uint8_t>(control.active != 0);
    edit.window.brush_id = edit.window.cursor_id = edit.window.help_text = -1;
    edit.window.font_id = slot;
    edit.text.characters = text_place;
    edit.text.length = edit.text.capacity = static_cast<uint32_t>(length);
    edit.text_length = length;
    edit.caret = std::clamp(control.caret, 0, length);
    edit.selection_start = std::clamp(control.selection_start, 0, length);
    edit.selection_end = std::clamp(control.selection_end, 0, length);
    ui::gui::DesktopRecords desktop{};
    desktop.store.context = &line;
    desktop.store.bytes = [](void* p, oa_ref32 place) -> uint8_t* {
        auto& owner = *static_cast<Line*>(p);
        return place >= text_place
                   ? reinterpret_cast<uint8_t*>(owner.text.data()) + (place - text_place)
                   : reinterpret_cast<uint8_t*>(&owner.edit) + (place - edit_place);
    };
    desktop.store.reference_of = [](void*, const void*) { return edit_place; };
    draw_edit(cache, control, edit, desktop);
}

/// Tells how wide a language pack's caption may be: up to the control that follows on its row.
///
/// @param root the panel
/// @param control one of its controls
/// @return the pixels from the caption's left edge to that control, or the control's own width
///         without a pack, for a caption that wraps or does not start at the left edge, and where
///         nothing follows
int32_t room_for_caption(const gui::Widget& root, const gui::Widget& control) {
    constexpr int32_t gap = 1;
    constexpr int32_t not_left = 0x02;
    constexpr int32_t wraps = 0x10;
    const bool modern = ui::text::modern::modern_letters_asked();
    const bool labelled = control.kind == gui::Kind::static_widget ||
                          control.kind == gui::Kind::button ||
                          control.kind == gui::Kind::stage_button;
    if ((!shown_writing().whole && !modern) || !labelled || control.state < 0 ||
        static_cast<std::size_t>(control.state) >= control.texts.size())
        return control.width;
    const auto& caption = control.texts[static_cast<std::size_t>(control.state)];
    if (caption.text.text.empty() || (!modern && (caption.alignment & (not_left | wraps)) != 0))
        return control.width;
    const int32_t end = control.x + control.width;
    int32_t next = INT32_MAX;
    for (const auto& other : root.children)
        if (other.x > control.x && (modern || other.x >= end) &&
            other.y < control.y + control.height && other.y + other.height > control.y)
            next = std::min(next, other.x);
    if (next == INT32_MAX)
        return control.width;
    // Modern letters keep a few pixels clear of the next caption, so a full
    // cell does not sit against the one beside it.
    const int32_t until_next = std::max(1, next - (modern ? 4 : gap) - control.x);
    // A language pack may use the room up to the next control. Modern letters
    // stay inside the control, and inside that room when the control is wider.
    return modern ? std::min(control.width, until_next) : std::max(control.width, until_next);
}

/// Draws one control and returns its line, or an empty line with the
/// drawing's problem set.
///
/// @param cache the pictures, the fonts and the frame
/// @param control the control
/// @param room how wide its caption may be, from room_for_caption
/// @param version the game's version, for the version control
/// @param menu the menu's edits, or null
/// @param index the control's place in the menu
std::string draw_control(
    Cache& cache,
    const gui::Widget& control,
    int32_t room,
    std::string_view version,
    MenuInput* menu,
    std::size_t index
) {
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
    ui::screens_mainmenu::HitBox box;
    if (ui::screens_mainmenu::movie_hit_box(control.name.text, box))
        return line + ": the main menu makes it a movie button, which draws nothing at rest.";

    if (control.kind == gui::Kind::single_edit) {
        auto* edit = menu ? menu->single_edit(index) : nullptr;
        if (edit || control.active || !control.edit_text.text.empty()) {
            const int32_t slot = font_slot(cache, control.font.name.text);
            if (!cache.problem.empty())
                return {};
            if (edit) {
                edit->window.font_id = slot;
                draw_edit(cache, control, *edit, menu->desktop_records());
            } else {
                draw_typed_line(cache, control, slot);
            }
            return line + ": the edit is drawn.";
        }
    }
    const bool is_static = control.kind == gui::Kind::static_widget;
    const bool drawable =
        is_static || control.kind == gui::Kind::button || control.kind == gui::Kind::check_box ||
        control.kind == gui::Kind::radio_button || control.kind == gui::Kind::window ||
        control.kind == gui::Kind::scroll_button || control.kind == gui::Kind::slider ||
        control.kind == gui::Kind::dialog || control.kind == gui::Kind::panel ||
        control.kind == gui::Kind::group_box || control.kind == gui::Kind::stage_button;
    if (control.kind == gui::Kind::framed_window && control.fill_client) {
        fill_rectangle(
            *cache.frame,
            control.x,
            control.y,
            control.width,
            control.height,
            control.colour.component
        );
        return line + ": its client rectangle is filled.";
    }
    const auto [text, style] = state_caption(control, version);
    if (is_static) {
        line += ", font " + (control.font.name.text.empty() ? "none" : control.font.name.text);
        line += text.empty() ? ", no text" : ", text \"" + text + "\"";
    }
    if (!drawable)
        return line + ": " + std::string(kind_word(control.kind)) + " controls are not drawn.";

    bool picture_drawn = false;
    if (named != nullptr) {
        if (!draw_named(cache, *named, control.x, control.y, control.width, control.height))
            return {};
        picture_drawn = true;
    }
    bool text_drawn = false;
    const bool seat =
        (control.kind == gui::Kind::button || control.kind == gui::Kind::stage_button) &&
        (same_name(control.name.text, "PlayerName") || same_name(control.name.text, "PlayerSide") ||
         same_name(control.name.text, "PlayerTeam") || same_name(control.name.text, "PlayerPing"));
    if ((is_static || seat) && !text.empty()) {
        if (control.font.name.text.empty()) {
            cache.problem = "The control " + control.name.text + " has text and no font.";
            return {};
        }
        const int32_t slot = font_slot(cache, control.font.name.text);
        if (!cache.problem.empty())
            return {};
        gui::Widget text_box = control;
        place_caption(text_box);
        if (ui::text::modern::modern_letters_asked())
            text_box.width = std::max(1, std::min(text_box.width, room));
        else if (room > text_box.width)
            text_box.width =
                std::max(text_box.width, std::min(room, line_width(cache, slot, text)));
        draw_text_box(cache, text_box, text, style, slot);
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

} // namespace

/// Connects the font handler to the menu's picture cache and target frame.
PictureCache::Parts::Parts() {
    fonts::construct_font(handler, host);
    fonts::text_set_font_directory(handler, host, kFontFolder.data());
    tables = {this, read_kerning_text};
    images.context = this;
    images.count_frames = count_frames;
    images.load_frame = load_frame;
    images.frame_size = [](void* context, int32_t id, int32_t* width, int32_t* height) {
        const auto& glyph = static_cast<Parts*>(context)->glyphs.at(static_cast<size_t>(id)).frame;
        *width = glyph.width;
        *height = glyph.height;
    };
    images.frame_origin = [](void* context, int32_t id, int32_t* x, int32_t* y) {
        const auto& glyph = static_cast<Parts*>(context)->glyphs.at(static_cast<size_t>(id)).frame;
        *x = glyph.origin_x;
        *y = glyph.origin_y;
    };
    images.blit = [](void* context, int32_t id, int32_t x, int32_t y, int32_t, int32_t, int32_t) {
        if (id == -1)
            return;
        auto& cache = *static_cast<Parts*>(context);
        const auto& glyph = cache.glyphs.at(static_cast<size_t>(id));
        draw_picture_frame(
            *cache.frame, glyph.frame, *glyph.file, x, y, cache.letters ? &*cache.letters : nullptr
        );
    };
    images.release_frame = [](void* context, int32_t id) {
        if (id != -1)
            static_cast<Parts*>(context)->glyphs.at(static_cast<size_t>(id)) = {};
    };
    modern.context = this;
    modern.fonts = [](void*) { return language_fonts(); };
    modern.paint = paint_modern;
    modern.language = &shown_writing();
    host.modern = &modern;
    host.pictures = &images;
    host.tables = &tables;
}

void place_caption(gui::Widget& control) noexcept {
    const bool stages = control.kind == gui::Kind::stage_button;
    if (!stages && control.kind != gui::Kind::button)
        return;
    constexpr int32_t stage_inset = 5;
    const int32_t shift = control.state == ui::gui::toolkit_ops::face::pressed ? 1 : 0;
    control.x += (stages ? stage_inset : 0) + shift;
    control.y += shift;
}

void style_edit_line(KingdomsSingleEdit& edit, const gui::Widget& control) {
    const auto brush = [](const gui::Colour& colour) {
        return palette::pack_sample(
            static_cast<uint8_t>(colour.component[1]),
            static_cast<uint8_t>(colour.component[2]),
            static_cast<uint8_t>(colour.component[3])
        );
    };
    edit.colour = brush(control.text_colour);
    edit.colour_tail = brush(control.edge_colour);
    edit.text_size = control.text_width;
    edit.selection_height = -1;
    edit.repeat_period = control.repeat_period;
    edit.repeat_gated = static_cast<uint8_t>(control.repeat_half);
    edit.repeat_on = static_cast<uint8_t>(control.repeat_calls);
    edit.focus_frame = static_cast<uint8_t>(control.repeat_mark);
    edit.inset = control.inset;
}

Frame scale_menu_picture(const present::blit::Picture& source, int32_t width, int32_t height) {
    Frame scaled(width, height);
    present::blit::Draw draw{};
    draw.dest_right = width;
    draw.dest_bottom = height;
    draw.x_step = static_cast<int32_t>((int64_t(source.width) << 16) / width);
    draw.y_step = static_cast<int32_t>((int64_t(source.height) << 16) / height);
    present::blit::scale_picture(scaled, source, draw);
    return scaled;
}

std::string draw_jpeg(
    oa::AssetStore& store,
    const std::string& file,
    Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height
) {
    if (!jpeg_name(file)) {
        return "Only JPEG pictures are drawn, and " + file + " is not one.";
    }
    const auto bytes = store.read_if_present(file);
    if (!bytes) {
        return "The picture " + file + " is not in this installation.";
    }
    const auto decoded = oa::formats::jpeg::decode(bytes->bytes);
    if (decoded.error != oa::formats::jpeg::Error::none || decoded.picture.color_components != 3) {
        return "The picture " + file + " could not be read as a colour picture.";
    }
    const auto& rgb = decoded.picture;
    Frame picture(static_cast<int32_t>(rgb.width), static_cast<int32_t>(rgb.height));
    present::core::store_picture(
        rgb.pixels.data(),
        static_cast<int32_t>(rgb.width),
        static_cast<int32_t>(rgb.height),
        static_cast<int32_t>(rgb.bytes_per_row),
        picture
    );
    if (width > 0 && height > 0 && (width != picture.width() || height != picture.height())) {
        if (width > frame.width() || height > frame.height())
            return "The picture control is larger than the desktop.";
        const auto scaled = scale_menu_picture(
            {picture.width(), picture.height(), picture.pixels()}, width, height
        );
        present::output::draw_picture(frame, scaled, x, y);
    } else {
        present::output::draw_picture(frame, picture, x, y);
    }
    return {};
}

PictureCache::PictureCache() : parts(std::make_unique<Parts>()) {
}

PictureCache::~PictureCache() = default;

void PictureCache::release_pictures() noexcept {
    release_picture_files(*parts);
}

void PictureCache::prefer_archive(std::string archive) {
    parts->side_archive = std::move(archive);
}

void wrap_caption(
    AssetStore& store, Frame& frame, PictureCache& cache, const gui::Widget& line, std::string& text
) {
    auto& parts = *cache.parts;
    Drawing drawing(store, frame, parts);
    const auto slot = font_slot(parts, line.font.name.text);
    if (slot >= 0 && parts.problem.empty())
        (void)fonts::break_text(parts.handler, parts.host, line.width, text, slot);
}

KingdomsFontHandler& PictureCache::font_handler() {
    return parts->handler;
}

fonts::FontHostStore& PictureCache::font_store() {
    return parts->host;
}

int32_t PictureCache::load_face(AssetStore& store, Frame& frame, const char* name) {
    Drawing drawing(store, frame, *parts);
    const auto slot = font_slot(*parts, name);
    return parts->problem.empty() ? slot : -1;
}

std::string PictureCache::draw_label(
    oa::AssetStore& store,
    Frame& frame,
    int32_t x,
    int32_t y,
    int32_t slot,
    const char* text,
    int32_t limit,
    const uint8_t (*colour)[3]
) {
    Drawing drawing(store, frame, *parts);
    if (slot == -1) {
        const auto face = font_slot(*parts, std::string(fonts::default_font_file));
        if (!parts->problem.empty())
            return parts->problem;
        fonts::text_set_active_font(parts->handler, face);
    }
    if (colour != nullptr)
        parts->letters =
            palette::EntryColour{kLetterEntry, (*colour)[0], (*colour)[1], (*colour)[2]};
    fonts::draw_text(parts->handler, parts->host, x, y, slot, text, limit);
    parts->letters.reset();
    return parts->problem;
}

std::string PictureCache::draw_caption(
    oa::AssetStore& store,
    Frame& frame,
    int32_t slot,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const char* text
) {
    Drawing drawing(store, frame, *parts);
    constexpr int32_t centred = 0;
    fonts::gui_draw_wrapped_text(
        parts->handler, parts->host, x, y, width, height, text, centred, slot
    );
    return parts->problem;
}

int32_t PictureCache::text_width(
    AssetStore& store, Frame& frame, const std::string& font, const std::string& text
) {
    Drawing drawing(store, frame, *parts);
    const auto slot = font_slot(*parts, font);
    if (!parts->problem.empty())
        return 0;
    return line_width(*parts, slot, text);
}

const ui::text::modern::Hooks* PictureCache::modern_fonts() const noexcept {
    return &parts->modern;
}

std::vector<oa::present::drawing::GlyphEnd> PictureCache::character_ends(
    AssetStore& store, Frame& frame, const std::string& font, std::string_view text
) {
    Drawing drawing(store, frame, *parts);
    const auto slot = font_slot(*parts, font);
    if (!parts->problem.empty())
        return {};
    return fonts::character_ends(parts->handler, parts->host, slot, text);
}

int32_t PictureCache::text_height(
    AssetStore& store, Frame& frame, const std::string& font, std::string text, int32_t width
) {
    Drawing drawing(store, frame, *parts);
    const auto slot = font_slot(*parts, font);
    if (!parts->problem.empty() || slot < 0)
        return 0;
    const auto lines = fonts::break_text(parts->handler, parts->host, width, text, slot);
    const auto line_height = fonts::font_height(parts->handler, slot);
    const auto spacing = fonts::row_spacing(parts->handler, parts->host, slot, text);
    // The block is placed as if every line had the space under it.
    return lines > 1 ? lines * spacing : line_height;
}

void draw_box_caret(
    AssetStore& store,
    Frame& frame,
    PictureCache& cache,
    const gui::Widget& box,
    std::string_view text,
    std::size_t caret
) {
    auto& parts = *cache.parts;
    Drawing drawing(store, frame, parts);
    const auto slot = font_slot(parts, box.font.name.text);
    if (!parts.problem.empty() || slot < 0)
        return;
    const auto place = fonts::caret_place(parts.handler, parts.host, box.width, text, caret, slot);
    const auto spacing = fonts::row_spacing(parts.handler, parts.host, slot, std::string(text));
    constexpr int32_t caret_width = 2, trim = 2;
    constexpr int32_t grey[4]{192, 192, 192, 255};
    fill_rectangle(
        frame,
        std::min(box.x + place.column, box.x + box.width - caret_width),
        box.y + place.row * spacing,
        caret_width,
        fonts::font_height(parts.handler, slot) - trim,
        grey
    );
}

void fill_rectangle(
    Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const int32_t (&colour)[4],
    bool keep_clear
) {
    const int32_t rgb[3]{colour[0], colour[1], colour[2]};
    const int32_t alpha = std::clamp(colour[3], 0, 255);
    for (int32_t row = std::max(0, y); row < std::min(frame.height(), y + height); ++row) {
        auto* pixels = frame.pixels() + static_cast<std::ptrdiff_t>(row) * frame.stride();
        for (int32_t at = std::max(0, x); at < std::min(frame.width(), x + width); ++at)
            if (!keep_clear || pixels[at] != 0)
                pixels[at] = blend_pixel(pixels[at], rgb, alpha);
    }
}

void fill_brush(
    Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const std::array<int32_t, 4>& colour
) {
    const auto [red, green, blue, opacity] = colour;
    const int32_t weight = opacity >> 3;
    const auto mix = [weight](int32_t under, int32_t over) {
        return ((under & 31) * (32 - weight) + (over >> 3) * weight) >> 5;
    };
    for (int32_t row = std::max(0, y); row < std::min(frame.height(), y + height); ++row) {
        auto* pixels = frame.pixels() + static_cast<std::ptrdiff_t>(row) * frame.stride();
        for (int32_t at = std::max(0, x); at < std::min(frame.width(), x + width); ++at) {
            const uint16_t under = pixels[at];
            pixels[at] = static_cast<uint16_t>(
                (mix(under >> 10, red) << 10) | (mix(under >> 5, green) << 5) | mix(under, blue)
            );
        }
    }
}

void set_hover_text(gui::Caption& caption, const std::string& text) {
    constexpr int32_t wrapped = 0x10;
    caption.alignment = wrapped;
    caption.text.text = text;
    caption.text.length = static_cast<int32_t>(text.size());
}

void fit_help_line(AssetStore& store, Frame& frame, PictureCache& cache, gui::Widget& line) {
    constexpr int32_t wrapped = 0x10;
    if (line.state < 0 || static_cast<size_t>(line.state) >= line.texts.size() ||
        line.font.name.text.empty())
        return;
    const auto& caption = line.texts[static_cast<size_t>(line.state)];
    if (caption.text.text.empty() || (caption.alignment & wrapped) == 0)
        return;
    const auto more =
        cache.text_height(store, frame, line.font.name.text, caption.text.text, line.width) -
        line.height;
    if (more <= 0)
        return;
    line.y -= more;
    line.height += more;
}

void wrap_briefing(
    AssetStore& store,
    Frame& frame,
    PictureCache& cache,
    const gui::Widget& label,
    std::string& text
) {
    auto& parts = *cache.parts;
    Drawing drawing(store, frame, parts);
    const auto slot = font_slot(parts, label.font.name.text);
    if (slot >= 0 && parts.problem.empty())
        (void)fonts::break_text(parts.handler, parts.host, label.width, text, slot);
}

void dim_frame(Frame& frame) {
    for (auto& pixel : std::span(frame.pixels(), static_cast<size_t>(frame.pixel_count())))
        pixel = dimmed(pixel);
}

DrawnControls draw_controls(oa::AssetStore& store, const gui::Widget& root, Frame& frame) {
    PictureCache cache;
    return draw_controls(store, root, frame, cache);
}

int32_t picture_count(AssetStore& store, PictureCache& cache, const gui::Frame& named) {
    if (list_name(named.gaf.text)) {
        const auto* list = list_sequence(store, *cache.parts, named);
        return list ? static_cast<int32_t>(list->frames.size()) : 0;
    }
    const auto* sequence = picture_sequence(store, *cache.parts, named);
    return sequence ? static_cast<int32_t>(sequence->frames.size()) : 0;
}

uint32_t picture_delay(AssetStore& store, PictureCache& cache, const gui::Frame& named) {
    const auto* frame = gaf::frame_at(picture_sequence(store, *cache.parts, named), named.frame);
    return frame ? frame->duration : 0;
}

PictureSize picture_size(AssetStore& store, PictureCache& cache, const gui::Frame& named) {
    const auto* frame = gaf::frame_at(picture_sequence(store, *cache.parts, named), named.frame);
    return frame ? PictureSize{frame->width, frame->height} : PictureSize{};
}

std::string draw_picture(
    AssetStore& store,
    PictureCache& cache,
    const gui::Frame& named,
    Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height
) {
    Drawing drawing(store, frame, *cache.parts);
    if (!draw_named(*cache.parts, named, x, y, width, height))
        return cache.parts->problem;
    return {};
}

std::string
draw_panel(oa::AssetStore& store, const gui::Widget& root, Frame& frame, PictureCache& cache) {
    const auto* named = state_frame(root);
    if (!named)
        return "The menu has no panel picture.";
    Drawing drawing(store, frame, *cache.parts);
    if (!draw_named(*cache.parts, *named, root.x, root.y))
        return cache.parts->problem;
    return {};
}

bool has_sequence(
    oa::AssetStore& store, PictureCache& cache, std::string_view file, std::string_view sequence
) {
    gui::Frame named;
    named.gaf.text = std::string(file);
    named.sequence.text = std::string(sequence);
    return picture_sequence(store, *cache.parts, named) != nullptr;
}

int32_t cursor_number(oa::AssetStore& store, PictureCache& cache, std::string_view sequence) {
    const auto* file =
        picture_file(store, *cache.parts, std::string(kPictureFolder) + std::string(cursor_file));
    if (!file)
        return -1;
    const auto& sequences = file->archive.sequences;
    for (std::size_t i = 0; i < sequences.size(); ++i)
        if (same_name(sequences[i].name, sequence))
            return static_cast<int32_t>(i);
    return -1;
}

std::string_view cursor_name(oa::AssetStore& store, PictureCache& cache, int32_t number) {
    const auto* file =
        picture_file(store, *cache.parts, std::string(kPictureFolder) + std::string(cursor_file));
    if (!file || number < 0 || static_cast<std::size_t>(number) >= file->archive.sequences.size())
        return {};
    return file->archive.sequences[static_cast<std::size_t>(number)].name;
}

std::string draw_cursor(
    oa::AssetStore& store,
    Frame& frame,
    int32_t x,
    int32_t y,
    PictureCache& cache,
    std::string_view sequence,
    int32_t index
) {
    Drawing drawing(store, frame, *cache.parts);
    gui::Frame named;
    named.gaf.text = std::string(cursor_file);
    named.sequence.text = std::string(sequence);
    named.frame = index;
    if (!draw_named(*cache.parts, named, x, y))
        return cache.parts->problem.empty() ? "The cursor could not be drawn."
                                            : cache.parts->problem;
    return {};
}

namespace {

/// Gives samples to the shared drawing code.
oa::present::drawing::Plane<uint16_t>
sample_plane(uint16_t* samples, int32_t stride, int32_t width, int32_t height) {
    return {samples, stride * static_cast<int32_t>(sizeof(uint16_t)), width, height};
}

} // namespace

void CursorGround::keep(Frame& frame, int32_t x, int32_t y) {
    left_ = x - reach;
    top_ = y - reach;
    auto under = sample_plane(samples_.data(), side, side, side);
    oa::present::drawing::save_under(
        under,
        sample_plane(frame.pixels(), frame.stride(), frame.width(), frame.height()),
        left_,
        top_
    );
    kept_ = true;
}

void CursorGround::put_back(Frame& frame) {
    if (!std::exchange(kept_, false))
        return;
    auto shown = sample_plane(frame.pixels(), frame.stride(), frame.width(), frame.height());
    oa::present::drawing::restore_under(
        shown, sample_plane(samples_.data(), side, side, side), left_, top_
    );
}

DrawnControls draw_controls(
    oa::AssetStore& store,
    const gui::Widget& root,
    Frame& frame,
    PictureCache& cache,
    std::string_view version,
    MenuInput* menu
) {
    Drawing drawing(store, frame, *cache.parts);
    DrawnControls drawn;
    for (const gui::Widget& control : root.children) {
        std::string line = draw_control(
            *cache.parts,
            control,
            room_for_caption(root, control),
            version,
            menu,
            drawn.lines.size()
        );
        if (!cache.parts->problem.empty()) {
            DrawnControls refused;
            refused.problem = std::move(cache.parts->problem);
            return refused;
        }
        drawn.lines.push_back(std::move(line));
    }
    return drawn;
}

} // namespace oa::kingdoms::app
