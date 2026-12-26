// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The font handler: twelve slots, glyph pictures, and the kerning beside a font.

#include "oa/kingdoms/ui/text.hpp"

#include "oa/kingdoms/ui/text/modern_text.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/base/text.hpp"
#include "oa/base/text/line_break.hpp"
#include "oa/present/drawing/caption_layout.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <numeric>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::ui::text::fonts {
using oa::base::game_math::wrap_abs;

namespace {

/// Empty sequence names. A picture handler treats an empty name as its first
/// sequence, and each call keeps its own name.
char count_sequence[4] = {};
char frame_sequence[4] = {};
char reload_sequence[4] = {};

void require_hook(const void* function, const char* name) {
    if (function == nullptr)
        ::oa::kingdoms::ui::text::not_implemented(name);
}

int32_t pair_adjust(
    const FontHostStore& store, const FontSlot& slot, unsigned char first, unsigned char second
) {
    if (slot.kerning == 0 || slot.kerning >= store.kerning.size())
        return 0;
    const auto& hold = store.kerning.at(slot.kerning);
    if (!hold.open)
        return 0;
    return oa::formats::fnt::kerning_adjustment(hold.table, first, second);
}

bool channel_matches(int32_t stored, uint32_t channel) {
    return static_cast<uint32_t>(stored) == (channel & 0xffffu);
}

bool slot_in_range(int32_t index) {
    return static_cast<uint32_t>(index) < static_cast<uint32_t>(font_slot_count);
}

void release_surfaces(FontHostStore& store, FontSlot& slot) {
    if (store.pictures == nullptr) {
        for (FontGlyph& glyph : slot.glyphs)
            glyph.surface = -1;
        return;
    }
    require_hook(reinterpret_cast<const void*>(store.pictures->release_frame), "release_frame");
    for (FontGlyph& glyph : slot.glyphs) {
        store.pictures->release_frame(store.pictures->context, glyph.surface);
        glyph.surface = -1;
    }
}

void open_kerning(
    FontHostStore& store,
    FontSlot& slot,
    const char* directory,
    const char* name,
    int32_t& tracking,
    int32_t& numeral
) {
    tracking = 0;
    numeral = 0;
    auto& hold = store.hold_for(slot);
    if (store.tables == nullptr)
        ::oa::kingdoms::ui::text::not_implemented("read_kerning_text");
    if (store.tables->read_kerning_text == nullptr)
        ::oa::kingdoms::ui::text::not_implemented("read_kerning_text");
    const char* text = store.tables->read_kerning_text(store.tables->context, directory, name);
    if (text == nullptr) {
        hold.open = false;
        hold.table = {};
        return;
    }
    const auto decoded = oa::formats::fnt::parse_kerning_table(text);
    hold.table = decoded.ok() ? *decoded.value : oa::formats::fnt::KerningTable{};
    hold.open = true;
    if (hold.table.present) {
        tracking = hold.table.tracking;
        numeral = hold.table.numeral_tracking;
    }
}

int32_t glyph_span(const FontSlot& slot, int32_t index) {
    if (index < 0 || index >= glyphs_per_font)
        return 0;
    const FontGlyph& glyph = slot.glyphs[static_cast<std::size_t>(index)];
    return glyph.extra + glyph.width;
}

/// Glyph source reading advances, kerning pairs and line metrics from one font slot.
struct SlotGlyphSource {
    const FontHostStore& store;
    const FontSlot& slot;

    /// Returns the advance for the byte at `at` and, when requested, its kerning pair.
    [[nodiscard]] int32_t advance_at(const char* at, bool include_end) const {
        const auto base = static_cast<uint8_t>(slot.first_code);
        const auto code = static_cast<uint8_t>(*at - base);
        const auto& glyph = slot.glyphs[code];
        int32_t step = oa::base::game_math::wrap_add(glyph.width, glyph.extra);
        if (include_end || at[1] != '\0') {
            const auto next = static_cast<uint8_t>(at[1] - base);
            step = oa::base::game_math::wrap_add(step, pair_adjust(store, slot, code, next));
        }
        return step;
    }

