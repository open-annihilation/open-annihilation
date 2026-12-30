// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "slider.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "window_store.hpp"

#include "oa/kingdoms/ui/gui/button_edit.hpp"
#include "oa/kingdoms/ui/gui/slider_list.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"

#include <algorithm>
#include <limits>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::screens_skirmish {
namespace {
using gui::panel::find_deep;

using formats::gui::Widget;
using gui::ToolkitAccess;
namespace rules = gui::toolkit_rules;
namespace ops = gui::toolkit_ops;

constexpr uint32_t left_held = 1;

/// Keeps the edges and thumb centre representable throughout a drag.
bool read_window(KingdomsWindow& out, const Widget& w, oa_ref32 parent) {
    if (w.width < 0 || w.height < 0 || w.x < 0 || w.y < 0 ||
        int64_t{w.x} + w.width > std::numeric_limits<int32_t>::max() ||
        int64_t{w.y} + w.height > std::numeric_limits<int32_t>::max())
        return false;
    out = {};
    out.parent = parent;
    out.left = w.x;
    out.top = w.y;
    out.width = w.width;
    out.height = w.height;
    out.state_index = w.state;
    out.state_count = w.state_count;
    out.enabled = w.enabled != 0;
    return true;
}

} // namespace

gui::ToolkitAccess Slider::access() {
    auto store = window_store(*this);
    store.name_text = [](void* p, oa_ref32 name) {
        return reinterpret_cast<char*>(p) + (name - 1);
    };
    gui::ToolkitHooks hooks{};
    hooks.context = this;
    hooks.contains = [](void* p, oa_ref32 id, int32_t x, int32_t y) {
        const auto a = static_cast<Slider*>(p)->access();
        return ops::window_default_contains(a.resolve<KingdomsWindow>(id), x, y, a);
    };
    hooks.notify = [](void* p, oa_ref32 id, const gui::WindowNotify* note) {
        auto& s = *static_cast<Slider*>(p);
        if (s.access().resolve<KingdomsWindow>(id) == &s.units.window)
            ops::slider_on_notify(&s.units, note, s.access());
    };
    hooks.track_pressed = [](void* p, oa_ref32 id) {
        const auto a = static_cast<Slider*>(p)->access();
        return a.captured() == a.resolve<KingdomsWindow>(id);
    };
    hooks.slider_set_value = [](void* p, oa_ref32 id, int32_t value) {
        auto& s = *static_cast<Slider*>(p);
        if (s.access().resolve<KingdomsSlider>(id) == &s.units)
            s.position(value);
    };
    return {store, hooks, store.reference_of(this, &desktop_)};
}

bool Slider::bind(Widget& slider) {
    auto* thumb = find_deep(slider, "sbutton");
    auto* inc = find_deep(slider, "incbutton");
    auto* dec = find_deep(slider, "decbutton");
    const auto a = access();
    const auto parent = a.reference(&units);
    panel_ = nullptr;
    desktop_ = {};
    units = {};
    if (!thumb || !inc || !dec || slider.maximum <= 0 || !read_window(units.window, slider, 0) ||
        !read_window(thumb_, *thumb, parent) || !read_window(inc_, *inc, parent) ||
        !read_window(dec_, *dec, parent))
        return false;
    horizontal_ = slider.width > slider.height;
    const auto origin = [&](const Widget& w) { return horizontal_ ? w.x : w.y; };
    const auto length = [&](const Widget& w) { return horizontal_ ? w.width : w.height; };
    const bool reversed = origin(*inc) < origin(*dec);
    const auto& first = reversed ? *inc : *dec;
    const auto& last = reversed ? *dec : *inc;
    if (int64_t{origin(first)} + length(first) + length(*thumb) >= origin(last))
        return false;
    children_ = {a.reference(&thumb_), a.reference(&inc_), a.reference(&dec_)};
    units.window.children_begin = a.reference(children_.data());
    units.window.children_end = units.window.children_begin + sizeof(children_);
    units.window.children_cap = units.window.children_end;
    units.window.name = a.reference(bar_name_);
    thumb_.name = a.reference(thumb_name_);
    inc_.name = a.reference(inc_name_);
    dec_.name = a.reference(dec_name_);
    a.set_range(units, slider.maximum);
    a.set_index(units, slider.value);
    a.set_page_step(units, slider.step);
    a.set_repeat_delay(units, rules::slider_repeat_delay);
    units.track_start = slider.track_start;
    units.track_end = slider.track_end;
    panel_ = &slider;
    return true;
}

KingdomsWindow* Slider::window(Widget& w) {
    if (&w == panel_)
        return &units.window;
    if (&w == find_deep(*panel_, "sbutton"))
        return &thumb_;
    if (&w == find_deep(*panel_, "incbutton"))
        return &inc_;
    if (&w == find_deep(*panel_, "decbutton"))
        return &dec_;
    return nullptr;
}

void Slider::paint() {
    panel_->state = units.window.state_index;
    panel_->maximum = units.maximum;
    panel_->value = units.value;
    for (auto& face : panel_->children) {
        if (const auto* record = window(face)) {
            face.state = record->state_index;
            face.x = record->left;
            face.y = record->top;
        }
    }
}

void Slider::range(int32_t maximum) {
    const auto a = access();
    if (maximum <= 0) {
        (void)release();
        ops::slider_disable(&units.window, a);
        position(0);
        return;
    }
    if (a.state(units) == rules::slider_disabled_state)
        ops::slider_enable(&units.window, a);
    a.set_list_range(&units, maximum);
    paint();
}

