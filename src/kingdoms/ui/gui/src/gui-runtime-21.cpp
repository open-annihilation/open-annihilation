// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text table, font glyph widths, image names, and the button that never takes focus.

#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"

#include "oa/boneyards/routing.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <istream>
#include <ostream>
#include <string>

namespace oa::kingdoms::ui::gui {
namespace {

/// Ends the program when a required call was not provided.
template <typename Call>
void require(Call call, const char* name) {
    if (call == nullptr) {
        not_implemented(name);
    }
}

/// Allocates `bytes` or ends the program.
char* allocate_bytes(std::size_t bytes) {
    char* text = static_cast<char*>(std::malloc(bytes));
    if (text == nullptr) {
        not_implemented("text storage");
    }
    return text;
}

/// A new copy of `text`, including its terminator.
std::span<char> duplicate_text(const char* text) {
    const std::size_t length = std::strlen(text);
    const std::size_t bytes = length + 1;
    char* copy = allocate_bytes(bytes);
    std::memcpy(copy, text, bytes);
    return {copy, bytes};
}

/// One empty terminated string.
std::span<char> empty_text() {
    return duplicate_text("");
}

/// True when both strings hold the same characters.
bool same_text(const char* left, const char* right) {
    if (left == nullptr || right == nullptr) {
        return false;
    }
    return std::strcmp(left, right) == 0;
}

/// True when a slot index is inside the table.
bool slot_in_range(int32_t index) {
    return index >= 0 && index < text_slot_count;
}

/// True when every span covers the fixed table.
bool spans_cover(const TextSpans& slots) {
    const auto count = static_cast<std::size_t>(text_slot_count);
    return slots.counts.size() >= count && slots.texts.size() >= count &&
           slots.styles.size() >= count;
}

/// Characters for a reference. A zero reference is null.
char* text_of(TextHooks& hooks, oa_ref32 ref) {
    if (ref == 0) {
        return nullptr;
    }
    require(hooks.text_of, "stored text");
    return hooks.text_of(hooks.context, ref);
}

/// Hands a new block to the owner and returns its reference.
oa_ref32 adopt_text(TextHooks& hooks, std::span<char> text) {
    require(hooks.adopt_text, "text storage");
    return hooks.adopt_text(hooks.context, text);
}

/// Characters stored for a slot, or null.
const char* slot_text(const TextSpans& slots, int32_t index, TextHooks& hooks) {
    return text_of(hooks, slots.texts[static_cast<std::size_t>(index)]);
}

/// Keeps `text` as the slot's characters.
void hold_text(TextSpans& slots, int32_t index, std::span<char> text, TextHooks& hooks) {
    slots.texts[static_cast<std::size_t>(index)] = adopt_text(hooks, text);
}

/// Releases the slot's block and clears its reference.
void drop_text(TextSpans& slots, int32_t index, TextHooks& hooks) {
    const auto at = static_cast<std::size_t>(index);
    const oa_ref32 ref = slots.texts[at];
    if (ref == 0) {
        return;
    }
    std::free(text_of(hooks, ref));
    require(hooks.forget_text, "text storage");
    hooks.forget_text(hooks.context, ref);
    slots.texts[at] = 0;
}

/// Font handler the table draws and measures with.
const KingdomsFontHandler* fonts_of(const KingdomsTextHandler& handler, TextHooks& hooks) {
    require(hooks.font_handler, "font handler");
    const KingdomsFontHandler* fonts = hooks.font_handler(hooks.context, handler);
    if (fonts == nullptr) {
        not_implemented("font handler");
    }
    return fonts;
}

/// Replaces the low byte and keeps every other bit.
int32_t with_low_byte(int32_t value, int32_t low) {
    return static_cast<int32_t>(
        (static_cast<uint32_t>(value) & kept_high_bits) | static_cast<uint32_t>(low)
    );
}

/// Fills a message from a mouse sample.
void fill_mouse(WindowMessage& out, const PointerSample& sample) {
    out.key = 0;
    out.buttons = 0;
    out.code = sample.kind;
    out.x = sample.x;
    out.y = sample.y;
}

/// Fills a message from a key code.
void fill_key(WindowMessage& out, uint32_t code) {
    out.key = static_cast<int32_t>(code);
    out.buttons = 0;
    out.x = 0;
    out.y = 0;
    out.code = key_message;
}

/// Fills a message from a display sample.
void fill_display(WindowMessage& out, const PointerSample& sample) {
    out.code = sample.kind;
    out.key = 0;
    out.buttons = static_cast<uint32_t>(sample.extra);
    out.x = sample.x;
    out.y = sample.y;
}

} // namespace

std::span<const std::string_view> not_implemented_text_handler() noexcept {
    return {};
}

bool no_focus_class_name_is(const char* name) {
    return oa::boneyards::ops::is_class_named(name, oa::boneyards::class_name::no_focus_button);
}

KingdomsNoFocusButton* construct(KingdomsNoFocusButton& button, TextHooks& hooks) {
    require(hooks.construct_button, "button construct");
    hooks.construct_button(hooks.context, &button);
    button.calls = hooks.no_focus_calls;
    return &button;
}

KingdomsNoFocusButton*
load_from_stream(KingdomsNoFocusButton& button, std::istream* stream, TextHooks& hooks) {
    require(hooks.load_button, "button load");
    if (stream != nullptr) {
        int32_t version{};
        *stream >> version;
    }
    hooks.load_button(hooks.context, &button, stream);
    return &button;
}

int32_t write_to_stream(KingdomsNoFocusButton& button, std::ostream& stream, TextHooks& hooks) {
    stream << button_write_version << ' ' << std::endl;
    require(hooks.write_button, "button write");
    return hooks.write_button(hooks.context, &button, stream);
}

uint32_t is_key_down(uint32_t key, TextHooks& hooks) {
    require(hooks.key_down, "key down");
    const uint32_t reported = hooks.key_down(hooks.context, key);
    const int32_t low = reported == 0 ? 0 : 1;
    return static_cast<uint32_t>(with_low_byte(static_cast<int32_t>(reported), low));
}

int32_t glyph_extent(const KingdomsFontHandler& fonts, int32_t font_index, uint32_t character) {
    const auto& words = text::fonts::font_words(fonts);
    if (font_index == -1) {
        font_index = words.current;
        if (font_index == -1) {
            return 0;
        }
    }
    if (font_index < 0 || font_index >= text::fonts::font_slot_count) {
        return 0;
    }
    const auto& slot = words.slots.at(static_cast<std::size_t>(font_index));
    if (slot.references == 0) {
        return 0;
    }
    const auto delta = static_cast<uint8_t>(
        static_cast<uint8_t>(character) - static_cast<uint8_t>(slot.first_code)
    );
    const auto& glyph = slot.glyphs[delta];
    return static_cast<int32_t>(
        static_cast<uint32_t>(glyph.width) + static_cast<uint32_t>(glyph.extra)
    );
}

KingdomsTextHandler* construct(KingdomsTextHandler& handler, TextSpans slots, TextHooks& hooks) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    handler.calls = hooks.text_calls;
    slots.font_reference = 0;
    for (int32_t index = 0; index < text_slot_count; ++index) {
        const auto at = static_cast<std::size_t>(index);
        slots.counts[at] = 0;
        hold_text(slots, index, empty_text(), hooks);
        slots.styles[at] = 0;
    }
    return &handler;
}