    /// Returns the advance used while scanning for wrap breaks.
    [[nodiscard]] int32_t wrap_advance_at(const char* at) const {
        const auto current = static_cast<unsigned char>(*at);
        const auto next = static_cast<unsigned char>(at[1]);
        const int32_t span = glyph_span(slot, static_cast<int32_t>(current) - slot.first_code);
        return oa::base::game_math::wrap_add(span, pair_adjust(store, slot, current, next));
    }

    /// Returns the single-line height of the slot, in pixels.
    [[nodiscard]] int32_t line_height() const noexcept { return slot.line_height; }

    /// Returns the multi-line spacing of the slot, in pixels.
    [[nodiscard]] int32_t wrapped_line_spacing() const noexcept { return slot.extra_spacing; }
};

static_assert(oa::present::drawing::WrappableGlyphSource<SlotGlyphSource>);

/// The used slot an index names, -1 being the selected one; null for none.
const FontSlot* used_slot(const oa::kingdoms::KingdomsFontHandler& handler, int32_t& index) {
    const auto& words = font_words(handler);
    if (index == -1)
        index = words.current;
    if (!slot_in_range(index))
        return nullptr;
    const auto& slot = words.slots[static_cast<std::size_t>(index)];
    return slot.references == 0 ? nullptr : &slot;
}

/// What the modern fonts need to know of the installed font they stand in for.
modern::Font stood_for(const FontHostStore& store, const FontSlot& slot, int32_t index) {
    constexpr std::string_view bold = "b_";
    const auto& name = store.text(slot.name);
    return {
        index,
        slot.line_height,
        slot.extra_spacing,
        name.size() > bold.size() && base::text::iequals(name.substr(0, bold.size()), bold)
    };
}

/// Lists where the characters that are drawn of a text start: every byte without the modern fonts.
std::vector<std::size_t> character_starts(const FontHostStore& store, std::string_view text) {
    if (store.modern != nullptr)
        return modern::character_starts(text);
    std::vector<std::size_t> starts(text.size());
    std::iota(starts.begin(), starts.end(), std::size_t{0});
    return starts;
}

/// Draws a run in the installed font from the pen.
void draw_installed(
    const FontHostStore& store,
    const FontSlot& slot,
    int32_t x,
    int32_t y,
    const char* text,
    int32_t count
) {
    const auto base = static_cast<uint8_t>(slot.first_code);
    const SlotGlyphSource source{store, slot};
    for (; count > 0 && *text; --count, ++text) {
        const auto adjusted = static_cast<uint8_t>(*text - base);
        const FontGlyph& glyph = slot.glyphs[adjusted];
        if (adjusted != ' ' && adjusted != '\n' && adjusted != '\r') {
            require_hook(reinterpret_cast<const void*>(store.pictures->blit), "blit");
            store.pictures->blit(
                store.pictures->context,
                glyph.surface,
                x,
                oa::base::game_math::wrap_add(y, slot.line_height),
                glyph.width,
                glyph.height,
                0
            );
        }
        x = oa::base::game_math::wrap_add(x, source.advance_at(text, true));
    }
}

const char* duplicate(const char* text) {
    const auto count = std::strlen(text);
    auto* copy = new char[count + 1];
    std::memcpy(copy, text, count + 1);
    return copy;
}

} // namespace

void FontHostStore::set_text(oa::kingdoms::oa_ref32& ref, std::string value) {
    if (ref == 0 || ref >= texts.size()) {
        texts.push_back(std::move(value));
        ref = static_cast<oa::kingdoms::oa_ref32>(texts.size() - 1);
        return;
    }
    texts.at(ref) = std::move(value);
}

void FontHostStore::forget_text(oa::kingdoms::oa_ref32& ref) {
    if (ref != 0 && ref < texts.size())
        texts.at(ref).clear();
    ref = 0;
}

