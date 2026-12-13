// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Gadget and panel loading: fonts, brushes, cursors, pictures, anchor layers.

#include "oa/kingdoms/ui/gui/gadget_panel.hpp"

#include "oa/boneyards/operations.hpp"
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr int32_t k_missing_id = -1;
constexpr int32_t k_color_default = 0xf6;
constexpr int32_t k_number_default = 0;
constexpr int32_t k_filename_maxlen = 0xff;
constexpr uint32_t k_small_capacity = 31;
constexpr uint32_t k_length_limit = 0xfffffffd;
constexpr uint32_t k_owned_filename = 1;
constexpr uint8_t k_share_unique = 0;
constexpr uint8_t k_share_fixed = 0xff;
constexpr int k_text_bytes = 256;

const char k_anchor_x[] = "AnchorX";
const char k_anchor_y[] = "AnchorY";
const char k_color_key[] = "XColor";
const char k_filename_key[] = "Filename";
const char k_filename_default[] = "none";
const char k_delay_key[] = "Delay";
const char k_layer_key[] = "Layer";

/// Ends the program when `function` is unset.
template <typename Fn>
Fn required(Fn function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

/// Writes `text` into the layer's file name, or clears it when `length` is 0.
///
/// @quirk A share count from 1 to 254 is overwritten in this slot and becomes
/// 0. The program grows a new buffer and leaves the old one with its other
/// holders. The slot's bytes are the only buffer it has, so it cannot leave
/// the previous text behind.
void assign_filename(AnchorSlot& slot, const char* text, uint32_t length) {
    if (length > k_length_limit) {
        not_implemented("anchor filename");
    }
    const bool owned = slot.layer.filename.characters == k_owned_filename;
    const uint8_t share = owned ? slot.filename_storage[0] : 0;
    const bool unique = !owned || share == k_share_unique || share == k_share_fixed;
    if (length == 0) {
        if (!unique) {
            slot.filename_storage[0] = static_cast<uint8_t>(share - 1);
        }
        slot.layer.filename.characters = 0;
        slot.layer.filename.length = 0;
        slot.layer.filename.capacity = 0;
        return;
    }
    if (unique && owned && slot.layer.filename.capacity <= k_small_capacity &&
        length <= slot.layer.filename.capacity) {
        char* chars = reinterpret_cast<char*>(slot.filename_storage + 1);
        for (uint32_t index = 0; index < length; ++index) {
            chars[index] = text[index];
        }
        chars[length] = '\0';
        slot.layer.filename.length = length;
        return;
    }
    const uint32_t room = length | k_small_capacity;
    slot.filename_storage[0] = 0;
    char* chars = reinterpret_cast<char*>(slot.filename_storage + 1);
    for (uint32_t index = 0; index < length; ++index) {
        chars[index] = text[index];
    }
    chars[length] = '\0';
    slot.layer.filename.characters = k_owned_filename;
    slot.layer.filename.length = length;
    slot.layer.filename.capacity = room;
}

/// Writes "Layer" and the index with no separator and no padding.
void write_layer_name(char* dest, int32_t index) {
    int used = 0;
    while (k_layer_key[used] != '\0') {
        dest[used] = k_layer_key[used];
        used += 1;
    }
    char digits[k_layer_name_bytes] = {};
    int count = 0;
    int32_t value = index;
    do {
        digits[count] = static_cast<char>('0' + (value % 10));
        count += 1;
        value /= 10;
    } while (value != 0);
    while (count != 0) {
        count -= 1;
        dest[used] = digits[count];
        used += 1;
    }
    dest[used] = '\0';
}

} // namespace

std::span<const std::string_view> not_implemented_gadget_panel() noexcept {
    return {};
}

int32_t gui_load_font_stream(FontCalls* fonts, const void* stream) {
    if (fonts == nullptr) {
        return k_missing_id;
    }
    return required(fonts->load_stream, "load font from stream")(fonts, stream);
}

int32_t gui_load_color_stream(BrushCalls* brushes, const void* stream) {
    if (brushes == nullptr) {
        return k_missing_id;
    }
    return required(brushes->load_stream, "load color from stream")(brushes, stream);
}

void gui_forward_color_pair(BrushCalls* brushes, const void* stream, uint32_t brush) {
    if (brushes == nullptr) {
        return;
    }
    required(brushes->write_color, "write brush to stream")(brushes, stream, brush);
}

int32_t gui_load_cursor_by_name(CursorCalls* cursors, const char* name) {
    if (cursors == nullptr) {
        return k_missing_id;
    }
    return required(cursors->load_name, "load cursor by name")(cursors, name);
}

int32_t gui_load_cursor_stream(CursorCalls* cursors, const void* stream) {
    if (cursors == nullptr) {
        return k_missing_id;
    }
    return required(cursors->load_stream, "load cursor from stream")(cursors, stream);
}

