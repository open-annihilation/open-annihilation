// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The message box's answers and the animated progress bar.
#pragma once

#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/kingdoms/ui/gui/desktop_services.hpp"
#include "oa/kingdoms/ui/gui/room_lists.hpp"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::gui {

struct WindowNotify;
struct ToolkitHooks;

/// Supplies the screen's records, desktop and resource operations.
/// Each operation is required when reached. A missing one ends the program with its name.
struct WidgetHooks {
    void* context{};
    ToolkitStore store{};
    const ToolkitHooks* toolkit{};
    oa_ref32 desktop{};
    oa_ref32 progress_method{};

    /// Supplies storage for one progress control, or null on allocation failure. Required.
    KingdomsProgress* (*make_progress)(void* context, uint32_t bytes){};
    /// Initializes the progress control in the supplied storage. Required for live storage.
    KingdomsProgress* (*create_progress)(void* context, KingdomsProgress& storage){};
    /// Names and attaches the child at the given pixel bounds, initially hidden. Required.
    void (*place_child)(
        void* context,
        KingdomsProgress* child,
        const char* name,
        int32_t left,
        int32_t top,
        int32_t width,
        int32_t height,
        KingdomsWindow* parent,
        int32_t zero
    ){};
    /// Replaces the child brush with the given red, green, blue and alpha channels. Required.
    void (*set_colour)(
        void* context,
        KingdomsProgress* child,
        int32_t red,
        int32_t green,
        int32_t blue,
        int32_t alpha
    ){};
    /// Resolves a window reference, returning null for zero.
    KingdomsWindow* (*window_at)(void* context, oa_ref32 address){};
    /// Passes the answer code to the registered callback.
    void (*message_result)(void* context, oa_ref32 call, int32_t code){};
};

/// Closes the message box when the notice source is named Ok, Cancel, Yes, or No.
///
/// Ok posts 1, Cancel posts 2, Yes posts 4, and No posts 8, and only when the result call is set.
/// Any of those four names marks the box to close. Any other name leaves the box open.
///
/// @param[in,out] self message box window
/// @param answer the box's answer callback reference, or zero
/// @param notice notice whose source is the named control. Null ends the program and names
/// `message source`.
/// @param hooks screen and toolkit services
/// @quirk The box is marked to close even when the result call is absent.
void message_box_on_notify(
    KingdomsWindow& self, oa_ref32 answer, const WindowNotify* notice, WidgetHooks& hooks
) noexcept;

/// Loads an animated label and adds a progress child with the same bounds.
///
/// @param[out] self animated label that owns the child
/// @param[in,out] source control whose caption, frames and bounds are copied before it closes
/// @param[in,out] store picture rows and playback flags for the label
/// @param animation label and resource services
/// @param hooks child storage, construction, placement and colour services
/// @return the newly built label
/// @quirk The child becomes visible and its fill direction flips after placement.
AnimStatic* anim_progress_bar_construct(
    AnimStatic& self,
    KingdomsWindow& source,
    AnimStore store,
    const AnimHooks& animation,
    WidgetHooks& hooks
);

/// Tests the animated progress class name byte for byte.
///
/// @param name class name or null
/// @return true for AnimProgressBar
[[nodiscard]] bool anim_progress_bar_class_name_is(const char* name) noexcept;

} // namespace oa::kingdoms::ui::gui
