// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The access the interface toolkit's shared bodies take, over the core's
// Kingdoms records. Every reference a record holds is a 32-bit slot that the
// caller's store resolves: the access keeps no native pointer, no table of
// its own and no log. The routines the shared bodies ask the caller for (a
// window's own handlers, images, text, sound, fonts, key state) are hooks the
// caller binds; an unset hook ends the program and names it. The values where
// Kingdoms differs from the toolkit are the named constants in toolkit_rules.
#pragma once

#include "oa/boneyards/controls.hpp"
#include "oa/boneyards/drawing.hpp"
#include "oa/boneyards/edits.hpp"
#include "oa/boneyards/routing.hpp"
#include "oa/boneyards/scroll.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/slider_list.hpp"
#include "oa/kingdoms/ui/gui/toolkit_hooks.hpp"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>

namespace oa::kingdoms::ui::gui {

/// Window operations available to screens using ToolkitAccess.
namespace toolkit_ops = oa::boneyards::ops;

/// The values the Kingdoms program uses where the toolkit's own differ.
///
/// Each names the recorded set in the toolkit access test (or the toolkit's
/// Kingdoms record tests) that pins it.
namespace toolkit_rules {

/// Navigation codes one above the toolkit's; Backspace, Tab, Enter and Escape
/// are the character codes.
///
/// Backspace 8, Delete 0x18e, Home 0x18f, End 0x190, Left 0x193 and Right
/// 0x195: set stzztzsyrn. Page Up 0x191, Page Down 0x192, Up 0x194 and Down
/// 0x196: set hgmprsvqmz. Tab 9: set qrvqytqypn. Shift 0x198 and Control
/// 0x199: the single edit's set in the access test.
///
/// No key is F6: a window's default key handling passes every key but Tab to
/// its parent, 0x197 included (set jgzsqtswkq), so F6 is a code no message
/// carries. Enter 13 is the key that restores a minimised frame. Escape, Alt
/// and the system key are not in a recorded set; no body this access serves
/// reads them for a Kingdoms record (no edit holds a composition, and every
/// typed key lies below Delete).
[[nodiscard]] constexpr boneyards::KeyCodes keys() noexcept {
    return {
        8,         // Backspace
        9,         // Tab
        13,        // Enter
        27,        // Escape
        0x18e,     // Delete
        0x18f,     // Home
        0x190,     // End
        0x191,     // Page Up
        0x192,     // Page Down
        0x193,     // Left
        0x194,     // Up
        0x195,     // Right
        0x196,     // Down
        INT32_MIN, // F6: no key
        0x198,     // Shift
        0x199,     // Control
        0x19a,     // Alt
        0x19b,     // system key
    };
}

/// The message codes a window's dispatch understands.
///
/// Focus gained 4, focus lost 5, key press 6 and release 7, pointer move
/// 0x200 and the buttons 0x201 to 0x209: sets zsktwrxxrp and jwqynktzjj.
/// Draw 1 and the wheel 0x20a: set hpwstmjqsx.
[[nodiscard]] constexpr boneyards::ops::DispatchCodes dispatch_codes() noexcept {
    boneyards::ops::DispatchCodes codes{};
    codes.draw = 1;
    codes.reserved_2 = 2;
    codes.reserved_3 = 3;
    codes.focus_gained = 4;
    codes.focus_lost = 5;
    codes.key_down = 6;
    codes.key_up = 7;
    codes.mouse_move = 0x200;
    codes.left_down = 0x201;
    codes.left_up = 0x202;
    codes.left_double = 0x203;
    codes.right_down = 0x204;
    codes.right_up = 0x205;
    codes.right_double = 0x206;
    codes.middle_down = 0x207;
    codes.middle_up = 0x208;
    codes.middle_double = 0x209;
    codes.wheel = 0x20a;
    return codes;
}

/// The states an animated button counts as pressed.
inline constexpr int32_t anim_button_pressed_states[] = {1, 3};

/// An animated button's release: states 1 and 3 are pressed, and the
/// release stores state 4. Set of the button release in the access test.
inline constexpr boneyards::PressRule anim_button_press_rule{anim_button_pressed_states, 2, 4};

/// The state a plain button counts as pressed.
inline constexpr int32_t button_pressed_states[] = {1};

/// A plain button's release: only state 1 is pressed, and the release
/// stores state 2. Set of the plain button release in the access test.
inline constexpr boneyards::PressRule button_press_rule{button_pressed_states, 1, 2};

/// A plain or animated button plays its sound, then tells its parent:
/// set xvytsptkgv.
inline constexpr boneyards::ops::ActivateOrder button_activate_order =
    boneyards::ops::ActivateOrder::sound_first;

/// A stage button tells its parent first, then plays its sound: set pmhqgvrmkv.
inline constexpr boneyards::ops::ActivateOrder stage_activate_order =
    boneyards::ops::ActivateOrder::notify_first;

/// The state whose sound an activated button plays: sets pmhqgvrmkv and xvytsptkgv.
inline constexpr int32_t activate_sound_state = 2;

/// The event code an activated control reports to its parent: sets
/// pmhqgvrmkv and xvytsptkgv.
inline constexpr int32_t activated_code = 1;

/// Plain controls use fixed sound and caption slots, consume pointer misses
/// and update a tracked check box only when it crosses an edge.
inline constexpr boneyards::ops::ControlRules controls{
    keys(),
    ' ',
    dispatch_codes().key_down,
    0x13,
    activated_code,
    7,
    boneyards::ops::ControlSlots::fixed,
    boneyards::ops::MoveMiss::handle,
    boneyards::ops::CheckTracking::transitions_only
};

/// Lists use the inclusive maximum, leave the page step alone and
/// apply slider settings again after bringing an earlier row into view.
inline constexpr toolkit_ops::ScrollRules scroll{
    toolkit_ops::SliderRange::maximum,
    toolkit_ops::ListPage::unchanged,
    false,
    false,
    true,
    controls.buttons,
    activated_code,
    2,
    3,
    200
};

/// Draws keep the original caption, pass the full check-box width, and use
/// left-aligned byte text. The single-line edit has no child draw.
inline constexpr toolkit_ops::DrawRules drawing{
    controls.slots,
    toolkit_ops::CaptionRead::before_face,
    toolkit_ops::LabelWidth::full,
    toolkit_ops::EmptyRange::fill_zero,
    toolkit_ops::EditChildren::none,
    1
};

/// Desktop inset in pixels when placing a top-level window.
inline constexpr int32_t desktop_margin = 5;

/// A null insertion point appends a child.
inline constexpr int32_t append_child = -1;

/// A window that cannot take the focus asks its parent forwards, whatever
/// direction it was asked in: set jshrnrqzms.
inline constexpr boneyards::ops::ParentAsk focus_parent_ask = boneyards::ops::ParentAsk::forwards;

/// A single-line edit types a key whatever its state and holds no
/// composition: the single edit's set in the access test.
inline constexpr boneyards::ops::TextKeyRules single_edit_key_rules{
    .skip_when_disabled = false,
    .hold_composition = false,
};

/// A state no single-line edit is in: the edit has no disabled test.
inline constexpr int32_t single_edit_no_disabled_state = -1;

/// Prefix of a string whose characters can no longer be shared.
inline constexpr uint8_t private_string = 255;

/// A counted string keeps room for a terminator in groups of 32 bytes.
inline constexpr uint32_t string_capacity_mask = 31;

/// Bytes an edit box's text buffer holds, the terminating byte included.
inline constexpr int32_t edit_box_text_bytes = OA_KINGDOMS_EDIT_TEXT_BYTES;

/// Bytes of an edit box's text kept before the terminating byte.
inline constexpr int32_t edit_box_text_limit = OA_KINGDOMS_EDIT_TEXT_BYTES - 1;

/// An edit box measures its text in bytes and trims it until it fits, an
/// empty text included: set gphprprttr.
inline constexpr boneyards::ops::TrimStop edit_box_trim_stop = boneyards::ops::TrimStop::never;

/// The lowest key an edit box or a single-line edit types: sets stzztzsyrn
/// and mxrzxgrkmz.
inline constexpr int32_t first_typed_key = 0x20;

/// The highest key an edit box types: set stzztzsyrn.
inline constexpr int32_t last_typed_key = 0x100;

/// The highest key a single-line edit types, one below an edit box's: set
/// mxrzxgrkmz.
inline constexpr int32_t single_edit_last_typed_key = 0xff;

/// A plain window opens in its ordinary state and has no creation sequence.
inline constexpr int32_t window_initial_state = 1;
inline constexpr auto window_serial = toolkit_ops::WindowSerial::absent;

/// The caller deletes the window after detaching it from the tree.
inline constexpr auto window_disposal = toolkit_ops::WindowDisposal::separate;
inline constexpr int32_t release_window_storage = 1; ///< free the detached child's record

/// A slider's range, index, page step, repeat delay, state count and state
/// when it is built: set tthywtzkwx.
inline constexpr int32_t slider_initial_range = 100;
inline constexpr int32_t slider_initial_index = 50;    ///< see slider_initial_range
inline constexpr int32_t slider_initial_page_step = 1; ///< see slider_initial_range
inline constexpr int32_t slider_repeat_delay = 30;     ///< see slider_initial_range
inline constexpr int32_t slider_state_count = 3;       ///< see slider_initial_range
inline constexpr int32_t slider_initial_state = 2;     ///< see slider_initial_range

/// A slider is disabled in state 0: set hgmprsvqmz moves a slider in state 2.
inline constexpr int32_t slider_disabled_state = 0;

/// A rectangle's size is the raw edge difference: set rnvjsvyqps.
inline constexpr int32_t rect_span = 0;

/// The state a minimised frame shows, and the state of an open frame: sets
/// mwzyqxhgsy and the frame restore in the access test.
inline constexpr int32_t frame_icon_state = 2;
inline constexpr int32_t frame_open_state = 1; ///< see frame_icon_state

/// Words of the desktop record (`KingdomsUiBlock::leading`): its rectangle,
/// then the windows that hold the focus, the capture and the pointer.
inline constexpr int32_t desktop_x_word = 0;
inline constexpr int32_t desktop_y_word = 1;       ///< see desktop_x_word
inline constexpr int32_t desktop_width_word = 2;   ///< see desktop_x_word
inline constexpr int32_t desktop_height_word = 3;  ///< see desktop_x_word
inline constexpr int32_t desktop_focus_word = 4;   ///< see desktop_x_word
inline constexpr int32_t desktop_capture_word = 5; ///< see desktop_x_word
inline constexpr int32_t desktop_hover_word = 6;   ///< see desktop_x_word

} // namespace toolkit_rules

/// Drops one share of a string and preserves its leading bytes.
/// @param[in,out] block string to clear
/// @param prefix resolves the share byte at the start of an allocation
/// @param release frees the allocation when the last user lets go
template <class Prefix, class Release>
void release_counted(KingdomsStringObject& block, Prefix prefix, Release release) {
    constexpr uint8_t unique = 0;
    if (block.characters != 0) {
        const oa_ref32 allocation = block.characters - 1u;
        auto* count = prefix(allocation);
        const auto share = static_cast<uint8_t>(*count);
        if (share == unique || share == toolkit_rules::private_string) {
            release(allocation);
        } else {
            *count = static_cast<uint8_t>(share - 1u);
        }
    }
    block.characters = 0;
    block.length = 0;
    block.capacity = 0;
}

/// The access the shared bodies in `oa::boneyards::ops` take, over the core's
/// Kingdoms records.
///
/// Build one from the caller's store, hooks and desktop, then pass it to a
/// body with the constants of toolkit_rules. It copies the two records and
/// keeps the desktop as a reference, so it holds no pointer to a record.
///
/// A record type `R` is `KingdomsWindow` or a control that begins with one
/// (`KingdomsSlider`, `KingdomsSingleEdit`, `KingdomsEditBox`, `KingdomsIWnd`,
/// `KingdomsPageControl`, `KingdomsListBox`, ...). The bodies type a parent and
/// a child as the record they were called on, so a parent is read as the
/// control type only through its window fields.
class ToolkitAccess {
  public:

