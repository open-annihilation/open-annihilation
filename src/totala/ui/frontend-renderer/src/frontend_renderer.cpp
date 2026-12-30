// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/frontend_renderer.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/base/rand15.hpp"
#include "oa/base/text/line_break.hpp"
#include "oa/ui/frontend_renderer/game_text.hpp"
#include "oa/ui/decoded.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/data/languages/translation.hpp"

#include "oa/ui/frontend_renderer/gadget_draw.hpp"
#include "oa/ui/frontend_renderer/indexed_picture.hpp"
#include "oa/ui/frontend_renderer/main_menu_art.hpp"
#include "oa/ui/frontend_renderer/scroll_bars.hpp"
#include "oa/ui/gui_input/gadget_panel.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace oa::ui::frontend_renderer {
namespace {

constexpr std::string_view main_menu_layout_file = "mainmenu.gui";
constexpr std::string_view main_menu_background = main_menu_background_path;
constexpr std::string_view main_menu_palette = "palettes/guipal.pal";
constexpr std::string_view main_menu_sprites = main_menu_sprites_path;
constexpr std::string_view shared_gui_sprites = "anims/commongui.gaf";
constexpr std::string_view default_gui_font = "anims/hattfont12.gaf";
constexpr std::string_view label_gui_font = "anims/hattfont11.gaf";
constexpr std::string_view default_light_table = "palettes/palette.lht";
constexpr std::string_view default_shade_table = "palettes/palette.shd";
constexpr std::string_view game_palette_file = "palettes/palette.pal";
constexpr std::string_view global_logo_sprites = "textures/logos.gaf";

// Entries of the destination palette map the button drawing uses.
constexpr uint8_t palette_black = 0;
constexpr uint8_t palette_underline = 2; // a caption's quick-key underline
constexpr uint8_t palette_bevel_shadow = 17;
constexpr uint8_t palette_disabled_fill = 19;
constexpr uint8_t palette_button_fill = 20;
// A grayed-out button's art frame sits this far past its normal frame, and
// the button is then darkened through this row of the shade table.
constexpr std::size_t grayed_frame_offset = 2;
constexpr std::size_t grayed_shade_row = 0x20 - 0x14;
constexpr std::size_t shade_table_rows = 32;
// A button's caption shows no wider than its record less this many pixels.
constexpr int32_t caption_margin = 6;
// A list whose items are taller than the line height and this many pixels
// draws an item's text in lines.
constexpr int32_t list_wrap_margin = 6;
// A list row flagged list_row_shaded is darkened through these rows of the
// shade table, one after another.
constexpr std::array<std::size_t, 4> flagged_row_shades = {
    0x20 - 0x13, 0x20 - 0x14, 0x20 - 0x15, 0x20 - 0x16
};

struct Rectangle {
    int left = 0;
    int top = 0;
    int right = -1;
    int bottom = -1;
};

[[nodiscard]] bool ascii_equal(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t i = 0; i < left.size(); ++i) {
        const auto l = static_cast<unsigned char>(left[i]);
        const auto r = static_cast<unsigned char>(right[i]);
        const auto lower = [](unsigned char value) {
            return static_cast<unsigned char>(
                value >= 'A' && value <= 'Z' ? value + ('a' - 'A') : value
            );
        };
        if (lower(l) != lower(r))
            return false;
    }
    return true;
}

[[nodiscard]] std::array<uint8_t, 3> palette_rgb(const PaletteBytes& palette, uint8_t index) {
    const auto offset = static_cast<std::size_t>(index) * palette_entry_bytes;
    return {palette[offset], palette[offset + 1], palette[offset + 2]};
}

void set_pixel(Surface& surface, int x, int y, const std::array<uint8_t, 3>& color) {
    if (x < 0 || y < 0 || x >= static_cast<int>(surface.width) ||
        y >= static_cast<int>(surface.height))
        return;
    const auto offset =
        (static_cast<std::size_t>(y) * surface.width + static_cast<std::size_t>(x)) * 3;
    std::copy(
        color.begin(), color.end(), surface.rgb.begin() + static_cast<std::ptrdiff_t>(offset)
    );
}

void horizontal_line(Surface& surface, int x1, int x2, int y, const std::array<uint8_t, 3>& color) {
    if (y < 0 || y >= static_cast<int>(surface.height))
        return;
    x1 = std::max(x1, 0);
    x2 = std::min(x2, static_cast<int>(surface.width) - 1);
    if (x1 > x2)
        return;
    for (int x = x1; x <= x2; ++x)
        set_pixel(surface, x, y, color);
}

void vertical_line(Surface& surface, int x, int y1, int y2, const std::array<uint8_t, 3>& color) {
    if (x < 0 || x >= static_cast<int>(surface.width))
        return;
    y1 = std::max(y1, 0);
    y2 = std::min(y2, static_cast<int>(surface.height) - 1);
    if (y1 > y2)
        return;
    for (int y = y1; y <= y2; ++y)
        set_pixel(surface, x, y, color);
}

void fill(Surface& surface, const Rectangle& rectangle, const std::array<uint8_t, 3>& color) {
    const int top = std::max(rectangle.top, 0);
    const int bottom = std::min(rectangle.bottom, static_cast<int>(surface.height) - 1);
    for (int y = top; y <= bottom; ++y) {
        horizontal_line(surface, rectangle.left, rectangle.right, y, color);
    }
}

// The game's raised and sunken bevels.
void bevel(
    Surface& surface,
    const Rectangle& rectangle,
    const std::array<uint8_t, 3>& top_left,
    const std::array<uint8_t, 3>& bottom_right
) {
    horizontal_line(surface, rectangle.left, rectangle.right, rectangle.top, top_left);
    horizontal_line(surface, rectangle.left, rectangle.right - 1, rectangle.top + 1, top_left);
    vertical_line(surface, rectangle.left, rectangle.top, rectangle.bottom, top_left);
    vertical_line(surface, rectangle.left + 1, rectangle.top, rectangle.bottom - 1, top_left);
    vertical_line(surface, rectangle.right, rectangle.top + 1, rectangle.bottom, bottom_right);
    vertical_line(surface, rectangle.right - 1, rectangle.top + 2, rectangle.bottom, bottom_right);
    horizontal_line(surface, rectangle.left + 1, rectangle.right, rectangle.bottom, bottom_right);
    horizontal_line(
        surface, rectangle.left + 2, rectangle.right, rectangle.bottom - 1, bottom_right
    );
}

[[nodiscard]] Rectangle gadget_rectangle(const ui::gui_layout::Gadget& gadget) {
    return {
        gadget.common.x,
        gadget.common.y,
        gadget.common.x + gadget.common.width - 1,
        gadget.common.y + gadget.common.height - 1
    };
}

[[nodiscard]] const ButtonPresentation*
presentation_for(std::string_view name, std::span<const ButtonPresentation> states) {
    const auto found =
        std::find_if(states.begin(), states.end(), [name](const ButtonPresentation& state) {
            return ascii_equal(name, state.name);
        });
    return found == states.end() ? nullptr : &*found;
}

[[nodiscard]] const ListPresentation*
list_for(std::string_view name, std::span<const ListPresentation> lists) {
    const auto found =
        std::find_if(lists.begin(), lists.end(), [name](const ListPresentation& list) {
            return ascii_equal(name, list.name);
        });
    return found == lists.end() ? nullptr : &*found;
}

[[nodiscard]] const formats::gaf::Sequence*
sequence_for(const formats::gaf::Archive& archive, std::string_view name) {
    const auto found = std::find_if(
        archive.sequences.begin(),
        archive.sequences.end(),
        [name](const formats::gaf::Sequence& sequence) { return ascii_equal(name, sequence.name); }
    );
    return found == archive.sequences.end() ? nullptr : &*found;
}

[[nodiscard]] const formats::gaf::Archive&
archive_of(const ScreenResources& resources, SpriteArchive archive) {
    switch (archive) {
    case SpriteArchive::shared:
        return resources.shared_sprites;
    case SpriteArchive::global:
        return resources.global_sprites;
    case SpriteArchive::screen:
        break;
    }
    return resources.sprites;
}

/// Finds the art a button is drawn from: the sequence its presentation names,
/// in the archive it names, found or not, else the art button_sprite() finds.
///
/// @param resources the screen's resources
/// @param gadget the button
/// @param presentation the button's presentation; null when it has none
/// @return the art; no sequence when the button is drawn without art
[[nodiscard]] ButtonSprite resolve_button_sprite(
    const ScreenResources& resources,
    const ui::gui_layout::Gadget& gadget,
    const ButtonPresentation* presentation
) {
    if (presentation != nullptr && presentation->sprite.has_value()) {
        const auto& override = *presentation->sprite;
        return {
            sequence_for(archive_of(resources, override.archive), override.sequence),
            0,
            override.archive
        };
    }
    return button_sprite(resources, gadget);
}

// Notes a picture a record is drawn without, when the caller asked for them.
void note_fault(
    std::vector<DrawFault>* faults,
    const ScreenResources& resources,
    DrawFaultKind kind,
    const ui::gui_layout::Gadget& gadget,
    const ButtonSprite& binding,
    std::string_view sequence_name,
    std::size_t frame,
    std::string error = {}
) {
    if (faults == nullptr)
        return;
    DrawFault fault;
    fault.kind = kind;
    fault.gadget = gadget.common.name;
    fault.archive = binding.archive;
    fault.sequence = std::string(sequence_name);
    fault.frame = frame;
    if (binding.sequence != nullptr) {
        const auto& sequences = archive_of(resources, binding.archive).sequences;
        if (binding.sequence >= sequences.data() &&
            binding.sequence < sequences.data() + sequences.size())
            fault.sequence_index = static_cast<std::size_t>(binding.sequence - sequences.data());
        fault.sequence = binding.sequence->name;
        fault.frames = binding.sequence->frames.size();
    }
    fault.error = std::move(error);
    faults->push_back(std::move(fault));
}

// The light-table row a gadget's colour names, or null when the colour is
// zero (the frame is drawn as authored). A type-1 button's colour lights its
// GAF frame and a label's lights its glyphs through the game's 32x256
// PALETTE.LHT. A panel's first draw, which a sub-panel merged into it gets
// too, zeroes its records' authored colours, so only a colour set after it
// is applied: a lit campaign emblem, a dialog's label or the rows of the Game
// Settings sheet.
[[nodiscard]] const uint8_t*
light_row_for(std::span<const uint8_t> light_table, uint16_t foreground_color) {
    constexpr std::size_t shade_levels = 32;
    if (foreground_color == 0 || foreground_color >= shade_levels ||
        light_table.size() != shade_levels * palette_color_count)
        return nullptr;
    return light_table.data() + static_cast<std::size_t>(foreground_color) * palette_color_count;
}

// A GAF frame's palette indices and coverage as formats::gaf::render_normal
// draws them.
struct FramePixels {
    uint32_t width = 0;
    uint32_t height = 0;
    std::span<const uint8_t> pixels;
    std::span<const uint8_t> coverage;
};

// Tells whether a frame is drawn as its own pixels: render_normal copies a
// frame without layers that holds all its pixels as they are.
[[nodiscard]] bool drawn_as_held(const formats::gaf::Frame& frame) noexcept {
    const auto count = static_cast<std::size_t>(frame.width) * frame.height;
    return frame.layers.empty() && frame.layer_count == 0 && count != 0 &&
           count <= formats::gaf::limit::pixels_per_frame && frame.pixels.size() == count &&
           frame.coverage.size() == count;
}

// Gives a frame's pixels as render_normal draws them: those of a frame drawn
// as its own pixels, or those of the frame drawn into `rendered`. None when
// the frame cannot be drawn, its error then in `rendered`.
[[nodiscard]] std::optional<FramePixels>
frame_pixels(const formats::gaf::Frame& frame, formats::gaf::RenderResult& rendered) {
    if (drawn_as_held(frame))
        return FramePixels{frame.width, frame.height, frame.pixels, frame.coverage};
    rendered = formats::gaf::render_normal(frame);
    if (!rendered.ok())
        return std::nullopt;
    const auto& drawn = *rendered.frame;
    return FramePixels{drawn.width, drawn.height, drawn.pixels, drawn.coverage};
}