void Slider::layout(KingdomsListBox& list, std::span<KingdomsWindow> rows) {
    // The list, its rows and the slider have separate owners. Expose the
    // rows and their child slots after the slider's own records for this call.
    struct Storage {
        gui::ToolkitStore bar;
        KingdomsListBox& list;
        std::span<KingdomsWindow> rows;
        std::vector<oa_ref32> children;
    } storage{access().store(), list, rows, {}};

    constexpr oa_ref32 owner = sizeof(Slider) + 1;
    constexpr oa_ref32 first = owner + sizeof(KingdomsListBox);
    const auto slots = static_cast<oa_ref32>(first + rows.size_bytes());
    storage.children.reserve(rows.size() + 1);
    storage.children.push_back(window_reference(*this, &units));
    for (size_t i = 0; i < rows.size(); ++i) {
        storage.children.push_back(static_cast<oa_ref32>(first + i * sizeof(KingdomsWindow)));
        rows[i].parent = owner;
    }
    gui::ToolkitStore store{};
    store.context = &storage;
    store.bytes = [](void* p, oa_ref32 id) -> uint8_t* {
        auto& s = *static_cast<Storage*>(p);
        if (id < owner)
            return s.bar.bytes(s.bar.context, id);
        if (id < first)
            return reinterpret_cast<uint8_t*>(&s.list) + (id - owner);
        const auto offset = id - first;
        if (offset < s.rows.size_bytes())
            return reinterpret_cast<uint8_t*>(s.rows.data()) + offset;
        return reinterpret_cast<uint8_t*>(s.children.data()) + (offset - s.rows.size_bytes());
    };
    store.name_text = [](void* p, oa_ref32 name) {
        auto& bar = static_cast<Storage*>(p)->bar;
        return bar.name_text(bar.context, name);
    };
    store.reference_of = [](void* p, const void* byte) {
        auto& bar = static_cast<Storage*>(p)->bar;
        return bar.reference_of(bar.context, byte);
    };
    gui::ToolkitHooks hooks{};
    hooks.context = this;
    hooks.is_class = [](void* p, oa_ref32 id, const char* name) {
        auto& bar = *static_cast<Slider*>(p);
        return id == window_reference(bar, &bar.units) && std::string_view(name) == "Slider";
    };
    const auto window = list.window;
    list.window.children_begin = slots;
    list.window.children_end =
        static_cast<oa_ref32>(slots + storage.children.size() * sizeof(oa_ref32));
    list.window.children_cap = list.window.children_end;
    ops::list_layout(&list, ToolkitAccess(store, hooks));
    list.window = window;
    for (auto& row : rows)
        row.parent = window_reference(list, &list.window);
    panel_->enabled = units.window.enabled;
    paint();
}

void Slider::position(int32_t value) {
    ops::slider_set_index(&units, value, access());
    paint();
}

void Slider::point(int32_t code, int32_t along, std::optional<int32_t> across) {
    message_.code = code;
    message_.buttons = left_held;
    message_.x = horizontal_ ? along : across.value_or(static_cast<int32_t>(thumb_.left));
    message_.y = horizontal_ ? across.value_or(static_cast<int32_t>(thumb_.top)) : along;
}

bool Slider::press(Widget& child, int32_t along, std::optional<int32_t> across) {
    const auto a = access();
    if (!panel_ || !units.window.enabled || a.state(units) == rules::slider_disabled_state)
        return false;
    auto* target = window(child);
    if (!target || !child.enabled || a.state(*target) == ops::face::disabled)
        return false;
    point(ToolkitAccess::codes().left_down, along, across);
    if (target == &units.window) {
        if (!ops::slider_left_down(&units, &message_, a))
            return false;
    } else if (a.captured() != target) {
        a.capture(target);
        ops::window_set_state(target, ops::face::pressed, a);
        ops::window_notify_parent(target, rules::activated_code, 0, a);
    }
    paint();
    return true;
}

bool Slider::move(int32_t along, std::optional<int32_t> across) {
    const auto a = access();
    auto* target = a.captured();
    if (!target)
        return false;
    point(ToolkitAccess::codes().mouse_move, along, across);
    if (target == &units.window) {
        (void)ops::slider_mouse_move(&units, &message_, a);
    } else {
        (void)gui::sbutton_track_pointer(target, &message_, a);
    }
    paint();
    return true;
}

bool Slider::release() {
    const auto a = access();
    auto* target = a.captured();
    if (!target)
        return false;
    message_.code = ToolkitAccess::codes().left_up;
    message_.buttons = 0;
    if (target == &units.window) {
        (void)ops::slider_left_up(&units, a);
    } else {
        (void)gui::sbutton_handle_release(target, &message_, a);
    }
    paint();
    return true;
}

bool Slider::key(int32_t code) {
    const auto keys = rules::keys();
    if (!panel_ || !units.window.enabled || code < keys.page_up || code > keys.down)
        return false;
    const gui::WindowMessage key_down{ToolkitAccess::codes().key_down, code, 0, 0, 0};
    return ops::slider_key_down(
        &units,
        &key_down,
        keys,
        rules::slider_disabled_state,
        ToolkitAccess::codes().key_down,
        access()
    );
}

} // namespace oa::kingdoms::ui::screens_skirmish