    /// Makes an access over the caller's records.
    ///
    /// @param store resolves and issues references
    /// @param hooks the routines the bodies ask for
    /// @param desktop the desktop record (`KingdomsUiBlock`); 0 when there is none
    ToolkitAccess(const ToolkitStore& store, const ToolkitHooks& hooks, oa_ref32 desktop) noexcept
        : store_(store), hooks_(hooks), desktop_(desktop) {}

    /// Makes an access over records that need no desktop.
    ///
    /// @param store resolves and issues references
    /// @param hooks the routines the bodies ask for
    ToolkitAccess(const ToolkitStore& store, const ToolkitHooks& hooks) noexcept
        : store_(store), hooks_(hooks), desktop_() {}

    /// The store this access resolves references through.
    [[nodiscard]] const ToolkitStore& store() const noexcept { return store_; }

    /// The message codes this access hands to the bodies.
    [[nodiscard]] static constexpr boneyards::ops::DispatchCodes codes() noexcept {
        return toolkit_rules::dispatch_codes();
    }

    // --- References -------------------------------------------------------

    /// Resolves a reference as a record; 0 is null.
    template <class R>
    [[nodiscard]] R* resolve(oa_ref32 reference) const {
        if (reference == 0) {
            return nullptr;
        }
        return reinterpret_cast<R*>(
            need(store_.bytes, "ToolkitStore::bytes")(store_.context, reference)
        );
    }

    /// The reference of a record; 0 for null.
    template <class R>
    [[nodiscard]] oa_ref32 reference(const R* record) const {
        if (record == nullptr) {
            return 0;
        }
        return need(store_.reference_of, "ToolkitStore::reference_of")(store_.context, record);
    }

    /// The window a record begins with.
    template <class R>
    [[nodiscard]] static KingdomsWindow& window_of(R& record) noexcept {
        if constexpr (std::is_same_v<std::remove_cv_t<R>, KingdomsWindow>) {
            return const_cast<KingdomsWindow&>(record);
        } else {
            return window_of(const_cast<std::remove_cv_t<decltype(record.window)>&>(record.window));
        }
    }

    // --- Geometry and state ------------------------------------------------

    /// The record's left edge.
    template <class R>
    [[nodiscard]] int32_t x(const R& self) const noexcept {
        return window_of(self).left;
    }

    /// The record's top edge.
    template <class R>
    [[nodiscard]] int32_t y(const R& self) const noexcept {
        return window_of(self).top;
    }

    /// The record's width in pixels.
    template <class R>
    [[nodiscard]] int32_t width(const R& self) const noexcept {
        return window_of(self).width;
    }

    /// The record's height in pixels.
    template <class R>
    [[nodiscard]] int32_t height(const R& self) const noexcept {
        return window_of(self).height;
    }

    /// Stores the left edge.
    template <class R>
    void set_x(R& self, int32_t value) const noexcept {
        window_of(self).left = value;
    }

    /// Stores the top edge.
    template <class R>
    void set_y(R& self, int32_t value) const noexcept {
        window_of(self).top = value;
    }

    /// Stores the width.
    template <class R>
    void set_width(R& self, int32_t value) const noexcept {
        window_of(self).width = value;
    }

    /// Stores the height.
    template <class R>
    void set_height(R& self, int32_t value) const noexcept {
        window_of(self).height = value;
    }

    /// Clears the fields of a new window without changing its vector padding.
    void clear(KingdomsWindow& w) const noexcept {
        w.left = w.top = w.width = w.height = 0;
        w.enabled = w.active = w.close = 0;
        w.name = w.parent = 0;
        w.children_vector = w.frame_vector = w.text_vector = w.sound_vector = 0;
        w.children_begin = w.children_end = w.children_cap = 0;
        w.state_index = w.state_count = 0;
        w.frame_begin = w.frame_end = w.frame_cap = 0;
        w.text_begin = w.text_end = w.text_cap = 0;
        w.sound_begin = w.sound_end = w.sound_cap = 0;
    }

    /// Installs the window's handler table.
    void set_ops(KingdomsWindow& w, const CallTable* table) const noexcept {
        w.calls = table->table;
    }

    /// Sets whether the window accepts a hit.
    void set_focusable(KingdomsWindow& w, uint8_t value) const noexcept { w.hittable = value; }

    /// Selects the window's pointer image.
    void set_cursor_id(KingdomsWindow& w, int32_t value) const noexcept { w.cursor_id = value; }

    /// Returns the window's help text handle.
    [[nodiscard]] int32_t text_handle(const KingdomsWindow& w) const noexcept {
        return w.help_text;
    }

    /// Installs the window's help text handle.
    void set_text_handle(KingdomsWindow& w, int32_t value) const noexcept { w.help_text = value; }

    /// Sets whether the window writes its children with its own record.
    void set_reserved(KingdomsWindow& w, uint8_t value) const noexcept { w.write_children = value; }

    /// The record's current state index.
    template <class R>
    [[nodiscard]] int32_t state(const R& self) const noexcept {
        return window_of(self).state_index;
    }

    /// The record's state count.
    template <class R>
    [[nodiscard]] int32_t state_count(const R& self) const noexcept {
        return window_of(self).state_count;
    }

    /// Stores a state index.
    template <class R>
    void set_state(R& self, int32_t value) const noexcept {
        window_of(self).state_index = value;
    }

    /// Stores a state count.
    template <class R>
    void set_state_count(R& self, int32_t value) const noexcept {
        window_of(self).state_count = value;
    }

    /// The byte a parent tests before drawing or hitting a child: `enabled`.
    template <class R>
    [[nodiscard]] uint8_t shown(const R* self) const noexcept {
        return window_of(*self).enabled;
    }

    /// Stores the shown byte, `enabled`.
    template <class R>
    void set_shown(R& self, uint8_t value) const noexcept {
        window_of(self).enabled = value;
    }

    /// A window takes the focus only when its hit byte is set.
    template <class R>
    [[nodiscard]] uint8_t focusable(const R& self) const noexcept {
        return window_of(self).hittable;
    }

    /// The byte that makes a window the current one: `active`.
    template <class R>
    [[nodiscard]] uint8_t focused(const R& self) const noexcept {
        return window_of(self).active;
    }

    /// A desktop or a parent destroys the windows whose `close` byte is set.
    template <class R>
    [[nodiscard]] uint8_t owned(const R& self) const noexcept {
        return window_of(self).close;
    }

    /// The record's cursor handle; -1 for none.
    template <class R>
    [[nodiscard]] int32_t cursor(const R& self) const noexcept {
        return window_of(self).cursor_id;
    }

    /// The record's brush handle; -1 for none.
    template <class R>
    [[nodiscard]] int32_t color(const R& self) const noexcept {
        return window_of(self).brush_id;
    }

    /// The record's font handle; -1 for none.
    template <class R>
    [[nodiscard]] int32_t font(const R& self) const noexcept {
        return window_of(self).font_id;
    }

    /// Installs the brush acquired by a window.
    void set_color(KingdomsWindow& self, int32_t color) const noexcept { self.brush_id = color; }

    /// Installs a retained font, or clears the font.
    void set_font(KingdomsWindow& self, int32_t font) const noexcept { self.font_id = font; }

    /// Kingdoms has no fixed stacking positions. Every child may come to the front.
    [[nodiscard]] static constexpr bool keep_place(const KingdomsWindow&) noexcept { return false; }

    /// The handle a row holds when it holds none.
    [[nodiscard]] static constexpr int32_t empty_handle() noexcept { return -1; }

    /// The parent a record names; null when it has none.
    template <class R>
    [[nodiscard]] R* parent(const R* self) const {
        return resolve<R>(window_of(*self).parent);
    }

    /// Stores a parent reference.
    template <class R>
    void set_parent(R& self, R* parent) const {
        window_of(self).parent = reference(parent);
    }

    /// The record's name; null when it has none.
    template <class R>
    [[nodiscard]] char* name(const R& self) const {
        const oa_ref32 stored = window_of(self).name;
        return stored == 0
                   ? nullptr
                   : need(store_.name_text, "ToolkitStore::name_text")(store_.context, stored);
    }

    /// An arena keeps the old bytes when a name is replaced or cleared.
    template <class R>
    bool assign_arena_name(R& self, const char* text) const {
        if (!store_.copy_name)
            return false;
        window_of(self).name = text ? store_.copy_name(store_.context, text) : 0;
        return true;
    }

    /// Stores a name the C library allocated.
    template <class R>
    void set_name(R& self, char* text) const {
        KingdomsWindow& window = window_of(self);
        window.name =
            need(store_.adopt_name, "ToolkitStore::adopt_name")(store_.context, text, window.name);
    }

    // --- Children ------------------------------------------------------------

    /// Children in the record's vector, read again on every call.
    template <class R>
    [[nodiscard]] int32_t child_count(const R* self) const noexcept {
        const KingdomsWindow& window = window_of(*self);
        return entry_count(window.children_begin, window.children_end);
    }

    /// The child at an index of the record's vector; null for an empty entry.
    template <class R>
    [[nodiscard]] R* child_at(const R* self, int32_t index) const {
        return resolve<R>(read_entry(window_of(*self).children_begin, index));
    }

    /// Removes the entry at an index; later entries move down.
    template <class R>
    void remove_child_at(R* self, int32_t index) const {
        KingdomsWindow& window = window_of(*self);
        window.children_end = erase_entry(window.children_begin, window.children_end, index);
    }

    /// Empties the child list before releasing the window's handles.
    void clear_children(KingdomsWindow* self) const noexcept {
        self->children_end = self->children_begin;
    }

    /// Frees the child vector after the state rows.
    void free_children(KingdomsWindow* self) const {
        release_block(self->children_begin);
        self->children_begin = self->children_end = self->children_cap = 0;
    }

