// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "widget_desk.hpp"

#include "menu_controls.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace oa::kingdoms::app {
namespace {
namespace gui = ui::gui;
using formats::gui::Kind;
using formats::gui::Widget;
} // namespace

WidgetDesk::WidgetDesk(Widget& root, int32_t width, int32_t height, uint32_t root_bytes) {
    bind();
    desktop_ = allocate(sizeof(KingdomsUiBlock));
    auto& desk = *reinterpret_cast<KingdomsUiBlock*>(at(desktop_));
    desk.leading[gui::toolkit_rules::desktop_width_word] = width;
    desk.leading[gui::toolkit_rules::desktop_height_word] = height;
    root_ = build(root, 0, root_bytes);
}

gui::DesktopRecords WidgetDesk::records() const {
    return {store_, hooks_, desktop_};
}

oa_ref32 WidgetDesk::allocate(uint32_t size) {
    const uint32_t rounded = (size + 3U) & ~3U;
    if (used_ + rounded > arena_bytes)
        throw std::runtime_error("The screen has more controls than its records hold.");
    const oa_ref32 reference = arena_base + used_;
    std::memset(arena_->data() + used_, 0, rounded);
    used_ += rounded;
    return reference;
}

uint8_t* WidgetDesk::at(oa_ref32 reference) {
    if (reference < arena_base && outside_)
        return outside_(outside_context_, reference);
    if (reference < arena_base || reference - arena_base >= used_)
        throw std::runtime_error("A screen reference is outside its records.");
    return arena_->data() + (reference - arena_base);
}

KingdomsWindow& WidgetDesk::window(oa_ref32 reference) {
    return *reinterpret_cast<KingdomsWindow*>(at(reference));
}

Widget* WidgetDesk::widget(oa_ref32 reference) {
    for (auto& [ref, item] : windows_)
        if (ref == reference)
            return item;
    return nullptr;
}

oa_ref32 WidgetDesk::reference(const void* record) const {
    const auto* base = arena_->data();
    const auto* address = static_cast<const uint8_t*>(record);
    if (address < base || address >= base + used_)
        return 0;
    return arena_base + static_cast<oa_ref32>(address - base);
}

int32_t WidgetDesk::picture(const char* file, const char* sequence, int32_t frame, int32_t flags) {
    formats::gui::Frame named{};
    named.kind = 1;
    named.gaf = {static_cast<int32_t>(std::strlen(file)), file};
    named.sequence = {static_cast<int32_t>(std::strlen(sequence)), sequence};
    named.frame = frame;
    named.flag = flags;
    pictures_.push_back(named);
    return static_cast<int32_t>(pictures_.size() - 1);
}

oa_ref32 WidgetDesk::build(Widget& item, oa_ref32 parent, uint32_t bytes) {
    const oa_ref32 ref = allocate(bytes);
    windows_.emplace_back(ref, &item);
    // Slots for each state's picture and caption, empty to start.
    const auto states = static_cast<uint32_t>(std::max(2, item.state_count));
    const oa_ref32 frames = allocate(states * 4U);
    const oa_ref32 captions = allocate(states * 4U);
    std::memset(at(frames), 0xff, states * 4U);
    std::memset(at(captions), 0xff, states * 4U);
    const auto count = static_cast<uint32_t>(item.children.size());
    const oa_ref32 children = count ? allocate(count * 4U) : 0;
    auto& w = window(ref);
    w.left = item.x;
    w.top = item.y;
    w.width = item.width;
    w.height = item.height;
    w.enabled = static_cast<uint8_t>(item.enabled);
    w.hittable = static_cast<uint8_t>(item.hittable);
    w.brush_id = w.cursor_id = w.font_id = -1;
    w.help_text = -1;
    w.parent = parent;
    w.state_index = item.state;
    w.state_count = item.state_count;
    w.frame_begin = frames;
    w.frame_end = w.frame_cap = frames + states * 4U;
    w.text_begin = captions;
    w.text_end = w.text_cap = captions + states * 4U;
    w.calls = static_cast<oa_ref32>(item.kind);
    if (!item.name.text.empty()) {
        const auto size = static_cast<uint32_t>(item.name.text.size() + 1);
        w.name = allocate(size);
        std::memcpy(at(w.name), item.name.text.c_str(), size);
    }
    w.children_begin = children;
    w.children_end = w.children_cap = children + count * 4U;
    for (uint32_t i = 0; i < count; ++i) {
        const oa_ref32 child = build(item.children[i], ref, sizeof(KingdomsWindow));
        std::memcpy(at(children + i * 4U), &child, sizeof child);
    }
    return ref;
}

