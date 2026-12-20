// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's controls as they rest, drawn over its background: their
// pictures from the installation's picture files and a static control's
// text in its font, through the interface expand and a keyed copy.

#include "menu_controls.hpp"

#include "loading.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include "oa/formats/fnt.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/jpeg.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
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
namespace fonts = oa::kingdoms::ui::text::fonts;
namespace palette = oa::kingdoms::present::palette;
using oa::kingdoms::present::surface::Frame;

/// The folder a control's picture file is read from.
constexpr std::string_view kPictureFolder = "anims/";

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

using Cache = PictureCache::Parts;

} // namespace

/// One reference per font, held until the menu closes.
struct PictureCache::Parts {
    Parts();

    /// The hook that releases a glyph still has access to its picture here.
    ~Parts() { fonts::destroy_font(handler, host); }

    std::map<std::string, std::unique_ptr<PictureFile>> pictures;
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
};

namespace {

/// Binds the cache's hooks to the files and destination of this drawing only.
struct Drawing {
    Drawing(oa::AssetStore& files, Frame& target, Cache& read) : cache(read) {
        cache.store = &files;
        cache.frame = &target;
        cache.problem.clear();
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
const PictureFile*
picture_file(AssetStore& store, Cache& cache, const std::string& file, bool font = false) {
    auto& slot = cache.pictures[file];
    if (slot)
        return slot.get();
    const std::string label = (font ? "The font " : "The picture ") + file;
    const auto bytes = store.read_if_present(file);
    if (!bytes) {
        cache.problem = label + " is not in this installation.";
        return nullptr;
    }
    if (font && bytes->bytes.size() > fnt::limit::input_bytes) {
        cache.problem = label + " could not be read.";
        return nullptr;
    }
    auto parsed = gaf::parse(
        bytes->bytes,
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
    }
    slot = std::move(loaded);
    return slot.get();
}

/// Places a picture's origin at the requested point.
void draw_picture_frame(
    Frame& frame, const gaf::RenderedFrame& drawn, const PictureFile& picture, int32_t x, int32_t y
) {
    draw_indexed(
        frame,
        drawn.pixels,
        drawn.width,
        drawn.height,
        drawn.transparency_index,
        picture.colours,
        x - drawn.origin_x,
        y - drawn.origin_y
    );
}

[[nodiscard]] bool jpeg_name(std::string_view name) noexcept {
    return name.size() >= 4 && same_name(name.substr(name.size() - 4), ".jpg");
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
    draw_picture_frame(*cache.frame, *rendered.frame, *picture, x, y);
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

/// Uses the menu's font and frame for the edit's text, selection and caret.
void draw_edit(Cache& cache, KingdomsSingleEdit& edit, const ui::gui::DesktopRecords& desktop) {
    struct Paint {
        Cache& cache;
        ui::gui::ToolkitHooks hooks{};
        const ui::gui::DesktopRecords& desktop;

        ui::gui::ToolkitAccess access() const { return {desktop.store, hooks, desktop.desktop}; }
    } paint{cache, {}, desktop};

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
        auto& c = static_cast<Paint*>(p)->cache;
        fonts::gui_draw_wrapped_text(c.handler, c.host, x, y, w, h, text, style, font);
    };
    hooks.text_width = [](void* p, int32_t font, const char* text) {
        auto& c = static_cast<Paint*>(p)->cache;
        int32_t width{}, height{};
        fonts::gui_measure_font_text(c.handler, c.host, width, height, font, text);
        return width;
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
        caret.draw_run =
            [](void* owner, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t colour) {
                auto& target = *static_cast<Paint*>(owner);
                target.hooks.fill_color(owner, x, y, w, h, static_cast<int32_t>(colour));
            };
        ui::gui::gui_draw_inset_centered(*line, caret);
    };
    (void)oa::boneyards::ops::single_edit_draw(&edit, paint.access());
}

/// Draws one control and returns its line, or an empty line with the
/// drawing's problem set.
std::string draw_control(
    Cache& cache,
    const gui::Widget& control,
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

    if (control.kind == gui::Kind::single_edit && menu) {
        if (auto* edit = menu->single_edit(index)) {
            edit->window.font_id = font_slot(cache, control.font.name.text);
            if (!cache.problem.empty())
                return {};
            draw_edit(cache, *edit, menu->desktop_records());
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
         same_name(control.name.text, "PlayerTeam"));
    if ((is_static || seat) && !text.empty()) {
        if (control.font.name.text.empty()) {
            cache.problem = "The control " + control.name.text + " has text and no font.";
            return {};
        }
        const int32_t slot = font_slot(cache, control.font.name.text);
        if (!cache.problem.empty())
            return {};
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
        draw_picture_frame(*cache.frame, glyph.frame, *glyph.file, x, y);
    };
    images.release_frame = [](void* context, int32_t id) {
        if (id != -1)
            static_cast<Parts*>(context)->glyphs.at(static_cast<size_t>(id)) = {};
    };
    host.pictures = &images;
    host.tables = &tables;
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
    auto& pictures = parts->pictures;
    for (auto at = pictures.begin(); at != pictures.end();) {
        const auto* file = at->second.get();
        const bool glyph =
            std::any_of(parts->glyphs.begin(), parts->glyphs.end(), [&](const auto& picture) {
                return picture.file == file;
            });
        if (file && (file->font || glyph))
            ++at;
        else
            at = pictures.erase(at);
    }
}

void wrap_caption(
    AssetStore& store, Frame& frame, PictureCache& cache, const gui::Widget& line, std::string& text
) {
    auto& parts = *cache.parts;
    Drawing drawing(store, frame, parts);
    const auto slot = font_slot(parts, line.font.name.text);
    if (slot >= 0 && parts.problem.empty())
        (void)fonts::text_wrap_font_line(parts.handler, parts.host, line.width, text.data(), slot);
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
    int32_t limit
) {
    Drawing drawing(store, frame, *parts);
    if (slot == -1) {
        const auto face = font_slot(*parts, std::string(fonts::default_font_file));
        if (!parts->problem.empty())
            return parts->problem;
        fonts::text_set_active_font(parts->handler, face);
    }
    fonts::draw_text(parts->handler, parts->host, x, y, slot, text, limit);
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

void set_hover_text(gui::Caption& caption, const std::string& text) {
    constexpr int32_t wrapped = 0x10;
    caption.alignment = wrapped;
    caption.text.text = text;
    caption.text.length = static_cast<int32_t>(text.size());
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
        (void)fonts::text_wrap_font_line(parts.handler, parts.host, label.width, text.data(), slot);
}

void dim_frame(Frame& frame) {
    constexpr uint16_t half_mask = 0x3def;
    for (auto& pixel : std::span(frame.pixels(), static_cast<size_t>(frame.pixel_count())))
        pixel = static_cast<uint16_t>((pixel >> 1) & half_mask);
}

DrawnControls draw_controls(oa::AssetStore& store, const gui::Widget& root, Frame& frame) {
    PictureCache cache;
    return draw_controls(store, root, frame, cache);
}

int32_t picture_count(AssetStore& store, PictureCache& cache, const gui::Frame& named) {
    const auto* sequence = picture_sequence(store, *cache.parts, named);
    return sequence ? static_cast<int32_t>(sequence->frames.size()) : 0;
}

uint32_t picture_delay(AssetStore& store, PictureCache& cache, const gui::Frame& named) {
    const auto* frame = gaf::frame_at(picture_sequence(store, *cache.parts, named), named.frame);
    return frame ? frame->duration : 0;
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
        std::string line = draw_control(*cache.parts, control, version, menu, drawn.lines.size());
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