    /// Removes a child from the record's vector; true when it was there.
    template <class R>
    bool remove_child(R* self, R* child) const {
        const oa_ref32 target = reference(child);
        for (int32_t i = 0; i < child_count(self); ++i) {
            if (read_entry(window_of(*self).children_begin, i) == target) {
                remove_child_at(self, i);
                return true;
            }
        }
        return false;
    }

    /// Inserts a child at a position; a position outside the vector appends.
    template <class R>
    void insert_child(R* self, R* child, int32_t position) const {
        KingdomsWindow& window = window_of(*self);
        const oa_ref32 target = reference(child);
        for (int32_t i = 0; i < child_count(self); ++i) {
            if (read_entry(window.children_begin, i) == target) {
                return;
            }
        }
        const VectorSlots grown = insert_entry(
            {window.children_begin, window.children_end, window.children_cap}, position, target
        );
        window.children_begin = grown.begin;
        window.children_end = grown.end;
        window.children_cap = grown.cap;
    }

    /// Appends a child.
    template <class R>
    void add_child(R* self, R* child) const {
        insert_child(self, child, -1);
    }

    // --- State rows ----------------------------------------------------------

    /// The image handle of a state; the empty handle when the record has no image row.
    template <class R>
    [[nodiscard]] int32_t image_at(const R& self, int32_t index) const {
        return row_at(window_of(self).frame_begin, index);
    }

    /// The text handle of a state; the empty handle when the record has no text row.
    template <class R>
    [[nodiscard]] int32_t text_at(const R& self, int32_t index) const {
        return row_at(window_of(self).text_begin, index);
    }

    /// The sound handle of a state; the empty handle when the record has no sound row.
    template <class R>
    [[nodiscard]] int32_t sound_at(const R& self, int32_t index) const {
        return row_at(window_of(self).sound_begin, index);
    }

    /// Stores the image handle of a state.
    template <class R>
    void set_image_at(R& self, int32_t index, int32_t value) const {
        write_entry(window_of(self).frame_begin, index, static_cast<uint32_t>(value));
    }

    /// Stores the text handle of a state.
    template <class R>
    void set_text_at(R& self, int32_t index, int32_t value) const {
        write_entry(window_of(self).text_begin, index, static_cast<uint32_t>(value));
    }

    /// Stores the sound handle of a state.
    template <class R>
    void set_sound_at(R& self, int32_t index, int32_t value) const {
        write_entry(window_of(self).sound_begin, index, static_cast<uint32_t>(value));
    }

    /// Gives the image row `count` entries, keeping the first `old_count`.
    template <class R>
    void resize_images(R& self, int32_t old_count, int32_t count) const {
        KingdomsWindow& w = window_of(self);
        const VectorSlots row =
            resize_row({w.frame_begin, w.frame_end, w.frame_cap}, old_count, count);
        w.frame_begin = row.begin;
        w.frame_end = row.end;
        w.frame_cap = row.cap;
    }

    /// Gives the text row `count` entries, keeping the first `old_count`.
    template <class R>
    void resize_texts(R& self, int32_t old_count, int32_t count) const {
        KingdomsWindow& w = window_of(self);
        const VectorSlots row =
            resize_row({w.text_begin, w.text_end, w.text_cap}, old_count, count);
        w.text_begin = row.begin;
        w.text_end = row.end;
        w.text_cap = row.cap;
    }

    /// Gives the sound row `count` entries, keeping the first `old_count`.
    template <class R>
    void resize_sounds(R& self, int32_t old_count, int32_t count) const {
        KingdomsWindow& w = window_of(self);
        const VectorSlots row =
            resize_row({w.sound_begin, w.sound_end, w.sound_cap}, old_count, count);
        w.sound_begin = row.begin;
        w.sound_end = row.end;
        w.sound_cap = row.cap;
    }

    // --- Services ------------------------------------------------------------

    /// Acquires a brush for the given channels.
    [[nodiscard]] int32_t create_color(uint8_t r, uint8_t g, uint8_t b, uint8_t a) const {
        return need(hooks_.create_color, "create_color")(hooks_.context, r, g, b, a);
    }

    /// Drops a brush.
    void release_color(int32_t color) const {
        need(hooks_.release_color, "release_color")(hooks_.context, color);
    }

    /// Retains a shared font.
    void add_font(int32_t font) const { need(hooks_.add_font, "add_font")(hooks_.context, font); }

    /// Drops a font.
    void release_font(int32_t font) const {
        need(hooks_.release_font, "release_font")(hooks_.context, font);
    }

    /// Removes a top-level window.
    void desktop_remove(KingdomsWindow* self) const {
        need(hooks_.desktop_remove, "desktop_remove")(hooks_.context, reference(self));
    }

    /// Registers a new top-level window.
    void desktop_add(KingdomsWindow* self) const {
        need(hooks_.desktop_add, "desktop_add")(hooks_.context, reference(self));
    }

    /// Brings a top-level window to the front.
    void desktop_raise(KingdomsWindow* self) const {
        need(hooks_.desktop_raise, "desktop_raise")(hooks_.context, reference(self));
    }

    /// Raises the parent through its own handler.
    void raise(KingdomsWindow* self) const {
        need(hooks_.raise, "raise")(hooks_.context, reference(self));
    }

    /// Releases an image handle.
    void release_image(int32_t image) const {
        need(hooks_.release_image, "release_image")(hooks_.context, image);
    }

    /// Adds a reference to an image handle.
    void add_image(int32_t image) const {
        need(hooks_.add_image, "add_image")(hooks_.context, image);
    }

    /// Draws an image into a rectangle.
    void draw_image(int32_t x, int32_t y, int32_t width, int32_t height, int32_t image) const {
        need(hooks_.draw_image, "draw_image")(hooks_.context, x, y, width, height, image);
    }

    /// Fills a rectangle with a brush.
    void fill_color(int32_t x, int32_t y, int32_t width, int32_t height, int32_t brush) const {
        need(hooks_.fill_color, "fill_color")(hooks_.context, x, y, width, height, brush);
    }

    /// Rules for the controls' paint handlers.
    static constexpr auto draw_rules = toolkit_rules::drawing;

    /// Sends the draw message to each live child.
    void draw_children(KingdomsWindow* w) const {
        toolkit_ops::window_draw_children(w, codes(), *this);
    }

    /// Frames a focused control when the desktop has a drawing service.
    void focus_frame(toolkit_ops::FrameRect r) const {
        toolkit_ops::draw_focus_frame(
            hooks_.draw_service,
            r,
            [this](oa_ref32 service, int32_t x, int32_t y, int32_t width, int32_t height) {
                need(hooks_.focus_frame, "focus_frame")(
                    hooks_.context, service, x, y, width, height
                );
            }
        );
    }

    /// Uses the regular text service for all static labels.
    bool custom_label(KingdomsWindow*, int32_t) const { return false; }

    /// Paints a stored caption.
    void draw_label(int32_t font, toolkit_ops::FrameRect r, int32_t text) const {
        need(hooks_.draw_label, "draw_label")(
            hooks_.context, font, r.x, r.y, r.width, r.height, text
        );
    }

    /// Measures an icon.
    void image_size(int32_t image, int32_t* width, int32_t* height) const {
        need(hooks_.image_size, "image_size")(hooks_.context, image, width, height);
    }

    /// The gap after the check mark in pixels.
    int32_t label_gap(KingdomsCheckBox* box) const { return box->caption_inset; }

    /// Text retained during the press.
    int32_t saved_text(KingdomsStageButton* stage) const { return stage->latched_text; }

    /// The frame is showing its icon.
    bool minimized(KingdomsIWindow* frame) const { return frame->filled != 0; }

    /// The list's highlight is hidden.
    bool hide_selection(KingdomsListBox* list) const { return list->hide_selection != 0; }

    /// Row compared with the visible interval.
    int32_t selection_index(KingdomsListBox* list) const { return list_selected(list); }

    /// Unfocused row brush.
    int32_t highlight(KingdomsListBox* list) const { return list->selected_brush; }

    /// Focused row brush.
    int32_t focused_highlight(KingdomsListBox* list) const { return list->row_brush; }

    /// A drag has a drop outline to show.
    bool dragging(KingdomsDockBar* bar) const { return bar->draw_frame != 0; }

    /// The proposed drop rectangle in desktop coordinates.
    toolkit_ops::FrameRect outline(KingdomsDockBar* bar) const {
        return {bar->rect_left, bar->rect_top, bar->rect_width, bar->rect_height};
    }

    /// Stores the proposed left edge.
    void set_outline_x(KingdomsDockBar* bar, int32_t value) const { bar->rect_left = value; }

    /// Stores the proposed top edge.
    void set_outline_y(KingdomsDockBar* bar, int32_t value) const { bar->rect_top = value; }

    /// Stores the proposed width.
    void set_outline_width(KingdomsDockBar* bar, int32_t value) const { bar->rect_width = value; }

    /// Stores the proposed height.
    void set_outline_height(KingdomsDockBar* bar, int32_t value) const { bar->rect_height = value; }

    /// Paints the drop target.
    void draw_frame(toolkit_ops::FrameRect r) const {
        need(hooks_.draw_frame, "draw_frame")(hooks_.context, r.x, r.y, r.width, r.height);
    }

    /// The edit box displays its byte buffer directly.
    const char* box_display(KingdomsEditBox* box) const { return box_text(box); }

    /// Horizontal text margin in pixels.
    template <class Edit>
    int32_t inset(Edit* edit) const {
        return edit->inset;
    }

    /// Height of the edit box's caret.
    int32_t caret_height(KingdomsEditBox* box) const { return box->pixel_measure; }

    /// Measures through the last byte before the caret.
    int32_t prefix_width(KingdomsEditBox* box, int32_t last) const {
        return need(hooks_.prefix_width, "prefix_width")(
            hooks_.context, font(*box), box_text(box), last
        );
    }

    /// Paints the edit box caret.
    void draw_caret(int32_t x, int32_t y, int32_t visible, int32_t height) const {
        need(hooks_.draw_caret, "draw_caret")(hooks_.context, x, y, visible, height);
    }

    /// Paints the given characters before the temporary string expires.
    void
    draw_string(int32_t face, toolkit_ops::FrameRect r, const char* text, int32_t style) const {
        need(hooks_.draw_string, "draw_string")(
            hooks_.context, face, r.x, r.y, r.width, r.height, text, style
        );
    }

    /// Draws since the start of the cycle, compared as an unsigned count.
    uint32_t counter(KingdomsSingleEdit* edit) const {
        return static_cast<uint32_t>(edit->repeat_counter);
    }

    /// Stores the advanced or reset blink counter.
    void set_counter(KingdomsSingleEdit* edit, int32_t value) const {
        edit->repeat_counter = value;
    }

    /// Length of a complete blink cycle.
    uint32_t period(KingdomsSingleEdit* edit) const {
        return static_cast<uint32_t>(edit->repeat_period);
    }

    /// The caret waits until the second half of the cycle.
    bool blinks(KingdomsSingleEdit* edit) const { return edit->repeat_gated != 0; }

