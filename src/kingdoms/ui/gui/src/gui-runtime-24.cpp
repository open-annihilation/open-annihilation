// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Activity labels, shutting the interface down, the current frame id, and a
// console static load.

#include "oa/kingdoms/ui/gui.hpp"

#include "oa/kingdoms/data/tdf/reader.hpp"

#include <cstring>

namespace oa::kingdoms::ui::gui {
namespace {

constexpr uint32_t moderate = 0;
constexpr uint32_t high = 1;
constexpr uint32_t maximum = 2;
constexpr uint32_t delete_storage = 1;

/// Requires a service on the path that uses it.
template <class Function>
Function required(Function operation, const char* name) {
    if (!operation) {
        not_implemented(name);
    }
    return operation;
}

/// Selects the sequence name for the activity level.
const char* activity_name(uint32_t level) {
    if (level == moderate) {
        return "Activity Mod";
    }
    if (level == high) {
        return "Activity High";
    }
    if (level == maximum) {
        return "Activity Maximum";
    }
    return nullptr;
}

/// Clears a published service even when the next handler is absent.
void clear_then_delete(
    void (*clear)(void*, uint32_t), const char* name, oa_ref32 handler, const UiDestroyHooks& hooks
) {
    required(clear, name)(hooks.context, 0);
    if (handler != 0) {
        required(hooks.delete_handler, "delete handler")(hooks.context, handler, delete_storage);
    }
}

} // namespace

uint8_t gui_label_activity_level(
    ActivityOwner& owner,
    uint32_t level,
    uint32_t step,
    const ActivityClip& clip,
    const ActivityHooks& hooks
) {
    const char* name = activity_name(level);
    if (name == nullptr) {
        return 0;
    }
    required(hooks.set_picture_name, "set picture name")(hooks.context, owner.picture, name);
    const KingdomsGafSequence* frames = nullptr;
    if (owner.picture.sequence != 0) {
        frames = required(hooks.frame_table, "frame table")(hooks.context, owner.picture.sequence);
    }
    const uint32_t count = frames == nullptr ? 0u : frames->frame_count;
    if (step == 0u || count == 0u) {
        not_implemented("activity frame");
    }
    const uint32_t index = (owner.clock / step) % count;
    required(hooks.select_frame, "select frame")(hooks.context, owner.picture, index);
    required(hooks.compose, "compose surface")(hooks.context, owner.compose, owner.picture, clip);
    return 1;
}

void kingdoms_ui_destroy(KingdomsUi& ui, const UiDestroyHooks& hooks) {
    ui.calls = hooks.interface_calls;
    if (ui.font_handler == 0) {
        not_implemented("font release");
    }
    uint32_t font_handle{};
    std::memcpy(&font_handle, ui.block_before_handlers, sizeof font_handle);
    required(hooks.release, "font release")(hooks.context, ui.font_handler, font_handle);
    if (ui.cursor_handler == 0) {
        not_implemented("cursor release");
    }
    required(hooks.release, "cursor release")(
        hooks.context, ui.cursor_handler, static_cast<uint32_t>(ui.marker)
    );
    const oa_ref32 block = ui.block;
    if (block != 0) {
        required(hooks.destroy_children, "destroy children")(hooks.context, block);
        required(hooks.free_block, "free block")(hooks.context, block);
    }
    clear_then_delete(hooks.clear_desktop, "clear desktop", ui.text_handler, hooks);
    clear_then_delete(hooks.clear_text, "clear text", ui.font_handler, hooks);
    clear_then_delete(hooks.clear_font, "clear font", ui.cursor_handler, hooks);
    clear_then_delete(hooks.clear_cursor, "clear cursor", ui.image_handler, hooks);
    clear_then_delete(hooks.clear_image, "clear image", ui.input_handler, hooks);
    clear_then_delete(hooks.clear_input, "clear input", ui.brush_handler, hooks);
    clear_then_delete(hooks.clear_brush, "clear brush", ui.sound_handler, hooks);
    clear_then_delete(hooks.clear_sound, "clear sound", ui.graphics_handler, hooks);
    clear_then_delete(hooks.clear_graphics, "clear graphics", ui.firesurf, hooks);
    ui.calls = hooks.base_calls;
}

void gui_load_console_static(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
) {
    load_window_from_control(destination, source, hooks);
}

int32_t gui_edit_state_word(const KingdomsWindow& window, const ToolkitStore& store) {
    namespace reader = oa::kingdoms::data::tdf::reader;
    reader::CursorRows rows{};
    auto* begin = required(store.bytes, "frame rows")(store.context, window.frame_begin);
    rows.rows = reinterpret_cast<uint32_t*>(begin);
    int32_t frame{};
    std::memcpy(&frame, reader::index_cursor(rows, window.state_index), sizeof frame);
    return frame;
}

} // namespace oa::kingdoms::ui::gui