void gui_forward_draw(
    GraphicsCalls* graphics, uint32_t word0, uint32_t word1, uint32_t word2, uint32_t word3
) {
    if (graphics == nullptr) {
        return;
    }
    required(graphics->draw, "draw graphics")(graphics, word0, word1, word2, word3);
}

void gui_forward_draw_next(
    GraphicsCalls* graphics, uint32_t word0, uint32_t word1, uint32_t word2, uint32_t word3
) {
    if (graphics == nullptr) {
        return;
    }
    required(graphics->fill, "fill graphics")(graphics, word0, word1, word2, word3);
}

void gui_read_anchor_keys(AnchorSlot& slot, const void* section, const LayerReadHooks& hooks) {
    slot.layer.anchor_x = required(hooks.read_int, "read anchor number")(
        hooks.context, section, k_anchor_x, k_number_default
    );
    slot.layer.anchor_y = required(hooks.read_int, "read anchor number")(
        hooks.context, section, k_anchor_y, k_number_default
    );
    slot.layer.color = required(hooks.read_int, "read anchor number")(
        hooks.context, section, k_color_key, k_color_default
    );
    char text[k_text_bytes] = {};
    required(hooks.read_text, "read anchor text")(
        hooks.context, section, text, k_filename_key, k_filename_maxlen, k_filename_default
    );
    uint32_t length = 0;
    while (length < static_cast<uint32_t>(k_text_bytes) && text[length] != '\0') {
        length += 1;
    }
    assign_filename(slot, text, length);
}

void gui_read_delay_and_layer(LayerList& list, const void* document, const LayerReadHooks& hooks) {
    list.delay = required(hooks.read_int, "read layer delay")(
        hooks.context, document, k_delay_key, k_number_default
    );
    int32_t entries = required(hooks.entry_count, "count layer entries")(hooks.context, document);
    if (entries <= 0) {
        return;
    }
    for (int32_t index = 0;;) {
        char name[k_layer_name_bytes] = {};
        write_layer_name(name, index);
        const void* entry =
            required(hooks.find_entry, "find layer entry")(hooks.context, document, name);
        if (entry == nullptr) {
            return;
        }
        AnchorSlot slot{};
        gui_read_anchor_keys(slot, entry, hooks);
        const oa_ref32 head = list.node_head;
        const oa_ref32 next = required(hooks.node_forward, "layer node link")(hooks.context, head);
        const oa_ref32 node =
            required(hooks.allocate_node, "allocate layer node")(hooks.context, head, next);
        required(hooks.set_node_forward, "layer node link")(hooks.context, head, node);
        const oa_ref32 linked =
            required(hooks.node_forward, "layer node link")(hooks.context, node);
        required(hooks.set_node_back, "layer node link")(hooks.context, linked, node);
        required(hooks.copy_layer, "copy layer node")(hooks.context, node, &slot);
        list.count += 1;
        index += 1;
        entries = required(hooks.entry_count, "count layer entries")(hooks.context, document);
        if (entries <= index) {
            return;
        }
    }
}

::oa::kingdoms::KingdomsPanel* panel_load_from_stream(
    ::oa::kingdoms::KingdomsPanel* panel, PanelLoadStream* stream, const PanelLoadHooks& hooks
) {
    if (stream != nullptr && stream->values != nullptr && stream->index < stream->count) {
        stream->index += 1;
    }
    required(hooks.load_window, "load window from stream")(hooks.context, panel, stream);
    return panel;
}

namespace {

namespace ops = ::oa::boneyards::ops;

/// The access over the owner's records and the screen's routines.
ToolkitAccess access_for(const GadgetPanelHooks& hooks) {
    return ToolkitAccess(hooks.records, *required(hooks.services, "gadget and panel services"));
}

} // namespace

bool gadget_draw(::oa::kingdoms::KingdomsGadget* self, const GadgetPanelHooks& hooks) {
    const ToolkitAccess access = access_for(hooks);
    return ops::window_draw_background(self, ToolkitAccess::codes(), access);
}

bool panel_draw(::oa::kingdoms::KingdomsPanel* self, const GadgetPanelHooks& hooks) {
    const ToolkitAccess access = access_for(hooks);
    return ops::window_draw_background(self, ToolkitAccess::codes(), access);
}

::oa::kingdoms::KingdomsSlider*
slider_construct(::oa::kingdoms::KingdomsSlider* self, const GadgetPanelHooks& hooks) {
    const ToolkitAccess access = access_for(hooks);
    const CallTable table{hooks.slider_calls};
    ops::slider_init(
        self,
        &table,
        toolkit_rules::slider_initial_range,
        toolkit_rules::slider_initial_index,
        toolkit_rules::slider_initial_page_step,
        toolkit_rules::slider_repeat_delay,
        toolkit_rules::slider_state_count,
        toolkit_rules::slider_initial_state,
        access
    );
    return self;
}

} // namespace oa::kingdoms::ui::gui
