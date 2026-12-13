// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Gadget and panel loading: fonts, brushes, cursors, pictures, anchor layers.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_gadget_panel() noexcept;

/// Font operations the caller supplies. A null operation ends the program.
struct FontCalls {
    /// Loads one font from a stream and returns its id. The id is returned whole.
    int32_t (*load_stream)(FontCalls* fonts, const void* stream) = nullptr;
};

/// Brush operations the caller supplies. A null operation ends the program.
struct BrushCalls {
    /// Loads one brush from a stream and returns its id. The id is returned whole.
    int32_t (*load_stream)(BrushCalls* brushes, const void* stream) = nullptr;
    /// Writes one brush id to a stream. Both values are passed even when they are zero.
    void (*write_color)(BrushCalls* brushes, const void* stream, uint32_t brush) = nullptr;
};

/// Cursor operations the caller supplies. A null operation ends the program.
struct CursorCalls {
    /// Loads one cursor from its name and returns its id. The id is returned whole.
    int32_t (*load_name)(CursorCalls* cursors, const char* name) = nullptr;
    /// Loads one cursor from a stream and returns its id. The id is returned whole.
    int32_t (*load_stream)(CursorCalls* cursors, const void* stream) = nullptr;
};

/// Picture operations the caller supplies. A null operation ends the program.
struct GraphicsCalls {
    /// Draws with the four words, in the order they were given.
    void (*draw)(
        GraphicsCalls* graphics, uint32_t word0, uint32_t word1, uint32_t word2, uint32_t word3
    ) = nullptr;
    /// Fills with the four words, in the order they were given.
    void (*fill)(
        GraphicsCalls* graphics, uint32_t word0, uint32_t word1, uint32_t word2, uint32_t word3
    ) = nullptr;
};

/// One anchored picture. The file name is a counted string: 0 means none, and 1
/// means the bytes in the slot that holds this layer. The byte before those
/// characters is the share count.
#pragma pack(push, 1)