void destroy(KingdomsTextHandler& handler, TextSpans slots, TextHooks& hooks) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    handler.calls = hooks.text_calls;
    for (int32_t index = 0; index < text_slot_count; ++index) {
        const auto at = static_cast<std::size_t>(index);
        if (slots.counts[at] != 0 && (slots.styles[at] & direct_text) == 0) {
            require(hooks.find_text, "find text");
            hooks.find_text(hooks.context, slot_text(slots, index, hooks));
        }
        slots.counts[at] = 0;
        drop_text(slots, index, hooks);
    }
    slots.font_reference = 0;
    handler.calls = hooks.base_calls;
}

int32_t
apply_with_zero(KingdomsTextHandler& handler, TextSpans slots, const char* text, TextHooks& hooks) {
    return intern_string(handler, slots, text, 0, hooks);
}

int32_t intern_string(
    KingdomsTextHandler&, TextSpans slots, const char* text, uint32_t style, TextHooks& hooks
) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    if (text == nullptr || text[0] == '\0') {
        return -1;
    }
    const char* shown = text;
    if ((style & direct_text) == 0) {
        require(hooks.resolve_text, "resolve text");
        shown = hooks.resolve_text(hooks.context, text);
        if (shown == nullptr) {
            not_implemented("resolved text");
        }
    }
    for (int32_t index = 0; index < text_slot_count; ++index) {
        const auto at = static_cast<std::size_t>(index);
        if (slots.counts[at] != 0 && same_text(slot_text(slots, index, hooks), shown) &&
            slots.styles[at] == style) {
            slots.counts[at] = static_cast<int32_t>(static_cast<uint32_t>(slots.counts[at]) + 1);
            return index;
        }
    }
    for (int32_t index = 0; index < text_slot_count; ++index) {
        const auto at = static_cast<std::size_t>(index);
        if (slots.counts[at] == 0) {
            drop_text(slots, index, hooks);
            hold_text(slots, index, duplicate_text(shown), hooks);
            slots.counts[at] = 1;
            slots.styles[at] = style;
            return index;
        }
    }
    return -1;
}