// Draws a frame's covered pixels through `light_row` when it is set, so a
// button's GAF frame is lit as 3.1c draws it with a colour table.
void blit(
    Surface& surface,
    const FramePixels& frame,
    int x,
    int y,
    const PaletteBytes& palette,
    const uint8_t* light_row = nullptr
) {
    const auto pixel_count = static_cast<std::size_t>(frame.width) * frame.height;
    if (frame.pixels.size() != pixel_count || frame.coverage.size() != pixel_count) {
        throw std::runtime_error("rendered GAF frame has inconsistent buffers");
    }
    // Clip once, then copy covered texels straight into the RGB rows.
    const auto frame_w = static_cast<int64_t>(frame.width);
    const auto frame_h = static_cast<int64_t>(frame.height);
    const auto first_column = std::max<int64_t>(0, -static_cast<int64_t>(x));
    const auto first_row = std::max<int64_t>(0, -static_cast<int64_t>(y));
    const auto end_column = std::min<int64_t>(frame_w, static_cast<int64_t>(surface.width) - x);
    const auto end_row = std::min<int64_t>(frame_h, static_cast<int64_t>(surface.height) - y);
    if (first_column >= end_column || first_row >= end_row ||
        surface.rgb.size() < static_cast<std::size_t>(surface.width) * surface.height * 3U)
        return;
    const auto* pixels = frame.pixels.data();
    const auto* coverage = frame.coverage.data();
    const auto* colors = palette.data();
    for (auto row = first_row; row < end_row; ++row) {
        const auto source = static_cast<std::size_t>(row * frame_w);
        auto* out = surface.rgb.data() + (static_cast<std::size_t>(y + row) * surface.width +
                                          static_cast<std::size_t>(x + first_column)) *
                                             3U;
        for (auto column = first_column; column < end_column; ++column, out += 3) {
            const auto offset = source + static_cast<std::size_t>(column);
            if (coverage[offset] == 0)
                continue;
            const auto source_index =
                light_row != nullptr ? light_row[pixels[offset]] : pixels[offset];
            std::memcpy(
                out, colors + static_cast<std::size_t>(source_index) * palette_entry_bytes, 3U
            );
        }
    }
}

// Cuts characters from a caption's end until it is no wider than `limit`
// pixels, its modern runs drawn at most `most_size`, or nothing is left; a
// character is a byte of the game's code page, or a whole UTF-8 sequence
// where the game text is UTF-8.
std::string_view fitted_caption(
    const formats::fnt::Font& font,
    std::string_view text,
    int32_t limit,
    bool game_text,
    int32_t most_size = present::game_font_text_size
) {
    const bool utf8 = present::game_text_settings().utf8;
    while (!text.empty() && measure_fnt_game_text(font, text, game_text, most_size) > limit)
        text = text.substr(0, utf8 ? present::last_character_start(text) : text.size() - 1);
    return text;
}

// Underlines the first appearance of a quick key in a line of text drawn from
// a pen, on one row, over the key's own width. Text the modern fonts draw any
// part of leaves its key unmarked.
void underline_quick_key(
    Surface& surface,
    const formats::fnt::Font& font,
    std::string_view text,
    char quick_key,
    int x,
    int row,
    const std::array<uint8_t, 3>& color,
    bool game_text
) {
    const auto key = quick_key_offset(text, quick_key);
    if (key == std::string_view::npos)
        return;
    if (needs_text_runs(text, game_text)) {
        const auto runs = split_game_text(text, fnt_font_characters(font), game_text);
        if (std::any_of(runs.begin(), runs.end(), [](const present::TextRun& run) {
                return run.modern;
            }))
            return;
    }
    const int left = x + measure_fnt_game_text(font, text.substr(0, key), game_text);
    const int right = left + measure_fnt_game_text(font, text.substr(key, 1), game_text) - 1;
    horizontal_line(surface, left, right, row, color);
}

// Draws a button's caption, and the underline under its quick key when the
// caption is centred and the button is not grayed. A caption wider than the
// record less caption_margin first draws its modern text smaller, down to
// present::lowest_text_size, until it fits (fitted_fnt_text_size). The
// caption, or the first stage's of a button with stages, that the game font
// draws, or that is still too wide, then loses characters from its end until
// it fits. A side name (game text) skips that stage translation and is fitted
// to the record's inclusive width, so the table's spelling stays whole when
// it fits the button and two names that share a prefix stay distinct. It is
// placed as a caption that fits: centred, a long label shows its start inside
// the button rather than running past both its sides. Down the button it is
// centred by `row_height`, the line height of the screen's first font,
// whichever font writes it. A whole name too wide for that is drawn by
// draw_whole_name.
void draw_button_text(
    Surface& surface,
    const ui::gui_layout::Gadget& gadget,
    int32_t record_width,
    ButtonCondition condition,
    const formats::fnt::Font& selected_font,
    int32_t row_height,
    const PaletteBytes& active_palette,
    std::size_t selected_stage,
    char quick_key,
    const std::array<uint8_t, 3>& underline,
    bool game_text,
    bool whole_name
) {
    const auto* fields = std::get_if<ui::gui_layout::ButtonFields>(&gadget.fields);
    if (fields == nullptr || fields->text.empty())
        return;
    auto text = staged_caption(fields->text, selected_stage);
    const bool fitted = text.data() == fields->text.data();
    const auto translated =
        game_text ? std::nullopt : translated_stage_caption(*fields, selected_stage);
    if (translated)
        text = *translated;
    // Inclusive width: the ordinary margin would cut two side names that share
    // a prefix down to that prefix on a button the size of one SIDEx frame.
    const int32_t limit = game_text ? record_width - 1 : record_width - caption_margin;
    if (whole_name && measure_fnt_game_text(selected_font, text, game_text) > limit) {
        const int32_t pressed_by = condition == ButtonCondition::pressed ? 1 : 0;
        const TextBox box{
            gadget.common.x + caption_margin / 2 + pressed_by,
            gadget.common.y + 1 + pressed_by,
            limit,
            gadget.common.height - 2
        };
        const auto ink = palette_rgb(active_palette, fnt_font_ink(selected_font, active_palette));
        if (draw_whole_name(surface, selected_font, text, box, true, ink, active_palette))
            return;
    }
    const int32_t most_size = fitted_fnt_text_size(selected_font, text, limit, game_text);
    if (fitted)
        text = fitted_caption(selected_font, text, limit, game_text, most_size);
    if (text.empty())
        return;
    const auto text_width = measure_fnt_game_text(selected_font, text, game_text, most_size);
    const auto text_height = formats::fnt::line_height(selected_font);
    const int depressed_offset = condition == ButtonCondition::pressed ? 1 : 0;
    // A caption is placed within the record's inclusive rectangle, whose far
    // edges lie at x + width - 1 and y + height - 1: centred, it sits half the
    // space that rectangle's span leaves, rounded toward zero.
    const int rectangle_span_x = gadget.common.width - 1;
    const int rectangle_span_y = gadget.common.height - 1;
    int x = gadget.common.x + depressed_offset + 1;
    const auto attributes = static_cast<uint32_t>(gadget.common.attributes);
    constexpr uint32_t align_left = 1U;
    constexpr uint32_t align_center = 2U;
    constexpr uint32_t align_right = 4U;
    if ((attributes & align_left) != 0) {
        x = gadget.common.x + depressed_offset + 3;
    } else if ((attributes & align_right) != 0) {
        x = gadget.common.x + std::max(0, rectangle_span_x - static_cast<int>(text_width) - 3);
    } else if ((attributes & align_center) != 0) {
        x = gadget.common.x + (rectangle_span_x - static_cast<int>(text_width)) / 2 +
            depressed_offset + 1;
    }
    const int y = gadget.common.y + (rectangle_span_y - row_height) / 2 + depressed_offset;
    const bool centred =
        (attributes & (align_left | align_right)) == 0 && (attributes & align_center) != 0;
    const auto mark_key = [&] {
        if (centred && condition != ButtonCondition::disabled)
            underline_quick_key(
                surface,
                selected_font,
                text,
                quick_key,
                x,
                y + static_cast<int>(text_height) - 1,
                underline,
                game_text
            );
    };
    // Game text, or text with characters past ASCII, goes through the game
    // text's runs, the modern fonts' letters in the font's own colour.
    if (needs_text_runs(text, game_text)) {
        std::ignore = draw_fnt_game_text(
            surface,
            selected_font,
            text,
            x,
            y,
            palette_rgb(active_palette, fnt_font_ink(selected_font, active_palette)),
            active_palette,
            {0,
             0,
             static_cast<int32_t>(surface.width) - 1,
             static_cast<int32_t>(surface.height) - 1},
            game_text,
            most_size
        );
        mark_key();
        return;
    }

    draw_fnt_glyphs(
        surface,
        selected_font,
        text,
        x,
        y,
        active_palette,
        {0, 0, static_cast<int32_t>(surface.width) - 1, static_cast<int32_t>(surface.height) - 1}
    );
    mark_key();
}

// Lights the focus marker's outline round a record, each ring's edges in
// turn, through the light table; pixels outside `clip` are left. The lit
// pixels are read back as palette entries (the nearest entry stands for a
// colour off the palette) and lit as entries, so a corner lit twice goes
// through the table twice.
void light_focus_outline(
    Surface& surface,
    const ui::gui_layout::GadgetRect& record,
    const Rectangle& clip,
    const PaletteBytes& palette,
    std::span<const uint8_t> light_table
) {
    constexpr int32_t light_levels = 32;
    if (light_table.size() != static_cast<std::size_t>(light_levels) * palette_color_count)
        return;
    const auto rings = focus_rings(record);
    // The outermost ring bounds the others.
    const auto& outer = rings.back().rect;
    const int32_t left = std::max(outer.x1, clip.left);
    const int32_t top = std::max(outer.y1, clip.top);
    const int32_t right = std::min(outer.x2, clip.right);
    const int32_t bottom = std::min(outer.y2, clip.bottom);
    if (left > right || top > bottom)
        return;
    auto area = read_indices(surface, palette, left, top, right - left + 1, bottom - top + 1);
    std::vector<uint8_t> lit(area.pixels.size());
    const auto light = [&](int32_t x, int32_t y, int32_t level) {
        if (x < area.left || x >= area.left + area.width || y < area.top ||
            y >= area.top + area.height || level < 0 || level >= light_levels)
            return;
        const auto at = static_cast<std::size_t>(y - area.top) * area.width +
                        static_cast<std::size_t>(x - area.left);
        area.pixels[at] =
            light_table[static_cast<std::size_t>(level) * palette_color_count + area.pixels[at]];
        lit[at] = 1;
    };
    for (const auto& ring : rings) {
        const auto& r = ring.rect;
        for (int32_t x = r.x1; x <= r.x2; ++x)
            light(x, r.y1, ring.level);
        for (int32_t y = r.y1; y <= r.y2; ++y)
            light(r.x2, y, ring.level);
        for (int32_t x = r.x1; x <= r.x2; ++x)
            light(x, r.y2, ring.level);
        for (int32_t y = r.y1; y <= r.y2; ++y)
            light(r.x1, y, ring.level);
    }
    for (int32_t row = 0; row < area.height; ++row)
        for (int32_t column = 0; column < area.width; ++column) {
            const auto at = static_cast<std::size_t>(row) * area.width + column;
            if (lit[at] != 0)
                set_pixel(
                    surface,
                    area.left + column,
                    area.top + row,
                    palette_rgb(palette, area.pixels[at])
                );
        }
}

// Draws one line of text from a pen, kept to a clip. The modern fonts' letters
// may stand over the line's first row and reach under its last one, as the
// marks of Turkish and Bengali do: the clip grows up and down to hold them, so
// that a box as tall as the font's own letters cuts none of them. A line whose
// middle row is off the clip, as a text's last lines under a full box, stays cut.
void draw_clipped_text(
    Surface& surface,
    const formats::fnt::Font& selected_font,
    std::string_view text,
    int x,
    int y,
    const Rectangle& clip,
    const PaletteBytes& active_palette,
    const uint8_t* light_row = nullptr,
    bool game_text = false,
    int32_t most_size = present::game_font_text_size
) {
    if (text.empty() || clip.left > clip.right || clip.top > clip.bottom)
        return;
    if (needs_text_runs(text, game_text)) {
        // The modern fonts' letters take the font's own colour, lit as its
        // glyphs are.
        const uint8_t ink = fnt_font_ink(selected_font, active_palette);
        const uint8_t index = light_row != nullptr ? light_row[ink] : ink;
        TextClip held{clip.left, clip.top, clip.right, clip.bottom};
        const int middle = y + formats::fnt::line_height(selected_font) / 2;
        const auto rows = middle >= clip.top && middle <= clip.bottom
                              ? fnt_game_text_modern_rows(selected_font, text, game_text, most_size)
                              : std::nullopt;
        if (rows) {
            held.top = std::min(held.top, y + rows->top);
            held.bottom = std::max(held.bottom, y + rows->bottom);
        }
        std::ignore = draw_fnt_game_text(
            surface,
            selected_font,
            text,
            x,
            y,
            palette_rgb(active_palette, index),
            active_palette,
            held,
            game_text,
            most_size
        );
        return;
    }
    // Glyphs are drawn up to the first one that does not wholly fit the width
    // left; that glyph and the rest of the text are dropped, never clipped.
    const auto available = std::max(0, clip.right - x + 1);
    std::size_t fitted = 0;
    uint32_t used = 0;
    for (const unsigned char character : text) {
        const auto& glyph = selected_font.glyphs[character];
        const uint32_t width = glyph ? glyph->width : 0U;
        if (width > static_cast<uint32_t>(available) - std::min<uint32_t>(used, available))
            break;
        used += width;
        ++fitted;
    }
    draw_fnt_glyphs(
        surface,
        selected_font,
        text.substr(0, fitted),
        x,
        y,
        active_palette,
        {clip.left, clip.top, clip.right, clip.bottom},
        light_row
    );
}