    /// The caret is enabled.
    bool caret_visible(KingdomsSingleEdit* edit) const { return edit->repeat_on != 0; }

    /// Default height of the selection band.
    int32_t caret_height(KingdomsSingleEdit* edit) const { return edit->text_size; }

    /// Brush for the selection.
    int32_t selection_color(KingdomsSingleEdit* edit) const { return edit->colour_tail; }

    /// First visible character.
    int32_t first_visible(KingdomsSingleEdit* edit) const { return edit->visible_start; }

    /// End of the visible span, exclusive.
    int32_t last_visible(KingdomsSingleEdit* edit) const { return edit->visible_end; }

    /// Height in pixels before subtracting the line's leading.
    int32_t line_height(int32_t face) const {
        return need(hooks_.line_height, "line_height")(hooks_.context, face);
    }

    /// Checks the first stored character, independently of the visible span.
    bool has_text(KingdomsSingleEdit* edit) const {
        const char* text = resolve<char>(edit->text.characters);
        return text != nullptr && *text != '\0';
    }

    /// Measures a selection endpoint from the first visible character.
    int32_t span_width(const KingdomsSingleEdit* edit, int32_t first, int32_t last) const {
        const auto run = edit_span(edit, first, last);
        return need(hooks_.text_width, "text_width")(hooks_.context, font(*edit), run.c_str());
    }

    /// Paints only the visible bytes.
    void draw_entry(
        KingdomsSingleEdit* edit,
        toolkit_ops::FrameRect r,
        int32_t first,
        int32_t last,
        int32_t style
    ) const {
        const auto run = edit_span(edit, first, last);
        draw_string(font(*edit), r, run.c_str(), style);
    }

    /// Asks the control's own handler to draw the caret.
    void draw_edit_caret(KingdomsSingleEdit* edit) const {
        need(hooks_.draw_edit_caret, "draw_edit_caret")(hooks_.context, reference(edit));
    }

    /// Makes a text handle from bytes in a style.
    [[nodiscard]] int32_t create_text(const char* text, int32_t style) const {
        return need(hooks_.create_text, "create_text")(hooks_.context, text, style);
    }

    /// Releases a text handle.
    void release_text(int32_t text) const {
        need(hooks_.release_text, "release_text")(hooks_.context, text);
    }

    /// Plays a sound handle.
    void play_sound(int32_t sound) const {
        need(hooks_.play_sound, "play_sound")(hooks_.context, sound);
    }

    /// Releases a sound handle.
    void release_sound(int32_t sound) const {
        need(hooks_.release_sound, "release_sound")(hooks_.context, sound);
    }

    /// Sounds the refusal beep.
    void beep() const { need(hooks_.beep, "beep")(hooks_.context); }

    /// Shows a cursor.
    void apply_cursor(int32_t cursor) const {
        need(hooks_.apply_cursor, "apply_cursor")(hooks_.context, cursor);
    }

    /// True while a key is held down.
    [[nodiscard]] bool key_is_down(int32_t key) const {
        return need(hooks_.key_is_down, "key_is_down")(hooks_.context, key);
    }

    // --- The desktop ---------------------------------------------------------

    /// Sets the desktop width and height and ticks its top-level windows.
    /// Requires a desktop bound to this access.
    ///
    /// @param width new desktop width in pixels
    /// @param height new desktop height in pixels
    void gui_set_top_and_width(int32_t width, int32_t height) const;

    /// The desktop's width; 0 with no desktop.
    [[nodiscard]] int32_t desktop_width() const {
        return desktop_word(toolkit_rules::desktop_width_word);
    }

    /// The desktop's height; 0 with no desktop.
    [[nodiscard]] int32_t desktop_height() const {
        return desktop_word(toolkit_rules::desktop_height_word);
    }

    /// The window holding the capture; null when none does.
    [[nodiscard]] KingdomsWindow* captured() const {
        return resolve<KingdomsWindow>(
            static_cast<oa_ref32>(desktop_word(toolkit_rules::desktop_capture_word))
        );
    }

    /// Gives a window the capture.
    template <class R>
    void capture(R* self) const {
        set_desktop_word(
            toolkit_rules::desktop_capture_word, static_cast<int32_t>(reference(self))
        );
    }

    /// Clears the capture.
    void release_capture() const { set_desktop_word(toolkit_rules::desktop_capture_word, 0); }

    /// Returns the window under the pointer, or null with no desktop or hover.
    [[nodiscard]] KingdomsWindow* hover() const {
        return resolve<KingdomsWindow>(
            static_cast<oa_ref32>(desktop_word(toolkit_rules::desktop_hover_word))
        );
    }

    /// Changes the window under the pointer without sending pointer messages.
    void set_hover(KingdomsWindow* window) const {
        set_desktop_word(
            toolkit_rules::desktop_hover_word, static_cast<int32_t>(reference(window))
        );
    }

    /// Moves the keyboard focus through the desktop's focus change.
    template <class R>
    void desktop_focus(R* window) const {
        KingdomsUiBlock* desk = resolve<KingdomsUiBlock>(desktop_);
        if (desk != nullptr) {
            boneyards::ops::desktop_set_focus(
                desk, reinterpret_cast<KingdomsWindow*>(window), codes(), *this
            );
        }
    }

    /// Clears the keyboard focus.
    void desktop_focus(std::nullptr_t) const {
        desktop_focus(static_cast<KingdomsWindow*>(nullptr));
    }

    // The desktop record, for the routing bodies.

    /// Windows in the desktop's list, read again on every call.
    [[nodiscard]] int32_t window_count(const KingdomsUiBlock* desk) const noexcept {
        return entry_count(desk->begin, desk->end);
    }

    /// The desktop window at an index of its list.
    [[nodiscard]] KingdomsWindow* window_at(const KingdomsUiBlock* desk, int32_t index) const {
        return resolve<KingdomsWindow>(read_entry(desk->begin, index));
    }

    /// The window that holds the keyboard focus; null for none.
    [[nodiscard]] KingdomsWindow* focus(const KingdomsUiBlock* desk) const {
        return resolve<KingdomsWindow>(
            static_cast<oa_ref32>(desk->leading[toolkit_rules::desktop_focus_word])
        );
    }

    /// Stores the window that holds the keyboard focus.
    void set_focus(KingdomsUiBlock* desk, KingdomsWindow* window) const {
        desk->leading[toolkit_rules::desktop_focus_word] = static_cast<int32_t>(reference(window));
    }

    /// The window that holds the capture; null for none.
    [[nodiscard]] KingdomsWindow* capture(KingdomsUiBlock* desk) const {
        return resolve<KingdomsWindow>(
            static_cast<oa_ref32>(desk->leading[toolkit_rules::desktop_capture_word])
        );
    }

    /// Stores the window that holds the capture.
    void set_capture(KingdomsUiBlock* desk, KingdomsWindow* window) const {
        desk->leading[toolkit_rules::desktop_capture_word] =
            static_cast<int32_t>(reference(window));
    }

    /// The window under the pointer; null for none.
    [[nodiscard]] KingdomsWindow* hover(const KingdomsUiBlock* desk) const {
        return resolve<KingdomsWindow>(
            static_cast<oa_ref32>(desk->leading[toolkit_rules::desktop_hover_word])
        );
    }

    /// Stores the window under the pointer.
    void set_hover(KingdomsUiBlock* desk, KingdomsWindow* window) const {
        desk->leading[toolkit_rules::desktop_hover_word] = static_cast<int32_t>(reference(window));
    }

    /// The Kingdoms desktop notes nothing around a focus change or a pointer message.
    void focus_leaving(KingdomsUiBlock*, KingdomsWindow*, KingdomsWindow*) const noexcept {}

    /// Notes nothing after the focus arrives.
    void focus_arrived(KingdomsUiBlock*, KingdomsWindow*) const noexcept {}

    /// Notes nothing after the focus changes.
    void focus_changed(KingdomsUiBlock*, KingdomsWindow*) const noexcept {}

    /// Notes nothing about a pointer message.
    void note_pointer(KingdomsUiBlock*, const WindowMessage*) const noexcept {}

    /// Any window may take the focus from a click.
    [[nodiscard]] bool click_focus_allowed(const KingdomsWindow*) const noexcept { return true; }

    /// Keys go to the focused window only.
    [[nodiscard]] bool route_key(KingdomsUiBlock* desk, const WindowMessage* message) const {
        return boneyards::ops::desktop_key_to_focus(desk, message, *this);
    }

    // --- A window's own handlers ---------------------------------------------

    /// Sends a message to the window's dispatch slot.
    template <class R>
    [[nodiscard]] bool dispatch(R* self, const WindowMessage* message) const {
        return need(hooks_.dispatch, "dispatch")(hooks_.context, reference(self), message);
    }

    /// Asks the window's focus slot for the window that takes the focus.
    template <class R>
    [[nodiscard]] R* focus_target(R* self, R* from, bool backwards) const {
        return resolve<R>(need(hooks_.focus_target, "focus_target")(
            hooks_.context, reference(self), reference(from), backwards
        ));
    }

    /// Asks the window's hit slot whether a point lies in it.
    template <class R>
    [[nodiscard]] bool contains(R* self, int32_t x, int32_t y) const {
        return need(hooks_.contains, "contains")(hooks_.context, reference(self), x, y);
    }

    /// Asks the window's deepest-hit slot for the window under a point.
    template <class R>
    [[nodiscard]] R* hit_test(R* self, int32_t x, int32_t y) const {
        return resolve<R>(need(hooks_.hit_test, "hit_test")(hooks_.context, reference(self), x, y));
    }

    /// Asks the window's child-at slot for the window under a point.
    template <class R>
    [[nodiscard]] R* child_hit(R* self, int32_t x, int32_t y) const {
        return resolve<R>(
            need(hooks_.child_hit, "child_hit")(hooks_.context, reference(self), x, y)
        );
    }

    /// Tells the window the pointer entered it.
    template <class R>
    void mouse_enter(R* self) const {
        need(hooks_.mouse_enter, "mouse_enter")(hooks_.context, reference(self));
    }

    /// Tells the window the pointer left it.
    template <class R>
    void mouse_leave(R* self) const {
        need(hooks_.mouse_leave, "mouse_leave")(hooks_.context, reference(self));
    }

    /// Pulses one window in the desktop walk.
    template <class R>
    void pulse(R* self) const {
        need(hooks_.pulse, "pulse")(hooks_.context, reference(self));
    }

    /// Pulses the window and its children.
    template <class R>
    void pulse_tree(R* self) const {
        need(hooks_.pulse_tree, "pulse_tree")(hooks_.context, reference(self));
    }

    /// Runs the window's tick slot.
    template <class R>
    void tick(R* self) const {
        need(hooks_.tick, "tick")(hooks_.context, reference(self));
    }

    /// Runs the window's closing handler while its children are still present.
    void on_destroy(KingdomsWindow* self) const {
        need(hooks_.on_destroy, "on_destroy")(hooks_.context, reference(self));
    }

