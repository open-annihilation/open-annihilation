// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The text table, image names and text widths.

#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"

#include "oa/kingdoms/ui/text/fonts.hpp"

#include <cstddef>
#include <cstdlib>
#include <cstring>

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

} // namespace

KingdomsNoFocusButton* construct(KingdomsNoFocusButton& button, TextHooks& hooks) {
    require(hooks.construct_button, "button construct");
    hooks.construct_button(hooks.context, &button);
    button.calls = hooks.no_focus_calls;
    return &button;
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

} // namespace oa::kingdoms::ui::gui
