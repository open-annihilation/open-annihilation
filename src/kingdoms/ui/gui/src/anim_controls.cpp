// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Animated button and label states, dialog backgrounds and chat rows.

#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/base/text.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"
#include "oa/kingdoms/ui/gui.hpp"

#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace oa::kingdoms::ui::gui {
namespace {
constexpr int32_t button_states = 8;
constexpr int32_t button_rest = 2;
constexpr int32_t first_caption = 1;
constexpr int32_t button_sounds = 3;
constexpr int32_t missing_picture = -1;
constexpr uint32_t playback_mask = 0xfff;
constexpr uint32_t repeat_sequence = 1;
constexpr int32_t pressed_state = 1;
constexpr int32_t chat_style = 1;
constexpr size_t sequence_bytes = 256;

/// Requires the host operation only on paths that use it.
template <class F>
F need(F operation, const char* name) {
    if (!operation) {
        not_implemented(name);
    }
    return operation;
}

/// Stops when a control no longer fits the space reserved for it.
[[noreturn]] void exhausted(const char* list) {
    std::fprintf(stderr, "%s full\n", list);
    std::abort();
}

/// Returns the number of live entries, regardless of unused capacity.
template <class T>
size_t count(const AnimRange& range) {
    return range.begin ? (range.end - range.begin) / sizeof(T) : 0;
}

/// Binds a range to its caller's buffer and reserves the requested entries.
template <class T>
AnimRange bind_range(AnimBuffer<T> buffer, size_t length, const char* name) {
    if (length > buffer.entries.size() || buffer.entries.size_bytes() > UINT32_MAX - buffer.base ||
        !buffer.base) {
        exhausted(name);
    }
    AnimRange range{};
    range.begin = buffer.base;
    range.end = buffer.base + static_cast<uint32_t>(length * sizeof(T));
    range.capacity = buffer.base + static_cast<uint32_t>(buffer.entries.size_bytes());
    return range;
}

/// Starts each sequence with a single missing picture.
void size_sequences(Animation& animation, AnimStore store, size_t length) {
    animation.sequences = bind_range(store.sequences, length, "animation states");
    if (length > store.pictures.size()) {
        exhausted("animation picture lists");
    }
    for (size_t i = 0; i < length; ++i) {
        auto row = store.pictures[i];
        store.sequences.entries[i] = bind_range(row, 1, "animation pictures");
        row.entries.front() = missing_picture;
    }
    animation.flags = bind_range(store.flags, length, "animation flags");
    for (auto& bits : store.flags.entries.first(length)) {
        bits = 0;
    }
}

/// Clears playback bookkeeping without disturbing the newly built window.
void start(Animation& a, oa_ref32 calls) {
    a.interval = 1;
    a.elapsed = 0;
    a.frame = 0;
    a.last_state = 0;
    a.sequences = {};
    a.flags = {};
    a.window.calls = calls;
}

/// Constructs the button before loading any additional fields.
void start_button(AnimButton& button, const AnimHooks& h) {
    need(h.button_init, "button_init")(h.context, button.animation.window);
    start(button.animation, h.button_calls);
    button.pressed = 0;
}

/// Creates the two regular label states.
void start_static(Animation& a, const AnimHooks& h) {
    need(h.static_init, "static_init")(h.context, a.window);
    start(a, h.static_calls);
    need(h.resize_states, "resize_states")(h.context, a.window, OA_KINGDOMS_WINDOW_STATES);
}

/// Reads one handle from the window's resource lists.
int32_t handle(const AnimHooks& h, oa_ref32 list, size_t index) {
    return need(h.handles, "handles")(h.context, list)[index];
}

/// Gets both names and the two frame options while the image table is locked.
PictureInfo picture_info(const KingdomsUi& owner, int32_t id, const AnimHooks& h) {
    oa_ref32 file{}, sequence{};
    uint32_t index{}, options{};
    gui_copy_image_info(owner, id, file, sequence, index, options, h.images);
    const auto take = need(h.take_name, "take_name");
    return {
        take(h.context, file),
        take(h.context, sequence),
        static_cast<int32_t>(index),
        static_cast<int32_t>(options)
    };
}

/// Drops pictures in frame order, including empty slots.
void release_frames(AnimStore store, size_t state) {
    const auto length = count<int32_t>(store.sequences.entries[state]);
    for (int32_t id : store.pictures[state].entries.first(length)) {
        oa::boneyards::image_release(id);
    }
}

/// Appends a picture to one state's list.
void append(AnimStore store, size_t state, int32_t id) {
    auto& row = store.sequences.entries[state];
    if (row.end == row.capacity) {
        exhausted("animation pictures");
    }
    store.pictures[state].entries[count<int32_t>(row)] = id;
    row.end += sizeof(id);
}

/// Restarts playback on a state change and keeps the frame within the sequence.
bool draw_animation(Animation& a, AnimStore store, const AnimHooks& h, bool button) {
    auto& w = a.window;
    const auto state = static_cast<uint32_t>(w.state_index);
    if (a.last_state != w.state_index) {
        a.frame = 0;
        store.flags.entries[state] &= playback_mask;
    }
    a.last_state = w.state_index;
    if (state >= count<AnimRange>(a.sequences)) {
        return true;
    }
    if (static_cast<uint32_t>(a.frame) >= count<int32_t>(store.sequences.entries[state])) {
        a.frame = 0;
    }
    if (need(h.shown, "shown")(h.context, w)) {
        const auto selected = static_cast<uint32_t>(w.state_index);
        const auto id = store.pictures[selected].entries[static_cast<uint32_t>(a.frame)];
        const auto text = handle(h, w.text_begin, selected);
        if (id < 0) {
            oa::boneyards::color_fill(w.left, w.top, w.width, w.height, w.brush_id);
        } else {
            oa::boneyards::image_draw(w.left, w.top, w.width, w.height, id);
        }
        if (text >= 0) {
            const uint32_t inset = button && w.state_index == pressed_state ? 1u : 0u;
            const auto left = static_cast<int32_t>(static_cast<uint32_t>(w.left) + inset);
            const auto top = static_cast<int32_t>(static_cast<uint32_t>(w.top) + inset);
            oa::boneyards::text_draw(w.font_id, left, top, w.width, w.height, text);
        }
        if (w.active) {
            oa::boneyards::draw_focus_frame(w.left, w.top, w.width, w.height);
        }
        if (!button) {
            need(h.children, "children")(h.context, w);
        }
    }
    return need(h.plain_draw, "plain_draw")(h.context, w);
}
} // namespace