void light_rectangle(
    Surface& surface,
    const Rectangle& rectangle,
    const PaletteBytes& palette,
    std::span<const uint8_t> light_table,
    std::size_t level
) {
    constexpr std::size_t shade_levels = 32;
    constexpr std::size_t signed_entries = 0x80;
    if (light_table.size() != shade_levels * palette_color_count || level == 0 ||
        level >= shade_levels)
        return;
    const int left = std::max(rectangle.left, 0);
    const int right = std::min(rectangle.right, static_cast<int>(surface.width) - 1);
    const int top = std::max(rectangle.top, 0);
    const int bottom = std::min(rectangle.bottom, static_cast<int>(surface.height) - 1);
    // Each colour is looked up in the palette once, the first time it is met.
    std::unordered_map<uint32_t, std::array<uint8_t, 3>> lit;
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x) {
            const auto offset =
                (static_cast<std::size_t>(y) * surface.width + static_cast<std::size_t>(x)) * 3U;
            const uint32_t drawn = static_cast<uint32_t>(surface.rgb[offset]) << 16 |
                                   static_cast<uint32_t>(surface.rgb[offset + 1]) << 8 |
                                   surface.rgb[offset + 2];
            auto [entry, added] = lit.try_emplace(drawn);
            if (added) {
                uint8_t source = 0;
                for (std::size_t index = 0; index < palette_color_count; ++index) {
                    const auto color = index * palette_entry_bytes;
                    if (surface.rgb[offset] == palette[color] &&
                        surface.rgb[offset + 1] == palette[color + 1] &&
                        surface.rgb[offset + 2] == palette[color + 2]) {
                        source = static_cast<uint8_t>(index);
                        break;
                    }
                }
                // The entry indexes the table as a signed byte.
                const std::size_t row = source < signed_entries ? level : level - 1U;
                entry->second =
                    palette_rgb(palette, light_table[row * palette_color_count + source]);
            }
            const auto& rgb = entry->second;
            std::copy(
                rgb.begin(), rgb.end(), surface.rgb.begin() + static_cast<std::ptrdiff_t>(offset)
            );
        }
}

// Grays and darkens drawn colours: through the gray table, then one row of
// the shade table, in the palette the tables index. A colour is read back as
// the first palette entry that holds it, else the nearest by summed squared
// channel difference; its gray entry is darkened, and entries 0x80..0xFF
// index the row as signed bytes and so read the row before. Each
// colour's darkened colour is kept in a direct-mapped table, so a colour met
// again, as most of a button's pixels are, is not searched for again while
// the table keeps it.
class GrayedShade {
  public:

    /// Sets the darkening up; it does nothing unless usable().
    ///
    /// @param palette the palette the tables index
    /// @param gray_table the palette's gray table (build_gray_table); a shorter
    ///        one leaves each entry as it is
    /// @param shade_table the 32x256 shade table
    /// @param row the table row the colours are darkened through, 1 to 31
    GrayedShade(
        const PaletteBytes& palette,
        std::span<const uint8_t> gray_table,
        std::span<const uint8_t> shade_table,
        std::size_t row
    )
        : palette_(palette), gray_table_(gray_table), shade_table_(shade_table), row_(row),
          slots_(remembered_slots()) {}

    /// Tells whether the table is whole and the row within it.
    ///
    /// @return true when darken() changes colours
    [[nodiscard]] bool usable() const {
        return shade_table_.size() == shade_table_rows * palette_color_count && row_ != 0 &&
               row_ < shade_table_rows;
    }

    /// Darkens one drawn colour in place.
    ///
    /// @param[in,out] rgb the colour's red, green and blue bytes
    void darken(uint8_t* rgb) {
        const uint32_t color = static_cast<uint32_t>(rgb[0]) << 16 |
                               static_cast<uint32_t>(rgb[1]) << 8 | static_cast<uint32_t>(rgb[2]);
        // A multiplicative hash of the 24-bit colour; its top slot_bits bits
        // pick the slot.
        Slot& slot = slots_[(color * color_hash_multiplier) >> (32U - slot_bits)];
        if (!slot.filled || slot.color != color)
            slot = {color, darkened(rgb), true};
        rgb[0] = slot.darkened[0];
        rgb[1] = slot.darkened[1];
        rgb[2] = slot.darkened[2];
    }

  private:

    static constexpr uint32_t slot_bits = 12;
    static constexpr uint32_t color_hash_multiplier = 2654435761U;

    struct Slot {
        uint32_t color{};
        std::array<uint8_t, 3> darkened{};
        bool filled{};
    };

    /// The colours darkened through the last palette, tables and row a
    /// thread darkened through: screens darken through the same ones on every
    /// frame they draw.
    struct Memory {
        bool kept{};
        PaletteBytes palette{};
        std::vector<uint8_t> gray_table;
        std::vector<uint8_t> shade_table;
        std::size_t row{};
        std::vector<Slot> slots;
    };

    /// Returns the thread's darkened colours for this shade's palette, tables
    /// and row, emptied first when they are not the ones it remembers.
    [[nodiscard]] std::vector<Slot>& remembered_slots() {
        thread_local Memory memory;
        if (!memory.kept || memory.row != row_ || memory.palette != palette_ ||
            !std::equal(
                memory.gray_table.begin(),
                memory.gray_table.end(),
                gray_table_.begin(),
                gray_table_.end()
            ) ||
            !std::equal(
                memory.shade_table.begin(),
                memory.shade_table.end(),
                shade_table_.begin(),
                shade_table_.end()
            )) {
            memory.kept = true;
            memory.palette = palette_;
            memory.gray_table.assign(gray_table_.begin(), gray_table_.end());
            memory.shade_table.assign(shade_table_.begin(), shade_table_.end());
            memory.row = row_;
            memory.slots.assign(std::size_t{1} << slot_bits, Slot{});
        }
        return memory.slots;
    }

    /// Searches the palette for a colour and darkens the entry found's gray.
    [[nodiscard]] std::array<uint8_t, 3> darkened(const uint8_t* rgb) const {
        std::size_t source = 0;
        int32_t nearest = std::numeric_limits<int32_t>::max();
        for (std::size_t index = 0; index < palette_color_count && nearest != 0; ++index) {
            const auto entry = index * palette_entry_bytes;
            int32_t distance = 0;
            for (std::size_t channel = 0; channel < 3; ++channel) {
                const int32_t difference = static_cast<int32_t>(rgb[channel]) -
                                           static_cast<int32_t>(palette_[entry + channel]);
                distance += difference * difference;
            }
            if (distance < nearest) {
                nearest = distance;
                source = index;
            }
        }
        const std::size_t gray =
            gray_table_.size() >= palette_color_count ? gray_table_[source] : source;
        const auto signed_row = gray >= 0x80 ? row_ - 1 : row_;
        return palette_rgb(palette_, shade_table_[signed_row * palette_color_count + gray]);
    }

    const PaletteBytes& palette_;
    std::span<const uint8_t> gray_table_;
    std::span<const uint8_t> shade_table_;
    std::size_t row_{};
    std::vector<Slot>& slots_;
};

// The gray table of a palette (build_gray_table), kept for the palette a
// thread built it for last: screens gray through the same one on every frame.
[[nodiscard]] std::span<const uint8_t> remembered_gray_table(const PaletteBytes& palette) {
    struct Memory {
        bool kept{};
        PaletteBytes palette{};
        std::vector<uint8_t> table;
    };

    thread_local Memory memory;
    if (!memory.kept || memory.palette != palette) {
        memory.kept = true;
        memory.palette = palette;
        memory.table = build_gray_table(palette);
    }
    return memory.table;
}

// The palette entries a flagged list row's entries become under every shade
// but its last, which a GrayedShade over this table applies; empty without a
// whole shade table. Entries from 0x80 up read the row before, as there.
[[nodiscard]] std::vector<uint8_t> flagged_row_table(std::span<const uint8_t> shade_table) {
    if (shade_table.size() != shade_table_rows * palette_color_count)
        return {};
    std::vector<uint8_t> table(palette_color_count);
    for (std::size_t index = 0; index < table.size(); ++index) {
        std::size_t entry = index;
        for (std::size_t shade = 0; shade + 1 < flagged_row_shades.size(); ++shade) {
            const auto row = flagged_row_shades[shade] - (entry >= 0x80 ? 1U : 0U);
            entry = shade_table[row * palette_color_count + entry];
        }
        table[index] = static_cast<uint8_t>(entry);
    }
    return table;
}

// Darkens a rectangle's colours through a grayed-out button's shade.
void shade_rectangle(Surface& surface, const Rectangle& rectangle, GrayedShade& shade) {
    if (!shade.usable())
        return;
    const int left = std::max(rectangle.left, 0);
    const int right = std::min(rectangle.right, static_cast<int>(surface.width) - 1);
    const int top = std::max(rectangle.top, 0);
    const int bottom = std::min(rectangle.bottom, static_cast<int>(surface.height) - 1);
    if (left > right)
        return;
    for (int y = top; y <= bottom; ++y) {
        uint8_t* pixel =
            surface.rgb.data() +
            (static_cast<std::size_t>(y) * surface.width + static_cast<std::size_t>(left)) * 3U;
        for (int x = left; x <= right; ++x, pixel += 3)
            shade.darken(pixel);
    }
}

// Draws a grayed-out button's frame and darkens the frame's rectangle through
// `shade`, as blit then shade_rectangle over that rectangle would: a covered
// pixel takes its palette entry's darkened colour, found once per entry, and
// an uncovered one its drawn colour's.
//
// It stays a function of its own: inlined into render_screen_into by GCC 12,
// it drew frontend-renderer's six grayed 64x64 buttons in 77 us, and on its
// own in 47.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
void blit_grayed(
    Surface& surface,
    const FramePixels& frame,
    int x,
    int y,
    const PaletteBytes& palette,
    const uint8_t* light_row,
    GrayedShade& shade
) {
    const auto pixel_count = static_cast<std::size_t>(frame.width) * frame.height;
    if (frame.pixels.size() != pixel_count || frame.coverage.size() != pixel_count) {
        throw std::runtime_error("rendered GAF frame has inconsistent buffers");
    }
    const auto frame_w = static_cast<int64_t>(frame.width);
    const auto frame_h = static_cast<int64_t>(frame.height);
    const auto first_column = std::max<int64_t>(0, -static_cast<int64_t>(x));
    const auto first_row = std::max<int64_t>(0, -static_cast<int64_t>(y));
    const auto end_column = std::min<int64_t>(frame_w, static_cast<int64_t>(surface.width) - x);
    const auto end_row = std::min<int64_t>(frame_h, static_cast<int64_t>(surface.height) - y);
    if (first_column >= end_column || first_row >= end_row ||
        surface.rgb.size() < static_cast<std::size_t>(surface.width) * surface.height * 3U)
        return;
    std::array<std::array<uint8_t, 3>, palette_color_count> darkened{};
    std::array<bool, palette_color_count> found{};
    const auto* pixels = frame.pixels.data();
    const auto* coverage = frame.coverage.data();
    for (auto row = first_row; row < end_row; ++row) {
        const auto source = static_cast<std::size_t>(row * frame_w);
        auto* out = surface.rgb.data() + (static_cast<std::size_t>(y + row) * surface.width +
                                          static_cast<std::size_t>(x + first_column)) *
                                             3U;
        for (auto column = first_column; column < end_column; ++column, out += 3) {
            const auto offset = source + static_cast<std::size_t>(column);
            if (coverage[offset] == 0) {
                shade.darken(out);
                continue;
            }
            const auto entry = light_row != nullptr ? light_row[pixels[offset]] : pixels[offset];
            if (!found[entry]) {
                darkened[entry] = palette_rgb(palette, entry);
                shade.darken(darkened[entry].data());
                found[entry] = true;
            }
            std::memcpy(out, darkened[entry].data(), 3U);
        }
    }
}