const std::string& FontHostStore::text(oa::kingdoms::oa_ref32 ref) const {
    if (ref == 0 || ref >= texts.size())
        return texts[0];
    return texts.at(ref);
}

const char* FontHostStore::cstr(oa::kingdoms::oa_ref32 ref) const {
    if (ref == 0 || ref >= texts.size())
        return "";
    return texts.at(ref).c_str();
}

FontHostStore::KerningHold& FontHostStore::hold_for(FontSlot& slot) {
    if (slot.kerning == 0 || slot.kerning >= kerning.size()) {
        kerning.push_back(KerningHold{});
        slot.kerning = static_cast<oa::kingdoms::oa_ref32>(kerning.size() - 1);
    }
    return kerning.at(slot.kerning);
}

void FontHostStore::forget_kerning(FontSlot& slot) {
    if (slot.kerning != 0 && slot.kerning < kerning.size())
        kerning.at(slot.kerning) = {};
    slot.kerning = 0;
}

void construct_font(oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store) {
    auto& words = font_words(handler);
    words.calls = 0;
    words.directory = 0;
    words.pictures = 0;
    words.current = -1;
    store.pictures = nullptr;
    for (FontSlot& slot : words.slots) {
        slot.line_height = 0;
        slot.extra_spacing = 0;
        slot.first_code = 0;
        slot.frame_count = 0;
        slot.name = 0;
        slot.references = 0;
        slot.kerning = 0;
        slot.red = -1;
        slot.green = -1;
        slot.blue = -1;
        for (FontGlyph& glyph : slot.glyphs) {
            glyph.width = 0;
            glyph.height = 0;
            glyph.extra = 0;
            glyph.y_origin = 0;
            glyph.surface = -1;
        }
    }
}

void destroy_font(oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store) {
    auto& words = font_words(handler);
    store.forget_text(words.directory);
    for (FontSlot& slot : words.slots) {
        store.forget_kerning(slot);
        store.forget_text(slot.name);
        release_surfaces(store, slot);
    }
    store.pictures = nullptr;
    words.pictures = 0;
}

void text_set_font_directory(
    oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store, const char* directory
) {
    if (directory == nullptr)
        return;
    store.set_text(font_words(handler).directory, directory);
}

void text_load_font_glyphs(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    const char* name,
    int32_t index
) {
    auto& words = font_words(handler);
    const std::string path = store.text(words.directory) + name;
    FontSlot& slot = words.slots.at(static_cast<std::size_t>(index));
    store.set_text(slot.name, name);
    // Stale on entry. The kerning open clears both before it reads the file.
    int32_t tracking = 1;
    int32_t numeral = 1;
    open_kerning(store, slot, store.cstr(words.directory), name, tracking, numeral);
    if (store.pictures != nullptr) {
        require_hook(reinterpret_cast<const void*>(store.pictures->count_frames), "count_frames");
        require_hook(reinterpret_cast<const void*>(store.pictures->load_frame), "load_frame");
        require_hook(reinterpret_cast<const void*>(store.pictures->frame_size), "frame_size");
        require_hook(reinterpret_cast<const void*>(store.pictures->frame_origin), "frame_origin");
        int32_t count =
            store.pictures->count_frames(store.pictures->context, path.c_str(), count_sequence, 0);
        count = std::min(count, static_cast<int32_t>(glyphs_per_font));
        for (int32_t frame = 0; frame < count; ++frame) {
            const int32_t surface = store.pictures->load_frame(
                store.pictures->context, path.c_str(), frame_sequence, frame
            );
            int32_t width = 0;
            int32_t height = 0;
            store.pictures->frame_size(store.pictures->context, surface, &width, &height);
            int32_t origin_x = 0;
            int32_t origin_y = 0;
            store.pictures->frame_origin(store.pictures->context, surface, &origin_x, &origin_y);
            const int32_t tracking_for_frame = frame >= 0x30 && frame <= 0x39 ? numeral : tracking;
            FontGlyph& glyph = slot.glyphs[static_cast<std::size_t>(frame)];
            glyph.surface = surface;
            glyph.width = width;
            glyph.height = height;
            glyph.extra = wrap_abs(origin_x) + tracking_for_frame;
            glyph.y_origin = wrap_abs(origin_y);
            if (frame == 0x49) {
                slot.line_height = height;
                slot.extra_spacing = height + height / 2;
            }
        }
        slot.frame_count = count;
    }
    slot.first_code = 0;
    slot.references += 1;
}

