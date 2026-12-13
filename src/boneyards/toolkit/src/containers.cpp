// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Container classes: Panel, Dialog, GroupBox, PageControl, IWindow and the
// draggable, minimisable IWnd frame.
#include <cstdlib>
#include <cstring>

#include "list.hpp"
#include "oa/boneyards/operations.hpp"
#include "oa/boneyards/routing.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "ops_defaults.hpp"

namespace oa::boneyards {
namespace {

constexpr int32_t k_iwindow_states = 3;
constexpr int32_t k_iwindow_open_state = 1;
constexpr int32_t k_iwindow_icon_state = 2;
constexpr int32_t k_iwindow_icon_size = 20; // default minimised rectangle
constexpr const char* k_minimize_name = "MINIMIZE_BUTTON";
// A black 20x20 button 30 pixels from the right edge and 10 from the top.
constexpr ops::MinimizeButton k_minimize_button{k_minimize_name, 30, 10, 20, 0, 0, 0, 0xFF};
const char* const k_iwindow_state_names[] = {"Disabled", "Normal", "Icon"};

template <typename T>
T* allocate(const WindowOps* ops) {
    auto* record = static_cast<T*>(std::calloc(1, sizeof(T)));
    if (record == nullptr) {
        std::abort();
    }
    window_init(reinterpret_cast<Window*>(record), ops);
    return record;
}

void destroy_record(Window* self) {
    window_release(self);
    std::free(self);
}

int32_t zero_type_code() {
    return 0;
}

// Image or caption of the current state, then the children.
bool draw_image_text_children(Window* self) {
    if (window_is_shown(self)) {
        const int32_t state = self->states.current;
        const bool valid = state >= 0 && state < self->states.count;
        const Handle image = valid ? self->states.images[state] : k_no_handle;
        const Handle text = valid ? self->states.texts[state] : k_no_handle;
        if (image >= 0) {
            image_draw(self->x, self->y, self->width, self->height, image);
        }
        if (text >= 0) {
            text_draw(self->font, self->x, self->y, self->width, self->height, text);
        }
        window_draw_children(self);
    }
    return true;
}

/// Field and service calls for the containers' focus scans, the forward
/// handler and the frame.
struct ContainerAccess {
    Window* parent(const Window* self) const { return self->parent; }

    uint8_t shown(const Window* self) const { return self->visible; }

    void set_shown(Window& self, uint8_t value) const { self.visible = value; }

    uint8_t focusable(const Window& self) const { return self.focusable; }

    char* name(const Window& self) const { return self.name; }

    int32_t child_count(const Window* self) const { return self->children.count; }

    Window* child_at(const Window* self, int32_t index) const {
        return self->children.items[index];
    }

    Window* focus_target(Window* self, Window* from, bool backwards) const {
        return self->ops->focus_target(self, from, backwards);
    }

    void on_notify(Window* self, const Notify* notify) const { self->ops->on_notify(self, notify); }

    Window* notify_source(const Notify* notify) const { return notify->source; }

    int32_t notify_code(const Notify* notify) const { return static_cast<int32_t>(notify->code); }

    bool contains(Window* self, int32_t x, int32_t y) const {
        return self->ops->contains(self, x, y);
    }

    void refresh(Window* self) const { self->ops->refresh(self); }

    int32_t message_key(const Message* msg) const { return msg->key; }

    int32_t message_x(const Message* msg) const { return msg->x; }

    int32_t message_y(const Message* msg) const { return msg->y; }

    bool default_key_down(Window* self, const Message* msg) const {
        return window_default_key_down(self, msg);
    }

    void beep() const { sound_beep(); }

    int32_t state(const Window& self) const { return self.states.current; }

    int32_t state_count(const Window& self) const { return self.states.count; }

    void set_state(Window& self, int32_t value) const { self.states.current = value; }

    void set_states(Window* self, int32_t count) const { window_set_state_count(self, count); }

    uint8_t minimized(Window* self) const { return reinterpret_cast<IWindow*>(self)->minimized; }

    void set_minimized(Window* self, uint8_t value) const {
        reinterpret_cast<IWindow*>(self)->minimized = value;
    }