    /// Calls a detached child's delete handler with the storage release flag.
    void destroy_slot(KingdomsWindow* self) const {
        need(hooks_.delete_window, "delete_window")(
            hooks_.context, reference(self), toolkit_rules::release_window_storage
        );
    }

    /// Tears the window down and frees it.
    template <class R>
    void destroy_window(R* self) const {
        need(hooks_.destroy_window, "destroy_window")(hooks_.context, reference(self));
    }

    /// Asks the window to lay itself out again.
    template <class R>
    void refresh(R* self) const {
        need(hooks_.refresh, "refresh")(hooks_.context, reference(self));
    }

    /// Asks the window's class test about a class name.
    template <class R>
    [[nodiscard]] bool is_class(R* self, const char* name) const {
        return need(hooks_.is_class, "is_class")(hooks_.context, reference(self), name);
    }

    /// Runs the window's draw handler.
    template <class R>
    [[nodiscard]] bool draw(R* self) const {
        return slot(self, codes().draw, nullptr);
    }

    /// Runs the window's handler for message 2.
    template <class R>
    [[nodiscard]] bool on_reserved_2(R* self) const {
        return slot(self, codes().reserved_2, nullptr);
    }

    /// Runs the window's handler for message 3.
    template <class R>
    [[nodiscard]] bool on_reserved_3(R* self) const {
        return slot(self, codes().reserved_3, nullptr);
    }

    /// Runs the window's focus-gained handler.
    template <class R>
    [[nodiscard]] bool focus_gained(R* self) const {
        return slot(self, codes().focus_gained, nullptr);
    }

    /// Runs the window's focus-lost handler.
    template <class R>
    [[nodiscard]] bool focus_lost(R* self) const {
        return slot(self, codes().focus_lost, nullptr);
    }

    /// Runs the window's key-press handler.
    template <class R>
    [[nodiscard]] bool key_down(R* self, const WindowMessage* m) const {
        return slot(self, codes().key_down, m);
    }

    /// Runs the window's key-release handler.
    template <class R>
    [[nodiscard]] bool key_up(R* self, const WindowMessage* m) const {
        return slot(self, codes().key_up, m);
    }

    /// Runs the window's pointer-move handler.
    template <class R>
    [[nodiscard]] bool mouse_move(R* self, const WindowMessage* m) const {
        return slot(self, codes().mouse_move, m);
    }

    /// Runs the window's left-press handler.
    template <class R>
    [[nodiscard]] bool left_down(R* self, const WindowMessage* m) const {
        return slot(self, codes().left_down, m);
    }

    /// Runs the window's left-release handler.
    template <class R>
    [[nodiscard]] bool left_up(R* self, const WindowMessage* m) const {
        return slot(self, codes().left_up, m);
    }

    /// Runs the window's left double-click handler.
    template <class R>
    [[nodiscard]] bool left_double(R* self, const WindowMessage* m) const {
        return slot(self, codes().left_double, m);
    }

    /// Runs the window's right-press handler.
    template <class R>
    [[nodiscard]] bool right_down(R* self, const WindowMessage* m) const {
        return slot(self, codes().right_down, m);
    }

    /// Runs the window's right-release handler.
    template <class R>
    [[nodiscard]] bool right_up(R* self, const WindowMessage* m) const {
        return slot(self, codes().right_up, m);
    }

    /// Runs the window's right double-click handler.
    template <class R>
    [[nodiscard]] bool right_double(R* self, const WindowMessage* m) const {
        return slot(self, codes().right_double, m);
    }

    /// Runs the window's middle-press handler.
    template <class R>
    [[nodiscard]] bool middle_down(R* self, const WindowMessage* m) const {
        return slot(self, codes().middle_down, m);
    }

    /// Runs the window's middle-release handler.
    template <class R>
    [[nodiscard]] bool middle_up(R* self, const WindowMessage* m) const {
        return slot(self, codes().middle_up, m);
    }

    /// Runs the window's middle double-click handler.
    template <class R>
    [[nodiscard]] bool middle_double(R* self, const WindowMessage* m) const {
        return slot(self, codes().middle_double, m);
    }

    /// Runs the window's wheel handler.
    template <class R>
    [[nodiscard]] bool wheel(R* self, const WindowMessage* m) const {
        return slot(self, codes().wheel, m);
    }

    /// Activates a button: its sound and its parent's notice, in `activate_order`.
    template <class R>
    void activate(R* self) const {
        boneyards::ops::button_activate(
            self,
            toolkit_rules::activate_sound_state,
            toolkit_rules::activated_code,
            activate_order,
            *this
        );
    }

    /// Delivers an event from `source` to the parent's notify slot.
    template <class R>
    void
    deliver_notify(R* parent, R* source, int32_t code, int32_t value, const WindowMessage*) const {
        const WindowNotify note{code, reference(source), value};
        need(hooks_.notify, "notify")(hooks_.context, reference(parent), &note);
    }

    /// Passes an event on to a window's notify slot.
    template <class R>
    void on_notify(R* self, const WindowNotify* note) const {
        need(hooks_.notify, "notify")(hooks_.context, reference(self), note);
    }

    // --- Messages ------------------------------------------------------------

    /// The message's code.
    [[nodiscard]] int32_t message_code(const WindowMessage* m) const noexcept { return m->code; }

    /// The message's key.
    [[nodiscard]] int32_t message_key(const WindowMessage* m) const noexcept { return m->key; }

    /// The message's pointer x.
    [[nodiscard]] int32_t message_x(const WindowMessage* m) const noexcept { return m->x; }

    /// The message's pointer y.
    [[nodiscard]] int32_t message_y(const WindowMessage* m) const noexcept { return m->y; }

    /// The message's button bits.
    [[nodiscard]] uint32_t message_buttons(const WindowMessage* m) const noexcept {
        return m->buttons;
    }

    /// A message holding only a code.
    [[nodiscard]] WindowMessage blank_message(int32_t code) const noexcept {
        WindowMessage message{};
        message.code = code;
        return message;
    }

    /// The message an event to a parent carries: none.
    [[nodiscard]] const WindowMessage* null_message() const noexcept { return nullptr; }

    /// The event's code.
    [[nodiscard]] int32_t notify_code(const WindowNotify* note) const noexcept {
        return note->code;
    }

    /// The window that sent the event; null for none.
    [[nodiscard]] KingdomsWindow* notify_source(const WindowNotify* note) const {
        return resolve<KingdomsWindow>(note->source);
    }

  private:

    /// Looks up the owner's handlers for one layer of a control.
    [[nodiscard]] oa_ref32 control_table(KingdomsWindow* w, ControlTable kind) const {
        return need(hooks_.control_table, "control_table")(hooks_.context, reference(w), kind)
            .table;
    }

    /// Installs the handlers for one layer of the control.
    void install_control(KingdomsWindow* w, ControlTable kind) const {
        w->calls = control_table(w, kind);
    }

    /// Push buttons and radio buttons start on the same face.
    KingdomsWindow* construct_button(KingdomsWindow* self, ControlTable kind) const {
        return boneyards::ops::button_create(
            self,
            [this](KingdomsWindow* w) { gadget_create(w); },
            [this, kind](KingdomsWindow* w) { install_control(w, kind); },
            [this](KingdomsWindow* w, int32_t n) {
                boneyards::ops::window_set_state_count(w, n, *this);
            },
            [this](KingdomsWindow* w, int32_t i) { boneyards::ops::window_set_state(w, i, *this); }
        );
    }

    /// Binds the window's text store to the caption operations.
    auto state_text_writer() const {
        return [this](KingdomsWindow* w, int32_t state, const char* text, int32_t style) {
            boneyards::ops::window_set_state_text(w, state, text, style, *this);
        };
    }

  public:

    // --- Standard controls --------------------------------------------------

    /// Builds the plain window and installs the gadget handlers.
    KingdomsGadget* gadget_create(KingdomsGadget* self) const {
        return boneyards::ops::gadget_create(
            self,
            [this](KingdomsWindow* w) {
                need(hooks_.construct_window, "construct_window")(hooks_.context, reference(w));
            },
            [this](KingdomsWindow* w) { install_control(w, ControlTable::gadget); }
        );
    }

    /// Builds a label that cannot take the focus.
    KingdomsStatic* static_create(KingdomsStatic* self) const {
        return boneyards::ops::static_create(
            self,
            [this](KingdomsWindow* w) { gadget_create(w); },
            [this](KingdomsWindow* w) { install_control(w, ControlTable::label); },
            [](KingdomsWindow* w, uint8_t value) { w->hittable = value; }
        );
    }

    /// Builds a resting push button.
    KingdomsButton* button_create(KingdomsButton* self) const {
        return construct_button(self, ControlTable::button);
    }

    /// Builds an unselected radio button.
    KingdomsRadioButton* radio_button_create(KingdomsRadioButton* self) const {
        return construct_button(self, ControlTable::radio);
    }

    /// Builds the check box rows before setting the caption inset.
    KingdomsCheckBox* check_box_create(KingdomsCheckBox* self) const {
        boneyards::ops::check_box_create(
            &self->window,
            [this](KingdomsWindow* w) { gadget_create(w); },
            [this](KingdomsWindow* w) { install_control(w, ControlTable::check_box); },
            [this](KingdomsWindow* w, int32_t n) {
                boneyards::ops::window_set_state_count(w, n, *this);
            },
            [this](KingdomsWindow* w, int32_t i) { boneyards::ops::window_set_state(w, i, *this); },
            [self](KingdomsWindow*, int32_t inset) { self->caption_inset = inset; }
        );
        return self;
    }

    /// Gives both label faces the same caption.
    void static_set_caption(KingdomsStatic* self, const char* text, int32_t style) const {
        boneyards::ops::static_set_caption(self, text, style, state_text_writer());
    }

    /// Updates the raised and pressed faces of a button.
    void button_set_caption(KingdomsButton* self, const char* text, int32_t style) const {
        boneyards::ops::button_set_caption(self, text, style, state_text_writer());
    }

    /// Updates all five check box faces.
    void check_box_set_caption(KingdomsCheckBox* self, const char* text, int32_t style) const {
        boneyards::ops::check_box_set_caption(&self->window, text, style, state_text_writer());
    }

    // --- Sliders and lists ---------------------------------------------------

    /// Range and notification conventions of the scroll controls.
    static constexpr auto scroll_rules = toolkit_rules::scroll;

    /// The slider whose first member is this window.
    KingdomsSlider* as_slider(KingdomsWindow* w) const {
        return reinterpret_cast<KingdomsSlider*>(w);
    }

    /// The inclusive maximum.
    int32_t slider_range(const KingdomsSlider* self) const { return self->maximum; }

    /// The pointer message carried by a thumb drag.
    const WindowMessage* drag_message(const WindowNotify* n) const {
        return resolve<WindowMessage>(static_cast<oa_ref32>(n->value));
    }