struct AnchorLayer {
    int32_t anchor_x = 0;
    int32_t anchor_y = 0;
    int32_t color = 0;
    ::oa::kingdoms::KingdomsStringObject filename{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(AnchorLayer, 0x1c);
OA_ASSERT_OFFSET(AnchorLayer, anchor_x, 0x0);
OA_ASSERT_OFFSET(AnchorLayer, anchor_y, 0x4);
OA_ASSERT_OFFSET(AnchorLayer, color, 0x8);
OA_ASSERT_OFFSET(AnchorLayer, filename, 0x0c);
OA_ASSERT_OFFSET(AnchorLayer, filename.characters, 0x10);
OA_ASSERT_OFFSET(AnchorLayer, filename.length, 0x14);
OA_ASSERT_OFFSET(AnchorLayer, filename.capacity, 0x18);

/// Bytes owned by one anchor layer. The share count is the first byte. The
/// characters, when present, begin at the next byte. The room is the largest
/// file name the reader keeps (254 characters) rounded up, plus the share byte
/// and the terminating byte.
inline constexpr int k_anchor_filename_bytes = 257;

/// Bytes of one layer name: the word Layer, the digits of a 32-bit index, and
/// the terminating byte.
inline constexpr int k_layer_name_bytes = 16;

struct AnchorSlot {
    AnchorLayer layer{};
    uint8_t filename_storage[k_anchor_filename_bytes]{};
};

/// Reads of a definition section. An unset operation ends the program.
///
/// `read_int` returns the whole value, or `fallback` when the key is absent.
/// `read_text` writes into `dest`, including a terminating NUL, and forces a
/// NUL at `dest[maxlen - 1]`. Its return is 1 when the key is present and 0
/// when the default is used. The anchor reader ignores that return and uses
/// the length of the text. `entry_count` returns the signed count of child
/// entries, 0 when there are none, and a negative count when the range is
/// reversed. `find_entry` returns the matching child, or null when the name
/// is absent.
///
/// The definition-file reader binds these. This module does not.
struct LayerReadHooks {
    void* context = nullptr;
    int32_t (*read_int)(void* context, const void* section, const char* key, int32_t fallback) =
        nullptr;
    int32_t (*read_text)(
        void* context,
        const void* section,
        char* dest,
        const char* key,
        int32_t maxlen,
        const char* fallback
    ) = nullptr;
    int32_t (*entry_count)(void* context, const void* document) = nullptr;
    const void* (*find_entry)(void* context, const void* document, const char* name) = nullptr;
    /// Forward link of a node (the dword at +4). An unset operation ends the program.
    oa_ref32 (*node_forward)(void* context, oa_ref32 node) = nullptr;
    /// Stores the forward link of a node (the dword at +4).
    void (*set_node_forward)(void* context, oa_ref32 node, oa_ref32 value) = nullptr;
    /// Stores the back link of a node (the dword at +0).
    void (*set_node_back)(void* context, oa_ref32 node, oa_ref32 value) = nullptr;
    /// Allocates one node of 0x24 bytes. `head` is the list head and `next` is
    /// that head's current forward link. The new node's back link is `head`
    /// (or the new node when `head` is 0). Its forward link is `next` (or the
    /// new node when `next` is 0). An unset operation ends the program.
    oa_ref32 (*allocate_node)(void* context, oa_ref32 head, oa_ref32 next) = nullptr;
    /// Copies one layer into the node at +8. An unset operation ends the program.
    void (*copy_layer)(void* context, oa_ref32 node, const AnchorSlot* slot) = nullptr;
};

/// Layers the caller owns. The head is a 32-bit reference to the sentinel node.
/// `count` is how many layers have been linked. `delay` is the wait before the
/// first layer. Nodes are allocated and copied by the hooks the owner binds.
struct LayerList {
    uint32_t leading = 0;
    oa_ref32 node_head = 0;
    int32_t count = 0;
    int32_t delay = 0;
};

OA_ASSERT_OFFSET(LayerList, node_head, 0x4);
OA_ASSERT_OFFSET(LayerList, count, 0x8);
OA_ASSERT_OFFSET(LayerList, delay, 0xc);

/// Stream of integers a panel load reads. One integer is taken and discarded.
struct PanelLoadStream {
    const int32_t* values = nullptr;
    int32_t count = 0;
    int32_t index = 0;
};

/// Window load the panel load does not do itself. The window record owns it.
/// An unset operation ends the program. The stream pointer is the one the
/// caller passed, including null.
struct PanelLoadHooks {
    void* context = nullptr;
    void (*load_window)(
        void* context, ::oa::kingdoms::KingdomsPanel* panel, PanelLoadStream* stream
    ) = nullptr;
};

/// Returns the font id for `stream`, or -1 when `fonts` is null.
///
/// A null operation on a present handler ends the program. A zero stream is
/// still passed when a handler is present.
///
/// @param fonts the font handler, or null when none is installed
/// @param stream the stream the font is read from
/// @return the font id, or -1 when no handler is installed
[[nodiscard]] int32_t gui_load_font_stream(FontCalls* fonts, const void* stream);

/// Returns the brush id for `stream`, or -1 when `brushes` is null.
///
/// A null operation on a present handler ends the program. A zero stream is
/// still passed when a handler is present.
///
/// @param brushes the brush handler, or null when none is installed
/// @param stream the stream the brush is read from
/// @return the brush id, or -1 when no handler is installed
[[nodiscard]] int32_t gui_load_color_stream(BrushCalls* brushes, const void* stream);

/// Writes `brush` to `stream` when a brush handler is installed.
///
/// A null handler returns without writing. A null operation on a present
/// handler ends the program. A zero stream and a zero brush are still passed.
///
/// @param brushes the brush handler, or null when none is installed
/// @param stream the stream the brush id is written to
/// @param brush the brush id
void gui_forward_color_pair(BrushCalls* brushes, const void* stream, uint32_t brush);

/// Returns the cursor id for `name`, or -1 when `cursors` is null.
///
/// A null operation on a present handler ends the program. A null name is
/// still passed when a handler is present.
///
/// @param cursors the cursor handler, or null when none is installed
/// @param name the cursor name
/// @return the cursor id, or -1 when no handler is installed
[[nodiscard]] int32_t gui_load_cursor_by_name(CursorCalls* cursors, const char* name);

/// Returns the cursor id for `stream`, or -1 when `cursors` is null.
///
/// A null operation on a present handler ends the program. A zero stream is
/// still passed when a handler is present.
///
/// @param cursors the cursor handler, or null when none is installed
/// @param stream the stream the cursor is read from
/// @return the cursor id, or -1 when no handler is installed
[[nodiscard]] int32_t gui_load_cursor_stream(CursorCalls* cursors, const void* stream);

/// Draws through the graphics handler. The four words are forwarded in order.
///
/// A null handler returns without drawing. A null operation on a present
/// handler ends the program. Zero words are still passed.
///
/// @param graphics the graphics handler, or null when none is installed
/// @param word0 the first word
/// @param word1 the second word
/// @param word2 the third word
/// @param word3 the fourth word
void gui_forward_draw(
    GraphicsCalls* graphics, uint32_t word0, uint32_t word1, uint32_t word2, uint32_t word3
);

/// Fills through the graphics handler. The four words are forwarded in order.
///
/// A null handler returns without filling. A null operation on a present
/// handler ends the program. Zero words are still passed.
///
/// @param graphics the graphics handler, or null when none is installed
/// @param word0 the first word
/// @param word1 the second word
/// @param word2 the third word
/// @param word3 the fourth word
void gui_forward_draw_next(
    GraphicsCalls* graphics, uint32_t word0, uint32_t word1, uint32_t word2, uint32_t word3
);

/// Reads one anchor layer from a definition section into `slot`.
///
/// Stores AnchorX and AnchorY, defaulting each to 0, and XColor, defaulting
/// to 246. The file name defaults to "none". An empty name clears the text.
/// A name that fits an existing buffer of at most 31 bytes is written there.
/// Any other name replaces the text, and the room becomes the length rounded
/// up with the low five bits set. A share count of 0 or 255 owns the buffer.
///
/// @quirk A file name whose share count is from 1 to 254 is written into this
/// slot's bytes and the share count becomes 0. The program grows a new buffer
/// and leaves the old buffer with its other holders. This slot has one fixed
/// buffer, so there is no second block to leave behind.
///
/// @param slot the layer and the bytes its file name uses
/// @param section the definition section
/// @param hooks the definition reads
void gui_read_anchor_keys(AnchorSlot& slot, const void* section, const LayerReadHooks& hooks);

/// Stores the Delay key, default 0, then links one layer per child entry.
///
/// A count of zero or less adds nothing and leaves `count` as it was. The
/// count is read again after each layer, and the walk stops when the index is
/// no longer below that count. Each name is "Layer" and the index with no
/// separator, starting at 0. The first missing name stops the walk and keeps
/// the layers already linked. The owner binds node allocation and the copy.
/// An unset node operation ends the program and names that operation.
///
/// @param list the delay, the count and the head node
/// @param document the definition document
/// @param hooks the definition reads and the node operations
void gui_read_delay_and_layer(LayerList& list, const void* document, const LayerReadHooks& hooks);

/// Reads one discarded integer, then loads the panel from the original stream.
///
/// Both steps run, including when `stream` is null. A null stream is not
/// read. The result of the window load is discarded.
///
/// @param panel the panel
/// @param stream the stream, or null
/// @param hooks the window load
/// @return `panel`
[[nodiscard]] ::oa::kingdoms::KingdomsPanel* panel_load_from_stream(
    ::oa::kingdoms::KingdomsPanel* panel, PanelLoadStream* stream, const PanelLoadHooks& hooks
);

struct ToolkitHooks;

/// What a gadget's or a panel's paint and a slider's construction reach.
///
/// `records` resolves the references a window holds: its parent, its picture
/// row and its children, and issues the slider's state rows. `services` are
/// the screen's routines (`toolkit_access.hpp`): a paint calls `draw_image` or
/// `fill_color` and runs each child's `handle` with the draw code; a slider
/// calls `construct_window` for its gadget part. A null `services` or an unset
/// routine ends the program and names it.
struct GadgetPanelHooks {
    ToolkitStore records{};
    const ToolkitHooks* services{};
    /// The call table a constructed slider stores in its `calls` slot.
    oa_ref32 slider_calls{};
};

/// Paints one gadget: its state picture, or its colour when that picture is
/// missing, then each child.
///
/// A gadget that is hidden, or whose parent or any ancestor is hidden, paints
/// nothing and draws no child. The result is the plain draw.
///
/// @param self the gadget
/// @param hooks the records and the screen's routines
/// @return true when the paint was handled
[[nodiscard]] bool gadget_draw(::oa::kingdoms::KingdomsGadget* self, const GadgetPanelHooks& hooks);

/// Paints one panel: its state picture, or its colour when that picture is
/// missing, then each child.
///
/// A panel that is hidden, or whose parent or any ancestor is hidden, paints
/// nothing and draws no child. The result is the plain draw.
///
/// @param self the panel
/// @param hooks the records and the screen's routines
/// @return true when the paint was handled
[[nodiscard]] bool panel_draw(::oa::kingdoms::KingdomsPanel* self, const GadgetPanelHooks& hooks);

/// Builds a slider on its gadget part: range 100, thumb 50, step 1, repeat
/// delay 30, three states and state 2. The track ends and the repeat count
/// are stored as 0, and `hooks.slider_calls` becomes its call table.
///
/// @param self the slider
/// @param hooks the records and the screen's routines
/// @return `self`
[[nodiscard]] ::oa::kingdoms::KingdomsSlider*
slider_construct(::oa::kingdoms::KingdomsSlider* self, const GadgetPanelHooks& hooks);

} // namespace oa::kingdoms::ui::gui
