// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/boneyards/toolkit.hpp"
#include "oa/ui/toolkit/drawing.hpp"

namespace oa::boneyards::detail {

/// Window fields and services shared by the base and widget draws.
struct DrawAccess {
    static constexpr ops::DrawRules draw_rules{
        ops::ControlSlots::by_state,
        ops::CaptionRead::after_face,
        ops::LabelWidth::remaining,
        ops::EmptyRange::skip,
        ops::EditChildren::always,
        text_style::left
    };

    /// The base of a control.
    template <class T>
    Window& window_of(T& self) const {
        return self.base;
    }

    /// Left edge.
    int32_t x(const Window& self) const { return self.x; }

    /// Top edge.
    int32_t y(const Window& self) const { return self.y; }

    /// Width in pixels.
    int32_t width(const Window& self) const { return self.width; }

    /// Height in pixels.
    int32_t height(const Window& self) const { return self.height; }

    /// Parent window, or null at the root.
    Window* parent(const Window* self) const { return self->parent; }

    /// Local visibility.
    uint8_t shown(const Window* self) const { return self->visible; }

    /// Keyboard focus.
    uint8_t focused(const Window& self) const { return self.focused; }

    /// Background brush.
    int32_t color(const Window& self) const { return self.color; }

    /// Caption font.
    int32_t font(const Window& self) const { return self.font; }

    /// Current visual state.
    int32_t state(const Window& self) const { return self.states.current; }

    /// Available visual states.
    int32_t state_count(const Window& self) const { return self.states.count; }

    /// Missing resource.
    int32_t empty_handle() const { return k_no_handle; }

    /// Live child count.
    int32_t child_count(const Window* self) const { return self->children.count; }

    /// Child in drawing order.
    Window* child_at(const Window* self, int32_t index) const {
        return self->children.items[index];
    }

    /// Image of one state.
    int32_t image_at(const Window& self, int32_t index) const { return self.states.images[index]; }

    /// Caption of one state.
    int32_t text_at(const Window& self, int32_t index) const { return self.states.texts[index]; }

    /// Paints a state image.
    void draw_image(int32_t x, int32_t y, int32_t width, int32_t height, int32_t image) const {
        image_draw(x, y, width, height, image);
    }

    /// Fills a rectangle.
    void fill_color(int32_t x, int32_t y, int32_t width, int32_t height, int32_t color) const {
        color_fill(x, y, width, height, color);
    }

    /// Sends a draw to each live child.
    void draw_children(Window* w) const { window_draw_children(w); }

    /// Frames the focused control.
    void focus_frame(ops::FrameRect r) const { draw_focus_frame(r.x, r.y, r.width, r.height); }

    /// Paints a caption by handle.
    void draw_label(Handle font, ops::FrameRect r, Handle text) const {
        text_draw(font, r.x, r.y, r.width, r.height, text);
    }

    /// Gives modern chat the first chance to draw a static label.
    bool custom_label(Window* w, Handle text) const {
        return modern_chat_paint_window(w, text_get(text));
    }

    /// Measures the icon before placing the label.
    void image_size(Handle image, int32_t* width, int32_t* height) const {
        boneyards::image_size(image, width, height);
    }

    /// Returns the row to paint, zero in a log.
    int32_t list_selected(ListBox* list) const { return list_box_selected(list); }

    /// The row the visibility check uses, even in a log.
    int32_t selection_index(ListBox* list) const { return list->selected; }

    /// First visible row.
    int32_t list_top(ListBox* list) const { return list->top; }

    /// Last visible row.
    int32_t list_last(ListBox* list) const { return list->last; }

    /// Suppresses the selection band.
    bool hide_selection(ListBox* list) const { return list->no_highlight != 0; }

    /// Brush of the selection without focus.
    Handle highlight(ListBox* list) const { return list->highlight; }

    /// Brush of the focused selection.
    Handle focused_highlight(ListBox* list) const { return list->focused_highlight; }

    /// Space between the check and caption.
    int32_t label_gap(CheckBox* box) const { return box->label_gap; }

    /// The caption before the stage was pressed.
    Handle saved_text(StageButton* button) const { return button->saved_text; }

    /// Whether a frame shows only its icon.
    bool minimized(IWindow* frame) const { return frame->minimized != 0; }

    /// Whether the bar has a drop target to show.
    bool dragging(DockBar* bar) const { return bar->dragging != 0; }

    /// The drop target in desktop coordinates.
    ops::FrameRect outline(DockBar* bar) const {
        return {bar->outline_x, bar->outline_y, bar->outline_width, bar->outline_height};
    }

    /// Paints a drag outline.
    void draw_frame(ops::FrameRect r) const { boneyards::draw_frame(r.x, r.y, r.width, r.height); }

    /// Sets the drop rectangle's x in pixels.
    void set_outline_x(DockBar* bar, int32_t value) const { bar->outline_x = value; }

    /// Sets the drop rectangle's y in pixels.
    void set_outline_y(DockBar* bar, int32_t value) const { bar->outline_y = value; }

    /// Sets the drop rectangle's width in pixels.
    void set_outline_width(DockBar* bar, int32_t value) const { bar->outline_width = value; }

    /// Sets the drop rectangle's height in pixels.
    void set_outline_height(DockBar* bar, int32_t value) const { bar->outline_height = value; }
};

} // namespace oa::boneyards::detail