// Which way centred text leans when the width left over is odd.
enum class CentreLean {
    left,   // a list's row: half of what is left over, rounded down
    halves, // a label: half its width less half the text's, each rounded down
};

[[nodiscard]] int aligned_text_x(
    const ui::gui_layout::Gadget& gadget,
    std::string_view text,
    const formats::fnt::Font& selected_font,
    CentreLean lean,
    bool game_text = false,
    int32_t most_size = present::game_font_text_size
) {
    const auto width = measure_fnt_game_text(selected_font, text, game_text, most_size);
    const auto attributes = static_cast<uint32_t>(gadget.common.attributes);
    constexpr uint32_t align_left = 1U;
    constexpr uint32_t align_center = 2U;
    constexpr uint32_t align_right = 4U;
    if ((attributes & align_left) != 0)
        return gadget.common.x;
    if ((attributes & align_right) != 0)
        return gadget.common.x + gadget.common.width - width;
    if ((attributes & align_center) != 0)
        return gadget.common.x + (lean == CentreLean::halves ? gadget.common.width / 2 - width / 2
                                                             : (gadget.common.width - width) / 2);
    return gadget.common.x;
}

[[nodiscard]] const formats::fnt::Font& label_font_of(const ScreenResources& resources) {
    return resources.label_font.glyphs['I'] ? resources.label_font : resources.font;
}

// The font a button's caption is written in: the label font for a button
// marked for the alternate font, as the battle room's other players' rows are.
[[nodiscard]] const formats::fnt::Font&
caption_font_of(const ScreenResources& resources, const ui::gui_layout::Gadget& gadget) {
    const bool alternate = (static_cast<uint32_t>(gadget.common.attributes) &
                            ui::gui_layout::attribute::alternate_font) != 0;
    return alternate ? label_font_of(resources) : resources.font;
}

// Draws text in lines from a pen, each two pixels and a line height below the
// one before, while a line starts no lower than `last_y`. A CR ends a line.
// Each line is measured as it is drawn, the modern fonts' letters at their own
// widths, and breaks where the line breaker lets it (oa::base::text::first_row):
// at a space, or between Chinese or Japanese characters; a word wider than
// `room` breaks before the character that does not fit.
void draw_text_lines(
    Surface& surface,
    const formats::fnt::Font& selected_font,
    std::string_view text,
    int x,
    int y,
    int32_t room,
    int last_y,
    const Rectangle& clip,
    const PaletteBytes& active_palette,
    const uint8_t* light_row = nullptr,
    bool game_text = false,
    int32_t most_size = present::game_font_text_size
) {
    const int line_height = formats::fnt::line_height(selected_font);
    const auto fits = [&](std::string_view start) {
        return measure_fnt_game_text(selected_font, start, game_text, most_size) <= room;
    };
    std::size_t start = 0;
    while (start < text.size() && y <= last_y) {
        const auto paragraph =
            text.substr(start, std::min(text.find('\r', start), text.size()) - start);
        const auto row = oa::base::text::first_row(paragraph, fits);
        draw_clipped_text(
            surface,
            selected_font,
            paragraph.substr(0, row.bytes),
            x,
            y,
            clip,
            active_palette,
            light_row,
            game_text,
            most_size
        );
        start += row.next;
        while (start < text.size() && (text[start] == ' ' || text[start] == '\r'))
            ++start;
        y += line_height + 2;
    }
}

// Counts the lines draw_text_lines breaks a label's text into, its modern
// letters drawn at most a size.
[[nodiscard]] int32_t count_text_lines(
    const formats::fnt::Font& selected_font, std::string_view text, int32_t room, int32_t most_size
) {
    const auto fits = [&](std::string_view start) {
        return measure_fnt_game_text(selected_font, start, false, most_size) <= room;
    };
    int32_t lines = 0;
    std::size_t start = 0;
    while (start < text.size()) {
        const auto paragraph =
            text.substr(start, std::min(text.find('\r', start), text.size()) - start);
        start += oa::base::text::first_row(paragraph, fits).next;
        while (start < text.size() && (text[start] == ' ' || text[start] == '\r'))
            ++start;
        ++lines;
    }
    return lines;
}

void draw_label(
    Surface& surface,
    const ui::gui_layout::Gadget& gadget,
    const formats::fnt::Font& selected_font,
    const PaletteBytes& active_palette,
    std::span<const uint8_t> light_table,
    const std::array<uint8_t, 3>& underline,
    bool whole_name
) {
    const auto* fields = std::get_if<ui::gui_layout::LabelFields>(&gadget.fields);
    if (fields == nullptr || fields->text.empty())
        return;
    const Rectangle clip = gadget_rectangle(gadget);
    // The authored background colour fills the label's rectangle first.
    if (gadget.common.background_color != 0) {
        fill(
            surface,
            clip,
            palette_rgb(active_palette, static_cast<uint8_t>(gadget.common.background_color))
        );
    }
    const auto* light_row = light_row_for(light_table, gadget.common.foreground_color);
    const int line_height = formats::fnt::line_height(selected_font);
    if (whole_name &&
        measure_fnt_game_text(selected_font, fields->text, false) > gadget.common.width) {
        const uint8_t ink = fnt_font_ink(selected_font, active_palette);
        const TextBox box{
            gadget.common.x, gadget.common.y, gadget.common.width, gadget.common.height
        };
        if (draw_whole_name(
                surface,
                selected_font,
                fields->text,
                box,
                false,
                palette_rgb(active_palette, light_row != nullptr ? light_row[ink] : ink),
                active_palette
            ))
            return;
    }
    // The label drawing switches to wrapped text only when two line heights
    // fit strictly inside the gadget. Wrapped text advances by line_height+2.
    if (line_height * 2 >= static_cast<int>(gadget.common.height) - 1) {
        // A line wider than the label draws its modern text smaller until it
        // fits (fitted_fnt_text_size), and is placed at that width.
        const int32_t most_size = fitted_fnt_text_size(
            selected_font, fields->text, std::max(0, static_cast<int>(gadget.common.width)), false
        );
        const int x = aligned_text_x(
            gadget, fields->text, selected_font, CentreLean::halves, false, most_size
        );
        // The single-line path limits the text by width only, so a label
        // authored with no height (MAINMENU's DebugString) still draws a line.
        Rectangle line_clip = clip;
        line_clip.bottom = std::max(clip.bottom, gadget.common.y + line_height - 1);
        draw_clipped_text(
            surface,
            selected_font,
            fields->text,
            x,
            gadget.common.y,
            line_clip,
            active_palette,
            light_row,
            false,
            most_size
        );
        // The key is measured from the label's left edge whatever its
        // alignment, as in 3.1c.
        underline_quick_key(
            surface,
            selected_font,
            fields->text,
            static_cast<char>(fields->quick_key),
            gadget.common.x,
            gadget.common.y + line_height - 1,
            underline,
            false
        );
        return;
    }
    const int room = std::max(0, static_cast<int>(gadget.common.width));
    // Text of more lines than the box holds, a line in it by its middle row,
    // draws its modern letters smaller when all of its lines then fit.
    int32_t most_size = present::game_font_text_size;
    if (needs_text_runs(fields->text, false)) {
        const int32_t held =
            1 + (clip.bottom - gadget.common.y - line_height / 2) / (line_height + 2);
        const auto lines = [&](int32_t size) {
            return count_text_lines(selected_font, fields->text, room, size);
        };
        const int32_t size = present::fitted_text_size(lines, held);
        if (lines(size) <= held)
            most_size = size;
    }
    draw_text_lines(
        surface,
        selected_font,
        fields->text,
        aligned_text_x(gadget, fields->text, selected_font, CentreLean::halves, false, most_size),
        gadget.common.y,
        room,
        clip.bottom,
        clip,
        active_palette,
        light_row,
        false,
        most_size
    );
}

void draw_list_box(
    Surface& surface,
    const ui::gui_layout::Gadget& gadget,
    const ListPresentation& list,
    const formats::fnt::Font& selected_font,
    const PaletteBytes& active_palette,
    std::span<const uint8_t> light_table,
    GrayedShade* shade,
    GrayedShade* flagged
) {
    const auto* fields = std::get_if<ui::gui_layout::ListBoxFields>(&gadget.fields);
    if (fields == nullptr)
        return;
    const int font_line_height = formats::fnt::line_height(selected_font);
    // The list drawing uses line_height+1 when the authored itemheight is zero.
    const int item_height = fields->item_height == 0 ? font_line_height + 1 : fields->item_height;
    if (item_height <= 0 || list.first_visible >= list.items.size())
        return;
    // A row reaches from two pixels inside the list's left edge to the column
    // just past its right one, and its text is placed within that.
    const Rectangle clip{
        gadget.common.x + 2,
        gadget.common.y + 2,
        gadget.common.x + gadget.common.width,
        gadget.common.y + gadget.common.height - 1
    };
    const bool in_lines = item_height > font_line_height + list_wrap_margin;
    const bool lights_selection = (static_cast<uint32_t>(gadget.common.attributes) &
                                   ui::gui_layout::attribute::cycle_frames) == 0;
    ui::gui_layout::Gadget row;
    row.common.attributes = gadget.common.attributes;
    row.common.x = static_cast<int16_t>(clip.left);
    row.common.width = static_cast<int16_t>(clip.right - clip.left);
    int y = gadget.common.y + 2;
    int remaining_height = gadget.common.height;
    for (std::size_t index = list.first_visible;
         index < list.items.size() && remaining_height >= font_line_height;
         ++index, y += item_height, remaining_height -= item_height) {
        const auto& text = list.items[index];
        const int x = std::max(
            clip.left, aligned_text_x(row, text, selected_font, CentreLean::left, list.game_text)
        );
        const Rectangle row_clip{clip.left, y, clip.right, std::min(clip.bottom, y + item_height)};
        // Only the shade and the light keep to the row. A letter may reach
        // over the row's top and left edges, as the marks of the results'
        // missions do.
        const Rectangle text_clip{0, 0, row_clip.right, row_clip.bottom};
        if (in_lines)
            draw_text_lines(
                surface,
                selected_font,
                text,
                x,
                y,
                clip.right - x + 1,
                y + item_height - font_line_height,
                text_clip,
                active_palette,
                nullptr,
                list.game_text
            );
        else
            draw_clipped_text(
                surface,
                selected_font,
                text,
                x,
                y,
                text_clip,
                active_palette,
                nullptr,
                list.game_text
            );
        // A greyed row is shaded after its text and before the selection
        // light, so choosing it still highlights the row.
        if (shade != nullptr && index < list.grey.size() && list.grey[index] != 0)
            shade_rectangle(surface, row_clip, *shade);
        if (index < list.flags.size() && list.flags[index] == list_row_shaded) {
            if (flagged != nullptr)
                shade_rectangle(surface, row_clip, *flagged);
            continue;
        }
        // A text list lights the whole selected row at light level 0x1E after
        // drawing it.
        if (lights_selection && list.selected && *list.selected == index)
            light_rectangle(surface, row_clip, active_palette, light_table, 0x1e);
    }
}

/// Parses a GUI layout, its texts in the game's language.
///
/// @param name The layout's name, for an error
/// @param layout The layout's GUI file
/// @return The layout
/// @throws std::runtime_error when the layout is malformed
ui::gui_layout::Layout
parse_screen_layout(const std::string& name, std::span<const uint8_t> layout) {
    // The panel's texts in the game's language, as 3.1c's GUI loader
    // translates them.
    auto parsed_layout = ui::gui_layout::parse(layout, ui::gui_layout::game_translation_lookup());
    if (!parsed_layout.ok()) {
        throw std::runtime_error(
            "cannot parse GUI layout '" + name + "': " + parsed_layout.error->message
        );
    }
    return std::move(*parsed_layout.layout);
}

ScreenResources load_screen_with_layout(
    AssetStore& assets, const ScreenAssetNames& names, std::span<const uint8_t> layout
) {
    ScreenResources result = load_screen_art(assets, names);
    auto parsed = parse_screen_layout(names.layout, layout);
    return lay_out_screen(std::move(result), std::move(parsed));
}

} // namespace