int32_t find_font(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    const char* name,
    uint32_t colour
) {
    if (name == nullptr)
        return -1;
    uint32_t red = 0xffffu;
    uint32_t green = 0xffffu;
    uint32_t blue = 0xffffu;
    const uint32_t high = colour & 0xff000000u;
    if (high == 0) {
        red = (colour >> 16) & 0xffu;
        green = (colour >> 8) & 0xffu;
        blue = colour & 0xffu;
    }
    auto& words = font_words(handler);
    for (int32_t index = 0; index < font_slot_count; ++index) {
        FontSlot& slot = words.slots.at(static_cast<std::size_t>(index));
        if (slot.references == 0)
            continue;
        if (!base::text::iequals(store.cstr(slot.name), name))
            continue;
        if (!channel_matches(slot.red, red) || !channel_matches(slot.green, green) ||
            !channel_matches(slot.blue, blue))
            continue;
        slot.references += 1;
        return index;
    }
    for (int32_t index = 0; index < font_slot_count; ++index) {
        FontSlot& slot = words.slots.at(static_cast<std::size_t>(index));
        if (slot.references != 0)
            continue;
        if (store.pictures != nullptr && high == 0) {
            require_hook(reinterpret_cast<const void*>(store.pictures->set_colour), "set_colour");
            store.pictures->set_colour(
                store.pictures->context,
                0xff,
                static_cast<int32_t>(red),
                static_cast<int32_t>(green),
                static_cast<int32_t>(blue)
            );
        }
        text_load_font_glyphs(handler, store, name, index);
        if (store.pictures != nullptr && high == 0) {
            require_hook(
                reinterpret_cast<const void*>(store.pictures->clear_colour), "clear_colour"
            );
            store.pictures->clear_colour(store.pictures->context, 0xff);
        }
        slot.red = static_cast<int32_t>(red & 0xffffu);
        slot.green = static_cast<int32_t>(green & 0xffffu);
        slot.blue = static_cast<int32_t>(blue & 0xffffu);
        return index;
    }
    return -1;
}

int32_t
load_font(oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store, const char* name) {
    return find_font(handler, store, name, 0xff000000u);
}

void release_font(oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store, int32_t index) {
    if (!slot_in_range(index))
        return;
    auto& words = font_words(handler);
    FontSlot& slot = words.slots.at(static_cast<std::size_t>(index));
    if (slot.references == 0)
        return;
    slot.references -= 1;
    if (slot.references != 0)
        return;
    if (words.current == index)
        words.current = -1;
    store.forget_kerning(slot);
    store.forget_text(slot.name);
    release_surfaces(store, slot);
    slot.first_code = 0;
    slot.frame_count = 0;
    slot.red = -1;
    slot.green = -1;
    slot.blue = -1;
}

void retain_font(oa::kingdoms::KingdomsFontHandler& handler, int32_t index) {
    if (!slot_in_range(index))
        return;
    FontSlot& slot = font_words(handler).slots.at(static_cast<std::size_t>(index));
    if (slot.references == 0)
        return;
    slot.references += 1;
}