AnimButton& AnimButton::construct(AnimStore store, const AnimHooks& h) {
    start_button(*this, h);
    need(h.resize_states, "resize_states")(h.context, animation.window, button_states);
    size_sequences(animation, store, button_states);
    return *this;
}

AnimButton& AnimButton::construct(KingdomsWindow& source, AnimStore store, const AnimHooks& h) {
    start_button(*this, h);
    auto& w = animation.window;
    std::stringstream fields;
    fields << need(h.widget_type, "widget_type")(h.context, source) << ' ';
    need(h.write_fields, "write_fields")(h.context, source, fields);
    int32_t type{};
    fields >> type;
    need(h.load_button, "load_button")(h.context, w, fields);
    need(h.resize_states, "resize_states")(h.context, w, button_states);
    need(h.set_state, "set_state")(h.context, w, button_rest);
    size_sequences(animation, store, button_states);
    need(h.set_parent, "set_parent")(h.context, w, source.parent);
    const auto& owner = need(h.acquire, "acquire")(h.context);
    need(h.button_frames, "button_frames")(
        h.context, *this, store, picture_info(owner, handle(h, source.frame_begin, 0), h)
    );
    const auto caption =
        need(h.label, "label")(h.context, owner, handle(h, source.text_begin, first_caption));
    gui_init_control_slots(*this, caption.c_str(), 0, h);
    for (int32_t i = 0; i < button_sounds; ++i) {
        need(h.state_sound, "state_sound")(h.context, w, i, handle(h, source.sound_begin, i));
        need(h.retain_sound, "retain_sound")(h.context, handle(h, source.sound_begin, i));
    }
    source.close = 1;
    need(h.unlock, "unlock")(h.context);
    return *this;
}

void gui_init_control_slots(
    AnimButton& button, const char* text, int32_t style, const AnimHooks& h
) {
    for (int32_t i = first_caption; i < button_states; ++i) {
        need(h.state_text, "state_text")(h.context, button.animation.window, i, text, style);
    }
}

bool AnimButton::draw(AnimStore store, const AnimHooks& h) {
    return draw_animation(animation, store, h, true);
}