void release_string(TextSpans slots, int32_t index, TextHooks& hooks) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    if (slot_in_range(index)) {
        const auto at = static_cast<std::size_t>(index);
        if (slots.counts[at] != 0) {
            slots.counts[at] = static_cast<int32_t>(static_cast<uint32_t>(slots.counts[at]) - 1);
            if (slots.counts[at] == 0) {
                drop_text(slots, index, hooks);
                hold_text(slots, index, empty_text(), hooks);
            }
        }
    }
}

void retain_string(TextSpans slots, int32_t index) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    if (slot_in_range(index)) {
        const auto at = static_cast<std::size_t>(index);
        if (slots.counts[at] != 0) {
            slots.counts[at] = static_cast<int32_t>(static_cast<uint32_t>(slots.counts[at]) + 1);
        }
    }
}

int32_t
read_string(KingdomsTextHandler& handler, TextSpans slots, std::istream& stream, TextHooks& hooks) {
    int32_t version{};
    int32_t style{};
    int32_t length{};
    stream >> version;
    if (version >= version_with_style) {
        stream >> style;
    }
    if (!(stream >> length) || length < 0) {
        stream.setstate(std::ios::failbit);
        return -1;
    }
    stream.ignore(skip_limit, ' ');
    // Grow only as bytes arrive, even for a corrupt length.
    std::string text;
    char byte{};
    for (int32_t i = 0; i < length; ++i) {
        if (!stream.get(byte)) {
            return -1;
        }
        text.push_back(byte);
    }
    return intern_string(handler, slots, text.c_str(), static_cast<uint32_t>(style), hooks);
}

void write_string(const TextSpans& slots, std::ostream& stream, int32_t index, TextHooks& hooks) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    stream << text_write_version << ' ';
    const bool live = slot_in_range(index) && slots.counts[static_cast<std::size_t>(index)] != 0;
    if (!live) {
        stream << "0 0 ";
        return;
    }
    const auto at = static_cast<std::size_t>(index);
    stream << static_cast<int32_t>(slots.styles[at]) << ' ';
    const char* stored = slot_text(slots, index, hooks);
    const char* shown = stored;
    if ((slots.styles[at] & direct_text) == 0) {
        require(hooks.find_text, "find text");
        shown = hooks.find_text(hooks.context, stored);
        if (shown == nullptr) {
            shown = stored;
        }
    }
    const char* text = shown == nullptr ? "" : shown;
    stream << std::strlen(text) << ' ' << text << ' ';
}

void measure_id(
    const KingdomsTextHandler& handler,
    const TextSpans& slots,
    int32_t font,
    int32_t* width,
    int32_t* height,
    int32_t index,
    TextHooks& hooks
) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    if (slot_in_range(index) && slots.counts[static_cast<std::size_t>(index)] != 0) {
        require(hooks.measure_text, "measure text");
        hooks.measure_text(
            hooks.context,
            fonts_of(handler, hooks),
            width,
            height,
            font,
            slot_text(slots, index, hooks)
        );
    }
}