int32_t load_from_stream(
    oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store, const FontStreamHooks& stream
) {
    require_hook(reinterpret_cast<const void*>(stream.read_integer), "read_integer");
    require_hook(reinterpret_cast<const void*>(stream.skip_to_name), "skip_to_name");
    require_hook(reinterpret_cast<const void*>(stream.read_name_bytes), "read_name_bytes");
    (void)stream.read_integer(stream.context);
    const int32_t length = stream.read_integer(stream.context);
    if (length < 0)
        ::oa::kingdoms::ui::text::not_implemented("font name length");
    std::string name(static_cast<std::size_t>(length), '\0');
    stream.skip_to_name(stream.context, 0x7fffffff, 0x20);
    stream.read_name_bytes(stream.context, name.data(), length);
    if (length == 0 || name[0] == '\0')
        return -1;
    return load_font(handler, store, name.c_str());
}

void write_font(
    oa::kingdoms::KingdomsFontHandler& handler,
    const FontHostStore& store,
    const FontStreamHooks& stream,
    int32_t index
) {
    require_hook(reinterpret_cast<const void*>(stream.write_integer), "write_integer");
    require_hook(reinterpret_cast<const void*>(stream.write_byte), "write_byte");
    require_hook(reinterpret_cast<const void*>(stream.stream_state), "stream_state");
    stream.write_integer(stream.context, 1);
    if (slot_in_range(index)) {
        const FontSlot& slot = font_words(handler).slots.at(static_cast<std::size_t>(index));
        if (slot.references != 0) {
            const std::string& name = store.text(slot.name);
            require_hook(reinterpret_cast<const void*>(stream.write_name), "write_name");
            stream.write_integer(stream.context, static_cast<int32_t>(name.size()));
            stream.write_name(stream.context, name.c_str());
        } else {
            stream.write_integer(stream.context, 0);
        }
    } else {
        stream.write_integer(stream.context, 0);
    }
    stream.write_byte(stream.context, 0x0a);
    const int32_t state = stream.stream_state(stream.context);
    if ((state & 6) == 0) {
        require_hook(reinterpret_cast<const void*>(stream.sync), "sync");
        if (stream.sync(stream.context) == -1) {
            require_hook(reinterpret_cast<const void*>(stream.mark_failed), "mark_failed");
            stream.mark_failed(stream.context, state | 4, 0);
        }
    }
}

int32_t font_height(const oa::kingdoms::KingdomsFontHandler& handler, int32_t index) {
    if (index == -1)
        index = font_words(handler).current;
    if (!slot_in_range(index))
        return 0;
    const FontSlot& slot = font_words(handler).slots.at(static_cast<std::size_t>(index));
    if (slot.references == 0)
        return 0;
    return slot.line_height;
}

void draw_text(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t x,
    int32_t y,
    int32_t index,
    const char* text,
    int32_t count
) {
    const auto* slot = used_slot(handler, index);
    if (slot == nullptr || store.pictures == nullptr || count <= 0)
        return;
    if (store.modern == nullptr) {
        draw_installed(store, *slot, x, y, text, count);
        return;
    }
    const std::string_view given(text);
    std::string line(
        given.substr(0, base::text::whole_character_bytes(given, static_cast<std::size_t>(count)))
    );
    if (modern::prepare(store.modern, line))
        modern::draw(*store.modern, stood_for(store, *slot, index), x, y, line);
    else
        draw_installed(store, *slot, x, y, line.c_str(), static_cast<int32_t>(line.size()));
}

void gui_measure_font_text(
    const oa::kingdoms::KingdomsFontHandler& handler,
    const FontHostStore& store,
    int32_t& width,
    int32_t& height,
    int32_t index,
    const char* text
) {
    const auto* slot = used_slot(handler, index);
    if (slot == nullptr)
        return;
    std::string line(text);
    if (modern::prepare(store.modern, line)) {
        width = modern::width(*store.modern, stood_for(store, *slot, index), line);
        height = slot->line_height;
        return;
    }
    const auto extent =
        oa::present::drawing::measure_caption(SlotGlyphSource{store, *slot}, line.c_str());
    width = extent.width;
    height = extent.height;
}