    ops::FrameRect icon_rect(Window* self) const {
        const IWindow* w = reinterpret_cast<IWindow*>(self);
        return {w->icon_x, w->icon_y, w->icon_width, w->icon_height};
    }

    void set_icon_rect(Window* self, ops::FrameRect rect) const {
        IWindow* w = reinterpret_cast<IWindow*>(self);
        w->icon_x = rect.x;
        w->icon_y = rect.y;
        w->icon_width = rect.width;
        w->icon_height = rect.height;
    }

    ops::FrameRect restore_rect(Window* self) const {
        const IWindow* w = reinterpret_cast<IWindow*>(self);
        return {w->restore_x, w->restore_y, w->restore_width, w->restore_height};
    }

    void set_restore_rect(Window* self, ops::FrameRect rect) const {
        IWindow* w = reinterpret_cast<IWindow*>(self);
        w->restore_x = rect.x;
        w->restore_y = rect.y;
        w->restore_width = rect.width;
        w->restore_height = rect.height;
    }

    Window* create_button() const { return button_create(); }

    void create_window(
        Window* self,
        const char* name,
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        Window* parent,
        bool visible
    ) const {
        window_create(self, name, x, y, width, height, parent, visible);
    }

    void paint(Window* self, uint8_t r, uint8_t g, uint8_t b, uint8_t a) const {
        window_set_color(self, r, g, b, a);
    }

    void capture(Window* self) const { services_desktop_capture(self); }

    void release_capture() const { services_desktop_release_capture(); }

    void set_dragging(Window* self, uint8_t value) const {
        reinterpret_cast<IWnd*>(self)->dragging = value;
    }

    void set_drag_point(Window* self, int32_t x, int32_t y) const {
        IWnd* frame = reinterpret_cast<IWnd*>(self);
        frame->drag_x = x;
        frame->drag_y = y;
    }

    uint8_t dragging(Window* self) const { return reinterpret_cast<IWnd*>(self)->dragging; }

    int32_t drag_x(Window* self) const { return reinterpret_cast<IWnd*>(self)->drag_x; }

    int32_t drag_y(Window* self) const { return reinterpret_cast<IWnd*>(self)->drag_y; }

    int32_t x(const Window& self) const { return self.x; }

    int32_t y(const Window& self) const { return self.y; }

    int32_t width(const Window& self) const { return self.width; }

    int32_t height(const Window& self) const { return self.height; }

    void set_x(Window& self, int32_t value) const { self.x = value; }

    void set_y(Window& self, int32_t value) const { self.y = value; }

    void set_width(Window& self, int32_t value) const { self.width = value; }

    void set_height(Window& self, int32_t value) const { self.height = value; }

    int32_t desktop_width() const { return services_desktop_width(); }

    int32_t desktop_height() const { return services_desktop_height(); }
};

void forward_notify(Window* self, const Notify* notify) {
    ops::forward_notify(self, notify, ContainerAccess{});
}

/// A page control's entries and shown page.
struct PageAccess : ContainerAccess {
    int32_t page_count(const PageControl* control) const { return control->page_count; }

    // A missing entry has no tab.
    Window* page_tab(const PageControl* control, int32_t index) const {
        const PageControlEntry* entry = control->pages[index];
        return entry != nullptr ? entry->tab : nullptr;
    }

    Window* page_at(const PageControl* control, int32_t index) const {
        return control->pages[index]->page;
    }

    Window* current_page(const PageControl* control) const { return control->selected; }

    void set_current_page(PageControl* control, Window* page) const { control->selected = page; }