int32_t glyph_span(
    const KingdomsTextHandler& handler, int32_t font_index, uint32_t character, TextHooks& hooks
) {
    const KingdomsFontHandler* fonts = fonts_of(handler, hooks);
    return glyph_extent(*fonts, font_index, character);
}

int32_t copy_string(
    const KingdomsTextHandler& handler,
    const TextSpans& slots,
    int32_t font,
    int32_t index,
    uint32_t count,
    TextHooks& hooks
) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    if (!slot_in_range(index) || slots.counts[static_cast<std::size_t>(index)] == 0) {
        return 0;
    }
    return gui_insert_limited_string(
        *fonts_of(handler, hooks), font, slot_text(slots, index, hooks), count, hooks
    );
}

void copy_chars(
    const KingdomsTextHandler& handler,
    int32_t font,
    const char* text,
    uint32_t count,
    TextHooks& hooks
) {
    if (text != nullptr) {
        (void)gui_insert_limited_string(*fonts_of(handler, hooks), font, text, count, hooks);
    }
}

void draw_text(
    const KingdomsTextHandler& handler,
    int32_t font,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const char* text,
    uint32_t style,
    TextHooks& hooks
) {
    if (text != nullptr) {
        require(hooks.draw_wrapped, "draw text");
        hooks.draw_wrapped(
            hooks.context, fonts_of(handler, hooks), x, y, width, height, text, style, font
        );
    }
}

void measure_text(
    const KingdomsTextHandler& handler,
    int32_t font,
    int32_t* width,
    int32_t* height,
    const char* text,
    TextHooks& hooks
) {
    if (text != nullptr) {
        require(hooks.measure_text, "measure text");
        hooks.measure_text(hooks.context, fonts_of(handler, hooks), width, height, font, text);
    }
}

void draw_id(
    const KingdomsTextHandler& handler,
    const TextSpans& slots,
    int32_t font,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    int32_t index,
    TextHooks& hooks
) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    if (slot_in_range(index) && slots.counts[static_cast<std::size_t>(index)] != 0) {
        require(hooks.draw_wrapped, "draw text");
        hooks.draw_wrapped(
            hooks.context,
            fonts_of(handler, hooks),
            x,
            y,
            width,
            height,
            slot_text(slots, index, hooks),
            slots.styles[static_cast<std::size_t>(index)],
            font
        );
    }
}

char* gui_copy_indexed_string(
    const TextSpans& slots, int32_t index, uint32_t* style_out, TextHooks& hooks
) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    if (style_out == nullptr) {
        not_implemented("text style");
    }
    if (!slot_in_range(index) || slots.counts[static_cast<std::size_t>(index)] == 0) {
        *style_out = 0;
        return empty_text().data();
    }
    const auto at = static_cast<std::size_t>(index);
    const char* stored = slot_text(slots, index, hooks);
    const char* shown = stored;
    if ((slots.styles[at] & direct_text) == 0) {
        require(hooks.find_text, "find text");
        shown = hooks.find_text(hooks.context, stored);
        if (shown == nullptr) {
            shown = stored;
        }
    }
    if (shown == nullptr) {
        not_implemented("stored text");
    }
    *style_out = slots.styles[at];
    return duplicate_text(shown).data();
}

void gui_replace_text_copies(TextSpans slots, TextHooks& hooks) {
    if (!spans_cover(slots)) {
        not_implemented("text storage");
    }
    for (int32_t index = 0; index < text_slot_count; ++index) {
        const auto at = static_cast<std::size_t>(index);
        if (slots.counts[at] == 0) {
            continue;
        }
        const char* stored = slot_text(slots, index, hooks);
        const char* shown = stored;
        if ((slots.styles[at] & direct_text) == 0) {
            require(hooks.find_text, "find text");
            shown = hooks.find_text(hooks.context, stored);
        }
        if (shown != nullptr) {
            const auto copy = duplicate_text(shown);
            drop_text(slots, index, hooks);
            hold_text(slots, index, copy, hooks);
        }
    }
}

