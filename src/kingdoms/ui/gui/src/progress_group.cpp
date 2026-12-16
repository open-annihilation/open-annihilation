// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Progress bars, group boxes, and the desktop list that holds their windows.

#include "oa/kingdoms/ui/gui/progress_group.hpp"

#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <istream>
#include <ostream>

namespace oa::kingdoms::ui::gui {
namespace ops = oa::boneyards::ops;

namespace {

constexpr int32_t progress_direction_version = 2;
constexpr int32_t group_box_version = 1;
constexpr const char* progress_names[] = {"Disabled", "Left Side", "Center", "Right Side"};

template <class T>
T required(T service, const char* name) {
    if (!service) {
        not_implemented(name);
    }
    return service;
}

/// The separator consumes the field width even on a failed stream. A newline that
/// cannot be written sets badbit before the base widget sees the stream.
void finish_widget_line(std::ostream& out) {
    if (out.good()) {
        out.put('\n').flush();
    } else {
        out.width(0);
        out.setstate(std::ios::badbit);
    }
}

bool low_byte(int32_t value) {
    return static_cast<uint8_t>(value) != 0;
}

oa_ref32 read_word(const ProgressGroupServices& services, oa_ref32 address) {
    return required(services.read_word, "read word")(services.context, address);
}

void write_word(const ProgressGroupServices& services, oa_ref32 address, oa_ref32 value) {
    required(services.write_word, "write word")(services.context, address, value);
}

/// The next list slot. A step that would pass `end` ends the program.
oa_ref32 slot_after(oa_ref32 at, oa_ref32 end, const char* list) {
    if (at > end || end - at < 4) {
        not_implemented(list);
    }
    return at + 4;
}

int32_t state_word(const ProgressGroupServices& services, oa_ref32 begin, int32_t index) {
    const oa_ref32 at = begin + static_cast<oa_ref32>(index) * 4u;
    return static_cast<int32_t>(read_word(services, at));
}

} // namespace

std::span<const std::string_view> not_implemented_progress_group() noexcept {
    return {};
}

void progress_set_value(KingdomsProgress& self, int32_t amount) noexcept {
    if (amount >= 0 && amount <= self.range) {
        self.value = amount;
    }
}

KingdomsProgress& progress_construct(
    KingdomsProgress& self, const ProgressGroupServices& services, const ToolkitHooks& hooks
) {
    required(services.gadget_construct, "gadget construct")(services.context, self);
    self.value = 0;
    self.block_after_value = 1;
    self.range = 100;
    self.reverse = 0;
    const ToolkitAccess access(services.store, hooks);
    ops::window_set_state_count(&self.window, 4, access);
    ops::window_set_state(&self.window, 1, access);
    self.window.hittable = 0;
    return self;
}

KingdomsProgress&
progress_load(KingdomsProgress& self, std::istream& file, const ProgressGroupServices& services) {
    int32_t version{};
    int32_t value{};
    file >> version;
    if (file >> value) {
        self.value = value;
    }
    if (file >> value) {
        self.block_after_value = value;
    }
    if (file >> value) {
        self.range = value;
    }
    if (version < progress_direction_version) {
        self.reverse = 0;
    } else {
        bool reverse{};
        if (file >> reverse) {
            self.reverse = static_cast<uint8_t>(reverse);
        }
    }
    required(services.load_gadget, "load gadget")(services.context, self, file);
    return self;
}

void progress_write(
    KingdomsProgress& self, std::ostream& out, const ProgressGroupServices& services
) {
    if (out.good()) {
        out << progress_direction_version << ' ' << self.value << ' ' << self.block_after_value
            << ' ' << self.range << ' ' << static_cast<bool>(self.reverse) << ' ';
    }
    finish_widget_line(out);
    required(services.write_gadget, "write gadget")(services.context, self, out);
}

bool progress_class_name_is(const char* name) noexcept {
    return ops::is_class_named(name, "Progress");
}

int32_t progress_state_index_for_name(
    const KingdomsProgress& bar, const char* name, const ToolkitAccess& access
) {
    return ops::window_plain_state_index(&bar, name, progress_names, 4, access);
}

const char*
progress_state_name(const KingdomsProgress& bar, int32_t index, const ToolkitAccess& access) {
    return ops::window_plain_state_name(&bar, index, progress_names, 4, access);
}

bool group_box_class_name_is(const char* name) noexcept {
    return ops::is_class_named(name, "GroupBox");
}

void group_box_forward_message(
    KingdomsGroupBox& box, const WindowNotify* note, const ToolkitAccess& access
) {
    ops::forward_notify(&box, note, access);
}

KingdomsWindow* group_box_cycle_focus(
    KingdomsGroupBox& box, KingdomsWindow* from, bool backwards, const ToolkitAccess& access
) {
    return ops::group_box_focus_target(&box, from, backwards, access);
}

oa_ref32 group_box_hit_test_children(
    KingdomsGroupBox& box, int32_t x, int32_t y, const ProgressGroupServices& services
) {
    if (!ops::window_is_shown(&box, ToolkitAccess(services.store, {}))) {
        return 0;
    }
    if (!low_byte(required(services.contains, "contains")(services.context, box, x, y))) {
        return 0;
    }
    const oa_ref32 begin = box.children_begin;
    const oa_ref32 end = box.children_end;
    if (begin == 0 || ((end - begin) & 0xfffffffc) == 0 || begin == end) {
        return 0;
    }
    oa_ref32 hit = 0;
    for (oa_ref32 at = begin; at != box.children_end;) {
        const oa_ref32 child = read_word(services, at);
        at = slot_after(at, box.children_end, "group children");
        if (child == 0) {
            continue;
        }
        const oa_ref32 found =
            required(services.child_hit, "child hit")(services.context, child, x, y);
        if (found != 0) {
            hit = found;
        }
    }
    return hit;
}

oa_ref32 group_box_child_at_point(
    KingdomsGroupBox& box, int32_t x, int32_t y, const ProgressGroupServices& services
) {
    if (!low_byte(required(services.contains, "contains")(services.context, box, x, y))) {
        return 0;
    }
    const oa_ref32 begin = box.children_begin;
    const oa_ref32 end = box.children_end;
    if (begin == 0 || ((end - begin) & 0xfffffffc) == 0 || begin == end) {
        return 0;
    }
    oa_ref32 hit = 0;
    for (oa_ref32 at = begin; at != box.children_end;) {
        const oa_ref32 child = read_word(services, at);
        at = slot_after(at, box.children_end, "group children");
        const oa_ref32 found =
            required(services.child_at, "child at")(services.context, child, x, y);
        if (found != 0) {
            hit = found;
        }
    }
    return hit;
}

void group_box_draw(KingdomsGroupBox& box, const ProgressGroupServices& services) {
    if (ops::window_is_shown(&box, ToolkitAccess(services.store, {}))) {
        const int32_t frame = state_word(services, box.frame_begin, box.state_index);
        const int32_t text = state_word(services, box.text_begin, box.state_index);
        if (frame > -1) {
            required(services.draw_image, "draw image")(
                services.context, box.left, box.top, box.width, box.height, frame
            );
        } else if (box.brush_id > -1) {
            required(services.fill_rect, "fill rect")(
                services.context, box.left, box.top, box.width, box.height, box.brush_id
            );
        }
        if (text > -1) {
            required(services.draw_text, "draw text")(
                services.context, box.font_id, box.left, box.top, box.width, box.height, text
            );
        }
        required(services.draw_children, "draw children")(services.context, box);
    }
    (void)ops::window_plain_draw(&box);
}

KingdomsGroupBox&
group_box_load(KingdomsGroupBox& box, std::istream& file, const ProgressGroupServices& services) {
    int32_t version{};
    file >> version;
    required(services.load_panel, "load panel")(services.context, box, file);
    required(services.clear_brush, "clear brush")(services.context, box);
    return box;
}

void group_box_write(
    KingdomsGroupBox& box, std::ostream& out, const ProgressGroupServices& services
) {
    if (out.good()) {
        out << group_box_version << ' ';
    }
    finish_widget_line(out);
    required(services.write_panel, "write panel")(services.context, box, out);
}

const char* property_name(int32_t index) {
    static constexpr const char* names[] = {
        "x",
        "y",
        "width",
        "height",
        "visible",
        "accepts focus",
        "name",
        "parent",
        "cursor",
        "image",
        "string",
        "sound",
        "value",
        "step",
        "range",
        "accepts children",
    };
    return names[index];
}

void destroy_child_windows(KingdomsUiBlock& desktop, const ProgressGroupServices& services) {
    while (desktop.begin != 0 && ((desktop.end - desktop.begin) & 0xfffffffc) != 0) {
        const oa_ref32 window = read_word(services, desktop.begin);
        // A null window is not advanced.
        if (window == 0) {
            continue;
        }
        required(services.detach, "detach")(services.context, window);
        required(services.destroy_window, "destroy window")(services.context, window, 1);
    }
    required(services.release_list, "release desktop list")(services.context, desktop.begin);
    desktop.begin = 0;
    desktop.end = 0;
    desktop.cap = 0;
}

void ToolkitAccess::gui_set_top_and_width(int32_t width, int32_t height) const {
    auto* desktop = required(resolve<KingdomsUiBlock>(desktop_), "desktop");
    set_desktop_word(toolkit_rules::desktop_width_word, width);
    set_desktop_word(toolkit_rules::desktop_height_word, height);
    ops::desktop_tick(desktop, *this);
}

void raise_window(
    KingdomsUiBlock& desktop, oa_ref32 window, const ProgressGroupServices& services
) {
    if (window == 0) {
        return;
    }
    const oa_ref32 end = desktop.end;
    oa_ref32 at = desktop.begin;
    while (at != end) {
        if (read_word(services, at) == window) {
            break;
        }
        at = slot_after(at, end, "desktop windows");
    }
    if (at == end) {
        return;
    }
    for (oa_ref32 tail = at; tail + 4 != end;) {
        write_word(services, tail, read_word(services, tail + 4));
        tail = slot_after(tail, end, "desktop windows");
    }
    const oa_ref32 new_end = end - 4;
    const int32_t shifted = static_cast<int32_t>(desktop.cap - new_end) >> 2;
    if (static_cast<uint32_t>(shifted) < 1) {
        not_implemented("desktop windows");
    }
    write_word(services, new_end, window);
}

oa_ref32 find_window_by_name(
    KingdomsUiBlock& desktop, oa_ref32 title, oa_ref32 group, const ProgressGroupServices& services
) {
    if (title == 0) {
        return 0;
    }
    const oa_ref32 begin = desktop.begin;
    const oa_ref32 end = desktop.end;
    if (begin == 0 || ((end - begin) & 0xfffffffc) == 0 || begin == end) {
        return 0;
    }
    for (oa_ref32 at = begin; at != end;) {
        const oa_ref32 window = read_word(services, at);
        at = slot_after(at, end, "desktop windows");
        if (window == 0) {
            continue;
        }
        const int32_t named =
            required(services.is_named, "is named")(services.context, window, title);
        if (group == 0) {
            if (static_cast<uint8_t>(named) != 0) {
                return window;
            }
        } else if (
            static_cast<uint8_t>(named) != 0 &&
            static_cast<uint8_t>(
                required(services.is_class, "is class")(services.context, window, group)
            ) != 0
        ) {
            return window;
        }
        const oa_ref32 found =
            required(services.find_child, "find child")(services.context, window, title, group);
        if (found != 0) {
            return found;
        }
    }
    return 0;
}

} // namespace oa::kingdoms::ui::gui
