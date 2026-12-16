// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Widget drawing over a window access and its owner's drawing services.
#pragma once

#include "oa/boneyards/controls.hpp"

namespace oa::boneyards::ops {

/// When the state caption is read relative to painting a button face.
enum class CaptionRead { before_face, after_face };
/// Width passed to a check box's caption after placing its icon.
enum class LabelWidth { full, remaining };
/// Whether a zero range suppresses the progress bar's fill call.
enum class EmptyRange { skip, fill_zero };
/// Whether an edit forwards a draw to children, even when hidden.
enum class EditChildren { none, always };

/// Pixel and state rules the window owner supplies.
struct DrawRules {
    ControlSlots slots{};
    CaptionRead caption{};
    LabelWidth label{};
    EmptyRange empty_range{};
    EditChildren edit_children{};
    int32_t left_style{};
};

/// Sends a focus rectangle only when the owner has a drawing service.
/// @param service installed service, or null
/// @param rect outer bounds in pixels
/// @param paint calls the service's focus handler
template <class Service, class Paint>
void draw_focus_frame(Service service, FrameRect rect, Paint paint) {
    if (service) {
        paint(service, rect.x, rect.y, rect.width, rect.height);
    }
}

/// Stores the proposed drop rectangle without moving the docked controls.
/// @param[in,out] bar dock bar being dragged
/// @param rect proposed position and size in pixels
/// @param a record access
template <class Bar, class Access>
void set_outline(Bar* bar, FrameRect rect, const Access& a) {
    a.set_outline_x(bar, rect.x);
    a.set_outline_y(bar, rect.y);
    a.set_outline_width(bar, rect.width);
    a.set_outline_height(bar, rect.height);
}

namespace paint {

/// Adds pixel positions with 32-bit wrap.
constexpr int32_t add(int32_t x, int32_t y) {
    return static_cast<int32_t>(static_cast<uint32_t>(x) + static_cast<uint32_t>(y));
}

/// Subtracts pixel positions with 32-bit wrap.
constexpr int32_t subtract(int32_t x, int32_t y) {
    return static_cast<int32_t>(static_cast<uint32_t>(x) - static_cast<uint32_t>(y));
}

/// Reads a window's current screen rectangle.
template <class W, class A>
FrameRect bounds(W* w, const A& a) {
    return {a.x(*w), a.y(*w), a.width(*w), a.height(*w)};
}

/// Looks up one state row. Fixed rows can outlive the visual state count.
template <class W, class A>
int32_t handle(W* w, const A& a, bool image) {
    const int32_t state = a.state(*w);
    if (a.draw_rules.slots == ControlSlots::by_state && (state < 0 || state >= a.state_count(*w))) {
        return a.empty_handle();
    }
    return image ? a.image_at(*w, state) : a.text_at(*w, state);
}

enum class Background { image_only, valid_brush, any_brush };

/// Draws a face. Buttons and grids pass even a negative brush to the colour service.
template <class W, class A>
void face_image(W* w, Background background, const A& a) {
    const int32_t image = handle(w, a, true);
    const auto r = bounds(w, a);
    if (image >= 0) {
        a.draw_image(r.x, r.y, r.width, r.height, image);
    } else if (
        background == Background::any_brush ||
        (background == Background::valid_brush && a.color(*w) >= 0)
    ) {
        a.fill_color(r.x, r.y, r.width, r.height, a.color(*w));
    }
}

/// Frames the window while it holds the focus.
template <class W, class A>
void focus(W* w, const A& a) {
    if (a.focused(*w) != 0) {
        a.focus_frame(bounds(w, a));
    }
}

/// Draws the caption in the full control rectangle, shifted on a press.
template <class W, class A, class Fallback>
void button(W* w, int32_t inset, Fallback fallback, const A& a) {
    if (!window_is_shown(w, a)) {
        return;
    }
    const bool early = a.draw_rules.caption == CaptionRead::before_face;
    int32_t text = early ? handle(w, a, false) : a.empty_handle();
    face_image(w, Background::any_brush, a);
    if (!early) {
        text = handle(w, a, false);
    }
    if (text == a.empty_handle()) {
        text = fallback();
    }
    if (text >= 0) {
        const int32_t shift = window_is_pressed(w, face::pressed, a) ? 1 : 0;
        auto r = bounds(w, a);
        r.x = add(add(r.x, inset), shift);
        r.y = add(r.y, shift);
        a.draw_label(a.font(*w), r, text);
    }
    focus(w, a);
}

/// Paints a label or page. The caption belongs to the state before the image was drawn.
template <class W, class A>
void label(W* w, bool page, const A& a) {
    if (window_is_shown(w, a)) {
        const auto text = handle(w, a, false);
        face_image(w, Background::image_only, a);
        if (text >= 0 && (page || !a.custom_label(w, text))) {
            a.draw_label(a.font(*w), bounds(w, a), text);
        }
        if (page) {
            a.draw_children(w);
        }
    }
}

/// Insets an edit's text on both sides.
template <class W, class A>
FrameRect text_rect(W* w, int32_t inset, const A& a) {
    auto r = bounds(w, a);
    r.x = add(r.x, inset);
    r.width = subtract(r.width, add(inset, inset));
    return r;
}

} // namespace paint

/// Paints the track, its focus frame and its buttons in that order.
template <class W, class A>
bool slider_draw(W* w, const A& a) {
    if (window_is_shown(w, a)) {
        paint::face_image(w, paint::Background::valid_brush, a);
        paint::focus(w, a);
        a.draw_children(w);
    }
    return window_plain_draw(w);
}

/// Paints the visible selection behind the row. Child zero is the slider.
template <class List, class A>
bool list_draw(List* list, const A& a) {
    auto* w = &a.window_of(*list);
    if (window_is_shown(w, a)) {
        paint::face_image(w, paint::Background::valid_brush, a);
        if (!a.hide_selection(list)) {
            const uint32_t item = static_cast<uint32_t>(a.list_selected(list)) + 1u;
            const int32_t selected = a.selection_index(list);
            if (item < static_cast<uint32_t>(a.child_count(w)) && a.list_top(list) <= selected &&
                selected <= a.list_last(list)) {
                auto* row = a.child_at(w, static_cast<int32_t>(item));
                if (row != nullptr && a.highlight(list) >= 0) {
                    const auto color =
                        a.focused(*w) != 0 ? a.focused_highlight(list) : a.highlight(list);
                    const auto r = paint::bounds(row, a);
                    a.fill_color(r.x, r.y, r.width, r.height, color);
                }
            }
        }
        a.draw_children(w);
    }
    return window_plain_draw(w);
}

/// Paints the static image and caption without children.
template <class W, class A>
bool static_draw(W* w, const A& a) {
    paint::label(w, false, a);
    return window_plain_draw(w);
}

/// Paints the page's image and caption before its controls.
template <class W, class A>
bool group_box_draw(W* w, const A& a) {
    paint::label(w, true, a);
    return window_plain_draw(w);
}

/// Centres the icon vertically and places the caption after the gap.
template <class Box, class A>
bool check_box_draw(Box* box, const A& a) {
    auto* w = &a.window_of(*box);
    if (window_is_shown(w, a)) {
        const auto image = paint::handle(w, a, true);
        const auto text = paint::handle(w, a, false);
        const auto origin = paint::bounds(w, a);
        int32_t width = 0;
        int32_t height = 0;
        if (image >= 0) {
            a.image_size(image, &width, &height);
            const auto top = paint::add(origin.y, paint::subtract(a.height(*w), height) / 2);
            a.draw_image(origin.x, top, width, height, image);
        }
        if (text >= 0) {
            auto r = paint::bounds(w, a);
            const auto offset = paint::add(a.label_gap(box), width);
            r.x = paint::add(origin.x, offset);
            if (a.draw_rules.label == LabelWidth::remaining) {
                r.width = paint::subtract(r.width, offset);
            }
            a.draw_label(a.font(*w), r, text);
        }
        paint::focus(w, a);
    }
    return window_plain_draw(w);
}

/// Paints a push button or radio button.
template <class W, class A>
bool button_draw(W* w, const A& a) {
    paint::button(w, 0, [&] { return a.empty_handle(); }, a);
    return window_plain_draw(w);
}

/// Paints the current stage, falling back to the latched caption during a press.
template <class Stage, class A>
bool stage_draw(Stage* stage, const A& a) {
    constexpr int32_t caption_inset = 5;
    auto* w = &a.window_of(*stage);
    paint::button(w, caption_inset, [&] { return a.saved_text(stage); }, a);
    return window_plain_draw(w);
}

/// Paints the dock and children before reading the drag outline.
template <class Bar, class A>
bool dock_bar_draw(Bar* bar, const A& a) {
    auto* w = &a.window_of(*bar);
    if (window_is_shown(w, a)) {
        paint::face_image(w, paint::Background::valid_brush, a);
        a.draw_children(w);
        if (a.dragging(bar)) {
            a.draw_frame(a.outline(bar));
        }
    }
    return window_plain_draw(w);
}

/// Draws the grid face and its cells.
template <class W, class A>
bool grid_box_draw(W* w, const A& a) {
    if (window_is_shown(w, a)) {
        paint::face_image(w, paint::Background::any_brush, a);
        a.draw_children(w);
    }
    return window_plain_draw(w);
}

/// Paints a frame and either its contents or its minimised focus rectangle.
template <class Frame, class A>
bool iwindow_draw(Frame* frame, const A& a) {
    auto* w = &a.window_of(*frame);
    if (window_is_shown(w, a)) {
        paint::face_image(w, paint::Background::valid_brush, a);
        if (a.minimized(frame)) {
            paint::focus(w, a);
        } else {
            a.draw_children(w);
        }
    }
    return true;
}

/// Fills the longer axis, truncating the signed ratio after a 32-bit product.
/// @quirk Reversing a vertical bar moves its bottom edge up by the fill height.
template <class Progress, class A>
bool progress_draw(Progress* bar, const A& a) {
    auto* w = &a.window_of(*bar);
    if (window_is_shown(w, a) && bar->value != 0 &&
        (bar->range != 0 || a.draw_rules.empty_range == EmptyRange::fill_zero)) {
        auto r = paint::bounds(w, a);
        const bool horizontal = r.height < r.width;
        const auto extent = horizontal ? r.width : r.height;
        const int32_t product =
            static_cast<int32_t>(static_cast<uint32_t>(bar->value) * static_cast<uint32_t>(extent));
        // Widen the division so that the most negative product divided by -1 wraps.
        int32_t fill =
            bar->range == 0 ? 0 : static_cast<int32_t>(static_cast<int64_t>(product) / bar->range);
        if (extent < fill) {
            fill = extent;
        }
        if (horizontal) {
            if (bar->reverse != 0) {
                r.x = paint::add(paint::subtract(r.x, fill), extent);
            }
            r.width = fill;
        } else {
            if (bar->reverse != 0) {
                r.y = paint::subtract(r.y, fill);
            }
            r.y = paint::subtract(paint::add(r.y, extent), fill);
            r.height = fill;
        }
        a.fill_color(r.x, r.y, r.width, r.height, a.color(*w));
    }
    return window_plain_draw(w);
}

/// Draws an edit box. Its owner supplies the displayed characters and their widths.
template <class Box, class A>
bool edit_box_draw(Box* box, const A& a) {
    auto* w = &a.window_of(*box);
    if (window_is_shown(w, a)) {
        paint::face_image(w, paint::Background::any_brush, a);
        const auto shown = a.box_display(box);
        if (shown[0] != '\0') {
            a.draw_string(
                a.font(*w), paint::text_rect(w, a.inset(box), a), shown, a.draw_rules.left_style
            );
        }
        if (a.focused(*w) != 0) {
            a.focus_frame(paint::bounds(w, a));
            const int32_t height = a.caret_height(box);
            const auto top = paint::add(a.y(*w), paint::subtract(a.height(*w), height) / 2);
            const int32_t x = a.x(*w);
            const int32_t prefix = a.prefix_width(box, paint::subtract(a.caret(box), 1));
            const int32_t left = paint::add(paint::add(x, a.inset(box)), paint::add(prefix, 1));
            a.draw_caret(left, top, 1, height);
        }
    }
    return window_plain_draw(w);
}

/// Paints a selected span clipped at the visible end of the edit.
template <class Edit, class A>
void draw_selection(Edit* edit, const A& a) {
    auto* w = &a.window_of(*edit);
    auto height = edit->selection_height;
    if (height == -1) {
        height = a.caret_height(edit);
        if (height == -1) {
            constexpr int32_t leading = 2;
            height = paint::subtract(a.line_height(a.font(*w)), leading);
        }
    }
    const auto first = a.first_visible(edit);
    const int32_t left =
        edit->selection_start > first ? a.span_width(edit, first, edit->selection_start) : 0;
    const auto last = a.last_visible(edit);
    const int32_t end = last < edit->selection_end ? last : edit->selection_end;
    const int32_t right = end > first ? a.span_width(edit, first, end) : 0;
    const auto width = paint::subtract(right, left);
    if (width > 0) {
        const auto x = paint::add(paint::add(a.x(*w), a.inset(edit)), left);
        const auto y = paint::add(a.y(*w), paint::subtract(a.height(*w), height) / 2);
        a.fill_color(x, y, width, height, a.selection_color(edit));
    }
}

/// Advances the blink, paints the visible selection and text, then the focus and caret.
template <class Edit, class A>
bool single_edit_draw(Edit* edit, const A& a) {
    auto* w = &a.window_of(*edit);
    if (window_is_shown(w, a)) {
        a.set_counter(edit, paint::add(static_cast<int32_t>(a.counter(edit)), 1));
        paint::face_image(w, paint::Background::image_only, a);
        if (a.font(*w) >= 0) {
            if (edit->selection_start != edit->selection_end) {
                draw_selection(edit, a);
            }
            if (a.has_text(edit)) {
                a.draw_entry(
                    edit,
                    paint::text_rect(w, a.inset(edit), a),
                    a.first_visible(edit),
                    a.last_visible(edit),
                    a.draw_rules.left_style
                );
            }
            if (a.focused(*w) != 0) {
                if (edit->focus_frame != 0) {
                    a.focus_frame(paint::bounds(w, a));
                }
                if ((!a.blinks(edit) || a.counter(edit) > a.period(edit) / 2) &&
                    a.caret_visible(edit)) {
                    a.draw_edit_caret(edit);
                }
            }
        }
        if (a.counter(edit) >= a.period(edit)) {
            a.set_counter(edit, 0);
        }
    }
    if (a.draw_rules.edit_children == EditChildren::always) {
        a.draw_children(w);
    }
    return window_plain_draw(w);
}

} // namespace oa::boneyards::ops