void gui_draw_wrapped_text(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const char* text,
    int32_t style,
    int32_t index
) {
    constexpr int32_t left = 0x01;
    constexpr int32_t right = 0x02;
    constexpr int32_t top = 0x04;
    constexpr int32_t bottom = 0x08;
    constexpr int32_t wrap = 0x10;

    const auto* slot = used_slot(handler, index);
    if (slot == nullptr)
        return;

    const oa::present::drawing::CaptionBoxStyle box_style{
        oa::present::drawing::resolve_span_align((style & left) != 0, (style & right) != 0),
        oa::present::drawing::resolve_span_align((style & top) != 0, (style & bottom) != 0),
        (style & wrap) != 0,
    };
    std::string caption(text);
    if (modern::prepare(store.modern, caption)) {
        modern::draw_box(
            *store.modern, stood_for(store, *slot, index), x, y, width, height, caption, box_style
        );
        return;
    }
    if (store.pictures == nullptr)
        return;
    oa::present::drawing::layout_caption_box(
        SlotGlyphSource{store, *slot},
        x,
        y,
        width,
        height,
        caption.c_str(),
        box_style,
        [&](int32_t column, int32_t row, const char* line, int32_t count) {
            draw_installed(store, *slot, column, row, line, count);
        }
    );
}

const char* copy_name(
    const oa::kingdoms::KingdomsFontHandler& handler, const FontHostStore& store, int32_t index
) {
    if (!slot_in_range(index))
        return duplicate("");
    const FontSlot& slot = font_words(handler).slots.at(static_cast<std::size_t>(index));
    if (slot.references == 0)
        return duplicate("");
    return duplicate(store.cstr(slot.name));
}

int32_t text_wrap_font_line(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t width,
    char* text,
    int32_t index
) {
    if (width < 1 || text == nullptr)
        return 0;
    auto& words = font_words(handler);
    if (index == -1)
        index = words.current;
    if (!slot_in_range(index))
        return 0;
    FontSlot& slot = words.slots.at(static_cast<std::size_t>(index));
    if (slot.references == 0)
        return 0;
    return oa::present::drawing::wrap_caption_in_place(SlotGlyphSource{store, slot}, width, text);
}

int32_t text_measure_wrapped_text(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t index,
    int32_t width,
    char* text
) {
    const int32_t lines = text_wrap_font_line(handler, store, width, text, index);
    if (!slot_in_range(index))
        return 0;
    const FontSlot& slot = font_words(handler).slots.at(static_cast<std::size_t>(index));
    return oa::present::drawing::wrapped_caption_height(
        lines, slot.line_height, slot.extra_spacing
    );
}

int32_t break_text(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t width,
    std::string& text,
    int32_t index
) {
    const auto* slot = used_slot(handler, index);
    if (width < 1 || slot == nullptr)
        return 0;
    if (!modern::prepare(store.modern, text))
        return text_wrap_font_line(handler, store, width, text.data(), index);
    std::string broken;
    const auto rows = modern::rows(*store.modern, stood_for(store, *slot, index), width, text);
    for (const auto& row : rows) {
        if (&row != &rows.front())
            broken += '\n';
        broken += text.substr(row.offset, row.bytes);
    }
    text = std::move(broken);
    return static_cast<int32_t>(rows.size());
}

int32_t row_spacing(
    const oa::kingdoms::KingdomsFontHandler& handler,
    const FontHostStore& store,
    int32_t index,
    std::string text
) {
    const auto* slot = used_slot(handler, index);
    if (slot == nullptr)
        return 0;
    return modern::prepare(store.modern, text) ? modern::row_spacing(stood_for(store, *slot, index))
                                               : slot->extra_spacing;
}