AnimStatic& AnimStatic::construct(AnimStore store, const AnimHooks& h) {
    start_static(animation, h);
    size_sequences(animation, store, static_cast<uint32_t>(animation.window.state_count));
    return *this;
}

AnimStatic& gui_load_progress_widget(
    AnimStatic& label, KingdomsWindow& source, AnimStore store, const AnimHooks& h
) {
    auto& a = label.animation;
    auto& w = a.window;
    start_static(a, h);
    need(h.set_state, "set_state")(h.context, w, first_caption);
    w.left = source.left;
    w.top = source.top;
    need(h.set_width, "set_width")(h.context, w, source.width);
    need(h.set_height, "set_height")(h.context, w, source.height);
    w.enabled = need(h.shown, "shown")(h.context, source);
    w.hittable = source.hittable != 0;
    if (source.active) {
        need(h.focus, "focus")(h.context, w);
    }
    need(h.set_name, "set_name")(h.context, w, source.name);
    need(h.set_parent, "set_parent")(h.context, w, source.parent);
    need(h.resize_states, "resize_states")(h.context, w, source.state_count);
    need(h.set_state, "set_state")(h.context, w, first_caption);
    size_sequences(a, store, static_cast<uint32_t>(w.state_count));
    const auto& owner = need(h.acquire, "acquire")(h.context);
    label.set_frames(picture_info(owner, handle(h, source.frame_begin, 0), h), store);
    const auto caption =
        need(h.label, "label")(h.context, owner, handle(h, source.text_begin, first_caption));
    for (int32_t i = 0; i < w.state_count; ++i) {
        need(h.state_text, "state_text")(h.context, w, i, caption.c_str(), 0);
    }
    source.close = 1;
    need(h.unlock, "unlock")(h.context);
    return label;
}

void AnimStatic::destroy(AnimStore store, const AnimHooks& h) {
    animation.window.calls = h.static_calls;
    const auto length = count<AnimRange>(animation.sequences);
    for (size_t i = 0; i < length; ++i) {
        release_frames(store, i);
    }
    animation.flags = {};
    for (auto& row : store.sequences.entries.first(length)) {
        row = {};
    }
    animation.sequences = {};
    need(h.release_window, "release_window")(h.context, animation.window);
}

void AnimStatic::set_state_frames(
    int32_t state,
    const char* file,
    const char* sequence,
    int32_t options,
    uint32_t flags,
    AnimStore store
) {
    const auto slot = static_cast<uint32_t>(state);
    if (state >= animation.window.state_count || slot >= count<AnimRange>(animation.sequences) ||
        !file || !sequence) {
        return;
    }
    release_frames(store, slot);
    auto& row = store.sequences.entries[slot];
    row.end = row.begin;
    auto* images = oa::boneyards::services().images;
    const auto frames =
        images ? need(images->frame_count, "frame_count")(images->self, file, sequence, 0) : 0;
    if (frames == 0) {
        append(store, slot, missing_picture);
    } else {
        for (int32_t i = 0; i < frames; ++i) {
            append(store, slot, oa::boneyards::image_load(file, sequence, i, options));
        }
    }
    store.flags.entries[slot] = flags;
}

void AnimStatic::pulse(AnimStore store, const AnimHooks& h) {
    animation.elapsed = static_cast<int32_t>(static_cast<uint32_t>(animation.elapsed) + 1);
    if (animation.elapsed >= animation.interval) {
        animation.elapsed = 0;
        gui_advance_button_notify(store, h);
    }
}

void AnimStatic::gui_advance_button_notify(AnimStore store, const AnimHooks& h) {
    constexpr uint32_t sequence_finished = 0x1000;
    constexpr int32_t finished_notice = 200;
    auto& a = animation;
    auto& w = a.window;
    const auto state = static_cast<uint32_t>(w.state_index);
    const auto length = count<int32_t>(store.sequences.entries[state]);
    const auto next = static_cast<uint32_t>(a.frame) + 1;
    a.frame = static_cast<int32_t>(next);
    if (next >= length) {
        auto& flags = store.flags.entries[state];
        if (flags & repeat_sequence) {
            a.frame = 0;
        } else {
            flags |= sequence_finished;
            a.frame = static_cast<int32_t>(length) - 1;
        }
        if (w.parent) {
            need(h.notify_parent, "notify_parent")(h.context, w, finished_notice);
        }
    }
    // The parent can select another sequence while handling the notice.
    const auto& ui = need(h.acquire, "acquire")(h.context);
    const auto pictures = store.pictures[static_cast<uint32_t>(w.state_index)].entries;
    const auto image = pictures[static_cast<uint32_t>(a.frame)];
    present::core::ImageSlotHooks slots{};
    slots.context = h.context;
    slots.read = h.frame_delay;
    a.interval =
        static_cast<int32_t>(present::core::render_read_image_slot_field(ui, image, slots));
    need(h.unlock, "unlock")(h.context);
}

