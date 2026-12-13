// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Interface image information.
#pragma once

#include "oa/kingdoms/core/ui.hpp"

#include <span>
#include <string_view>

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

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_gui_host() noexcept;

} // namespace oa::kingdoms::ui::gui