ScreenResources load_screen_art(AssetStore& assets, const ScreenAssetNames& names) {
    ScreenResources result;
    if (!names.background.empty()) {
        const std::string background = screen_background_path(assets, names.background);
        result.background =
            ui::decoded::require(decode_pcx(assets.read(background).bytes), background);
    }

    const auto palette = assets.read(names.palette).bytes;
    if (palette.size() != result.gui_palette.size()) {
        throw std::runtime_error("GUI palette must contain 256 four-byte RGB entries");
    }
    std::copy(palette.begin(), palette.end(), result.gui_palette.begin());

    if (!names.sprites.empty()) {
        auto parsed_sprites = formats::gaf::parse(assets.read(names.sprites).bytes);
        if (!parsed_sprites.ok()) {
            throw std::runtime_error(
                "cannot parse GUI sprites '" + names.sprites + "': " + parsed_sprites.error->message
            );
        }
        result.sprites = std::move(*parsed_sprites.archive);
    }
    if (!names.shared_sprites.empty()) {
        auto parsed_shared = formats::gaf::parse(assets.read(names.shared_sprites).bytes);
        if (!parsed_shared.ok()) {
            throw std::runtime_error(
                "cannot parse shared GUI sprites '" + names.shared_sprites +
                "': " + parsed_shared.error->message
            );
        }
        result.shared_sprites = std::move(*parsed_shared.archive);
    }
    result.font =
        ui::decoded::require(formats::fnt::load_gaf(assets, default_gui_font), default_gui_font);
    result.label_font =
        ui::decoded::require(formats::fnt::load_gaf(assets, label_gui_font), label_gui_font);
    auto parsed_global = formats::gaf::parse(assets.read(global_logo_sprites).bytes);
    if (!parsed_global.ok())
        throw std::runtime_error(
            "cannot parse global LOGOS.GAF sprites: " + parsed_global.error->message
        );
    result.global_sprites = std::move(*parsed_global.archive);
    result.light_table = assets.read(default_light_table).bytes;
    if (result.light_table.size() != 32U * palette_color_count)
        throw std::runtime_error("PALETTE.LHT must contain 32x256 entries");
    // Grayed-out buttons are darkened through PALETTE.SHD; without a whole
    // table they are drawn undarkened.
    if (assets.file_size(default_shade_table) == shade_table_rows * palette_color_count)
        result.shade_table = assets.read(default_shade_table).bytes;
    if (assets.file_size(game_palette_file) == result.gui_palette.size()) {
        const auto game = assets.read(game_palette_file).bytes;
        result.game_palette.emplace();
        std::copy(game.begin(), game.end(), result.game_palette->begin());
    }
    // Menus draw this copy of the logos. Off, and never recoloured, leaves it as parsed.
    const std::span<const uint8_t> logo_palette =
        result.game_palette.has_value()
            ? std::span<const uint8_t>(result.game_palette->data(), result.game_palette->size())
            : std::span<const uint8_t>{};
    oa::present::colour_vision::paint_team_archive(result.global_sprites, logo_palette, "menu");
    return result;
}

ScreenResources
load_screen_layout(AssetStore& assets, const ScreenResources& art, const std::string& layout) {
    auto parsed = read_screen_layout(assets, layout);
    return lay_out_screen(art, std::move(parsed));
}

ui::gui_layout::Layout read_screen_layout(AssetStore& assets, const std::string& layout) {
    return parse_screen_layout(layout, assets.read(layout).bytes);
}

ScreenResources lay_out_screen(ScreenResources art, ui::gui_layout::Layout layout) {
    art.layout = std::move(layout);
    bind_screen_buttons(art, 0);
    return art;
}

std::string screen_background_path(AssetStore& assets, const std::string& background) {
    // The background in the language's folder when the game data has it
    // there (bitmaps-German), as 3.1c looks first.
    if (auto variant = data::languages::language_folder_path(background);
        variant && assets.file_size(*variant) > 0)
        return std::move(*variant);
    return background;
}

std::string_view staged_caption(std::string_view text, std::size_t stage) noexcept {
    if (text.find('|') == std::string_view::npos)
        return text;
    for (std::size_t skipped = 0; skipped < stage; ++skipped) {
        const auto separator = text.find('|');
        if (separator == std::string_view::npos)
            return {};
        text.remove_prefix(separator + 1);
    }
    return text.substr(0, text.find('|'));
}

std::optional<std::string>
translated_stage_caption(const ui::gui_layout::ButtonFields& button, std::size_t stage) {
    if (button.stages == 0)
        return std::nullopt;
    return data::languages::translation_of(staged_caption(button.text, stage));
}

void bind_screen_buttons(ScreenResources& resources, std::size_t first, QuickKeyScope quick_keys) {
    for (auto index = first; index < resources.layout.gadgets.size(); ++index) {
        auto& gadget = resources.layout.gadgets[index];
        // The first panel draw clears a type-1 gadget's authored colorf and
        // colorb before resolving its GAF sequence, and a label's authored
        // colorf (keeping its colorb), so later drawing takes the normal path
        // unless a color table is installed at run time.
        if (gadget.common.type == ui::gui_layout::GadgetType::label) {
            gadget.common.foreground_color = 0;
        } else if (gadget.common.type == ui::gui_layout::GadgetType::button) {
            gadget.common.foreground_color = 0;
            gadget.common.background_color = 0;
            // A button with stages shows its caption at its left, before its
            // lamps, wherever its file places it.
            const auto* fields = std::get_if<ui::gui_layout::ButtonFields>(&gadget.fields);
            const auto attributes = static_cast<uint32_t>(gadget.common.attributes);
            if (fields != nullptr && fields->stages != 0 && !gadget.common.gaf_file &&
                (attributes & ui::gui_layout::attribute::scroll_step_mask) == 0)
                gadget.common.attributes = static_cast<int32_t>(
                    (attributes & ~(ui::gui_layout::attribute::centered |
                                    ui::gui_layout::attribute::right_aligned)) |
                    ui::gui_layout::attribute::horizontal
                );
        }
    }
    if (quick_keys == QuickKeyScope::whole_panel)
        ui::gui_input::assign_merged_quick_keys(resources.layout.gadgets);
    else
        ui::gui_input::assign_quick_keys(resources.layout.gadgets, first);
    fit_buttons_to_frames(resources, first);
}

ButtonSprite button_sprite(const ScreenResources& resources, const ui::gui_layout::Gadget& gadget) {
    if (const auto* named = sequence_for(resources.sprites, gadget.common.name)) {
        return {named, 0, SpriteArchive::screen};
    }
    if (const auto* named = sequence_for(resources.shared_sprites, gadget.common.name)) {
        return {named, 0, SpriteArchive::shared};
    }
    const auto* fields = std::get_if<ui::gui_layout::ButtonFields>(&gadget.fields);
    // Only a scroll bar's step arrow (attributes 0x800 or 0x1000) is filled
    // as a bevel, with no frame. Any other button without a sequence of its
    // own takes the shared art: a button that flips its status on release
    // (attribute 0x8) or a hold button (text_list), such as NEWGAME's Arm and
    // Core or the battle room's SYNCHING, takes BUTTONS0, its normal frame
    // while it is up and the next while it is down, or CHECKBOX with
    // attribute 0x80.
    if ((static_cast<uint32_t>(gadget.common.attributes) &
         ui::gui_layout::attribute::scroll_step_mask) != 0)
        return {};
    std::string fallback_name = "BUTTONS0";
    constexpr uint32_t checkbox_attribute = 0x80U;
    constexpr uint32_t stage_button_attribute = 0x4000U;
    const auto attributes = static_cast<uint32_t>(gadget.common.attributes);
    if ((attributes & checkbox_attribute) != 0) {
        fallback_name = "CHECKBOX";
    } else if (fields != nullptr && fields->stages != 0) {
        if (fields->text == "Off|On" || fields->stages == 1 ||
            (attributes & stage_button_attribute) != 0) {
            fallback_name = "stagebuttn1";
        } else {
            // commongui.gaf draws two to four stages; a button of more, such
            // as the music page's five-stage TRACKTYPE, takes the four-stage
            // art.
            constexpr uint8_t most_staged_art = 4;
            fallback_name =
                "stagebuttn" +
                std::to_string(std::min(static_cast<uint8_t>(fields->stages), most_staged_art));
        }
    }
    // The default art is commongui.gaf's: the shared archive of a frontend
    // screen, the screen's own archive of an in-game panel, which holds
    // commongui.gaf with the side's interface art shared.
    auto fallback_archive = SpriteArchive::shared;
    const auto* fallback = sequence_for(resources.shared_sprites, fallback_name);
    if (fallback == nullptr || fallback->frames.empty()) {
        fallback_archive = SpriteArchive::screen;
        fallback = sequence_for(resources.sprites, fallback_name);
    }
    if (fallback == nullptr || fallback->frames.empty())
        return {};
    std::size_t best = 0;
    // The best difference starts at 1000; malformed declarations farther
    // from every candidate retain group zero.
    int best_difference = 1000;
    // The frame selector advances by four, so the loop samples the first
    // frame of each four-state size group: 0, 4, 8, 12, ...
    for (std::size_t index = 0; index < fallback->frames.size(); index += 4) {
        const auto& frame = fallback->frames[index];
        const int difference = std::abs(static_cast<int>(gadget.common.width) - frame.width) +
                               std::abs(static_cast<int>(gadget.common.height) - frame.height);
        if (difference < best_difference) {
            best = index;
            best_difference = difference;
        }
    }
    return {fallback, best, fallback_archive};
}

void fit_buttons_to_frames(ScreenResources& resources, std::size_t first) {
    // The first panel draw commits the selected GAF frame's size back into
    // every type-1 gadget but a scroll bar's step arrow, so drawing and hit
    // testing share one rectangle. A hold button is fitted too: NEWGAME's
    // Side0 and Side1 (attribs 0x412, authored 132x106 and 129x104) take their
    // emblems' 160x160 and are hit over the whole emblem, and its focus marker
    // rings the emblem.
    for (auto index = first; index < resources.layout.gadgets.size(); ++index) {
        auto& gadget = resources.layout.gadgets[index];
        if (gadget.common.type != ui::gui_layout::GadgetType::button)
            continue;
        if ((static_cast<uint32_t>(gadget.common.attributes) &
             ui::gui_layout::attribute::scroll_step_mask) != 0)
            continue;
        const auto binding = button_sprite(resources, gadget);
        if (binding.sequence == nullptr || binding.base_frame >= binding.sequence->frames.size())
            continue;
        const auto& frame = binding.sequence->frames[binding.base_frame];
        gadget.common.width = static_cast<int16_t>(frame.width);
        gadget.common.height = static_cast<int16_t>(frame.height);
    }
}

ScreenResources load_screen(AssetStore& assets, const ScreenAssetNames& names) {
    return load_screen_with_layout(assets, names, assets.read(names.layout).bytes);
}

namespace {

/// Returns whether one archive holds a file at a path.
///
/// @param archive the archive
/// @param path the file's path in the archive
/// @return true when the path names a file, not a folder
bool holds_file(const HpiArchive& archive, std::string_view path) {
    const auto node = archive.lookup(path);
    return node && !archive.nodes()[*node].directory();
}

/// Returns whether a mounted archive lies directly in the played mod's folder.
///
/// Only that folder counts: an expansion's folder, which the store also
/// layers over the game folder, is the game's own.
///
/// @param archive the archive's mount path
/// @param mod_folder the played mod's folder; empty when no mod is played
/// @return true when the mod's folder holds the archive
bool in_mod_folder(const std::filesystem::path& archive, const std::filesystem::path& mod_folder) {
    if (mod_folder.empty())
        return false;
    std::error_code error;
    for (std::filesystem::directory_iterator entry{mod_folder, error}, last;
         !error && entry != last;
         entry.increment(error)) {
        // Mount paths are canonical, so a linked file is its target.
        std::error_code resolve_error;
        const auto resolved = std::filesystem::weakly_canonical(entry->path(), resolve_error);
        if (!resolve_error && resolved == archive)
            return true;
    }
    return false;
}

/// Finds the MAINMENU.GUI the main menu takes with no overlay drawn over it.
///
/// Walks the mounted archives in lookup order and takes the first copy whose
/// archive also holds FrontendX or lies in the played mod's folder. A copy in
/// another archive, an expansion's among them, brings a layout without a
/// background, as a layout made for an overlay drawn over the menu does, and
/// is passed over.
///
/// @param assets the asset store
/// @param mod_folder the played mod's folder; empty when no mod is played
/// @return the bytes and their archive, or nullopt when no copy qualifies
std::optional<AssetData> main_menu_layout_without_overlay(
    const AssetStore& assets, const std::filesystem::path& mod_folder
) {
    const auto layout = oa::data::defs::gui_path(main_menu_layout_file);
    const auto mounts = assets.mount_paths();
    for (std::size_t index = 0; index < mounts.size(); ++index) {
        const auto& mounted = assets.mounted(index);
        if (!holds_file(mounted, layout))
            continue;
        if (!holds_file(mounted, main_menu_background) && !in_mod_folder(mounts[index], mod_folder))
            continue;
        auto bytes = ui::decoded::require(mounted.read_node(*mounted.lookup(layout)), layout);
        return AssetData{std::move(bytes), mounts[index], true};
    }
    return std::nullopt;
}

} // namespace

