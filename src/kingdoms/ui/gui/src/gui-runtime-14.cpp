// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window records: names, brushes, focus, and the stream loader.

#include "oa/kingdoms/ui/gui/window_record.hpp"

#include "oa/boneyards/routing.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/sim/order_scheduler.hpp"

#include <cstdlib>
#include <memory>

namespace oa::kingdoms::ui::gui {
namespace ops = oa::boneyards::ops;

namespace {

constexpr int32_t k_no_handle = -1;
constexpr uint32_t k_link_in_sum = 0x100;
constexpr int32_t k_text_style = 0;
constexpr int32_t k_first_help_version = 2;
constexpr int32_t k_name_skip_limit = 0x7fffffff;
constexpr uint8_t k_fold_base = 'A';
constexpr uint8_t k_fold_span = 26;
constexpr uint8_t k_fold_add = 'a' - 'A';

/// Resolves the desktop and the windows through their owner's store.
ToolkitAccess access_of(const DesktopRecords& records) {
    return ToolkitAccess(records.store, records.hooks, records.desktop);
}

/// Requires a service only on paths that use it.
template <typename Call>
Call required(Call call, const char* name) {
    if (!call) {
        not_implemented(name);
    }
    return call;
}

/// Folds A through Z into the matching lower-case letter. Other bytes stay.
uint8_t fold_letter(uint8_t value) {
    uint8_t shifted = static_cast<uint8_t>(value - k_fold_base);
    if (shifted < k_fold_span) {
        shifted = static_cast<uint8_t>(shifted + k_fold_add);
    }
    return static_cast<uint8_t>(shifted + k_fold_base);
}

/// Whether the two texts match, with A through Z folded.
bool same_name(const char* catalog_name, const char* query) {
    const auto* catalog_bytes = reinterpret_cast<const uint8_t*>(catalog_name);
    const auto* query_bytes = reinterpret_cast<const uint8_t*>(query);
    for (;;) {
        const uint8_t query_byte = *query_bytes;
        const uint8_t catalog_byte = *catalog_bytes;
        ++query_bytes;
        ++catalog_bytes;
        if (query_byte != catalog_byte && fold_letter(query_byte) != fold_letter(catalog_byte)) {
            return false;
        }
        if (query_byte == 0) {
            return true;
        }
    }
}

/// True when `text` is missing or its first byte is zero.
bool empty_text(const char* text) {
    return text == nullptr || text[0] == 0;
}

/// Extracts a number into an aligned local before updating a packed record.
int32_t number(std::istream& stream) {
    int32_t value{};
    stream >> value;
    return value;
}

/// The four saved switches are formatted boolean values.
bool read_switch(std::istream& stream) {
    bool value{};
    stream >> value;
    return value;
}

/// Reads a counted name, including spaces, into storage owned by the screen.
void read_name(KingdomsWindow& window, std::istream& stream, const ToolkitAccess& access) {
    const int32_t count = number(stream);
    if (count < 0) {
        not_implemented("negative window name length");
    }
    if (count == 0) {
        window.name = 0;
        return;
    }
    std::unique_ptr<char[], decltype(&std::free)> text(
        static_cast<char*>(std::malloc(static_cast<size_t>(count) + 1)), &std::free
    );
    if (!text) {
        not_implemented("window name allocation");
    }
    stream.ignore(k_name_skip_limit, ' ');
    stream.read(text.get(), count);
    text[static_cast<size_t>(stream.gcount())] = '\0';
    access.set_name(window, text.release());
}

} // namespace

int32_t gui_sum_flagged_links(const KingdomsUnit& unit, const UnitLinkReader& links, uint32_t id) {
    return oa::sim::order_scheduler::queued_count(id, [&](auto&& visit) {
        for (oa_ref32 link : {unit.node_list, unit.flagged_node_list}) {
            while (link != 0) {
                uint32_t marks{}, parameter{};
                int32_t amount{};
                link = required(links.read, "read order piece")(
                    links.context, link, marks, parameter, amount
                );
                visit((marks & k_link_in_sum) != 0, parameter, amount);
            }
        }
    });
}

uint32_t gui_find_id_for_name(const char* name, oa_ref32 catalog, const ToolkitStore& store) {
    if (!name || !catalog) {
        return 0;
    }
    const ToolkitAccess access(store, {});
    const auto* names = access.resolve<NameCatalog>(catalog);
    for (oa_ref32 cursor = names->begin; cursor < names->end; cursor += sizeof(NameId)) {
        const auto* entry = access.resolve<NameId>(cursor);
        if (same_name(access.resolve<char>(entry->name), name)) {
            return entry->id;
        }
    }
    return 0;
}

void util_set_active_child(
    const DesktopRecords& records, KingdomsWindow& window, KingdomsWindow* parent
) {
    ops::window_set_parent(&window, parent, toolkit_rules::append_child, access_of(records));
}

void gui_set_brush(
    const DesktopRecords& records,
    KingdomsWindow& window,
    uint8_t r,
    uint8_t g,
    uint8_t b,
    uint8_t a
) {
    ops::window_set_color(&window, r, g, b, a, access_of(records));
}

void gui_clear_brush(KingdomsWindow& window, const DesktopRecords& records) {
    if (window.brush_id >= 0) {
        access_of(records).release_color(window.brush_id);
    }
    window.brush_id = k_no_handle;
}

void gui_set_widget_cursor(
    KingdomsWindow& window,
    const char* first,
    const char* second,
    CursorCalls* cursors,
    const WindowHooks& hooks
) {
    if (empty_text(first)) {
        window.cursor_id = k_no_handle;
    } else if (empty_text(second)) {
        window.cursor_id = gui_load_cursor_by_name(cursors, first);
    } else {
        window.cursor_id =
            required(hooks.load_cursor_pair, "load cursor pair")(hooks.context, first, second);
    }
}

void util_set_handle_ref(const DesktopRecords& records, KingdomsWindow& window, int32_t font) {
    ops::window_set_font_handle(&window, font, access_of(records));
}

void gui_set_widget_font(
    KingdomsWindow& window,
    oa_ref32 file,
    uint32_t color,
    const DesktopRecords& records,
    KingdomsFontHandler* fonts,
    const DesktopServiceHooks& hooks
) {
    if (window.font_id >= 0) {
        access_of(records).release_font(window.font_id);
    }
    window.font_id = gui_load_font_with_color(fonts, file, color, hooks);
}

void gui_clamp_widget_in_parent(
    const DesktopRecords& records, KingdomsWindow& window, int32_t x, int32_t y
) {
    ops::window_move_to(&window, x, y, toolkit_rules::desktop_margin, access_of(records));
}

bool window_class_name_is(const char* name) {
    return ops::is_class_named(name, boneyards::class_name::window);
}

void window_raise(const DesktopRecords& records, KingdomsWindow& window) {
    ops::window_default_raise(&window, access_of(records));
}

KingdomsWindow*
window_hit(const DesktopRecords& records, KingdomsWindow& window, int32_t x, int32_t y) {
    return ops::window_hit_test(&window, x, y, access_of(records));
}

KingdomsWindow*
window_child_at(const DesktopRecords& records, KingdomsWindow& window, int32_t x, int32_t y) {
    return ops::window_default_child_at(&window, x, y, access_of(records));
}

KingdomsWindow* window_focus_target(
    const DesktopRecords& records, KingdomsWindow& window, KingdomsWindow* from, bool backwards
) {
    return ops::window_default_focus_target(
        &window, from, backwards, toolkit_rules::focus_parent_ask, access_of(records)
    );
}

KingdomsWindow* window_named(
    const DesktopRecords& records, KingdomsWindow& root, const char* name, const char* kind
) {
    return ops::window_find_named(&root, name, kind, access_of(records));
}

bool window_key_down(
    const DesktopRecords& records, KingdomsWindow& window, const WindowMessage* message
) {
    return ops::window_default_key_down(
        &window, message, toolkit_rules::keys(), access_of(records)
    );
}

bool window_key_down(
    const DesktopRecords& records, KingdomsWindow& window, const WindowMessage& message
) {
    return window_key_down(records, window, &message);
}

void gui_set_named_state_frame(
    KingdomsWindow& window,
    const char* name,
    const char* text,
    int32_t option,
    const WindowHooks& hooks
) {
    if (empty_text(name)) {
        return;
    }
    const int32_t index = required(hooks.state_index, "state index")(hooks.context, window, name);
    gui_set_slot_string(window, index, text, option, hooks);
}

void gui_set_state_text(
    const DesktopRecords& records,
    KingdomsWindow& window,
    int32_t index,
    const char* text,
    int32_t style
) {
    ops::window_set_state_text(&window, index, text, style, access_of(records));
}

void gui_set_named_state_text(
    KingdomsWindow& window,
    const char* name,
    const char* text,
    int32_t style,
    const WindowHooks& hooks,
    const DesktopRecords& records
) {
    if (empty_text(name)) {
        return;
    }
    const int32_t index = required(hooks.state_index, "state index")(hooks.context, window, name);
    gui_set_state_text(records, window, index, text, style);
}

void gui_set_widget_text(KingdomsWindow& window, const char* text, const DesktopRecords& records) {
    const auto access = access_of(records);
    if (window.help_text != k_no_handle) {
        access.release_text(window.help_text);
    }
    window.help_text = empty_text(text) ? k_no_handle : access.create_text(text, k_text_style);
}

void gui_set_state_sample(
    KingdomsWindow& window,
    int32_t index,
    const char* name,
    const DesktopRecords& records,
    const WindowHooks& hooks
) {
    if (index < 0 || index >= window.state_count) {
        return;
    }
    const auto access = access_of(records);
    const int32_t old = access.sound_at(window, index);
    if (old >= 0) {
        access.release_sound(old);
    }
    const int32_t sound = empty_text(name)
                              ? k_no_handle
                              : required(hooks.load_sound, "load sound")(hooks.context, name);
    access.set_sound_at(window, index, sound);
}

KingdomsWindow& window_load_from_stream(
    KingdomsWindow& window,
    std::istream& stream,
    const WindowLoadSource& source,
    const DesktopRecords& records
) {
    const auto access = access_of(records);
    const int32_t version = number(stream);
    window.left = number(stream);
    window.top = number(stream);
    window.width = number(stream);
    window.height = number(stream);
    window.enabled = read_switch(stream);
    window.hittable = read_switch(stream);
    window.active = read_switch(stream);
    (void)read_switch(stream);
    window.close = 0;
    window.brush_id = gui_load_color_stream(source.brushes, &stream);
    window.cursor_id = gui_load_cursor_stream(source.cursors, &stream);
    window.font_id = gui_load_font_stream(source.fonts, &stream);
    read_name(window, stream, access);
    window.parent = 0;
    window.state_index = number(stream);
    const int32_t states = number(stream);
    window.state_count = 0;
    ops::window_set_state_count(&window, states, access);

    const int32_t frames = number(stream);
    if (frames != window.state_count) {
        access.resize_images(window, window.state_count, frames);
    }
    for (int32_t i = 0; i < frames; ++i) {
        access.set_image_at(
            window, i, gui_read_frame_id(source.pictures, stream, source.resources)
        );
    }
    const int32_t texts = number(stream);
    if (texts != window.state_count) {
        access.resize_texts(window, window.state_count, texts);
    }
    for (int32_t i = 0; i < texts; ++i) {
        access.set_text_at(window, i, gui_read_text_id(source.texts, stream, source.resources));
    }
    const int32_t sounds = number(stream);
    if (sounds != window.state_count) {
        access.resize_sounds(window, window.state_count, sounds);
    }
    for (int32_t i = 0; i < sounds; ++i) {
        access.set_sound_at(
            window, i, gui_read_sound_id(source.sounds, source.stream_ref, source.desktop)
        );
    }
    window.help_text = version < k_first_help_version
                           ? k_no_handle
                           : gui_read_text_id(source.texts, stream, source.resources);
    const int32_t children = number(stream);
    for (int32_t i = 0; i < children; ++i) {
        auto* child = required(source.read_child, "read child")(source.context, stream);
        if (!child) {
            not_implemented("child window");
        }
        util_set_active_child(records, *child, &window);
    }
    if (window.active) {
        access.desktop_focus(&window);
    }
    return window;
}
} // namespace oa::kingdoms::ui::gui
