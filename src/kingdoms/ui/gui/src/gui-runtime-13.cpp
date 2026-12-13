// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/anim_buttons.hpp"

#include "oa/base/text.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <charconv>
#include <cstring>

namespace oa::kingdoms::ui::gui {
namespace ops = oa::boneyards::ops;

namespace {

constexpr int32_t k_state_names = 8;
constexpr int32_t k_name_bytes = 256;
constexpr int32_t k_movie_count = 8;
constexpr int32_t k_base_states = 3;
constexpr int32_t k_radio_states = 4;
constexpr int32_t k_sentinel = -44;
constexpr uint32_t k_pointer_span = ~uint32_t{3};
constexpr uint32_t k_missing_frame = ~uint32_t{0};
constexpr int32_t k_disabled_state = 0;
constexpr int32_t k_selected_state = 1;
constexpr int32_t k_idle_state = 2;
constexpr int32_t k_press_state = 3;
constexpr int32_t k_release_state = 4;
constexpr int32_t k_enter_state = 5;
constexpr int32_t k_over_state = 6;
constexpr int32_t k_leave_state = 7;
constexpr int32_t k_help_style = 16;
constexpr int32_t k_plain_style = 0;
constexpr int32_t k_colour_alpha = 255;
constexpr int32_t k_dialog_mode = 3;
constexpr int32_t k_campaign_mode = 1;
constexpr int32_t k_skirmish_mode = 2;
constexpr int32_t k_code_ok = 1;
constexpr int32_t k_code_cancel = 2;
constexpr int32_t k_code_yes = 4;
constexpr int32_t k_code_no = 8;
constexpr int32_t k_seek_frame = 1;
constexpr uint8_t k_share_free = 0;
constexpr uint8_t k_share_alone = 255;

const char* const k_names[k_state_names] = {
    "Disabled",
    "Pressed",
    "Unpressed",
    "Press",
    "Release",
    "MouseEnter",
    "MouseOver",
    "MouseLeave",
};

/// Requires an operation only on the path that calls it.
template <class T>
T required(T service, const char* name) {
    if (!service) {
        not_implemented(name);
    }
    return service;
}

/// Opens the shared window operations on the screen's records.
ToolkitAccess access_for(const WidgetHooks& hooks) {
    return {hooks.store, hooks.toolkit ? *hooks.toolkit : ToolkitHooks{}, hooks.desktop};
}

/// Selects a state only if the window provides it.
void select_state(WidgetHooks& hooks, KingdomsWindow& window, int32_t state) {
    ops::window_set_state(&window, state, access_for(hooks));
}

/// Plays one entry of the button's sound row.
void play(WidgetHooks& hooks, KingdomsWindow& window, int32_t index) {
    const auto access = access_for(hooks);
    oa::boneyards::sound_play(access.sound_at(window, index));
}

/// Captures the window before starting its press animation.
void start_press(KingdomsWindow& window, WidgetHooks& hooks) {
    access_for(hooks).capture(&window);
    select_state(hooks, window, k_press_state);
    play(hooks, window, k_selected_state);
}

/// Reads the boolean part of a window response.
bool low_byte(int32_t value) {
    return (value & 0xff) != 0;
}

/// Keeps every bit above the low byte and sets that byte to 1.
int32_t low_one(int32_t prior) {
    return int32_t((uint32_t(prior) & ~uint32_t{0xff}) | 1u);
}

/// Includes both edges and wraps the far edge at coordinate width.
bool inside(int32_t origin, int32_t size, int32_t point) {
    const int32_t far = int32_t(uint32_t(origin) + uint32_t(size));
    return origin <= point && point <= far;
}

/// Finds the movie for one of the eight button states.
MovieSlot& movie_at(BinkAnimButton& button, int32_t state) {
    if (state < 0 || state >= k_movie_count) {
        not_implemented("movie slot");
    }
    return button.movies[state];
}

/// Starts the selected movie at its first frame.
void seek_current(BinkAnimButton& button, WidgetHooks& hooks) {
    MovieSlot& slot = movie_at(button, button.window.state_index);
    required(hooks.seek_movie, "seek movie")(hooks.context, slot, k_seek_frame);
}

/// Sends a group box notice when the parent is present.
int32_t post_parent(KingdomsWindow& self, int32_t code, WidgetHooks& hooks) {
    if (self.parent == 0) {
        return 0;
    }
    KingdomsWindow* parent = required(hooks.window_at, "parent window")(hooks.context, self.parent);
    if (parent == nullptr) {
        not_implemented("parent window");
    }
    WindowNotify notice{};
    notice.code = code;
    notice.source = required(hooks.identity, "identity")(hooks.context, self);
    notice.value = 0;
    return required(hooks.notify, "notify")(hooks.context, *parent, notice);
}

/// Counts the complete picture rows in the button.
uint32_t row_count(const Animation& animation) {
    const auto& rows = animation.sequences;
    return rows.begin ? (rows.end - rows.begin) / sizeof(AnimRange) : 0;
}

/// Resolves a row in the owner's sequence vector.
AnimRange& picture_row(const Animation& animation, uint32_t index, const ToolkitAccess& access) {
    return *access.resolve<AnimRange>(animation.sequences.begin + index * sizeof(AnimRange));
}

/// Drops the picture handles in order, including empty entries.
void release_row_frames(const AnimRange& row, const ToolkitAccess& access) {
    if (!row.begin)
        return;
    const uint32_t count = (row.end - row.begin) / sizeof(int32_t);
    for (uint32_t i = 0; i < count; ++i) {
        int32_t handle;
        std::memcpy(
            &handle, access.resolve<uint8_t>(row.begin + i * sizeof(handle)), sizeof(handle)
        );
        oa::boneyards::image_release(handle);
    }
}

/// Releases the vector's storage, preserving its allocator.
void release_range(AnimRange& range, const ToolkitStore& store) {
    required(store.release, "release vector")(store.context, range.begin);
    range.begin = 0;
    range.end = 0;
    range.capacity = 0;
}

/// Appends into the caller's frame storage, sized for the longest sequence of this state.
void append_frame(AnimRange& row, uint32_t handle, const ToolkitAccess& access) {
    if (!row.begin || row.end >= row.capacity)
        not_implemented("animation frames");
    std::memcpy(access.resolve<uint8_t>(row.end), &handle, sizeof(handle));
    row.end += sizeof(handle);
}

/// Visits the child references in their stored order.
template <class Visit>
void walk_children(KingdomsWindow& self, WidgetHooks& hooks, Visit&& visit) {
    const oa_ref32 begin = self.children_begin;
    const oa_ref32 end = self.children_end;
    if (!begin || !((end - begin) & k_pointer_span))
        return;
    if (required(hooks.object_address, "window address")(hooks.context, self) == k_sentinel)
        return;
    if (end < begin || (end - begin) % sizeof(oa_ref32))
        not_implemented("child list");
    for (oa_ref32 word = begin; word != self.children_end; word += sizeof(oa_ref32)) {
        const oa_ref32 child = required(hooks.load_dword, "child word")(hooks.context, word);
        visit(required(hooks.window_at, "child window")(hooks.context, child));
    }
}

/// Clears the hit flag before visiting descendants.
void clear_from(KingdomsWindow* self, WidgetHooks& hooks) {
    if (self == nullptr) {
        return;
    }
    self->hittable = 0;
    walk_children(*self, hooks, [&](KingdomsWindow* child) { clear_from(child, hooks); });
}

/// Applies the cursor before visiting descendants.
void cursor_from(KingdomsWindow* self, const char* group, const char* name, WidgetHooks& hooks) {
    if (self == nullptr || group == nullptr || name == nullptr) {
        return;
    }
    required(hooks.set_cursor, "set cursor")(hooks.context, *self, group, name);
    walk_children(*self, hooks, [&](KingdomsWindow* child) {
        cursor_from(child, group, name, hooks);
    });
}

/// Drops one share and clears the string while preserving its leading bytes.
void release_counted(WidgetHooks& hooks, KingdomsStringObject& block) {
    if (block.characters != 0) {
        char* chars = required(hooks.text_chars, "text")(hooks.context, block.characters);
        const auto share = static_cast<uint8_t>(chars[-1]);
        if (share == k_share_free || share == k_share_alone) {
            required(hooks.release_memory, "release memory")(
                hooks.context, uintptr_t(block.characters - 1u)
            );
        } else {
            chars[-1] = static_cast<uint8_t>(share - 1u);
        }
    }
    block.characters = 0;
    block.length = 0;
    block.capacity = 0;
}

/// Resolves the parent, or returns null at the root.
KingdomsWindow* parent_of(WidgetHooks& hooks, const KingdomsWindow& window) {
    if (window.parent == 0) {
        return nullptr;
    }
    return required(hooks.window_at, "parent window")(hooks.context, window.parent);
}

/// Tests membership in the target subtree.
bool climb_to(WidgetHooks& hooks, KingdomsWindow* cursor, KingdomsWindow* target) {
    while (cursor != target) {
        if (cursor == nullptr) {
            return false;
        }
        cursor = parent_of(hooks, *cursor);
    }
    return true;
}

/// Displays the plain waiting caption.
void show_idle(WidgetHooks& hooks, KingdomsWindow& self, const char* caption) {
    required(hooks.set_caption, "set caption")(hooks.context, self, caption, k_plain_style);
}

/// Builds the three-state base of a button or radio on the screen's gadget.
void start_button(KingdomsWindow& self, oa_ref32 methods, WidgetHooks& hooks) {
    const auto access = access_for(hooks);
    const auto& tk = *required(hooks.toolkit, "button toolkit");
    required(tk.construct_window, "construct window")(tk.context, access.reference(&self));
    self.calls = methods;
    ops::window_set_state_count(&self, k_base_states, access);
    ops::window_set_state(&self, k_idle_state, access);
}

/// Requires the template control used to build a button.
void require_source(KingdomsWindow* source) {
    if (source == nullptr) {
        not_implemented("button source");
    }
}

} // namespace

void gui_snapshot_open_panel_count(OpenPanelCount& panels) noexcept {
    panels.snapshot = panels.current;
}

int32_t gui_panels_are_open(int32_t presence) noexcept {
    const uint32_t bits = uint32_t(presence);
    return int32_t((bits & ~uint32_t{0xff}) | (presence != 0 ? 1u : 0u));
}

KingdomsWindow*
group_box_hit_self(KingdomsWindow& self, int32_t x, int32_t y, WidgetHooks& hooks) noexcept {
    const int32_t hit = required(hooks.contains, "contains")(hooks.context, self, x, y);
    if (!low_byte(hit)) {
        return nullptr;
    }
    if (!ops::window_is_shown(&self, access_for(hooks)))
        return nullptr;
    return &self;
}

int32_t group_box_notify_parent(KingdomsWindow& self, WidgetHooks& hooks) noexcept {
    return low_one(post_parent(self, k_code_ok, hooks));
}

int32_t group_box_notify_parent_secondary(KingdomsWindow& self, WidgetHooks& hooks) noexcept {
    return low_one(post_parent(self, k_code_cancel, hooks));
}

void group_box_relay_command(
    KingdomsWindow& self, WindowNotify* notice, WidgetHooks& hooks
) noexcept {
    if (notice == nullptr || self.parent == 0) {
        return;
    }
    notice->source = required(hooks.identity, "identity")(hooks.context, self);
    KingdomsWindow* parent = required(hooks.window_at, "parent window")(hooks.context, self.parent);
    if (parent == nullptr) {
        not_implemented("parent window");
    }
    required(hooks.notify, "notify")(hooks.context, *parent, *notice);
}

void message_box_on_notify(
    KingdomsWindow& self, oa_ref32 answer, const WindowNotify* notice, WidgetHooks& hooks
) noexcept {
    if (notice == nullptr) {
        not_implemented("message source");
    }
    KingdomsWindow* source =
        required(hooks.window_at, "message source")(hooks.context, notice->source);
    if (source == nullptr) {
        not_implemented("message source");
    }
    int32_t code;
    const auto named = [&](const char* name) {
        return ops::window_is_named(source, name, access_for(hooks));
    };
    if (named("Ok")) {
        code = k_code_ok;
    } else if (named("Cancel")) {
        code = k_code_cancel;
    } else if (named("Yes")) {
        code = k_code_yes;
    } else if (named("No")) {
        code = k_code_no;
    } else {
        return;
    }
    if (answer != 0) {
        required(hooks.message_result, "message result")(hooks.context, answer, code);
    }
    self.close = 1;
}

PanelText* panel_release_text(PanelText& self, uint32_t flag, WidgetHooks& hooks) noexcept {
    release_counted(hooks, self.upper);
    release_counted(hooks, self.lower);
    required(hooks.finish_panel, "finish panel")(hooks.context, self.window);
    if ((flag & 1u) != 0) {
        const int32_t address =
            required(hooks.object_address, "window address")(hooks.context, self.window);
        required(hooks.release_memory, "release memory")(
            hooks.context, uintptr_t(uint32_t(address))
        );
    }
    return &self;
}

void gui_clear_hittable(KingdomsWindow* self, WidgetHooks& hooks) noexcept {
    clear_from(self, hooks);
}

void gui_set_cursor_on_children(
    KingdomsWindow* self, const char* group, const char* name, WidgetHooks& hooks
) noexcept {
    cursor_from(self, group, name, hooks);
}

void anim_button_destroy(AnimButton& self, WidgetHooks& hooks) noexcept {
    auto& a = self.animation;
    a.window.calls = hooks.anim_method;
    const auto access = access_for(hooks);
    for (uint32_t i = 0; i < row_count(a); ++i) {
        release_row_frames(picture_row(a, i, access), access);
    }
    release_range(a.flags, hooks.store);
    for (uint32_t i = 0; i < row_count(a); ++i) {
        release_range(picture_row(a, i, access), hooks.store);
    }
    release_range(a.sequences, hooks.store);
    required(hooks.finish_button, "finish button")(hooks.context, a.window);
}

void gui_replace_row_ids(
    AnimButton& self,
    uint32_t index,
    const char* name,
    const char* indexed,
    uint32_t frame_param,
    uint32_t flag,
    WidgetHooks& hooks
) noexcept {
    auto& a = self.animation;
    if (int32_t(index) >= a.window.state_count || index >= row_count(a) || !name || !indexed)
        return;
    const auto access = access_for(hooks);
    auto& row = picture_row(a, index, access);
    release_row_frames(row, access);
    row.end = row.begin;
    auto* images = oa::boneyards::services().images;
    const int32_t count =
        images ? required(images->frame_count, "frame count")(images->self, name, indexed, 0) : 0;
    if (count == 0)
        append_frame(row, k_missing_frame, access);
    for (int32_t frame = 0; frame < count; ++frame) {
        const auto handle = oa::boneyards::image_load(name, indexed, frame, int32_t(frame_param));
        append_frame(row, handle, access);
    }
    if (!a.flags.begin)
        not_implemented("state ids");
    std::memcpy(access.resolve<uint8_t>(a.flags.begin + index * sizeof(flag)), &flag, sizeof(flag));
}

int32_t anim_button_set_state_frames(
    AnimButton& self, const char* name, uint32_t, uint32_t, uint32_t frame_param, WidgetHooks& hooks
) noexcept {
    char indexed[k_name_bytes];
    if (!name || std::strlen(name) >= sizeof(indexed))
        not_implemented("state name");
    oa::base::text::copy_terminated(indexed, name);
    oa::base::text::cut_at_last_dot(indexed);
    char* suffix = indexed + std::strlen(indexed);
    for (int32_t index = 0; index < self.animation.window.state_count; ++index) {
        auto digits = std::to_chars(suffix, indexed + sizeof(indexed) - 1, index);
        if (digits.ec != std::errc{})
            not_implemented("state name");
        *digits.ptr = '\0';
        const bool loop = index == k_selected_state || index == k_over_state;
        gui_replace_row_ids(self, uint32_t(index), name, indexed, frame_param, loop, hooks);
    }
    return 0;
}

int32_t anim_button_state_index_for_name(const AnimButton& self, const char* name) noexcept {
    if (name == nullptr || self.animation.window.state_count <= 0) {
        return -1;
    }
    for (int32_t index = 0; index < self.animation.window.state_count; ++index) {
        if (index >= k_state_names) {
            not_implemented("state-name table");
        }
        if (ops::names_equal(k_names[index], name)) {
            return index;
        }
    }
    return -1;
}

const char* anim_button_state_name(const AnimButton& self, int32_t index) noexcept {
    if (index < 0 || self.animation.window.state_count <= index) {
        return nullptr;
    }
    if (index >= k_state_names) {
        not_implemented("state-name table");
    }
    return k_names[index];
}

bool anim_button_class_name_is(const char* name) noexcept {
    return ops::names_equal("AnimButton", name);
}

bool anim_button_press(AnimButton& self, WidgetHooks& hooks) noexcept {
    auto& window = self.animation.window;
    if (window.state_index > k_selected_state)
        start_press(window, hooks);
    return true;
}

bool anim_button_handle_release(
    AnimButton& self, const WindowMessage* message, WidgetHooks& hooks
) noexcept {
    return ops::button_left_up(
        &self.animation.window, message, toolkit_rules::anim_button_press_rule, access_for(hooks)
    );
}

void anim_button_enter_hover(AnimButton& self, WidgetHooks& hooks) noexcept {
    self.pressed = 1;
    const int32_t state = self.animation.window.state_index;
    if (state == k_idle_state || state > k_release_state) {
        select_state(hooks, self.animation.window, k_enter_state);
        play(hooks, self.animation.window, k_enter_state);
    }
}

void anim_button_leave_hover(AnimButton& self, WidgetHooks& hooks) noexcept {
    self.pressed = 0;
    const int32_t state = self.animation.window.state_index;
    if (state == k_enter_state || state == k_over_state) {
        select_state(hooks, self.animation.window, k_leave_state);
        play(hooks, self.animation.window, k_leave_state);
    }
}

BinkAnimButton* bink_anim_button_construct(
    BinkAnimButton& self, KingdomsWindow* source, WidgetHooks& hooks
) noexcept {
    require_source(source);
    start_button(self.window, hooks.base_button_method, hooks);
    for (int32_t slot = 0; slot < k_movie_count; ++slot) {
        required(hooks.open_movie, "open movie")(hooks.context, self.movies[slot]);
    }
    self.hot = 0;
    self.shown_state = 0;
    self.hit_left = 0;
    self.hit_top = 0;
    self.hit_width = 0;
    self.hit_height = 0;
    self.window.calls = hooks.bink_method;
    load_window_from_control(self.window, *source, hooks.transfer);
    const auto access = access_for(hooks);
    ops::window_set_state_count(&self.window, k_movie_count, access);
    ops::window_set_state(&self.window, k_idle_state, access);
    required(hooks.reparent, "reparent")(hooks.context, self.window, source->parent);
    for (int32_t i = 0; i < k_base_states; ++i) {
        ops::window_set_state_sound(&self.window, i, access.sound_at(*source, i), access);
        gui_add_sound_ref(hooks.sounds, access.sound_at(*source, i), hooks.services);
    }
    source->close = 1;
    return &self;
}

void bink_anim_button_destroy(BinkAnimButton& self, WidgetHooks& hooks) noexcept {
    self.window.calls = hooks.bink_method;
    for (int32_t slot = k_movie_count - 1; slot >= 0; --slot) {
        required(hooks.close_movie, "close movie")(hooks.context, self.movies[slot]);
    }
    required(hooks.finish_button, "finish button")(hooks.context, self.window);
}

int32_t bink_anim_button_contains_point(const BinkAnimButton& self, int32_t x, int32_t y) noexcept {
    if (self.hit_width == 0 || self.hit_height == 0) {
        if (inside(self.window.left, self.window.width, x) &&
            inside(self.window.top, self.window.height, y)) {
            return 1;
        }
    } else if (
        inside(self.hit_left, self.hit_width, x) && inside(self.hit_top, self.hit_height, y)
    ) {
        return 1;
    }
    return 0;
}

bool bink_anim_button_activate(BinkAnimButton& self, WidgetHooks& hooks) noexcept {
    if (self.window.state_index > k_selected_state) {
        start_press(self.window, hooks);
        const auto access = access_for(hooks);
        access.release_capture();
        ops::window_set_state(&self.window, k_release_state, access);
        access.activate(&self.window);
    }
    return true;
}

void bink_anim_button_sync_movie(BinkAnimButton& self, WidgetHooks& hooks) noexcept {
    if (self.hot != 0) {
        KingdomsWindow* under = required(hooks.hover, "hover")(hooks.context);
        if (under != &self.window && self.window.state_index == k_over_state) {
            self.hot = 0;
            select_state(hooks, self.window, k_leave_state);
            seek_current(self, hooks);
        }
    }
    const int32_t state = self.window.state_index;
    MovieSlot& slot = movie_at(self, state);
    const int32_t span = required(hooks.movie_span, "movie span")(hooks.context, slot);
    const int32_t place = required(hooks.movie_place, "movie place")(hooks.context, slot);
    if (place >= span) {
        int32_t next = state;
        bool change = false;
        if (state == k_press_state) {
            next = k_selected_state;
            change = true;
        } else if (state == k_release_state) {
            next = self.hot == 0 ? k_idle_state : k_over_state;
            change = true;
        } else if (state == k_enter_state) {
            next = k_over_state;
            change = true;
        } else if (state == k_leave_state) {
            next = k_idle_state;
            change = true;
        }
        if (change) {
            select_state(hooks, self.window, next);
        }
    }
    if (self.window.state_index != self.shown_state) {
        seek_current(self, hooks);
        self.shown_state = self.window.state_index;
    }
}

void bink_anim_button_show_hot(BinkAnimButton& self, WidgetHooks& hooks) noexcept {
    const int32_t state = self.window.state_index;
    self.hot = 1;
    if (state == k_idle_state) {
        select_state(hooks, self.window, k_enter_state);
        play(hooks, self.window, k_enter_state);
        seek_current(self, hooks);
    }
}

AnimStatic* anim_progress_bar_construct(
    AnimStatic& self,
    KingdomsWindow& source,
    AnimStore store,
    const AnimHooks& animation,
    WidgetHooks& hooks
) {
    auto& window = gui_load_progress_widget(self, source, store, animation).animation.window;
    window.calls = hooks.progress_method;
    KingdomsProgress* storage =
        required(hooks.make_progress, "progress child")(hooks.context, sizeof(KingdomsProgress));
    KingdomsProgress* child = nullptr;
    if (storage != nullptr) {
        child = required(hooks.create_progress, "progress construct")(hooks.context, *storage);
    }
    required(hooks.place_child, "place child")(
        hooks.context,
        child,
        "ProgressBar",
        window.left,
        window.top,
        window.width,
        window.height,
        &window,
        0
    );
    required(hooks.set_colour, "set colour")(hooks.context, child, 0, 0, 0, k_colour_alpha);
    if (child == nullptr) {
        not_implemented("progress child");
    }
    child->window.enabled = 1;
    child->reverse = static_cast<uint8_t>(child->reverse == 0 ? 1 : 0);
    return &self;
}

bool anim_progress_bar_class_name_is(const char* name) noexcept {
    return ops::names_equal("AnimProgressBar", name);
}

void help_text_static_destroy(
    KingdomsWindow& self, HelpHoverClock& clock, WidgetHooks& hooks
) noexcept {
    self.calls = hooks.help_method;
    clock.reload = int32_t(uint32_t(clock.reload) - 1u);
    required(hooks.finish_static, "finish static")(hooks.context, self);
}

void help_text_static_refresh(
    KingdomsWindow& self, HelpHoverClock& clock, const char* idle_caption, WidgetHooks& hooks
) noexcept {
    clock.remaining = int32_t(uint32_t(clock.remaining) - 1u);
    if (clock.remaining != 0) {
        show_idle(hooks, self, idle_caption);
        return;
    }
    KingdomsWindow* under = required(hooks.hover, "hover")(hooks.context);
    if (under == nullptr) {
        show_idle(hooks, self, idle_caption);
        clock.remaining = clock.reload;
        return;
    }
    const int32_t mode = required(hooks.game_mode, "game mode")(hooks.context);
    if (mode == k_dialog_mode || mode == k_campaign_mode || mode == k_skirmish_mode) {
        if (self.parent == 0) {
            not_implemented("dialog parent");
        }
        KingdomsWindow* parent =
            required(hooks.window_at, "dialog parent")(hooks.context, self.parent);
        if (parent == nullptr) {
            not_implemented("dialog parent");
        }
        const int32_t dialog =
            required(hooks.is_class, "is dialog")(hooks.context, *parent, "Dialog");
        if (low_byte(dialog) && !climb_to(hooks, parent_of(hooks, *under), parent)) {
            return;
        }
        if (under->state_index == k_disabled_state) {
            auto* owner = required(parent_of(hooks, *under), "hover parent");
            if (ops::window_is_named(owner, "UnitMenu", access_for(hooks)))
                return;
        }
    } else {
        KingdomsWindow* parent = parent_of(hooks, self);
        if (parent != under && !climb_to(hooks, parent_of(hooks, *under), parent)) {
            return;
        }
    }
    required(hooks.interface_open, "interface open")(hooks.context);
    required(hooks.interface_read, "interface read")(hooks.context);
    uint32_t scratch = 0;
    uintptr_t token = 0;
    const char* text =
        required(hooks.copy_help, "help text")(hooks.context, under->help_text, &scratch, &token);
    required(hooks.set_caption, "set caption")(hooks.context, self, text, k_help_style);
    required(hooks.release_memory, "release memory")(hooks.context, token);
    required(hooks.interface_open, "interface open")(hooks.context);
    required(hooks.interface_close, "interface close")(hooks.context);
    clock.remaining = clock.reload;
}

KingdomsWindow* active_radio_button_construct(
    KingdomsWindow& self, KingdomsWindow* source, WidgetHooks& hooks
) noexcept {
    require_source(source);
    start_button(self, hooks.base_radio_method, hooks);
    self.calls = hooks.radio_method;
    load_window_from_control(self, *source, hooks.transfer);
    const auto access = access_for(hooks);
    ops::window_set_state_count(&self, k_radio_states, access);
    ops::window_set_state(&self, k_idle_state, access);
    required(hooks.reparent, "reparent")(hooks.context, self, source->parent);
    required(hooks.interface_open, "interface open")(hooks.context);
    required(hooks.interface_read, "interface read")(hooks.context);
    if (source->frame_begin == 0) {
        not_implemented("frame word");
    }
    oa_ref32 file{}, sequence{};
    uint32_t index{}, options{};
    gui_copy_image_info(
        *required(hooks.ui, "image owner"),
        access.image_at(*source, 0),
        file,
        sequence,
        index,
        options,
        hooks.images
    );
    required(hooks.bind_images, "bind images")(hooks.context, self, file, sequence, index, options);
    required(hooks.release_memory, "release memory")(hooks.context, file);
    required(hooks.release_memory, "release memory")(hooks.context, sequence);
    required(hooks.detach, "detach")(hooks.context, *source);
    required(hooks.destroy_source, "destroy source")(hooks.context, *source, 1u);
    required(hooks.interface_open, "interface open")(hooks.context);
    required(hooks.interface_close, "interface close")(hooks.context);
    return &self;
}

bool active_radio_button_press(KingdomsWindow& self, WidgetHooks& hooks) noexcept {
    if (self.state_index == k_disabled_state)
        play(hooks, self, k_disabled_state);
    else if (self.state_index != k_selected_state)
        start_press(self, hooks);
    return true;
}

bool active_radio_button_left_up(
    KingdomsWindow& self, const WindowMessage* message, WidgetHooks& hooks
) noexcept {
    if (!message)
        return false;
    const auto access = access_for(hooks);
    if (self.state_index == k_disabled_state) {
        if (access.captured() == &self)
            access.release_capture();
        return true;
    }
    if (low_byte(
            required(hooks.contains, "contains")(hooks.context, self, message->x, message->y)
        ) &&
        access.captured() == &self) {
        ops::window_set_state(&self, k_selected_state, access);
        required(hooks.notify_radios, "notify radios")(hooks.context, self);
    }
    access.release_capture();
    return true;
}

} // namespace oa::kingdoms::ui::gui