    /// Asks the track's own pressed handler.
    bool track_pressed(KingdomsWindow* w) const {
        return need(hooks_.track_pressed, "track_pressed")(hooks_.context, reference(w));
    }

    /// The press's horizontal coordinate.
    int32_t press_x(KingdomsSlider* s) const { return s->track_start; }

    /// The press's vertical coordinate.
    int32_t press_y(KingdomsSlider* s) const { return s->track_end; }

    /// Records the press in screen coordinates.
    void set_press(KingdomsSlider* s, int32_t x, int32_t y) const {
        s->track_start = x;
        s->track_end = y;
    }

    /// Pulses since the press.
    int32_t repeat_count(KingdomsSlider* s) const { return s->repeat_count; }

    /// Pulses to wait before repeating.
    int32_t repeat_delay(KingdomsSlider* s) const { return s->repeat_delay; }

    /// Stores the repeat counter.
    void set_repeat_count(KingdomsSlider* s, int32_t count) const { s->repeat_count = count; }

    /// Applies the list range, including the intermediate thumb movement.
    void set_list_range(KingdomsSlider* s, int32_t maximum) const {
        SliderListHooks range{};
        range.context = const_cast<ToolkitAccess*>(this);
        range.bind_slider_thumb = [](void* context, KingdomsSlider& bar, int32_t index) {
            toolkit_ops::slider_set_index(&bar, index, *static_cast<const ToolkitAccess*>(context));
        };
        gui_set_slider_range(*s, maximum, range);
    }

    /// Builds the gadget and clears every list field in the supplied storage.
    void init_list(KingdomsListBox* list, const CallTable* table) const {
        gadget_create(&list->window);
        list->item_count = 0;
        list->first_visible = 0;
        list->selection = 0;
        list->last_visible = 0;
        list->rows_at_bottom = 0;
        list->hide_selection = 0;
        list->hide_slider_only = 0;
        list->window.calls = table->table;
    }

    /// Restores the list's handler table before releasing its brushes.
    void prepare_list_release(KingdomsListBox* list) const {
        list->window.calls =
            need(hooks_.list_table, "list_table")(hooks_.context, reference(list)).table;
    }

    /// Releases the gadget in place. The owner keeps the storage.
    void release_list(KingdomsListBox* list) const {
        need(hooks_.release_gadget, "release_gadget")(hooks_.context, reference(list));
    }

    /// Stores the ordinary selection brush.
    void set_highlight(KingdomsListBox* list, int32_t id) const { list->selected_brush = id; }

    /// Stores the focused selection brush.
    void set_focused_highlight(KingdomsListBox* list, int32_t id) const { list->row_brush = id; }

    /// The number of rows retained.
    int32_t list_limit(KingdomsListBox* list) const { return list->item_limit; }

    /// Sets the number of rows retained.
    void set_list_limit(KingdomsListBox* list, int32_t v) const { list->item_limit = v; }

    /// Stores the number of items.
    void set_list_count(KingdomsListBox* list, int32_t v) const { list->item_count = v; }

    /// Stores the first visible row.
    void set_list_top(KingdomsListBox* list, int32_t v) const { list->first_visible = v; }

    /// Stores the last visible row.
    void set_list_last(KingdomsListBox* list, int32_t v) const { list->last_visible = v; }

    /// Stores the selection.
    void set_list_selected(KingdomsListBox* list, int32_t v) const { list->selection = v; }

    /// Asks the list's selection handler to choose the row.
    void list_select(KingdomsListBox* list, int32_t index) const {
        need(hooks_.list_select, "list_select")(hooks_.context, reference(list), index);
    }

    /// Bottom alignment leaves the selection available.
    bool can_select(KingdomsListBox*) const { return true; }

    /// True when rows sit against the bottom edge.
    bool bottom_align(KingdomsListBox* list) const { return list->rows_at_bottom != 0; }

    /// True when a list that fits hides its slider.
    bool hide_slider(KingdomsListBox* list) const { return list->hide_slider_only != 0; }

    /// Positions the row and its children.
    void move_item(KingdomsWindow* row, int32_t x, int32_t y) const {
        toolkit_ops::window_move_to(row, x, y, toolkit_rules::desktop_margin, *this);
    }

    /// Appends the row after all the existing children.
    void attach_item(KingdomsWindow* row, KingdomsWindow* parent, int32_t) const {
        toolkit_ops::window_set_parent(row, parent, toolkit_rules::append_child, *this);
    }

    /// Number of windows the desktop vector currently holds space for.
    int32_t window_capacity(KingdomsUiBlock* desk) const {
        return entry_count(desk->begin, desk->cap);
    }

    /// Moves the desktop's references to a block of the requested capacity.
    void grow_windows(KingdomsUiBlock* desk, int32_t capacity) const {
        const int32_t count = window_count(desk);
        const oa_ref32 block = allocate_entries(capacity);
        for (int32_t i = 0; i < window_count(desk); ++i)
            write_entry(block, i, read_entry(desk->begin, i));
        release_block(desk->begin);
        desk->begin = block;
        desk->end = entry_position(block, count);
        desk->cap = entry_position(block, capacity);
    }

    /// Inserts a window in the desktop's reserved space.
    void insert_window(KingdomsUiBlock* desk, int32_t position, KingdomsWindow* w) const {
        const auto slots =
            insert_entry({desk->begin, desk->end, desk->cap}, position, reference(w));
        desk->end = slots.end;
    }

    /// Builds the gadget part, stores the call table, and clears the track and
    /// the repeat count as the slider's constructor does. The shared
    /// constructor stores the range, index, page step and delay after this.
    void init_window(KingdomsSlider* self, const CallTable* table) const {
        need(hooks_.construct_window, "construct_window")(hooks_.context, reference(self));
        self->window.calls = table == nullptr ? 0 : table->table;
        self->track_start = 0;
        self->track_end = 0;
        self->repeat_count = 0;
    }

    /// Stores the slider's range.
    void set_range(KingdomsSlider& self, int32_t value) const noexcept { self.maximum = value; }

    /// Stores the slider's value.
    void set_index(KingdomsSlider& self, int32_t value) const noexcept { self.value = value; }

    /// Stores the slider's page step.
    void set_page_step(KingdomsSlider& self, int32_t value) const noexcept { self.step = value; }

    /// Stores the slider's repeat delay.
    void set_repeat_delay(KingdomsSlider& self, int32_t value) const noexcept {
        self.repeat_delay = value;
    }

    /// The slider's value.
    [[nodiscard]] int32_t slider_index(KingdomsSlider* self) const noexcept { return self->value; }

    /// The slider's page step.
    [[nodiscard]] int32_t page_step(KingdomsSlider* self) const noexcept { return self->step; }

    /// Moves the slider through its set-value routine.
    void set_slider_value(KingdomsSlider* self, int32_t value) const {
        need(hooks_.slider_set_value, "slider_set_value")(hooks_.context, reference(self), value);
    }

    /// Nonzero when the list's rows sit on its bottom edge.
    [[nodiscard]] int32_t log_mode(KingdomsListBox* self) const noexcept {
        return self->rows_at_bottom;
    }

    /// The list's first visible row.
    [[nodiscard]] int32_t list_top(KingdomsListBox* self) const noexcept {
        return self->first_visible;
    }

    /// The list's selected row.
    [[nodiscard]] int32_t list_selected(KingdomsListBox* self) const noexcept {
        return self->selection;
    }

    /// The list's row count.
    [[nodiscard]] int32_t list_count(KingdomsListBox* self) const noexcept {
        return self->item_count;
    }

    /// The list's last visible row.
    [[nodiscard]] int32_t list_last(KingdomsListBox* self) const noexcept {
        return self->last_visible;
    }

    /// The rows the list keeps.
    [[nodiscard]] int32_t list_page(KingdomsListBox* self) const noexcept {
        return self->item_limit;
    }

    // --- The single-line edit -------------------------------------------------

    /// Installs the edit's handlers for construction or teardown.
    void install_edit(KingdomsSingleEdit* edit) const {
        install_control(&edit->window, ControlTable::single_edit);
    }

    /// Builds the gadget and starts an empty byte string with the owner's mark.
    void init_edit(KingdomsSingleEdit* edit, int32_t padding, int32_t period) const {
        gadget_create(&edit->window);
        constexpr int mark_shift = 24;
        edit->text.lead = static_cast<uint8_t>(reference(edit) >> mark_shift);
        edit->text.characters = 0;
        edit->text.length = 0;
        edit->text.capacity = 0;
        edit->text_length = 0;
        edit->text_size = -1;
        edit->repeat_counter = 0;
        edit->inset = padding;
        edit->length_limit = 0;
        edit->repeat_period = period;
        edit->repeat_gated = 1;
        edit->repeat_on = 1;
        edit->notifies_typing = 0;
        edit->scrolls = 0;
        edit->visible_start = 0;
        edit->visible_end = 0;
        install_edit(edit);
    }

    /// Sets up the state rows before selecting the initial face.
    void edit_states(KingdomsSingleEdit* edit, int32_t count, int32_t state) const {
        toolkit_ops::window_set_state_count(&edit->window, count, *this);
        toolkit_ops::window_set_state(&edit->window, state, *this);
    }

    /// The window that owns the edit's background brush.
    [[nodiscard]] KingdomsWindow* as_window(KingdomsSingleEdit* edit) const noexcept {
        return &edit->window;
    }

    /// Drops the edit's share of its text before releasing the window.
    void release_edit_text(KingdomsSingleEdit* edit) const {
        release_counted(
            edit->text,
            [this](oa_ref32 block) { return resolve<uint8_t>(block); },
            [this](oa_ref32 block) { release_block(block); }
        );
    }

    /// Releases the gadget in place, leaving the record to its owner.
    void release_edit_base(KingdomsSingleEdit* edit) const {
        auto* window = &edit->window;
        install_control(window, ControlTable::gadget);
        const auto window_calls = control_table(window, ControlTable::window);
        const auto object_calls = control_table(window, ControlTable::object);
        Window::destroy(*window, window_calls, object_calls, {store_, hooks_, desktop_});
    }

    /// The length used for cursor movement.
    int32_t text_length(KingdomsSingleEdit* edit) const { return edit->text_length; }

    /// Word movement takes private access even when looking up the terminator.
    int32_t char_at(KingdomsSingleEdit* edit, int32_t at) const {
        auto& text = edit->text;
        if (!text.characters || static_cast<uint32_t>(at) > text.length) {
            return 0;
        }
        auto* prefix = resolve<uint8_t>(text.characters - 1u);
        if (*prefix != 0 && *prefix != toolkit_rules::private_string) {
            const uint32_t length = text.length;
            if (!length) {
                release_edit_text(edit);
                return 0;
            }
            constexpr uint32_t overhead = 2; // Share byte and terminator.
            const uint32_t capacity = length | toolkit_rules::string_capacity_mask;
            if (capacity > INT32_MAX - overhead) {
                not_implemented("single edit text length");
            }
            const auto block = need(store_.allocate, "ToolkitStore::allocate")(
                store_.context, capacity + overhead
            );
            if (!block) {
                not_implemented("single edit text storage");
            }
            prefix = resolve<uint8_t>(block);
            std::memcpy(prefix + 1, resolve<uint8_t>(text.characters), length);
            prefix[length + 1] = 0;
            release_edit_text(edit);
            text.characters = block + 1u;
            text.length = length;
            text.capacity = capacity;
        }
        *prefix = toolkit_rules::private_string;
        return prefix[at + 1u];
    }