void WidgetDesk::bind() {
    store_.context = this;
    store_.bytes = [](void* p, oa_ref32 ref) { return static_cast<WidgetDesk*>(p)->at(ref); };
    store_.reference_of = [](void* p, const void* byte) {
        return static_cast<WidgetDesk*>(p)->reference(byte);
    };
    store_.allocate = [](void* p, uint32_t size) {
        return static_cast<WidgetDesk*>(p)->allocate(size);
    };
    store_.release = [](void*, oa_ref32) {};
    store_.name_text = [](void* p, oa_ref32 ref) {
        return reinterpret_cast<char*>(static_cast<WidgetDesk*>(p)->at(ref));
    };
    store_.copy_name = [](void* p, const char* text) -> oa_ref32 {
        auto& self = *static_cast<WidgetDesk*>(p);
        const auto size = static_cast<uint32_t>(std::strlen(text) + 1);
        const auto ref = self.allocate(size);
        std::memcpy(self.at(ref), text, size);
        return ref;
    };
    hooks_.context = this;
    hooks_.is_class = [](void* p, oa_ref32 ref, const char* name) {
        const auto kind = static_cast<Kind>(static_cast<WidgetDesk*>(p)->window(ref).calls);
        return (kind == Kind::group_box && same_name(name, "GroupBox")) ||
               (kind == Kind::static_widget && same_name(name, "Static")) ||
               (kind == Kind::check_box && same_name(name, "CheckBox")) ||
               (kind == Kind::button && same_name(name, "Button")) || same_name(name, "Window");
    };
    hooks_.notify = [](void* p, oa_ref32 ref, const gui::WindowNotify* note) {
        const auto& self = *static_cast<WidgetDesk*>(p);
        if (self.notice_ && note)
            self.notice_(self.notice_context_, ref, *note);
    };
    hooks_.create_text = [](void* p, const char* text, int32_t style) {
        auto& texts = static_cast<WidgetDesk*>(p)->texts_;
        texts.emplace_back(text, style);
        return static_cast<int32_t>(texts.size() - 1);
    };
    hooks_.release_text = [](void*, int32_t) {};
    hooks_.add_image = [](void*, int32_t) {};
    hooks_.release_image = [](void*, int32_t) {};
    hooks_.add_font = [](void*, int32_t) {};
    hooks_.release_font = [](void*, int32_t) {};
}

void WidgetDesk::apply() {
    const gui::ToolkitAccess access(store_, hooks_, desktop_);
    for (auto& [ref, item] : windows_) {
        const auto& w = window(ref);
        item->x = w.left;
        item->y = w.top;
        item->enabled = w.enabled;
        item->state = w.state_index;
        for (int32_t state = 0; state < w.state_count; ++state) {
            const auto slot = static_cast<size_t>(state);
            const int32_t text = access.text_at(w, state);
            if (text >= 0) {
                if (item->texts.size() <= slot)
                    item->texts.resize(slot + 1);
                auto& caption = item->texts[slot];
                const auto& [words, style] = texts_.at(static_cast<size_t>(text));
                caption.text.text = cross_platform_caption(words);
                caption.text.length = static_cast<int32_t>(caption.text.text.size());
                caption.alignment = style;
            }
            const int32_t image = access.image_at(w, state);
            if (image >= 0 && static_cast<size_t>(image) < pictures_.size()) {
                if (item->frames.size() <= slot)
                    item->frames.resize(slot + 1);
                item->frames[slot] = pictures_[static_cast<size_t>(image)];
            }
        }
    }
}

oa_ref32 WidgetDesk::control_at(int32_t x, int32_t y) {
    oa_ref32 found = 0;
    const auto visit = [&](auto&& self, oa_ref32 ref) -> void {
        const auto& w = window(ref);
        if (!w.enabled)
            return;
        if (x >= w.left && x < w.left + w.width && y >= w.top && y < w.top + w.height)
            found = ref;
        for (oa_ref32 at_child = w.children_begin; at_child < w.children_end; at_child += 4) {
            oa_ref32 child{};
            std::memcpy(&child, this->at(at_child), sizeof child);
            self(self, child);
        }
    };
    visit(visit, root_);
    return found;
}

void WidgetDesk::flatten(Widget& into, const Widget& item) {
    for (const auto& child : item.children) {
        if (!child.enabled)
            continue;
        Widget shown = child;
        shown.children.clear();
        if (shown.kind == Kind::group_box && shown.state >= 0 &&
            static_cast<size_t>(shown.state) < shown.texts.size() &&
            !shown.texts[static_cast<size_t>(shown.state)].text.text.empty())
            shown.kind = Kind::static_widget;
        if (shown.font.name.text.empty()) {
            shown.font.name.text = std::string(ui::text::fonts::default_font_file);
            shown.font.name.length = static_cast<int32_t>(shown.font.name.text.size());
        }
        into.children.push_back(std::move(shown));
        flatten(into, child);
    }
}

} // namespace oa::kingdoms::app
