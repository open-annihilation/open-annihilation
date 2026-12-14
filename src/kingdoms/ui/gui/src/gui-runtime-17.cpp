// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/list_edit.hpp"

#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/gadget_panel.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <algorithm>
#include <cstdint>
#include <ostream>

namespace oa::kingdoms::ui::gui {
namespace ops = oa::boneyards::ops;

namespace {

// A single-line edit has two named states, even if a saved count is larger.
constexpr const char* k_edit_states[] = {"Disabled", "Enabled"};
constexpr int32_t k_slider_version = 1;
constexpr int32_t k_list_version = 2;
constexpr int32_t k_label_version = 1;
constexpr int32_t k_caret_width = 2;
constexpr int32_t k_font_trim = 2;

/// Names a missing operation at the point where the control needs it.
template <class Function>
Function required(Function operation, const char* name) {
    if (operation == nullptr) {
        not_implemented(name);
    }
    return operation;
}

/// Computes a row or screen coordinate with 32-bit wraparound.
int32_t add(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// Computes a distance with the same wraparound as the endpoints.
int32_t subtract(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Counts both endpoints of the visible page.
int32_t page_size(const KingdomsListBox& list) noexcept {
    return add(subtract(list.last_visible, list.first_visible), 1);
}

/// Ends a control line and marks the stream bad if its position is unavailable.
void finish_line(std::ostream& stream) {
    stream << '\n';
    if (stream.tellp() == std::streampos(-1)) {
        stream.setstate(std::ios::badbit);
    }
}

/// Finishes the control's final line before saving its gadget.
void finish_control(KingdomsWindow& window, std::ostream& stream, const StreamHooks& hooks) {
    finish_line(stream);
    required(hooks.write_fields, "write base fields")(hooks.context, window, stream);
}

} // namespace

bool single_edit_class_name_is(const char* name) {
    return ops::is_class_named(name, boneyards::class_name::single_edit);
}

int32_t single_edit_state_index_for_name(
    const KingdomsSingleEdit& edit, const char* name, const DesktopRecords& records
) {
    const ToolkitSingleEditAccess access(records.store, records.hooks, records.desktop);
    return ops::window_plain_state_index(&edit, name, k_edit_states, 2, access);
}

const char* single_edit_state_name(
    const KingdomsSingleEdit& edit, int32_t index, const DesktopRecords& records
) {
    const ToolkitSingleEditAccess access(records.store, records.hooks, records.desktop);
    return ops::window_plain_state_name(&edit, index, k_edit_states, 2, access);
}

uint8_t single_edit_focus_byte(const KingdomsSingleEdit& edit) noexcept {
    return edit.window.active;
}

uint32_t single_edit_caret_colour(const KingdomsSingleEdit& edit) noexcept {
    return static_cast<uint32_t>(edit.colour);
}

void gui_select_list_index(KingdomsListBox& list, int32_t index, const ListSelectHooks& hooks) {
    index = std::max(index, 0);
    const auto count = list.item_count;
    if (index >= count) {
        index = subtract(count, 1);
    }
    if (list.selection == index) {
        return;
    }
    const auto span = page_size(list);
    list.selection = index;
    list.first_visible = add(index, span) > count ? subtract(count, span) : index;
    required(hooks.layout_slider, "list slider layout")(hooks.context, list);
    required(hooks.notice_selection, "list selection notice")(hooks.context, list);
}

oa_ref32 gui_first_child_hit(
    const KingdomsListBox& list, int32_t x, int32_t y, const DesktopRecords& records
) {
    const ToolkitAccess access(records.store, records.hooks);
    const auto& window = list.window;
    if (!access.contains(&window, x, y) || !ops::window_is_shown(&window, access)) {
        return 0;
    }
    // A child's hit handler can shorten the list before the next slot.
    for (int32_t i = 0; i < access.child_count(&window); ++i) {
        auto* child = access.child_at(&window, i);
        if (child != nullptr) {
            if (auto* hit = access.hit_test(child, x, y)) {
                return access.reference(hit);
            }
        }
    }
    return access.reference(&window);
}

bool list_box_on_key(
    KingdomsListBox& list,
    const WindowMessage* message,
    const ListSelectHooks& hooks,
    const DesktopRecords& records
) {
    if (message == nullptr) {
        return false;
    }
    if (message->code != toolkit_rules::dispatch_codes().key_down) {
        return window_key_down(records, list.window, *message);
    }
    const auto choose = [&](int32_t row) {
        required(hooks.choose, "list chooses row")(hooks.context, list, row);
    };
    constexpr auto keys = toolkit_rules::keys();
    switch (message->key) {
    case keys.home:
        choose(0);
        break;
    case keys.end:
        choose(subtract(list.item_count, 1));
        break;
    case keys.page_up:
        gui_select_list_index(list, subtract(list.selection, page_size(list)), hooks);
        break;
    case keys.page_down:
        gui_select_list_index(list, add(list.selection, page_size(list)), hooks);
        break;
    case keys.up:
        if (list.selection > 0) {
            choose(subtract(list.selection, 1));
        }
        break;
    case keys.down:
        if (list.selection < subtract(list.item_count, 1)) {
            choose(add(list.selection, 1));
        }
        break;
    default:
        return window_key_down(records, list.window, *message);
    }
    return true;
}

void gui_write_widget_fields(
    KingdomsSlider& slider, std::ostream& stream, const StreamHooks& hooks
) {
    stream << k_slider_version << ' ' << slider.maximum << ' ' << slider.value << ' ' << slider.step
           << ' ' << slider.track_start << ' ' << slider.track_end << ' ';
    finish_control(slider.window, stream, hooks);
}

void gui_write_widget_type_and_fields(
    KingdomsListBox& list, std::ostream& stream, const StreamHooks& hooks
) {
    stream << k_list_version << ' ';
    gui_forward_color_pair(hooks.brushes, &stream, static_cast<uint32_t>(list.selected_brush));
    finish_line(stream);
    stream << list.item_count << ' ' << list.first_visible << ' ' << list.selection << ' '
           << list.last_visible << ' ';
    finish_control(list.window, stream, hooks);
}

void gui_write_stream_type_tag(
    KingdomsWindow& label, std::ostream& stream, const StreamHooks& hooks
) {
    stream << k_label_version << ' ';
    finish_control(label, stream, hooks);
}

bool gui_dispatch_edit_key(
    KingdomsSingleEdit& edit, const WindowMessage* message, const DesktopRecords& records
) {
    const ToolkitSingleEditAccess access(records.store, records.hooks, records.desktop);
    return ops::single_edit_key_down(
        &edit,
        message,
        toolkit_rules::keys(),
        toolkit_rules::single_edit_no_disabled_state,
        toolkit_rules::single_edit_key_rules,
        access
    );
}

void gui_draw_inset_centered(const KingdomsSingleEdit& edit, const EditDrawHooks& hooks) {
    const auto run = required(hooks.text_width, "edit text width")(hooks.context, edit);
    auto height = edit.text_size;
    if (height == -1) {
        const auto line =
            required(hooks.font_line, "font line height")(hooks.context, edit.window.font_id);
        height = subtract(line, k_font_trim);
    }
    const auto inset = edit.inset;
    if (run > subtract(edit.window.width, add(inset, inset))) {
        return;
    }
    const auto y = add(edit.window.top, subtract(edit.window.height, height) / 2);
    const auto x = subtract(add(add(edit.window.left, inset), run), k_caret_width);
    required(hooks.draw_run, "draw centered run")(
        hooks.context, x, y, k_caret_width, height, single_edit_caret_colour(edit)
    );
}

} // namespace oa::kingdoms::ui::gui