std::vector<oa::present::drawing::GlyphEnd> character_ends(
    const oa::kingdoms::KingdomsFontHandler& handler,
    const FontHostStore& store,
    int32_t index,
    std::string_view line
) {
    const auto* slot = used_slot(handler, index);
    if (slot == nullptr)
        return {};
    std::vector<oa::present::drawing::GlyphEnd> ends;
    std::string read(line);
    const bool drawn_modern = modern::prepare(store.modern, read);
    if (drawn_modern)
        ends = modern::characters(*store.modern, stood_for(store, *slot, index), read);
    // The places are those of the text given, which may hold bytes of the code page. What
    // is left of a cut character is not drawn, and goes with the character before it.
    const auto starts = character_starts(store, line);
    int32_t pen = 0;
    for (std::size_t place = 0; place < starts.size(); ++place) {
        const auto at = starts[place];
        const auto bytes = (place + 1 < starts.size() ? starts[place + 1] : line.size()) - at;
        if (drawn_modern) {
            ends[place].offset = at;
            ends[place].bytes = bytes;
        } else {
            const char letter[2]{read[place], '\0'};
            pen = oa::base::game_math::wrap_add(
                pen, SlotGlyphSource{store, *slot}.advance_at(letter, false)
            );
            ends.push_back({at, bytes, pen});
        }
    }
    return ends;
}

CaretPlace caret_place(
    oa::kingdoms::KingdomsFontHandler& handler,
    FontHostStore& store,
    int32_t width,
    std::string_view text,
    std::size_t caret,
    int32_t index
) {
    const auto* slot = used_slot(handler, index);
    if (slot == nullptr)
        return {};
    std::string whole(text);
    const auto starts = character_starts(store, text);
    const auto characters_before =
        static_cast<std::size_t>(std::ranges::lower_bound(starts, caret) - starts.begin());
    if (modern::prepare(store.modern, whole)) {
        const auto font = stood_for(store, *slot, index);
        const auto rows = modern::rows(*store.modern, font, width, whole);
        std::size_t at = 0;
        for (std::size_t i = 0; i < characters_before; ++i)
            at += base::text::break_character(std::string_view(whole).substr(at)).bytes;
        std::size_t row = 0;
        while (row + 1 < rows.size() && rows[row + 1].offset <= at)
            ++row;
        const auto before = whole.substr(rows[row].offset, at - rows[row].offset);
        return {static_cast<int32_t>(row), modern::width(*store.modern, font, before)};
    }
    // The space a row ends at becomes a line feed, and no byte moves.
    (void)text_wrap_font_line(handler, store, width, whole.data(), index);
    const auto end = whole.begin() + static_cast<std::ptrdiff_t>(characters_before);
    const auto start = std::find(std::make_reverse_iterator(end), whole.rend(), '\n').base();
    const std::string before(start, end);
    return {
        static_cast<int32_t>(std::count(whole.begin(), end, '\n')),
        oa::present::drawing::measure_caption(SlotGlyphSource{store, *slot}, before.c_str()).width
    };
}

void text_set_active_font(oa::kingdoms::KingdomsFontHandler& handler, int32_t index) {
    if (index < -1 || !slot_in_range(index))
        return;
    // Index -1 would read the word before the handler. A zero there does not select.
    if (index < 0)
        return;
    auto& words = font_words(handler);
    if (words.slots.at(static_cast<std::size_t>(index)).references == 0)
        return;
    words.current = index;
}

void text_reload_font_glyphs(oa::kingdoms::KingdomsFontHandler& handler, FontHostStore& store) {
    if (store.pictures == nullptr)
        return;
    require_hook(reinterpret_cast<const void*>(store.pictures->release_frame), "release_frame");
    require_hook(reinterpret_cast<const void*>(store.pictures->load_frame), "load_frame");
    auto& words = font_words(handler);
    for (FontSlot& slot : words.slots) {
        if (slot.references == 0)
            continue;
        const std::string path = store.text(words.directory) + store.text(slot.name);
        for (int32_t frame = 0; frame < glyphs_per_font; ++frame) {
            FontGlyph& glyph = slot.glyphs[static_cast<std::size_t>(frame)];
            store.pictures->release_frame(store.pictures->context, glyph.surface);
            glyph.surface = store.pictures->load_frame(
                store.pictures->context, path.c_str(), reload_sequence, frame
            );
        }
    }
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::text::fonts