void gui_copy_indexed_strings(
    const KingdomsImageHandler& images,
    int32_t index,
    char** name_out,
    char** caption_out,
    int32_t* primary,
    int32_t* secondary,
    TextHooks& hooks
) {
    if (name_out == nullptr || caption_out == nullptr) {
        not_implemented("image copy");
    }
    const bool live =
        index >= 0 && index < image_slot_count && images.slots[index].cleared_after_name != 0;
    if (!live) {
        *name_out = empty_text().data();
        *caption_out = empty_text().data();
        return;
    }
    const KingdomsImageSlot& slot = images.slots[index];
    require(hooks.image_name, "image copy");
    const char* name = hooks.image_name(hooks.context, slot);
    if (name == nullptr) {
        not_implemented("image copy");
    }
    *name_out = duplicate_text(name).data();
    require(hooks.image_caption, "image caption");
    const char* caption = hooks.image_caption(hooks.context, slot.name);
    if (caption == nullptr) {
        not_implemented("image caption");
    }
    *caption_out = duplicate_text(caption).data();
    if (primary == nullptr || secondary == nullptr) {
        not_implemented("image copy");
    }
    *primary = slot.name_tag;
    *secondary = slot.kind_code;
}

int32_t gui_peek_display_message(
    const KingdomsInputHandler& handler, WindowMessage* out, TextHooks& hooks
) {
    if (out == nullptr) {
        return 0;
    }
    require(hooks.mouse_sample, "mouse sample");
    PointerSample sample{};
    if (hooks.mouse_sample(hooks.context, &sample) != 0) {
        fill_mouse(*out, sample);
        return with_low_byte(sample.y, 1);
    }
    require(hooks.pending_key, "pending key");
    const uint32_t key = hooks.pending_key(hooks.context);
    out->key = static_cast<int32_t>(key);
    if (key != 0) {
        fill_key(*out, key);
        return with_low_byte(static_cast<int32_t>(key), 1);
    }
    require(hooks.display_sample, "display sample");
    hooks.display_sample(hooks.context, &sample);
    require(hooks.generation, "display sample");
    if (hooks.generation(hooks.context, handler) != sample.generation) {
        fill_display(*out, sample);
        return with_low_byte(sample.y, 1);
    }
    return with_low_byte(sample.generation, 0);
}

int32_t
gui_pop_display_message(KingdomsInputHandler& handler, WindowMessage* out, TextHooks& hooks) {
    if (out == nullptr) {
        return 0;
    }
    require(hooks.mouse_sample, "mouse sample");
    PointerSample sample{};
    if (hooks.mouse_sample(hooks.context, &sample) != 0) {
        require(hooks.take_mouse, "take mouse");
        hooks.take_mouse(hooks.context, &sample);
        fill_mouse(*out, sample);
        return with_low_byte(sample.x, 1);
    }
    require(hooks.pending_key, "pending key");
    const uint32_t key = hooks.pending_key(hooks.context);
    out->key = static_cast<int32_t>(key);
    if (key != 0) {
        require(hooks.take_key, "take key");
        const uint32_t taken = hooks.take_key(hooks.context);
        fill_key(*out, taken);
        return with_low_byte(static_cast<int32_t>(taken), 1);
    }
    require(hooks.display_sample, "display sample");
    hooks.display_sample(hooks.context, &sample);
    require(hooks.generation, "display sample");
    if (hooks.generation(hooks.context, handler) != sample.generation) {
        fill_display(*out, sample);
        require(hooks.set_generation, "display sample");
        hooks.set_generation(hooks.context, handler, sample.generation);
        return with_low_byte(sample.generation, 1);
    }
    return with_low_byte(sample.generation, 0);
}

int32_t gui_insert_limited_string(
    const KingdomsFontHandler& fonts,
    int32_t font,
    const char* source,
    uint32_t count,
    TextHooks& hooks
) {
    require(hooks.measure_text, "measure text");
    std::string prefix(source);
    prefix.resize(count);
    int32_t width{};
    int32_t height{};
    hooks.measure_text(hooks.context, &fonts, &width, &height, font, prefix.c_str());
    return width;
}

} // namespace oa::kingdoms::ui::gui