int32_t AnimStatic::set_interval(int32_t ticks) {
    const auto old = animation.interval;
    if (ticks > 0) {
        animation.interval = ticks;
    }
    return old;
}

int32_t AnimStatic::set_frames(const PictureInfo& picture, AnimStore store) {
    char name[sequence_bytes]{};
    if (picture.file.size() >= sizeof name) {
        exhausted("animation sequence name");
    }
    oa::base::text::copy_terminated(name, picture.file);
    const std::string_view stem{oa::base::text::cut_at_last_dot(name)};
    for (int32_t i = 0; i < animation.window.state_count; ++i) {
        const auto result = std::to_chars(name + stem.size(), name + sizeof name - 1, i);
        if (result.ec != std::errc{}) {
            exhausted("animation sequence name");
        }
        *result.ptr = '\0';
        set_state_frames(i, picture.file.c_str(), name, picture.options, repeat_sequence, store);
    }
    return 0;
}

bool AnimStatic::class_name_is(const char* name) {
    return oa::boneyards::names_equal("AnimStatic", name);
}

bool AnimStatic::draw(AnimStore store, const AnimHooks& h) {
    return draw_animation(animation, store, h, false);
}

uint8_t draw_dialog_backdrop(BackdropDialog& dialog, uint32_t& remaining, const AnimHooks& h) {
    auto& w = dialog.panel.window;
    if (dialog.panel.filled) {
        if (need(h.shown, "shown")(h.context, w)) {
            --remaining;
        }
        if (dialog.panel.filled && remaining == 0 && need(h.shown, "shown")(h.context, w)) {
            const auto brush = dialog.brush;
            const auto height = oa::boneyards::services_desktop_height();
            const auto width = oa::boneyards::services_desktop_width();
            oa::boneyards::color_fill(0, 0, width, height, brush);
        }
    }
    return need(h.background, "background")(h.context, w);
}

bool fit_game_desktop(KingdomsWindow& window, const AnimHooks& h) {
    const auto width = oa::boneyards::services_desktop_width();
    need(h.set_width, "set_width")(h.context, window, width);
    const auto height = oa::boneyards::services_desktop_height();
    need(h.set_height, "set_height")(h.context, window, height);
    return true;
}

void gui_bind_user_chat(
    KingdomsWindow& panel,
    std::istream& rows,
    const char* author,
    const char* message,
    int32_t width,
    const AnimHooks& h
) {
    if (!rows.fail()) {
        rows.rdbuf()->pubseekoff(0, std::ios::beg, std::ios::in);
    }
    auto& row = need(h.read_row, "read_row")(h.context, rows);
    auto* player = need(h.find, "find")(h.context, row, "ChatPlayerName", "Static");
    auto* body = h.find(h.context, row, "Message", "Static");
    if (!player || !body || !message) {
        return;
    }
    const auto delta = static_cast<uint32_t>(player->width) - static_cast<uint32_t>(width);
    if (author) {
        need(h.caption, "caption")(h.context, *player, author, chat_style);
        need(h.set_width, "set_width")(h.context, *player, width);
    } else {
        need(h.caption, "caption")(h.context, *player, "", 0);
    }
    body->left = static_cast<int32_t>(static_cast<uint32_t>(body->left) - delta);
    need(h.set_width, "set_width")(
        h.context, *body, static_cast<int32_t>(static_cast<uint32_t>(body->width) + delta)
    );
    h.caption(h.context, *body, message, chat_style);
    if (auto* child = h.find(h.context, panel, "UserChat", "ListBox")) {
        auto& list = *reinterpret_cast<KingdomsListBox*>(child);
        need(h.insert, "insert")(h.context, list, row);
        need(h.select, "select")(h.context, list, list.item_count);
    }
}

std::span<const std::string_view> not_implemented_anim_controls() noexcept {
    return {};
}
} // namespace oa::kingdoms::ui::gui