MainMenuResources
load_main_menu(AssetStore& assets, MainMenuLayout layout, const std::filesystem::path& mod_folder) {
    const auto main_menu_layout = oa::data::defs::gui_path(main_menu_layout_file);
    auto gui = assets.read(main_menu_layout);
    // With no overlay, an archived layout made for one is passed over; a
    // loose layout comes first, as loose files do.
    if (layout == MainMenuLayout::base_game && gui.archived)
        if (auto own = main_menu_layout_without_overlay(assets, mod_folder))
            gui = std::move(*own);
    auto result = load_screen_with_layout(
        assets,
        {main_menu_layout,
         std::string(main_menu_background),
         std::string(main_menu_palette),
         std::string(main_menu_sprites),
         std::string(shared_gui_sprites)},
        gui.bytes
    );
    if (result.background.width != 640 || result.background.height != 480) {
        throw std::runtime_error("FrontendX must be the game's 640x480 image");
    }
    return result;
}

MenuArtDifference
compare_menu_art(const Image& shown, const Image& base, int32_t top, int32_t rows) noexcept {
    MenuArtDifference difference;
    const std::size_t pixels = static_cast<std::size_t>(shown.width) * shown.height;
    if (shown.width != base.width || shown.height != base.height || top < 0 || rows <= 0 ||
        shown.rgb.size() < pixels * 3U || base.rgb.size() < pixels * 3U)
        return difference;
    const uint32_t first = static_cast<uint32_t>(top);
    const uint32_t last = std::min(shown.height, first + static_cast<uint32_t>(rows));
    for (uint32_t row = first; row < last; ++row) {
        for (uint32_t column = 0; column < shown.width; ++column) {
            const std::size_t at = (static_cast<std::size_t>(row) * shown.width + column) * 3U;
            bool differs = false;
            for (std::size_t channel = 0; channel < 3U; ++channel) {
                const int32_t gap = static_cast<int32_t>(shown.rgb[at + channel]) -
                                    static_cast<int32_t>(base.rgb[at + channel]);
                differs = differs || gap > menu_art_tolerance || -gap > menu_art_tolerance;
            }
            ++difference.compared;
            if (differs)
                ++difference.differing;
        }
    }
    return difference;
}

MenuArtDifference
compare_button_art(const ScreenResources& resources, std::string_view name, const Image& picture) {
    MenuArtDifference difference;
    const Image& background = resources.background;
    if (picture.width != background.width || picture.height != background.height ||
        picture.rgb.size() < static_cast<std::size_t>(picture.width) * picture.height * 3U)
        return difference;
    const auto named = std::find_if(
        resources.layout.gadgets.begin(),
        resources.layout.gadgets.end(),
        [name](const ui::gui_layout::Gadget& gadget) {
            return gadget.common.name.size() == name.size() &&
                   std::equal(
                       name.begin(), name.end(), gadget.common.name.begin(), [](char a, char b) {
                           return std::tolower(static_cast<unsigned char>(a)) ==
                                  std::tolower(static_cast<unsigned char>(b));
                       }
                   );
        }
    );
    if (named == resources.layout.gadgets.end() ||
        named->common.type != ui::gui_layout::GadgetType::button)
        return difference;
    const auto binding = button_sprite(resources, *named);
    if (binding.sequence == nullptr || binding.base_frame >= binding.sequence->frames.size())
        return difference;
    formats::gaf::RenderResult rendered;
    const auto pixels = frame_pixels(binding.sequence->frames[binding.base_frame], rendered);
    if (!pixels || pixels->pixels.size() != pixels->coverage.size())
        return difference;
    const PaletteBytes& palette =
        background.palette.has_value() ? *background.palette : resources.gui_palette;
    for (std::size_t row = 0; row < pixels->height; ++row) {
        for (std::size_t column = 0; column < pixels->width; ++column) {
            const std::size_t at = row * pixels->width + column;
            const int64_t x = int64_t{named->common.x} + static_cast<int64_t>(column);
            const int64_t y = int64_t{named->common.y} + static_cast<int64_t>(row);
            if (pixels->coverage[at] == 0 || x < 0 || y < 0 || x >= int64_t{picture.width} ||
                y >= int64_t{picture.height})
                continue;
            const uint8_t* drawn =
                palette.data() + static_cast<std::size_t>(pixels->pixels[at]) * palette_entry_bytes;
            const uint8_t* under =
                picture.rgb.data() +
                (static_cast<std::size_t>(y) * picture.width + static_cast<std::size_t>(x)) * 3U;
            bool differs = false;
            for (std::size_t channel = 0; channel < 3U; ++channel) {
                const int32_t gap =
                    static_cast<int32_t>(drawn[channel]) - static_cast<int32_t>(under[channel]);
                differs = differs || gap > menu_art_tolerance || -gap > menu_art_tolerance;
            }
            ++difference.compared;
            if (differs)
                ++difference.differing;
        }
    }
    return difference;
}

namespace {

/// The best square of the pictures a frame was cut from.
struct CutMatch {
    const Image* picture = nullptr; ///< the picture; null when none matched
    int64_t x = 0;                  ///< the square's left column in it
    int64_t y = 0;                  ///< the square's top row in it
    std::size_t matching = 0;       ///< the frame's pixels whose colours match the square's
};

/// Finds the square of the pictures, near a place, that matches a frame best.
///
/// @param colours the frame's colour at each of its pixels, three bytes a pixel
/// @param width the frame's width
/// @param height the frame's height
/// @param pictures the pictures searched
/// @param x the place's column
/// @param y the place's row
/// @param reach how far each way from the place a square is sought
/// @param least the fewest matching pixels a square must have
/// @return the best square, or no picture when none has `least`
CutMatch find_cut(
    std::span<const uint8_t> colours,
    std::size_t width,
    std::size_t height,
    std::span<const Image* const> pictures,
    int64_t x,
    int64_t y,
    int32_t reach,
    std::size_t least
) {
    CutMatch best;
    const std::size_t count = width * height;
    for (const Image* picture : pictures) {
        if (picture == nullptr ||
            picture->rgb.size() < static_cast<std::size_t>(picture->width) * picture->height * 3U)
            continue;
        for (int64_t top = y - reach; top <= y + reach; ++top) {
            for (int64_t left = x - reach; left <= x + reach; ++left) {
                if (left < 0 || top < 0 ||
                    left + static_cast<int64_t>(width) > int64_t{picture->width} ||
                    top + static_cast<int64_t>(height) > int64_t{picture->height})
                    continue;
                // A square that can no longer beat the best, or reach the
                // least, is left as soon as that is known.
                const std::size_t needed = std::max(least, best.matching + 1U);
                std::size_t matching = 0;
                std::size_t missed = 0;
                for (std::size_t row = 0; row < height && count - missed >= needed; ++row) {
                    const uint8_t* under = picture->rgb.data() +
                                           ((static_cast<std::size_t>(top) + row) * picture->width +
                                            static_cast<std::size_t>(left)) *
                                               3U;
                    const uint8_t* drawn = colours.data() + row * width * 3U;
                    for (std::size_t column = 0; column < width; ++column) {
                        if (std::memcmp(under + column * 3U, drawn + column * 3U, 3U) == 0)
                            ++matching;
                        else
                            ++missed;
                    }
                }
                if (matching >= needed) {
                    best = {picture, left, top, matching};
                }
            }
        }
    }
    return best;
}

/// Keeps, of the marked pixels of a frame, only its largest run: the most
/// pixels joined through their eight neighbours. A tie keeps the run found
/// first, row by row from the top.
///
/// @param[in,out] marked one byte a pixel, nonzero where marked; on return
///     nonzero only on the largest run
/// @param width the frame's width
/// @param height the frame's height
void keep_largest_run(std::vector<uint8_t>& marked, std::size_t width, std::size_t height) {
    const std::size_t count = width * height;
    // The run each pixel belongs to, from 1; 0 for a pixel not marked.
    std::vector<uint32_t> run(count, 0);
    std::vector<std::size_t> pending;
    uint32_t runs = 0;
    uint32_t largest = 0;
    std::size_t largest_size = 0;
    for (std::size_t start = 0; start < count; ++start) {
        if (marked[start] == 0 || run[start] != 0)
            continue;
        ++runs;
        std::size_t size = 0;
        run[start] = runs;
        pending.assign(1, start);
        while (!pending.empty()) {
            const std::size_t at = pending.back();
            pending.pop_back();
            ++size;
            const std::size_t row = at / width;
            const std::size_t column = at % width;
            for (std::size_t next_row = row == 0 ? 0 : row - 1;
                 next_row <= row + 1 && next_row < height;
                 ++next_row) {
                for (std::size_t next_column = column == 0 ? 0 : column - 1;
                     next_column <= column + 1 && next_column < width;
                     ++next_column) {
                    const std::size_t next = next_row * width + next_column;
                    if (marked[next] != 0 && run[next] == 0) {
                        run[next] = runs;
                        pending.push_back(next);
                    }
                }
            }
        }
        if (size > largest_size) {
            largest = runs;
            largest_size = size;
        }
    }
    for (std::size_t at = 0; at < count; ++at)
        marked[at] = largest != 0 && run[at] == largest ? 1 : 0;
}

} // namespace

std::size_t leave_out_cut_backdrop(
    ScreenResources& resources,
    std::string_view name,
    std::span<const Image* const> pictures,
    int32_t reach
) {
    const auto named = std::find_if(
        resources.layout.gadgets.begin(),
        resources.layout.gadgets.end(),
        [name](const ui::gui_layout::Gadget& gadget) {
            return ascii_equal(gadget.common.name, name);
        }
    );
    if (named == resources.layout.gadgets.end() || reach < 0)
        return 0;
    const auto sequence = std::find_if(
        resources.sprites.sequences.begin(),
        resources.sprites.sequences.end(),
        [name](const formats::gaf::Sequence& candidate) {
            return ascii_equal(name, candidate.name);
        }
    );
    if (sequence == resources.sprites.sequences.end())
        return 0;
    // The pictures the screen's background could be: the same size as it.
    std::vector<const Image*> sized;
    for (const Image* picture : pictures) {
        if (picture != nullptr && picture->width == resources.background.width &&
            picture->height == resources.background.height)
            sized.push_back(picture);
    }
    if (sized.empty())
        return 0;
    const PaletteBytes& palette = resources.background.palette.has_value()
                                      ? *resources.background.palette
                                      : resources.gui_palette;

    // Each frame drawn as its own pixels, with the pixels that differ from
    // the square it was cut from; none for a frame no square matches.
    struct Painted {
        formats::gaf::Frame* frame = nullptr;
        std::vector<uint8_t> differing;
    };

    std::vector<Painted> painted;
    std::vector<uint8_t> colours;
    for (auto& frame : sequence->frames) {
        if (!drawn_as_held(frame))
            continue;
        const std::size_t width = frame.width;
        const std::size_t height = frame.height;
        const std::size_t count = width * height;
        colours.resize(count * 3U);
        for (std::size_t at = 0; at < count; ++at) {
            const uint8_t* entry =
                palette.data() + static_cast<std::size_t>(frame.pixels[at]) * palette_entry_bytes;
            std::memcpy(colours.data() + at * 3U, entry, 3U);
        }
        const CutMatch cut = find_cut(
            colours,
            width,
            height,
            sized,
            named->common.x,
            named->common.y,
            reach,
            (count + 1U) / 2U
        );
        if (cut.picture == nullptr)
            continue;
        Painted found{&frame, std::vector<uint8_t>(count, 0)};
        for (std::size_t row = 0; row < height; ++row) {
            const uint8_t* under = cut.picture->rgb.data() +
                                   ((static_cast<std::size_t>(cut.y) + row) * cut.picture->width +
                                    static_cast<std::size_t>(cut.x)) *
                                       3U;
            for (std::size_t column = 0; column < width; ++column) {
                const std::size_t at = row * width + column;
                found.differing[at] =
                    std::memcmp(under + column * 3U, colours.data() + at * 3U, 3U) != 0 ? 1 : 0;
            }
        }
        painted.push_back(std::move(found));
    }
    if (painted.empty())
        return 0;
    // The first frame, the button at rest, is its paint's largest run.
    const formats::gaf::Frame& rest = *painted.front().frame;
    std::vector<uint8_t> rest_paint = painted.front().differing;
    keep_largest_run(rest_paint, rest.width, rest.height);
    // A pixel every frame of the same size holds alike is the same in all of
    // them: paint where the rest frame's paint has it, backdrop elsewhere.
    const std::size_t rest_count = std::size_t{rest.width} * rest.height;
    std::vector<uint8_t> alike(rest_count, 1);
    for (const Painted& each : painted) {
        if (each.frame->width != rest.width || each.frame->height != rest.height)
            continue;
        for (std::size_t at = 0; at < rest_count; ++at) {
            if (each.frame->pixels[at] != rest.pixels[at])
                alike[at] = 0;
        }
    }
    std::size_t changed = 0;
    for (Painted& each : painted) {
        formats::gaf::Frame& frame = *each.frame;
        const std::size_t count = std::size_t{frame.width} * frame.height;
        std::vector<uint8_t>& paint = each.differing;
        if (&frame == &rest) {
            paint = rest_paint;
        } else {
            if (frame.width == rest.width && frame.height == rest.height) {
                for (std::size_t at = 0; at < count; ++at) {
                    if (alike[at] != 0 && rest_paint[at] == 0)
                        paint[at] = 0;
                }
            }
            keep_largest_run(paint, frame.width, frame.height);
        }
        for (std::size_t at = 0; at < count; ++at) {
            if (paint[at] == 0)
                frame.coverage[at] = 0;
        }
        ++changed;
    }
    return changed;
}

