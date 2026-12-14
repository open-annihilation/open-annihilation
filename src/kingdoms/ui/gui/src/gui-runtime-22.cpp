// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window, grid, page, scroll button, stage button, and edit box construction,
// and the stream reads and writes those controls use.

#include "oa/kingdoms/ui/gui.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <cstdint>
#include <cstring>
#include <istream>
#include <ostream>

namespace oa::kingdoms::ui::gui {

namespace ops = oa::boneyards::ops;

namespace {

constexpr int k_mark_shift = 24;
constexpr int32_t k_latched = 2;
constexpr int32_t k_no_text = -1;
constexpr int32_t k_stage_states = 3;
constexpr int32_t k_stage_initial = 2;
constexpr int32_t k_edit_states = 2;
constexpr int32_t k_edit_initial = 1;
constexpr int32_t k_edit_inset = 6;
constexpr int32_t k_version = 1;
constexpr int32_t k_newline = 10;
constexpr int32_t k_fill = 32;
constexpr int32_t k_delimiter = 32;
constexpr int32_t k_rejected = -1;
constexpr uint32_t k_pair_step = 2;
constexpr int32_t k_state_names = 2;
constexpr int32_t k_pressed = 1;
constexpr int32_t k_unpressed = 2;
constexpr int32_t k_released = 200;
constexpr int32_t k_disabled = 0;
constexpr int32_t k_dragged = 3;
constexpr uint32_t k_button_mask = 0x13;

// The slot after the two names stays in the table so a count past two is not a read
// past the array. The two lookups still stop at k_state_names.
constexpr const char* k_names[] = {"Disabled", "Enabled", "Beyond"};

template <typename Fn>
Fn need(Fn function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

uint8_t list_mark(uint32_t carried) {
    return static_cast<uint8_t>(carried >> k_mark_shift);
}

uint32_t character_count(const char* text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        ++length;
    }
    return length;
}

bool same_name(const char* label, const char* name) {
    for (uint32_t index = 0;; index += k_pair_step) {
        const auto left = static_cast<unsigned char>(label[index]);
        const auto right = static_cast<unsigned char>(name[index]);
        if (left != right) {
            return false;
        }
        if (left == 0) {
            return true;
        }
        const auto left_next = static_cast<unsigned char>(label[index + 1]);
        const auto right_next = static_cast<unsigned char>(name[index + 1]);
        if (left_next != right_next) {
            return false;
        }
        if (left_next == 0) {
            return true;
        }
    }
}

void write_spaced(std::ostream& out, int32_t value) {
    out << value << static_cast<char>(k_fill);
}

void write_spaced_count(std::ostream& out, uint32_t value) {
    out << value << static_cast<char>(k_fill);
}

void finish_line(std::ostream& out) {
    out.put(static_cast<char>(k_newline));
    if (out.tellp() == std::streampos(k_rejected)) {
        out.setstate(std::ios::badbit);
    }
}

int32_t take_int(std::istream& in) {
    int32_t value = 0;
    in >> value;
    return value;
}

oa_ref32 allocate(const ToolkitStore& store, uint32_t size) {
    return need(store.allocate, "ToolkitStore::allocate")(store.context, size);
}

template <class Record>
Record* resolve(const ToolkitStore& store, oa_ref32 block) {
    return reinterpret_cast<Record*>(
        need(store.bytes, "ToolkitStore::bytes")(store.context, block)
    );
}

template <class Record>
Record* new_record(const ToolkitStore& store) {
    const oa_ref32 block = allocate(store, sizeof(Record));
    return block == 0 ? nullptr : resolve<Record>(store, block);
}

} // namespace

KingdomsWindow*
window_create(uint32_t carried, oa_ref32 calls, const WidgetConstructionHooks& hooks) {
    auto* window = new_record<KingdomsWindow>(hooks.records);
    if (window == nullptr) {
        return nullptr;
    }
    need(hooks.window_base, "window base")(hooks.context, window);
    const uint8_t mark = list_mark(carried);
    window->children_vector = mark;
    window->children_begin = 0;
    window->children_end = 0;
    window->children_cap = 0;
    window->frame_vector = mark;
    window->frame_begin = 0;
    window->frame_end = 0;
    window->frame_cap = 0;
    window->text_vector = mark;
    window->text_begin = 0;
    window->text_end = 0;
    window->text_cap = 0;
    window->sound_vector = mark;
    window->sound_begin = 0;
    window->sound_end = 0;
    window->sound_cap = 0;
    window->calls = calls;
    return window;
}

KingdomsSingleEdit*
single_edit_create(uint32_t carried, oa_ref32 calls, const WidgetConstructionHooks& hooks) {
    auto* edit = new_record<KingdomsSingleEdit>(hooks.records);
    if (edit == nullptr) {
        return nullptr;
    }
    need(hooks.gadget_base, "gadget base")(hooks.context, &edit->window);
    const uint8_t mark = list_mark(carried);
    edit->text.characters = 0;
    edit->text.lead = mark;
    edit->text.length = 0;
    edit->text.capacity = 0;
    edit->window.calls = calls;
    return edit;
}

KingdomsGridBox*
grid_box_create(uint32_t carried, oa_ref32 calls, const WidgetConstructionHooks& hooks) {
    auto* grid = new_record<KingdomsGridBox>(hooks.records);
    if (grid == nullptr) {
        return nullptr;
    }
    need(hooks.gadget_base, "gadget base")(hooks.context, &grid->window);
    const uint8_t mark = list_mark(carried);
    grid->cells_vector = mark;
    grid->cells_begin = 0;
    grid->cells_end = 0;
    grid->cells_cap = 0;
    grid->window.calls = calls;
    return grid;
}

KingdomsPageControl*
page_control_create(uint32_t carried, oa_ref32 calls, const WidgetConstructionHooks& hooks) {
    auto* page = new_record<KingdomsPageControl>(hooks.records);
    if (page == nullptr) {
        return nullptr;
    }
    need(hooks.panel_base, "panel base")(hooks.context, &page->window);
    const uint8_t mark = list_mark(carried);
    page->pages_vector = mark;
    page->pages_begin = 0;
    page->pages_end = 0;
    page->pages_cap = 0;
    page->window.calls = calls;
    return page;
}

KingdomsSButton*
sbutton_construct(KingdomsSButton* self, oa_ref32 calls, const WidgetConstructionHooks& hooks) {
    need(hooks.focus_free_base, "focus free base")(hooks.context, self);
    self->calls = calls;
    return self;
}

KingdomsSButton* sbutton_load_from_stream(
    KingdomsSButton* self, std::istream& stream, const WidgetConstructionHooks& hooks
) {
    const int32_t discarded = take_int(stream);
    (void)discarded;
    need(hooks.focus_free_load, "focus free load")(hooks.context, self, stream);
    return self;
}

void sbutton_write_to_stream(
    KingdomsSButton* self, std::ostream& stream, const WidgetConstructionHooks& hooks
) {
    write_spaced(stream, k_version);
    finish_line(stream);
    need(hooks.focus_free_write, "focus free write")(hooks.context, self, stream);
}

bool sbutton_handle_release(
    KingdomsSButton* self, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::scroll_button_left_up(self, message, k_pressed, k_unpressed, k_released, access);
}

bool sbutton_left_double(
    KingdomsSButton* self, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_down(self, message, access);
}

bool sbutton_track_pointer(
    KingdomsSButton* self, const WindowMessage* message, const ToolkitAccess& access
) {
    if (message == nullptr) {
        return false;
    }
    if ((access.message_buttons(message) & k_button_mask) == 0 || access.captured() != self) {
        return true;
    }
    if (access.state(*self) == k_disabled) {
        access.release_capture();
        return access.mouse_move(self, message);
    }
    const bool inside = access.contains(self, access.message_x(message), access.message_y(message));
    ops::window_set_state(self, inside ? k_pressed : k_unpressed, access);
    if (auto* parent = access.parent(self)) {
        const auto event = static_cast<int32_t>(access.reference(message));
        access.deliver_notify(parent, self, k_dragged, event, message);
    }
    return true;
}

KingdomsStageButton* stage_button_construct(
    KingdomsStageButton* self, oa_ref32 calls, const WidgetConstructionHooks& hooks
) {
    need(hooks.gadget_base, "gadget base")(hooks.context, &self->window);
    self->window.calls = calls;
    self->latched_state = k_latched;
    self->latched_text = k_no_text;
    need(hooks.set_count, "set count")(hooks.context, &self->window, k_stage_states);
    need(hooks.set_state, "set state")(hooks.context, &self->window, k_stage_initial);
    return self;
}

KingdomsStageButton* stage_button_load_state(
    KingdomsStageButton* self, std::istream& stream, const WidgetConstructionHooks& hooks
) {
    const int32_t discarded = take_int(stream);
    (void)discarded;
    self->latched_state = take_int(stream);
    self->latched_text = take_int(stream);
    need(hooks.gadget_load, "gadget load")(hooks.context, &self->window, stream);
    return self;
}

void stage_button_save_state(
    KingdomsStageButton* self, std::ostream& stream, const WidgetConstructionHooks& hooks
) {
    write_spaced(stream, k_version);
    write_spaced(stream, self->latched_state);
    write_spaced(stream, self->latched_text);
    finish_line(stream);
    need(hooks.gadget_check, "gadget check")(hooks.context, &self->window, stream);
}

bool stage_button_left_double(
    KingdomsStageButton* self, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_down(self, message, access);
}

bool stage_button_right_down(
    KingdomsStageButton* self, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_down(self, message, access);
}

bool stage_button_right_up(
    KingdomsStageButton* self, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_up(self, message, access);
}

bool stage_button_right_double(
    KingdomsStageButton* self, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_down(self, message, access);
}

KingdomsEditBox*
edit_box_construct(KingdomsEditBox* self, oa_ref32 calls, const WidgetConstructionHooks& hooks) {
    need(hooks.gadget_base, "gadget base")(hooks.context, &self->window);
    self->window.calls = calls;
    const oa_ref32 text = allocate(hooks.records, toolkit_rules::edit_box_text_bytes);
    self->text = text;
    if (text != 0) {
        resolve<char>(hooks.records, text)[0] = 0;
    }
    self->limit_index = 0;
    self->moving_index = 0;
    self->pixel_measure = 0;
    self->inset = 0;
    need(hooks.set_count, "set count")(hooks.context, &self->window, k_edit_states);
    need(hooks.set_state, "set state")(hooks.context, &self->window, k_edit_initial);
    self->inset = k_edit_inset;
    return self;
}

void edit_box_destroy(KingdomsEditBox* self, oa_ref32 calls, const WidgetConstructionHooks& hooks) {
    self->window.calls = calls;
    if (self->text != 0) {
        need(hooks.records.release, "ToolkitStore::release")(hooks.records.context, self->text);
    }
    need(hooks.gadget_teardown, "gadget teardown")(hooks.context, &self->window);
}

int32_t edit_box_state_index_for_name(const KingdomsEditBox* self, const char* label) {
    if (label == nullptr) {
        return k_rejected;
    }
    const int32_t count = self->window.state_count;
    for (int32_t index = 0; index < count && index < k_state_names; ++index) {
        if (same_name(label, k_names[index])) {
            return index;
        }
    }
    return k_rejected;
}

const char* edit_box_state_name(const KingdomsEditBox* self, int32_t index) {
    if (index < 0 || index >= self->window.state_count || index >= k_state_names) {
        return nullptr;
    }
    return k_names[index];
}

void edit_box_set_text(KingdomsEditBox* self, const char* text, const ToolkitAccess& access) {
    ops::edit_box_set_caption(
        self,
        text,
        toolkit_rules::edit_box_text_bytes,
        toolkit_rules::edit_box_text_limit,
        toolkit_rules::edit_box_trim_stop,
        access
    );
}

bool edit_box_on_key(
    KingdomsEditBox* self, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::edit_box_key_down(self, message, toolkit_rules::keys(), access);
}

KingdomsEditBox* edit_box_load_from_stream(
    KingdomsEditBox* self, std::istream& stream, const WidgetConstructionHooks& hooks
) {
    const int32_t version = take_int(stream);
    (void)version;
    const int32_t length = take_int(stream);
    const oa_ref32 text = allocate(hooks.records, toolkit_rules::edit_box_text_bytes);
    self->text = text;
    if (text == 0 || length < 0 || length > toolkit_rules::edit_box_text_limit) {
        stream.setstate(std::ios::failbit);
        return self;
    }
    stream.ignore(skip_limit, k_delimiter);
    char* buffer = resolve<char>(hooks.records, text);
    stream.read(buffer, length);
    buffer[length] = 0;
    self->limit_index = take_int(stream);
    self->moving_index = take_int(stream);
    self->pixel_measure = take_int(stream);
    self->inset = take_int(stream);
    need(hooks.gadget_load, "gadget load")(hooks.context, &self->window, stream);
    return self;
}

void edit_box_write_to_stream(
    KingdomsEditBox* self, std::ostream& stream, const WidgetConstructionHooks& hooks
) {
    write_spaced(stream, k_version);
    const char* text = resolve<char>(hooks.records, self->text);
    write_spaced_count(stream, character_count(text));
    stream << text << static_cast<char>(k_fill);
    write_spaced(stream, self->limit_index);
    write_spaced(stream, self->moving_index);
    write_spaced(stream, self->pixel_measure);
    write_spaced(stream, self->inset);
    finish_line(stream);
    need(hooks.gadget_check, "gadget check")(hooks.context, &self->window, stream);
}

bool dock_bar_class_name_is(const char* name, const ToolkitAccess&) {
    return ops::is_class_named(name, "DockBar");
}

} // namespace oa::kingdoms::ui::gui