    /// Adjusts the span only on scrolling edits.
    void adjust_view(KingdomsSingleEdit* edit) const {
        if (edit->scrolls) {
            need(hooks_.edit_adjust_view, "edit_adjust_view")(hooks_.context, reference(edit));
        }
    }

    /// The caret brush.
    int32_t caret_color(KingdomsSingleEdit* edit) const { return edit->colour; }

    /// Stores a new caret brush.
    void set_caret_color(KingdomsSingleEdit* edit, int32_t color) const { edit->colour = color; }

    /// Stores a new highlight brush.
    void set_selection_color(KingdomsSingleEdit* edit, int32_t color) const {
        edit->colour_tail = color;
    }

    /// The single edit holds no composition; its rules never ask.
    [[nodiscard]] bool is_composing(KingdomsSingleEdit*) const noexcept { return false; }

    /// True for a key an edit box types: 0x20 through 0x100. A single-line
    /// edit types one key fewer: use ToolkitSingleEditAccess for its keys.
    [[nodiscard]] bool character_taken(int32_t key) const noexcept {
        return key >= toolkit_rules::first_typed_key && key <= toolkit_rules::last_typed_key;
    }

    /// True when the edit has a selection.
    [[nodiscard]] bool selected(KingdomsSingleEdit* self) const noexcept {
        return self->selection_start != self->selection_end;
    }

    /// True when a typed key runs the edit's change slot.
    [[nodiscard]] bool wants_change(KingdomsSingleEdit* self) const noexcept {
        return self->notifies_typing != 0;
    }

    /// Erases the edit's selection.
    void erase_selection(KingdomsSingleEdit* self) const {
        need(hooks_.edit_erase_selection, "edit_erase_selection")(hooks_.context, reference(self));
    }

    /// Inserts a typed key at the edit's caret.
    void insert_char(KingdomsSingleEdit* self, int32_t key) const {
        need(hooks_.edit_insert_character, "edit_insert_character")(
            hooks_.context, reference(self), key
        );
    }

    /// Runs the edit's change slot.
    void notify_changed(KingdomsSingleEdit* self) const {
        need(hooks_.edit_changed, "edit_changed")(hooks_.context, reference(self));
    }

    /// Erases a character after or before the caret.
    void erase_char(KingdomsSingleEdit* self, bool forward) const {
        need(hooks_.edit_erase_character, "edit_erase_character")(
            hooks_.context, reference(self), forward
        );
    }

    /// Moves the caret to the end.
    void move_end(KingdomsSingleEdit* self, bool extend) const {
        move(hooks_.edit_move_end, "edit_move_end", self, extend);
    }

    /// Moves the caret to the start.
    void move_home(KingdomsSingleEdit* self, bool extend) const {
        move(hooks_.edit_move_home, "edit_move_home", self, extend);
    }

    /// Moves the caret one character left.
    void move_left(KingdomsSingleEdit* self, bool extend) const {
        move(hooks_.edit_move_left, "edit_move_left", self, extend);
    }

    /// Moves the caret one character right.
    void move_right(KingdomsSingleEdit* self, bool extend) const {
        move(hooks_.edit_move_right, "edit_move_right", self, extend);
    }

    /// Moves the caret one word left.
    void move_word_left(KingdomsSingleEdit* self, bool extend) const {
        move(hooks_.edit_move_word_left, "edit_move_word_left", self, extend);
    }

    /// Moves the caret one word right.
    void move_word_right(KingdomsSingleEdit* self, bool extend) const {
        move(hooks_.edit_move_word_right, "edit_move_word_right", self, extend);
    }

    // --- The edit box ----------------------------------------------------------

    /// Even a full box asks for both widths before sounding the bell.
    static constexpr auto measure_order = toolkit_ops::MeasureOrder::before_limit;
    static constexpr int32_t character_limit = toolkit_rules::edit_box_text_bytes;
    static constexpr int32_t storage_bytes = character_limit + 1;

    /// Stores one byte even when the key is outside the typing range.
    int32_t encode(int32_t key, char* bytes) const {
        bytes[0] = static_cast<char>(key);
        return 1;
    }

    /// The stored count includes any embedded zero bytes.
    int32_t byte_length(KingdomsEditBox* box) const { return box->limit_index; }

    /// Each character occupies one byte.
    int32_t character_bytes(KingdomsEditBox*, int32_t) const { return 1; }

    /// Character positions are byte positions.
    int32_t byte_offset(KingdomsEditBox*, int32_t index) const { return index; }

    /// Makes room for the terminator when typing fills the last byte of the initial block.
    char* writable_text(KingdomsEditBox* box, int32_t bytes) const {
        if (bytes == character_limit) {
            const auto grown =
                need(store_.allocate, "ToolkitStore::allocate")(store_.context, storage_bytes);
            if (!grown) {
                not_implemented("edit box text storage");
            }
            std::memcpy(resolve<char>(grown), box_text(box), character_limit);
            release_block(box->text);
            box->text = grown;
        }
        return box_text(box);
    }

    /// Measures the text before asking for the key width.
    int32_t insert_width(KingdomsEditBox* box, int32_t key, const char*, int32_t) const {
        const auto width = static_cast<uint32_t>(shown_width(box));
        const int32_t added =
            need(hooks_.box_key_width, "box_key_width")(hooks_.context, box->window.font_id, key);
        return static_cast<int32_t>(width + static_cast<uint32_t>(added));
    }

    /// Measures a sample in the current font.
    int32_t text_height(KingdomsEditBox* box, const char* text) const {
        return need(hooks_.box_text_height, "box_text_height")(
            hooks_.context, box->window.font_id, text
        );
    }

    /// Stores the measured caret height.
    void set_caret_height(KingdomsEditBox* box, int32_t height) const {
        box->pixel_measure = height;
    }

    /// An edit box holds no composition.
    [[nodiscard]] bool is_composing(KingdomsEditBox*) const noexcept { return false; }

    /// An edit box keeps no composition.
    void set_composition(KingdomsEditBox*, const char*) const noexcept {}

    /// An edit box counts bytes, with no bound: its length and caret are the text's.
    [[nodiscard]] boneyards::ops::TextMeasure
    measure_text(const char* text, int32_t, int32_t) const noexcept {
        const auto length = static_cast<int32_t>(std::strlen(text));
        return {length, length};
    }

    /// Copies the text into the box's buffer as the C library's bounded copy
    /// does: at most the buffer's bytes, the rest filled with zero bytes.
    void copy_text(KingdomsEditBox* self, const char* text, int32_t) const {
        char* buffer = box_text(self);
        constexpr auto capacity = static_cast<std::size_t>(toolkit_rules::edit_box_text_bytes);
        const std::size_t length = ::strnlen(text, capacity);
        std::memcpy(buffer, text, length);
        std::memset(buffer + length, 0, capacity - length);
    }

    /// An empty text clears the first byte; any other ends the buffer.
    void terminate_text(KingdomsEditBox* self, int32_t bytes) const {
        box_text(self)[bytes == 0 ? 0 : toolkit_rules::edit_box_text_limit] = '\0';
    }

    /// Stores the box's text length.
    void set_text_length(KingdomsEditBox* self, int32_t chars) const noexcept {
        self->limit_index = chars;
    }

    /// Stores the box's caret.
    void set_caret(KingdomsEditBox* self, int32_t caret) const noexcept {
        self->moving_index = caret;
    }

    /// The box's caret.
    [[nodiscard]] int32_t caret(KingdomsEditBox* self) const noexcept { return self->moving_index; }

    /// The box's text length.
    [[nodiscard]] int32_t text_length(KingdomsEditBox* self) const noexcept {
        return self->limit_index;
    }

    /// The box's width less its inset on both sides.
    [[nodiscard]] int32_t usable_width(KingdomsEditBox* self) const noexcept {
        return static_cast<int32_t>(
            static_cast<uint32_t>(self->window.width) - 2u * static_cast<uint32_t>(self->inset)
        );
    }

    /// The width of the box's text in its font.
    [[nodiscard]] int32_t shown_width(KingdomsEditBox* self) const {
        return need(hooks_.text_width, "text_width")(
            hooks_.context, self->window.font_id, box_text(self)
        );
    }

    /// Deletes a character after or before the box's caret.
    void delete_char(KingdomsEditBox* self, bool forward) const {
        need(hooks_.box_delete_character, "box_delete_character")(
            hooks_.context, reference(self), forward
        );
    }

    /// Inserts a typed key at the box's caret.
    void insert_key(KingdomsEditBox* self, int32_t key) const {
        need(hooks_.box_insert_key, "box_insert_key")(hooks_.context, reference(self), key);
    }

    // --- Frames ------------------------------------------------------------

    /// Nonzero when the frame is minimised.
    [[nodiscard]] uint8_t minimized(KingdomsIWnd* self) const noexcept {
        return self->window.filled;
    }

    /// Stores whether the frame is minimised.
    void set_minimized(KingdomsIWnd* self, uint8_t value) const noexcept {
        self->window.filled = value;
    }

    /// Nonzero while the frame is dragged.
    [[nodiscard]] uint8_t dragging(KingdomsIWnd* self) const noexcept { return self->dragging; }

    /// Stores whether the frame is dragged.
    void set_dragging(KingdomsIWnd* self, uint8_t value) const noexcept { self->dragging = value; }

    /// The pointer x the drag last saw.
    [[nodiscard]] int32_t drag_x(KingdomsIWnd* self) const noexcept { return self->anchor_x; }

    /// The pointer y the drag last saw.
    [[nodiscard]] int32_t drag_y(KingdomsIWnd* self) const noexcept { return self->anchor_y; }

    /// Stores the pointer point the drag last saw.
    void set_drag_point(KingdomsIWnd* self, int32_t x, int32_t y) const noexcept {
        self->anchor_x = x;
        self->anchor_y = y;
    }

    /// The open rectangle is the first four stored words, the icon the last four.
    [[nodiscard]] boneyards::ops::FrameRect restore_rect(KingdomsIWnd* self) const noexcept {
        return stored_rect(self, 0);
    }

    /// Stores the open rectangle.
    void set_restore_rect(KingdomsIWnd* self, boneyards::ops::FrameRect rect) const noexcept {
        store_rect(self, 0, rect);
    }

    /// The rectangle the frame takes when minimised.
    [[nodiscard]] boneyards::ops::FrameRect icon_rect(KingdomsIWnd* self) const noexcept {
        return stored_rect(self, 4);
    }