std::vector<Image> archived_pictures(const AssetStore& assets, std::string_view path) {
    std::vector<Image> copies;
    const auto mounts = assets.mount_paths();
    for (std::size_t index = 0; index < mounts.size(); ++index) {
        const auto& mounted = assets.mounted(index);
        if (!holds_file(mounted, path))
            continue;
        try {
            auto bytes = ui::decoded::require(mounted.read_node(*mounted.lookup(path)), path);
            auto decoded = decode_pcx(bytes);
            if (decoded.ok() && decoded.value)
                copies.push_back(std::move(*decoded.value));
        } catch (const std::exception&) {
            continue;
        }
    }
    return copies;
}

bool in_main_menu_band(const ui::gui_layout::Gadget& gadget) noexcept {
    const auto& common = gadget.common;
    if (common.width <= 0 || common.height <= 0)
        return false;
    return common.x >= 0 && common.y >= main_menu_band_top &&
           common.x + common.width <= main_menu_band_width &&
           common.y + common.height <= main_menu_band_top + main_menu_band_rows;
}

std::size_t cover_main_menu_band(
    ui::gui_layout::Layout& layout, std::span<const std::string_view> kept
) noexcept {
    const auto same_name = [](std::string_view left, std::string_view right) {
        return left.size() == right.size() &&
               std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
                   const auto lower = [](char c) {
                       return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
                   };
                   return lower(a) == lower(b);
               });
    };
    std::size_t covered = 0;
    for (std::size_t index = 1; index < layout.gadgets.size(); ++index) {
        auto& gadget = layout.gadgets[index];
        if (!in_main_menu_band(gadget))
            continue;
        if (std::any_of(kept.begin(), kept.end(), [&](std::string_view name) {
                return same_name(gadget.common.name, name);
            }))
            continue;
        gadget.common.attributes = static_cast<int32_t>(
            static_cast<uint32_t>(gadget.common.attributes) | ui::gui_layout::attribute::no_focus
        );
        if (auto* button = std::get_if<ui::gui_layout::ButtonFields>(&gadget.fields))
            button->quick_key = 0;
        ++covered;
    }
    return covered;
}

std::optional<AssetData>
base_game_main_menu_background(const AssetStore& assets, const std::filesystem::path& mod_folder) {
    const auto mounts = assets.mount_paths();
    for (std::size_t index = 0; index < mounts.size(); ++index) {
        const auto& mounted = assets.mounted(index);
        if (!holds_file(mounted, main_menu_background) || in_mod_folder(mounts[index], mod_folder))
            continue;
        auto bytes = ui::decoded::require(
            mounted.read_node(*mounted.lookup(main_menu_background)), main_menu_background
        );
        return AssetData{std::move(bytes), mounts[index], true};
    }
    return std::nullopt;
}

bool from_mod_folder(
    const AssetStore& assets, std::string_view path, const std::filesystem::path& mod_folder
) {
    if (mod_folder.empty())
        return false;
    if (const auto loose = assets.loose_file(path)) {
        // A loose file is the mod's when it lies under the mod's folder.
        std::error_code error;
        const auto folder = std::filesystem::weakly_canonical(mod_folder, error);
        if (error)
            return false;
        const auto file = std::filesystem::weakly_canonical(*loose, error);
        if (error)
            return false;
        const auto relative = file.lexically_relative(folder);
        return !relative.empty() && *relative.begin() != "..";
    }
    const auto archive = assets.providing_archive(path);
    return archive && in_mod_folder(*archive, mod_folder);
}

std::string describe_draw_fault(const DrawFault& fault, std::string_view file) {
    const std::string in_file = file.empty() ? std::string() : " in " + std::string(file);
    switch (fault.kind) {
    case DrawFaultKind::missing_sequence:
        return fault.gadget + " asks for GAF sequence " + fault.sequence +
               ", which the screen's art lacks; drawn without it";
    case DrawFaultKind::undecodable_frame:
        return fault.gadget + ": frame index " + std::to_string(fault.frame) + " of GAF sequence " +
               fault.sequence + in_file + " cannot be decoded (" + fault.error +
               "); drawn without it";
    case DrawFaultKind::missing_frame:
        break;
    }
    return fault.gadget + " asks for frame index " + std::to_string(fault.frame) +
           " of GAF sequence " + fault.sequence + in_file + ", which has " +
           std::to_string(fault.frames) + (fault.frames == 1 ? " frame" : " frames") +
           "; drawn without it";
}

Surface render_screen(
    const ScreenResources& resources,
    std::span<const ButtonPresentation> presentation,
    std::span<const ListPresentation> lists,
    std::vector<DrawFault>* faults
) {
    Surface result;
    render_screen_into(result, resources, presentation, lists, faults);
    return result;
}

void render_screen_into(
    Surface& result,
    const ScreenResources& resources,
    std::span<const ButtonPresentation> presentation,
    std::span<const ListPresentation> lists,
    std::vector<DrawFault>* faults
) {
    // The background is copied into the surface's own memory, which keeps
    // its size from one screen to the next.
    const Image& background = resources.background;
    const auto expected_background =
        static_cast<uint64_t>(background.width) * background.height * 3U;
    if (expected_background > std::numeric_limits<std::size_t>::max() ||
        background.rgb.size() != static_cast<std::size_t>(expected_background))
        throw std::runtime_error("GUI background has inconsistent RGB data");
    result.width = background.width;
    result.height = background.height;
    result.rgb.assign(background.rgb.begin(), background.rgb.end());
    const auto expected_rgb = static_cast<uint64_t>(result.width) * result.height * 3U;
    if (expected_rgb > std::numeric_limits<std::size_t>::max() ||
        result.rgb.size() != static_cast<std::size_t>(expected_rgb)) {
        throw std::runtime_error("main-menu background has inconsistent RGB data");
    }

    const PaletteBytes& active_palette = resources.background.palette.has_value()
                                             ? *resources.background.palette
                                             : resources.gui_palette;
    // The screen setup remaps as remap(guipal, active FrontendX palette).
    const auto gui_to_active = remap_palette(resources.gui_palette, active_palette);
    const auto gui_color = [&](uint8_t index) {
        return palette_rgb(active_palette, gui_to_active[index]);
    };
    // Grayed-out buttons are darkened in the game palette the shade table
    // indexes: the screen bitmap's, or PALETTE.PAL's for a screen drawn in the
    // GUI palette alone. The first one darkened sets up the shade the rest of
    // the render shares.
    const PaletteBytes* shade_palette =
        resources.background.palette.has_value() ? &*resources.background.palette
        : resources.game_palette.has_value()     ? &*resources.game_palette
                                                 : nullptr;
    std::optional<GrayedShade> grayed_shade;
    const int32_t caption_row_height = formats::fnt::line_height(resources.font);

    for (const auto& gadget : resources.layout.gadgets) {
        if (gadget.common.active == 0)
            continue;
        const auto* state = presentation_for(gadget.common.name, presentation);
        if (gadget.common.type == ui::gui_layout::GadgetType::label) {
            draw_label(
                result,
                gadget,
                label_font_of(resources),
                active_palette,
                resources.light_table,
                gui_color(palette_underline),
                state != nullptr && state->whole_name
            );
            continue;
        }
        if (gadget.common.type == ui::gui_layout::GadgetType::list_box) {
            if (const auto* list = list_for(gadget.common.name, lists)) {
                const bool grey_row =
                    std::any_of(list->grey.begin(), list->grey.end(), [](uint8_t mark) {
                        return mark != 0;
                    });
                if (grey_row && shade_palette != nullptr && !grayed_shade)
                    grayed_shade.emplace(
                        *shade_palette,
                        remembered_gray_table(
                            resources.game_palette.has_value() ? *resources.game_palette
                                                               : *shade_palette
                        ),
                        resources.shade_table,
                        grayed_shade_row
                    );
                // The table the shade reads lives as long as the shade does.
                std::vector<uint8_t> flagged_table;
                std::optional<GrayedShade> flagged_shade;
                if (shade_palette != nullptr &&
                    std::find(list->flags.begin(), list->flags.end(), list_row_shaded) !=
                        list->flags.end()) {
                    flagged_table = flagged_row_table(resources.shade_table);
                    flagged_shade.emplace(
                        *shade_palette,
                        flagged_table,
                        resources.shade_table,
                        flagged_row_shades.back()
                    );
                }
                draw_list_box(
                    result,
                    gadget,
                    *list,
                    resources.font,
                    active_palette,
                    resources.light_table,
                    grey_row && grayed_shade ? &*grayed_shade : nullptr,
                    flagged_shade ? &*flagged_shade : nullptr
                );
            }
            continue;
        }
        // A hot surface given an image and frame at run time (the setup rows'
        // colour and allegiance) shows that frame over its rectangle, and
        // nothing when the art lacks the sequence or the frame. A player's
        // colour, kept in the game's shared art, is stretched over the
        // rectangle; the screen's own art, such as the setup's team icons, is
        // drawn as large as it is from the rectangle's corner.
        if (gadget.common.type == ui::gui_layout::GadgetType::hot_surface && state != nullptr &&
            state->sprite.has_value() && state->gaf_frame.has_value()) {
            const auto binding = resolve_button_sprite(resources, gadget, state);
            const auto frame_index = *state->gaf_frame;
            if (binding.sequence == nullptr) {
                note_fault(
                    faults,
                    resources,
                    DrawFaultKind::missing_sequence,
                    gadget,
                    binding,
                    state->sprite->sequence,
                    frame_index
                );
                continue;
            }
            if (frame_index >= binding.sequence->frames.size()) {
                note_fault(
                    faults,
                    resources,
                    DrawFaultKind::missing_frame,
                    gadget,
                    binding,
                    {},
                    frame_index
                );
                continue;
            }
            formats::gaf::RenderResult rendered;
            const auto pixels = frame_pixels(binding.sequence->frames[frame_index], rendered);
            if (!pixels) {
                note_fault(
                    faults,
                    resources,
                    DrawFaultKind::undecodable_frame,
                    gadget,
                    binding,
                    {},
                    frame_index,
                    rendered.error->message
                );
                continue;
            }
            const SourceRect rect{
                gadget.common.x, gadget.common.y, gadget.common.width, gadget.common.height
            };
            if (state->sprite->archive == SpriteArchive::global && rect.width > 0 &&
                rect.height > 0)
                draw_picture(
                    result,
                    active_palette,
                    {static_cast<int32_t>(pixels->width),
                     static_cast<int32_t>(pixels->height),
                     pixels->pixels},
                    rect,
                    {0, 0, static_cast<int32_t>(result.width), static_cast<int32_t>(result.height)}
                );
            else
                blit(result, *pixels, rect.x, rect.y, active_palette);
            continue;
        }
        if (gadget.common.type != ui::gui_layout::GadgetType::button)
            continue;
        const auto condition = state == nullptr ? ButtonCondition::normal : state->condition;
        if (condition == ButtonCondition::hidden)
            continue;
        if (std::find(
                resources.undrawn_buttons.begin(),
                resources.undrawn_buttons.end(),
                gadget.common.name
            ) != resources.undrawn_buttons.end())
            continue;
        const auto text_stage =
            state != nullptr && state->text_stage.has_value() ? *state->text_stage : 0;
        const char quick_key = state != nullptr ? state->quick_key : '\0';
        // A pressed button underlines its key in the bevel's dark colour.
        const auto underline =
            gui_color(condition == ButtonCondition::pressed ? palette_black : palette_underline);
        // A side past the art shows its name on the plain face, never a frame.
        const bool caption_only = state != nullptr && state->caption_only;
        const auto binding =
            caption_only ? ButtonSprite{} : resolve_button_sprite(resources, gadget, state);
        const auto* sequence = binding.sequence;
        constexpr uint32_t invisible_hit_attribute = 0x400U;
        const auto* button_fields = std::get_if<ui::gui_layout::ButtonFields>(&gadget.fields);
        const bool portrait_hit =
            (static_cast<uint32_t>(gadget.common.attributes) & invisible_hit_attribute) != 0 &&
            (button_fields == nullptr || button_fields->text.empty());
        if (sequence != nullptr && !sequence->frames.empty()) {
            // A button given a colour after its panel's first draw is drawn
            // lit through the light table, as 3.1c draws it.
            const auto* light_row =
                light_row_for(resources.light_table, gadget.common.foreground_color);
            std::size_t relative_frame = 0;
            if (state != nullptr && state->gaf_frame.has_value()) {
                relative_frame = *state->gaf_frame;
            } else if (condition == ButtonCondition::pressed) {
                relative_frame = 1;
            } else if (
                condition == ButtonCondition::disabled &&
                binding.base_frame < sequence->frames.size()
            ) {
                // A grayed-out button shows the frame two past its normal one,
                // or the sequence's last when it has fewer.
                relative_frame = std::min(
                    grayed_frame_offset, sequence->frames.size() - 1U - binding.base_frame
                );
            }
            const auto frame_count = sequence->frames.size();
            const auto index = binding.base_frame + relative_frame;
            // 3.1c's frame lookup finds nothing past the sequence's last
            // frame, and the button is then drawn without a picture, its
            // caption alone: a mod's picture of one frame shows what lies
            // under it while a press on it is held. A frame that cannot be
            // decoded is drawn the same way.
            formats::gaf::RenderResult rendered;
            std::optional<FramePixels> pixels;
            if (binding.base_frame < frame_count &&
                relative_frame < frame_count - binding.base_frame) {
                pixels = frame_pixels(sequence->frames[index], rendered);
                if (!pixels)
                    note_fault(
                        faults,
                        resources,
                        DrawFaultKind::undecodable_frame,
                        gadget,
                        binding,
                        {},
                        index,
                        rendered.error->message
                    );
            } else {
                note_fault(
                    faults, resources, DrawFaultKind::missing_frame, gadget, binding, {}, index
                );
            }
            // A grayed-out button is grayed and darkened too, except one that
            // cycles its frames or plain CHECKBOX art.
            constexpr uint32_t checkbox_art_attribute = 0x80U;
            const auto attributes = static_cast<uint32_t>(gadget.common.attributes);
            const bool staged = button_fields != nullptr && button_fields->stages != 0;
            const bool shaded =
                (attributes & ui::gui_layout::attribute::cycle_frames) == 0 &&
                (staged || (attributes & ui::gui_layout::attribute::scroll_step_mask) != 0 ||
                 (attributes & checkbox_art_attribute) == 0);
            const bool grayed =
                condition == ButtonCondition::disabled && shaded && shade_palette != nullptr;
            if (grayed) {
                // The gray table is PALETTE.PAL's, else the shaded palette's.
                if (!grayed_shade)
                    grayed_shade.emplace(
                        *shade_palette,
                        remembered_gray_table(
                            resources.game_palette.has_value() ? *resources.game_palette
                                                               : *shade_palette
                        ),
                        resources.shade_table,
                        grayed_shade_row
                    );
                // A button without a caption darkens its frame as it draws it.
                if (pixels && grayed_shade->usable() &&
                    (button_fields == nullptr || button_fields->text.empty())) {
                    blit_grayed(
                        result,
                        *pixels,
                        gadget.common.x,
                        gadget.common.y,
                        active_palette,
                        light_row,
                        *grayed_shade
                    );
                    continue;
                }
            }
            // The frame keeps its own size at the gadget's corner, however
            // the record's rectangle differs, as for a picture set at run
            // time or a record the first draw left unfitted. A button drawn
            // without its frame keeps its own rectangle.
            auto resolved_gadget = gadget;
            if (pixels) {
                blit(result, *pixels, gadget.common.x, gadget.common.y, active_palette, light_row);
                resolved_gadget.common.width = static_cast<int16_t>(pixels->width);
                resolved_gadget.common.height = static_cast<int16_t>(pixels->height);
            }
            draw_button_text(
                result,
                resolved_gadget,
                gadget.common.width,
                condition,
                caption_font_of(resources, gadget),
                caption_row_height,
                active_palette,
                text_stage,
                quick_key,
                underline,
                state != nullptr && state->game_text,
                state != nullptr && state->whole_name
            );
            if (grayed)
                shade_rectangle(result, gadget_rectangle(resolved_gadget), *grayed_shade);
            continue;
        }
        // The plain face is the bevel even when the record is an empty hit target.
        if (portrait_hit && !caption_only)
            continue;

        // A button is filled with map entry 20, or 19 when grayed, then given
        // its raised or sunken bevel.
        const bool disabled = condition == ButtonCondition::disabled;
        const bool sunken = condition == ButtonCondition::pressed || disabled;
        const auto fill_index = disabled ? palette_disabled_fill : palette_button_fill;
        // A raised button has map[17] on its top and left edges and map[0] on
        // its bottom and right; a pressed or disabled one has map[0] on top and
        // left and map[17] below and right, map[19] there when disabled.
        const auto top_left = gui_color(sunken ? palette_black : palette_bevel_shadow);
        const auto bottom_right = gui_color(
            disabled ? palette_disabled_fill : (sunken ? palette_bevel_shadow : palette_black)
        );
        const auto rectangle = gadget_rectangle(gadget);
        fill(result, rectangle, gui_color(fill_index));
        bevel(result, rectangle, top_left, bottom_right);
        draw_button_text(
            result,
            gadget,
            gadget.common.width,
            condition,
            caption_font_of(resources, gadget),
            caption_row_height,
            active_palette,
            text_stage,
            quick_key,
            underline,
            state != nullptr && state->game_text,
            state != nullptr && state->whole_name
        );
    }
    // The focus marker goes on last, over the records. A label, a list or a
    // text box shows no outline.
    for (const auto& gadget : resources.layout.gadgets) {
        const auto* state = presentation_for(gadget.common.name, presentation);
        const auto type = gadget.common.type;
        if (state == nullptr || !state->focused || type == ui::gui_layout::GadgetType::label ||
            type == ui::gui_layout::GadgetType::list_box ||
            type == ui::gui_layout::GadgetType::text_box)
            continue;
        light_focus_marker(result, resources, gadget);
    }
}

