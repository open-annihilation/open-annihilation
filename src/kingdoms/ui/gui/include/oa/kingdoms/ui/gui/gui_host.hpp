// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Interface image information and the activity labels.
#pragma once

#include "oa/kingdoms/core/ui.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::gui {

/// Connects the interface to its image handler.
struct ImageInfoHooks {
    void* context{};
    /// Copies two string references and, for a live image, its two tags.
    /// A missing operation ends the program.
    void (*copy_indexed_strings)(
        void*,
        oa_ref32 handler,
        int32_t index,
        oa_ref32& file,
        oa_ref32& label,
        uint32_t& tag,
        uint32_t& kind
    ){};
};

/// Requests a copy of the image's names and tags from the interface's image handler.
///
/// @param ui interface that owns the image handler
/// @param index image slot, including the empty slot -1
/// @param[out] file reference to the new file name
/// @param[out] label reference to the new image name
/// @param[in,out] tag first tag, unchanged for an absent image
/// @param[in,out] kind image kind, unchanged for an absent image
/// @param hooks image handler operations
void gui_copy_image_info(
    const KingdomsUi& ui,
    int32_t index,
    oa_ref32& file,
    oa_ref32& label,
    uint32_t& tag,
    uint32_t& kind,
    const ImageInfoHooks& hooks
);

#pragma pack(push, 1)

/// Holds the four drawing surfaces through the last surface handle.
struct ActivityCompose {
    uint8_t before_split[12]{};
    int32_t split_x{};
    int32_t width{};
    int32_t split_y{};
    int32_t height{};
    oa_ref32 pixels[4]{};
    oa_ref32 surfaces[4]{};
};

OA_ASSERT_SIZE(ActivityCompose, 0x3c);
OA_ASSERT_OFFSET(ActivityCompose, before_split, 0);
OA_ASSERT_OFFSET(ActivityCompose, split_x, 0xc);
OA_ASSERT_OFFSET(ActivityCompose, width, 0x10);
OA_ASSERT_OFFSET(ActivityCompose, split_y, 0x14);
OA_ASSERT_OFFSET(ActivityCompose, height, 0x18);
OA_ASSERT_OFFSET(ActivityCompose, pixels, 0x1c);
OA_ASSERT_OFFSET(ActivityCompose, surfaces, 0x2c);

/// Holds the activity picture, its clock and the drawing surfaces.
struct ActivityOwner {
    uint8_t before_picture[0x15a4]{};
    KingdomsGafFile picture{};
    uint8_t before_clock[0x43]{};
    uint32_t clock{};
    ActivityCompose compose{};
};

OA_ASSERT_SIZE(ActivityOwner, 0x163f);
OA_ASSERT_OFFSET(ActivityOwner, before_picture, 0);
OA_ASSERT_OFFSET(ActivityOwner, picture, 0x15a4);
OA_ASSERT_OFFSET(ActivityOwner, picture.sequence, 0x15ac);
OA_ASSERT_OFFSET(ActivityOwner, before_clock, 0x15bc);
OA_ASSERT_OFFSET(ActivityOwner, clock, 0x15ff);
OA_ASSERT_OFFSET(ActivityOwner, compose, 0x1603);

/// Bounds the visible part of the activity label in pixels, inclusive.
struct ActivityClip {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
};

OA_ASSERT_SIZE(ActivityClip, 16);
OA_ASSERT_OFFSET(ActivityClip, left, 0);
OA_ASSERT_OFFSET(ActivityClip, top, 4);
OA_ASSERT_OFFSET(ActivityClip, right, 8);
OA_ASSERT_OFFSET(ActivityClip, bottom, 12);

#pragma pack(pop)

/// Connects the activity display to the picture and drawing services.
/// A missing operation ends the program when needed.
struct ActivityHooks {
    void* context{};
    /// Selects a named sequence on the picture and resets its frame and layer.
    void (*set_picture_name)(void* context, KingdomsGafFile& picture, const char* name){};
    /// Resolves the sequence selected by name. A zero reference skips this lookup.
    const KingdomsGafSequence* (*frame_table)(void* context, oa_ref32 sequence){};
    /// Sets the picture's frame from its sequence and resets the layer.
    void (*select_frame)(void* context, KingdomsGafFile& picture, uint32_t index){};
    /// Draws the selected frame on the target's surfaces inside the clip bounds.
    void (*compose)(
        void* context, ActivityCompose& target, KingdomsGafFile& picture, const ActivityClip& clip
    ){};
};

/// Paints one activity label and reports whether the level was one of the three.
///
/// Level 0, 1, or 2 selects "Activity Mod", "Activity High", or "Activity Maximum".
/// Any other level returns 0 and calls nothing. The frame is
/// `(clock / step) % frame count`, using the frame table present after the name
/// is set. A zero step or a zero frame count ends the program.
///
/// @param[in,out] owner the label, its picture, and the compose target
/// @param level activity level from 0 to 2
/// @param step clock ticks per frame, greater than zero
/// @param clip the rectangle passed to the compose step
/// @param hooks the picture, frame table, and compose steps
/// @return 1 when a level was painted, otherwise 0
[[nodiscard]] uint8_t gui_label_activity_level(
    ActivityOwner& owner,
    uint32_t level,
    uint32_t step,
    const ActivityClip& clip,
    const ActivityHooks& hooks
);

} // namespace oa::kingdoms::ui::gui