    /// Stores the icon rectangle.
    void set_icon_rect(KingdomsIWnd* self, boneyards::ops::FrameRect rect) const noexcept {
        store_rect(self, 4, rect);
    }

    /// Runs the frame's default key handler.
    [[nodiscard]] bool default_key_down(KingdomsIWnd* self, const WindowMessage* message) const {
        return need(hooks_.default_key_down, "default_key_down")(
            hooks_.context, reference(self), message
        );
    }

    // --- Page controls ---------------------------------------------------------

    /// Entries of the control's page vector, read again on every call.
    [[nodiscard]] int32_t page_count(const KingdomsPageControl* control) const noexcept {
        return entry_count(control->pages_begin, control->pages_end);
    }

    /// The tab of an entry; null for an empty entry.
    [[nodiscard]] KingdomsWindow*
    page_tab(const KingdomsPageControl* control, int32_t index) const {
        return resolve<KingdomsWindow>(pair_word(control, index, 1));
    }

    /// The page of an entry; null for an empty entry.
    [[nodiscard]] KingdomsWindow* page_at(const KingdomsPageControl* control, int32_t index) const {
        return resolve<KingdomsWindow>(pair_word(control, index, 0));
    }

    /// The page the control shows; null for none.
    [[nodiscard]] KingdomsWindow* current_page(const KingdomsPageControl* control) const {
        return resolve<KingdomsWindow>(control->current_page);
    }

    /// Stores the page the control shows.
    void set_current_page(KingdomsPageControl* control, KingdomsWindow* page) const {
        control->current_page = reference(page);
    }

    /// The control's window.
    [[nodiscard]] KingdomsWindow* as_window(KingdomsPageControl* control) const noexcept {
        return &control->window;
    }

    /// Which order an activated button plays its sound and tells its parent:
    /// toolkit_rules::button_activate_order, or stage_activate_order for a stage button.
    boneyards::ops::ActivateOrder activate_order = toolkit_rules::button_activate_order;

    /// Calls a hook, ending the program with its name when it is unset.
    template <class F>
    [[nodiscard]] static F need(F function, std::string_view name) {
        if (function == nullptr) {
            not_implemented(name);
        }
        return function;
    }

  private:

    /// A vector's begin, end and capacity, as byte positions.
    struct VectorSlots {
        oa_ref32 begin{};
        oa_ref32 end{};
        oa_ref32 cap{};
    };

    /// Calls one of the edit's caret moves.
    void move(
        void (*function)(void*, oa_ref32, bool),
        std::string_view name,
        KingdomsSingleEdit* self,
        bool extend
    ) const {
        need(function, name)(hooks_.context, reference(self), extend);
    }

    /// Runs the window's handler for a message code.
    template <class R>
    [[nodiscard]] bool slot(R* self, int32_t code, const WindowMessage* message) const {
        return need(hooks_.handle, "handle")(hooks_.context, reference(self), code, message);
    }

    /// Entries between two byte positions four bytes apart; a zero begin counts none.
    [[nodiscard]] static int32_t entry_count(oa_ref32 begin, oa_ref32 end) noexcept {
        if (begin == 0) {
            return 0;
        }
        return static_cast<int32_t>((end - begin) / static_cast<oa_ref32>(sizeof(oa_ref32)));
    }

    /// Reads one four-byte entry of a vector.
    [[nodiscard]] uint32_t read_entry(oa_ref32 begin, int32_t index) const {
        uint32_t value{};
        std::memcpy(&value, resolve<uint8_t>(entry_position(begin, index)), sizeof value);
        return value;
    }

    /// Writes one four-byte entry of a vector.
    void write_entry(oa_ref32 begin, int32_t index, uint32_t value) const {
        std::memcpy(resolve<uint8_t>(entry_position(begin, index)), &value, sizeof value);
    }

    /// One state row's handle; a row with no storage holds the empty handle.
    [[nodiscard]] int32_t row_at(oa_ref32 begin, int32_t index) const {
        return begin == 0 ? empty_handle() : static_cast<int32_t>(read_entry(begin, index));
    }

    /// Removes the entry at an index; later entries move down.
    ///
    /// @return the vector's new end
    [[nodiscard]] oa_ref32 erase_entry(oa_ref32 begin, oa_ref32 end, int32_t index) const {
        const int32_t count = entry_count(begin, end);
        if (index < 0 || index >= count) {
            return end;
        }
        for (int32_t i = index; i < count - 1; ++i) {
            write_entry(begin, i, read_entry(begin, i + 1));
        }
        return end - static_cast<oa_ref32>(sizeof(oa_ref32));
    }

    /// A new block of `entries` four-byte entries; none left ends the program.
    [[nodiscard]] oa_ref32 allocate_entries(int32_t entries) const {
        const oa_ref32 block = need(store_.allocate, "ToolkitStore::allocate")(
            store_.context, static_cast<uint32_t>(entries) * static_cast<uint32_t>(sizeof(oa_ref32))
        );
        if (block == 0) {
            not_implemented("ToolkitStore::allocate (no block left)");
        }
        return block;
    }

    /// Frees a block; 0 is ignored.
    void release_block(oa_ref32 block) const {
        if (block != 0) {
            need(store_.release, "ToolkitStore::release")(store_.context, block);
        }
    }

    /// Inserts an entry at a position, moving the vector to a block twice as
    /// large when it is full. A position outside the vector appends.
    ///
    /// @return the vector's slots afterwards
    [[nodiscard]] VectorSlots
    insert_entry(VectorSlots slots, int32_t position, uint32_t value) const {
        const int32_t count = entry_count(slots.begin, slots.end);
        if (slots.begin == 0 || slots.end == slots.cap) {
            const int32_t grown = count == 0 ? 4 : count * 2;
            const oa_ref32 block = allocate_entries(grown);
            for (int32_t i = 0; i < count; ++i) {
                write_entry(block, i, read_entry(slots.begin, i));
            }
            release_block(slots.begin);
            slots = {block, entry_position(block, count), entry_position(block, grown)};
        }
        if (position < 0 || position > count) {
            position = count;
        }
        for (int32_t i = count - 1; i >= position; --i) {
            write_entry(slots.begin, i + 1, read_entry(slots.begin, i));
        }
        write_entry(slots.begin, position, value);
        slots.end = entry_position(slots.begin, count + 1);
        return slots;
    }

    /// Gives a state row `count` entries, keeping the first ones and filling
    /// new ones with the empty handle. A count of 0 frees the row.
    ///
    /// @return the row's slots afterwards
    [[nodiscard]] VectorSlots
    resize_row(VectorSlots slots, int32_t old_count, int32_t count) const {
        if (count <= 0) {
            release_block(slots.begin);
            return {};
        }
        const oa_ref32 block = allocate_entries(count);
        const int32_t stored = entry_count(slots.begin, slots.end);
        const int32_t kept = old_count < stored ? old_count : stored;
        for (int32_t i = 0; i < count; ++i) {
            write_entry(
                block,
                i,
                i < kept ? read_entry(slots.begin, i) : static_cast<uint32_t>(empty_handle())
            );
        }
        release_block(slots.begin);
        return {block, entry_position(block, count), entry_position(block, count)};
    }

    /// The byte position of an entry of a vector.
    [[nodiscard]] static oa_ref32 entry_position(oa_ref32 begin, int32_t index) noexcept {
        return begin + static_cast<oa_ref32>(index) * static_cast<oa_ref32>(sizeof(oa_ref32));
    }

    /// A word of the desktop record; 0 with no desktop.
    [[nodiscard]] int32_t desktop_word(int32_t word) const {
        const KingdomsUiBlock* desk = resolve<KingdomsUiBlock>(desktop_);
        return desk == nullptr ? 0 : desk->leading[word];
    }

    /// Stores a word of the desktop record when there is a desktop.
    void set_desktop_word(int32_t word, int32_t value) const {
        KingdomsUiBlock* desk = resolve<KingdomsUiBlock>(desktop_);
        if (desk != nullptr) {
            desk->leading[word] = value;
        }
    }

    /// Copies a byte range, clipping a long count at the stored string's end.
    std::string edit_span(const KingdomsSingleEdit* edit, int32_t first, int32_t last) const {
        const auto begin = static_cast<uint32_t>(first);
        const auto count = static_cast<uint32_t>(last) - begin;
        const auto length = edit->text.length;
        if (begin >= length) {
            return {};
        }
        const auto available = length - begin;
        return std::string(
            resolve<char>(edit->text.characters) + begin, count < available ? count : available
        );
    }

    /// The box's text buffer.
    [[nodiscard]] char* box_text(KingdomsEditBox* self) const {
        return reinterpret_cast<char*>(resolve<uint8_t>(self->text));
    }

    /// A word of a page entry's pair: 0 the page, 1 the tab.
    [[nodiscard]] oa_ref32
    pair_word(const KingdomsPageControl* control, int32_t index, int32_t word) const {
        const oa_ref32 pair = read_entry(control->pages_begin, index);
        if (pair == 0) {
            return 0;
        }
        return read_entry(pair, word);
    }

    /// Four stored words of a frame from `first`, as a rectangle.
    [[nodiscard]] static boneyards::ops::FrameRect
    stored_rect(const KingdomsIWnd* self, int32_t first) noexcept {
        int32_t words[4]{};
        std::memcpy(
            words,
            reinterpret_cast<const uint8_t*>(&self->window) + offsetof(KingdomsIWindow, stored) +
                first * 4,
            sizeof words
        );
        return {words[0], words[1], words[2], words[3]};
    }

    /// Stores a rectangle in four stored words of a frame from `first`.
    static void
    store_rect(KingdomsIWnd* self, int32_t first, boneyards::ops::FrameRect rect) noexcept {
        const int32_t words[4]{rect.x, rect.y, rect.width, rect.height};
        std::memcpy(
            reinterpret_cast<uint8_t*>(&self->window) + offsetof(KingdomsIWindow, stored) +
                first * 4,
            words,
            sizeof words
        );
    }

    ToolkitStore store_;
    ToolkitHooks hooks_;
    oa_ref32 desktop_;
};

/// The access for a frame's notify handler, which reads the event's source
/// as a frame. Everything else is ToolkitAccess.
class ToolkitFrameAccess : public ToolkitAccess {
  public:

    using ToolkitAccess::ToolkitAccess;

    /// The event's source, read as a frame; null when it names none.
    [[nodiscard]] KingdomsIWnd* notify_source(const WindowNotify* note) const {
        return resolve<KingdomsIWnd>(note->source);
    }
};

/// The access for a single-line edit's key handling, which types 0x20
/// through 0xff. Everything else is ToolkitAccess.
class ToolkitSingleEditAccess : public ToolkitAccess {
  public:

    using ToolkitAccess::ToolkitAccess;

    /// True for a key a single-line edit types: 0x20 through 0xff.
    [[nodiscard]] bool character_taken(int32_t key) const noexcept {
        return key >= toolkit_rules::first_typed_key &&
               key <= toolkit_rules::single_edit_last_typed_key;
    }
};

} // namespace oa::kingdoms::ui::gui