void light_focus_marker(
    Surface& surface, const ScreenResources& resources, const ui::gui_layout::Gadget& record
) {
    if (resources.layout.gadgets.empty())
        return;
    const auto rect = gadget_rectangle(record);
    light_focus_outline(
        surface,
        {rect.left, rect.top, rect.right, rect.bottom},
        gadget_rectangle(resources.layout.gadgets.front()),
        resources.background.palette.has_value() ? *resources.background.palette
                                                 : resources.gui_palette,
        resources.light_table
    );
}

Surface render_main_menu(
    const MainMenuResources& resources, std::span<const ButtonPresentation> presentation
) {
    return render_screen(resources, presentation);
}

namespace {

constexpr int32_t spark_stride = menu_spark_width;

bool contour_pixel(uint8_t index) {
    return (index & 0x0fu) >= 0x0du;
}

int8_t horizontal_delta(int16_t x) {
    // Odd x steps by -3, even x by 3.
    return (x & 1) != 0 ? static_cast<int8_t>(-3) : static_cast<int8_t>(3);
}

int8_t vertical_delta(int16_t y) {
    // Odd y steps by 3, even y by -3.
    return (y & 1) != 0 ? static_cast<int8_t>(3) : static_cast<int8_t>(-3);
}

// A spark born moving vertically takes the opposite sense of a turning one:
// even y => 3, odd => -3.
int8_t spawn_vertical_delta(int16_t y) {
    return (y & 1) != 0 ? static_cast<int8_t>(-3) : static_cast<int8_t>(3);
}

} // namespace

void reset_menu_sparks(MenuSparks& state, const Image& background) {
    state = {};
    state.rand_seed = 1;
    const auto count =
        static_cast<std::size_t>(menu_spark_width) * static_cast<std::size_t>(menu_spark_height);
    if (background.indices.size() >= count)
        state.dest = background.indices;
    else
        state.dest.assign(count, 0);
}

void step_menu_sparks(MenuSparks& state, Surface& surface, const Image& background) {
    using base::rand15::draw15;
    const auto count =
        static_cast<std::size_t>(menu_spark_width) * static_cast<std::size_t>(menu_spark_height);
    if (state.dest.size() != count)
        reset_menu_sparks(state, background);
    if (state.dest.size() != count)
        return;
    const auto* source = background.indices.size() >= count ? background.indices.data()
                                                            : static_cast<const uint8_t*>(nullptr);
    auto* dest = state.dest.data();
    for (auto& spark : state.sparks) {
        if (spark.active == 0) {
            const auto x = static_cast<int16_t>(draw15(state.rand_seed) % menu_spark_width);
            const auto y = static_cast<int16_t>(draw15(state.rand_seed) % menu_spark_spawn_height);
            spark.x = x;
            spark.y = y;
            spark.offset = static_cast<int32_t>(y) * spark_stride + x;
            if (!contour_pixel(dest[static_cast<std::size_t>(spark.offset)]))
                continue;
            spark.active = 1;
            spark.life = static_cast<uint8_t>(static_cast<uint8_t>(draw15(state.rand_seed)) + 1u);
            spark.turn = static_cast<uint8_t>((draw15(state.rand_seed) & 0x1f) + 1);
            if ((spark.life & 1) != 0) {
                spark.dy = spawn_vertical_delta(spark.y);
                spark.dx = 0;
            } else {
                spark.dx = horizontal_delta(spark.x);
                spark.dy = 0;
            }
            continue;
        }
        const auto old = static_cast<std::size_t>(spark.offset);
        if (source != nullptr && old < count)
            dest[old] = source[old];
        spark.x = static_cast<int16_t>(spark.x + spark.dx);
        spark.y = static_cast<int16_t>(spark.y + spark.dy);
        if (spark.x < 0 || spark.x >= menu_spark_width || spark.y < 0 ||
            spark.y >= menu_spark_height || spark.life == 0) {
            spark.active = 0;
            continue;
        }
        --spark.life;
        spark.offset += spark.dx;
        if (spark.dy != 0)
            spark.offset += static_cast<int32_t>(spark.dy) * spark_stride;
        if (spark.offset < 0 || static_cast<std::size_t>(spark.offset) >= count ||
            !contour_pixel(dest[static_cast<std::size_t>(spark.offset)])) {
            spark.active = 0;
            continue;
        }
        dest[static_cast<std::size_t>(spark.offset)] = menu_spark_pixel;
        if (spark.turn == 0) {
            if (spark.dy != 0) {
                spark.dy = 0;
                spark.dx = horizontal_delta(spark.x);
            } else {
                spark.dy = vertical_delta(spark.y);
                spark.dx = 0;
            }
            spark.turn = static_cast<uint8_t>((draw15(state.rand_seed) & 0x0f) + 1);
        } else {
            --spark.turn;
        }
    }
    if (surface.width < static_cast<uint32_t>(menu_spark_width) ||
        surface.height < static_cast<uint32_t>(menu_spark_height) ||
        surface.rgb.size() < count * 3U)
        return;
    std::array<uint8_t, 3> color{0xff, 0xff, 0xff};
    if (background.palette.has_value()) {
        const auto pal = menu_spark_pixel * 4U;
        if (pal + 2 < background.palette->size()) {
            color = {
                (*background.palette)[pal],
                (*background.palette)[pal + 1],
                (*background.palette)[pal + 2]
            };
        }
    }
    for (const auto& spark : state.sparks) {
        if (spark.active == 0 || spark.offset < 0 ||
            static_cast<std::size_t>(spark.offset) >= count ||
            dest[static_cast<std::size_t>(spark.offset)] != menu_spark_pixel)
            continue;
        if (spark.x < 0 || spark.y < 0 || spark.x >= menu_spark_width ||
            spark.y >= menu_spark_height)
            continue;
        auto* pixel = surface.rgb.data() + (static_cast<std::size_t>(spark.y) * surface.width +
                                            static_cast<std::size_t>(spark.x)) *
                                               3U;
        pixel[0] = color[0];
        pixel[1] = color[1];
        pixel[2] = color[2];
    }
}

} // namespace oa::ui::frontend_renderer