    Window* as_window(PageControl* control) const { return &control->base; }
};

// ---------------------------------------------------------------------------
// Panel

/// Tests whether a class name is "Panel".
///
/// @param name class name to test; may be null
/// @return true when `name` is "Panel"
bool panel_is_class(const char* name) {
    return ops::is_class_named(name, class_name::panel);
}

/// Chooses the panel's next focus target: the first child after `from`
/// (wrapping round) that offers one, otherwise the default focus target.
///
/// @param self panel asked for a focus target
/// @param from window the focus is moving away from; the scan starts after
///     it when it is a child, else at the first (or last) child
/// @param backwards true for Shift+Tab, scanning the children in reverse
/// @return the window to focus, or null
Window* panel_focus_target(Window* self, Window* from, bool backwards) {
    return ops::panel_focus_target(
        self, from, backwards, ops::ParentAsk::same_direction, ContainerAccess{}
    );
}

constexpr WindowOps make_panel_ops() {
    WindowOps ops = detail::plain_window_ops();
    ops.class_name = class_name::panel;
    ops.destroy = destroy_record;
    ops.is_class = panel_is_class;
    ops.type_code = zero_type_code;
    ops.focus_target = panel_focus_target;
    ops.on_notify = forward_notify;
    ops.draw = window_draw_background;
    return ops;
}

// ---------------------------------------------------------------------------
// Dialog

/// Tests whether a class name is "Dialog".
///
/// @param name class name to test; may be null
/// @return true when `name` is "Dialog"
bool dialog_is_class(const char* name) {
    return ops::is_class_named(name, class_name::dialog);
}

/// Keeps the focus inside a shown dialog: the first child after `from`
/// (wrapping round) that offers a target, otherwise the dialog itself.
///
/// A hidden dialog takes the default focus target instead.
///
/// @param self dialog asked for a focus target
/// @param from window the focus is moving away from
/// @param backwards true for Shift+Tab
/// @return the window to focus
Window* dialog_focus_target(Window* self, Window* from, bool backwards) {
    return ops::dialog_focus_target(
        self, from, backwards, ops::ParentAsk::same_direction, ContainerAccess{}
    );
}

/// Finds the window under a point: the last child whose child_at slot reports
/// a hit, otherwise the dialog itself.
///
/// @param self dialog to search
/// @param x pointer x in screen pixels
/// @param y pointer y in screen pixels
/// @return the hit window, or null when the dialog is hidden or missed
Window* dialog_child_at(Window* self, int32_t x, int32_t y) {
    return child_at_over(
        self,
        x,
        y,
        [](Window* window, int32_t px, int32_t py) {
            return window_is_shown(window) && window->ops->contains(window, px, py);
        },
        ChildMiss::self,
        HitOrder::last,
        [](const Window* window) { return window->children.count; },
        [](Window* window, int32_t index) { return window->children.items[index]; },
        [](Window* child, int32_t px, int32_t py) { return child->ops->child_at(child, px, py); }
    );
}

/// Swallows a pointer press on a dialog, beeping when it falls outside the
/// dialog.
///
/// @param self dialog receiving the press
/// @param msg press message with the pointer position; must not be null
/// @return true (handled)
bool dialog_click(Window* self, const Message* msg) {
    return ops::dialog_click(self, msg, ContainerAccess{});
}

constexpr WindowOps make_dialog_ops() {
    WindowOps ops = detail::plain_window_ops();
    ops.class_name = class_name::dialog;
    ops.destroy = destroy_record;
    ops.is_class = dialog_is_class;
    ops.type_code = zero_type_code;
    ops.focus_target = dialog_focus_target;
    ops.child_at = dialog_child_at;
    ops.draw = window_draw_background;
    ops.left_down = dialog_click;
    ops.right_down = dialog_click;
    ops.middle_down = dialog_click;
    return ops;
}

// ---------------------------------------------------------------------------
// GroupBox

bool group_box_is_class(const char* name) {
    return ops::is_class_named(name, class_name::group_box);
}

int32_t group_box_type_code() {
    return 0;
}

/// Chooses the group box's next focus target: the children after `from` up
/// to the last one (no wrapping), then the parent.
///
/// @param self group box asked for a focus target
/// @param from window the focus is moving away from; the scan starts after
///     it when it is a child, else at the first (or last) child; a request
///     from the parent is not passed back to it
/// @param backwards true for Shift+Tab, scanning towards the first child
/// @return the window to focus, or null
Window* group_box_focus_target(Window* self, Window* from, bool backwards) {
    return ops::group_box_focus_target(self, from, backwards, ContainerAccess{});
}

/// Finds the window under a point: the last child whose child_at slot reports
/// a hit, otherwise the box itself. Visibility is not tested.
///
/// @param self group box to search
/// @param x pointer x in screen pixels
/// @param y pointer y in screen pixels
/// @return the hit window, or null when the box does not contain the point
Window* group_box_child_at(Window* self, int32_t x, int32_t y) {
    return child_at_over(
        self,
        x,
        y,
        [](Window* window, int32_t px, int32_t py) {
            return window->ops->contains(window, px, py);
        },
        ChildMiss::self,
        HitOrder::last,
        [](const Window* window) { return window->children.count; },
        [](Window* window, int32_t index) { return window->children.items[index]; },
        [](Window* child, int32_t px, int32_t py) { return child->ops->child_at(child, px, py); }
    );
}

/// Draws a group box or page control: the current state's image and caption,
/// then the children, with no background fill.
///
/// A hidden box draws nothing.
///
/// @param self window to draw
/// @return true (handled)
bool group_box_draw(Window* self) {
    return draw_image_text_children(self);
}

constexpr WindowOps make_group_box_ops() {
    WindowOps ops = make_panel_ops();
    ops.class_name = class_name::group_box;
    ops.is_class = group_box_is_class;
    ops.type_code = group_box_type_code;
    ops.focus_target = group_box_focus_target;
    ops.child_at = group_box_child_at;
    ops.on_notify = forward_notify;
    ops.draw = group_box_draw;
    return ops;
}

// ---------------------------------------------------------------------------
// PageControl

bool page_control_is_class(const char* name) {
    return ops::is_class_named(name, class_name::page_control);
}

/// Shows the page registered for an activated tab; other events go on to the
/// parent.
///
/// An activation from a window that is not a registered tab is dropped.
///
/// @param[in,out] self page control (a PageControl record) receiving the event
/// @param notify event from a child; null is ignored
void page_control_on_notify(Window* self, const Notify* notify) {
    ops::page_control_on_notify(
        reinterpret_cast<PageControl*>(self),
        notify,
        static_cast<int32_t>(NotifyCode::activated),
        PageAccess{}
    );
}

void page_control_destroy(Window* self) {
    auto* pages = reinterpret_cast<PageControl*>(self);
    for (int32_t i = 0; i < pages->page_count; ++i) {
        std::free(pages->pages[i]);
    }
    std::free(pages->pages);
    destroy_record(self);
}

constexpr WindowOps make_page_control_ops() {
    WindowOps ops = make_panel_ops();
    ops.class_name = class_name::page_control;
    ops.destroy = page_control_destroy;
    ops.is_class = page_control_is_class;
    ops.type_code = detail::window_plain_type_code;
    ops.focus_target = group_box_focus_target;
    ops.on_notify = page_control_on_notify;
    ops.draw = group_box_draw;
    return ops;
}

// ---------------------------------------------------------------------------
// IWindow

bool iwindow_is_class(const char* name) {
    return ops::is_class_named(name, class_name::iwindow);
}

int32_t iwindow_type_code() {
    return 0;
}

int32_t iwindow_state_index(Window* self, const char* name) {
    if (name == nullptr) {
        return -1;
    }
    for (int32_t i = 0; i < self->states.count && i < k_iwindow_states; ++i) {
        if (std::strcmp(k_iwindow_state_names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

const char* iwindow_state_name(Window* self, int32_t state) {
    if (state < 0 || state >= self->states.count || state >= k_iwindow_states) {
        return nullptr;
    }
    return k_iwindow_state_names[state];
}

/// Draws an IWindow: its state image or background colour, then its children
/// while open, or only the focus frame (while focused) when minimised.
///
/// A hidden window draws nothing.
///
/// @param self window (an IWindow record) to draw
/// @return true (handled)
bool iwindow_draw(Window* self) {
    if (!window_is_shown(self)) {
        return true;
    }
    auto* w = reinterpret_cast<IWindow*>(self);
    const int32_t state = self->states.current;
    const Handle image =
        state >= 0 && state < self->states.count ? self->states.images[state] : k_no_handle;
    if (image >= 0) {
        image_draw(self->x, self->y, self->width, self->height, image);
    } else if (self->color >= 0) {
        color_fill(self->x, self->y, self->width, self->height, self->color);
    }
    if (w->minimized == 0) {
        window_draw_children(self);
    } else if (self->focused != 0) {
        draw_focus_frame(self->x, self->y, self->width, self->height);
    }
    return true;
}

constexpr WindowOps make_iwindow_ops() {
    WindowOps ops = detail::plain_window_ops();
    ops.class_name = class_name::iwindow;
    ops.destroy = destroy_record;
    ops.state_index = iwindow_state_index;
    ops.state_name = iwindow_state_name;
    ops.is_class = iwindow_is_class;
    ops.type_code = iwindow_type_code;
    ops.draw = iwindow_draw;
    return ops;
}

// ---------------------------------------------------------------------------
// IWnd frame

bool iwnd_is_class(const char* name) {
    return ops::is_class_named(name, "IWnd");
}

/// Adds the frame's minimise button, a black 20x20 Button named
/// "MINIMIZE_BUTTON" 30 pixels from the right edge and 10 pixels from the top
/// (the on_bounds slot).
///
/// Each placement of the frame adds another button.
///
/// @param[in,out] self frame (an IWnd record) that was placed
void iwnd_on_bounds(Window* self) {
    ops::iwnd_on_bounds(self, k_minimize_button, ContainerAccess{});
}

/// Chooses the frame's next focus target: while open, the first child after
/// `from` (wrapping round) that offers one; otherwise the default focus
/// target.
///
/// @param self frame asked for a focus target
/// @param from window the focus is moving away from
/// @param backwards true for Shift+Tab
/// @return the window to focus, or null
Window* iwnd_focus_target(Window* self, Window* from, bool backwards) {
    return ops::iwnd_focus_target(
        self, from, backwards, ops::ParentAsk::same_direction, ContainerAccess{}
    );
}

/// Moves the frame to the top of its parent's children without raising the
/// parent; a top-level frame is raised on the installed desktop.
///
/// @param self frame to raise
void iwnd_raise(Window* self) {
    Window* parent = self->parent;
    if (parent == nullptr) {
        services_desktop_raise(self);
        return;
    }
    if (list_remove(&parent->children, self)) {
        list_add_unique(&parent->children, self);
    }
}

/// Minimises an open frame when its "MINIMIZE_BUTTON" is activated; other
/// events are dropped.
///
/// @param[in,out] self frame (an IWnd record) receiving the event
/// @param notify event from a child; null is ignored
void iwnd_on_notify(Window* self, const Notify* notify) {
    ops::iwnd_on_notify(
        self,
        notify,
        static_cast<int32_t>(NotifyCode::activated),
        k_minimize_name,
        k_iwindow_icon_state,
        ContainerAccess{}
    );
}

/// Restores a minimised frame on Enter; other keys take the default key
/// handling.
///
/// @param[in,out] self frame (an IWnd record) receiving the key
/// @param msg key_down message; null is not handled
/// @return true when Enter restored the frame, false for Enter on an open
///     frame, otherwise the default key_down result
bool iwnd_key_down(Window* self, const Message* msg) {
    return ops::iwnd_key_down(self, msg, toolkit_keys(), k_iwindow_open_state, ContainerAccess{});
}

/// Starts dragging the frame when pressed inside it: captures the pointer and
/// records the press point.
///
/// @param[in,out] self frame (an IWnd record) being pressed
/// @param msg left_down message with the pointer position; null is not
///     handled
/// @return true, or false for a null message
bool iwnd_left_down(Window* self, const Message* msg) {
    return ops::iwnd_left_down(self, msg, ContainerAccess{});
}

/// Ends a drag: releases the pointer capture and clears the dragging flag.
///
/// @param[in,out] self frame (an IWnd record) being released
/// @param msg pointer message (unused)
/// @return true (handled)
bool iwnd_left_up(Window* self, const Message* msg) {
    return ops::iwnd_left_up(self, msg, ContainerAccess{});
}

/// Restores a minimised frame on a double click.
///
/// @param[in,out] self frame (an IWnd record) double-clicked
/// @param msg pointer message (unused)
/// @return true when the frame was restored, else false
bool iwnd_left_double(Window* self, const Message* /*msg*/) {
    auto* w = reinterpret_cast<IWindow*>(self);
    if (w->minimized != 0) {
        iwindow_restore(w);
        return true;
    }
    return false;
}

/// Drags the frame by the pointer's movement since the last move.
///
/// An open frame moves through window_move_by, taking its children along. A
/// minimised icon moves only itself (its hidden children stay put) and is
/// kept wholly on the desktop.
///
/// @param[in,out] self frame (an IWnd record) receiving the move
/// @param msg mouse_move message with the pointer position; null is not
///     handled
/// @return true, or false for a null message
bool iwnd_mouse_move(Window* self, const Message* msg) {
    return ops::iwnd_mouse_move(self, msg, toolkit_desktop_margin, ContainerAccess{});
}

constexpr WindowOps make_iwnd_ops() {
    WindowOps ops = make_iwindow_ops();
    ops.class_name = "IWnd";
    ops.is_class = iwnd_is_class;
    ops.type_code = zero_type_code;
    ops.focus_target = iwnd_focus_target;
    ops.raise = iwnd_raise;
    ops.on_bounds = iwnd_on_bounds;
    ops.on_notify = iwnd_on_notify;
    ops.key_down = iwnd_key_down;
    ops.left_down = iwnd_left_down;
    ops.left_up = iwnd_left_up;
    ops.left_double = iwnd_left_double;
    ops.mouse_move = iwnd_mouse_move;
    return ops;
}

} // namespace

constinit const WindowOps k_panel_ops = make_panel_ops();
constinit const WindowOps k_dialog_ops = make_dialog_ops();
constinit const WindowOps k_group_box_ops = make_group_box_ops();
constinit const WindowOps k_page_control_ops = make_page_control_ops();
constinit const WindowOps k_iwindow_ops = make_iwindow_ops();
constinit const WindowOps k_iwnd_ops = make_iwnd_ops();

Window* panel_create() {
    return allocate<Window>(&k_panel_ops);
}

Window* dialog_create() {
    return allocate<Window>(&k_dialog_ops);
}

Window* group_box_create() {
    return allocate<Window>(&k_group_box_ops);
}

PageControl* page_control_create() {
    return allocate<PageControl>(&k_page_control_ops);
}

void page_control_add(PageControl* control, Window* tab, Window* page) {
    auto* grown = static_cast<PageControlEntry**>(
        std::realloc(control->pages, sizeof(PageControlEntry*) * (control->page_count + 1))
    );
    auto* entry = static_cast<PageControlEntry*>(std::malloc(sizeof(PageControlEntry)));
    if (grown == nullptr || entry == nullptr) {
        std::abort();
    }
    entry->page = page;
    entry->tab = tab;
    control->pages = grown;
    control->pages[control->page_count++] = entry;
}

Window* page_control_page_for(const PageControl* control, const Window* tab) {
    return ops::page_control_page_for(control, tab, PageAccess{});
}

void page_control_select(PageControl* control, Window* page) {
    ops::page_control_select(control, page, PageAccess{});
}

IWindow* iwindow_create() {
    auto* w = allocate<IWindow>(&k_iwindow_ops);
    iwindow_init_fields(w);
    return w;
}

void iwindow_init_fields(IWindow* window) {
    ops::iwindow_init_fields(
        &window->base,
        k_iwindow_icon_size,
        k_iwindow_states,
        k_iwindow_open_state,
        ContainerAccess{}
    );
}

IWnd* iwnd_create() {
    auto* frame = allocate<IWnd>(&k_iwnd_ops);
    iwindow_init_fields(&frame->window);
    return frame;
}

void iwindow_minimize(IWindow* window) {
    ops::iwindow_minimize(&window->base, k_iwindow_icon_state, ContainerAccess{});
}

void iwindow_restore(IWindow* window) {
    ops::iwindow_restore(&window->base, k_iwindow_open_state, ContainerAccess{});
}

} // namespace oa::boneyards
