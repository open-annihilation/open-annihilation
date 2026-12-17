// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Records embedded in the room, dialog and slider owners.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::screens_skirmish {

/// Moves installed controls with their panel, clamping each to its parent.
/// @param[in,out] panel parent in its new position, holding the controls to move
/// @param dx horizontal displacement of the panel
/// @param dy vertical displacement of the panel
void move_children(formats::gui::Widget& panel, int32_t dx, int32_t dy);

/// Returns the one-based byte position of a window, string or message.
/// @param owner stable storage for the lifetime of the open panel
/// @param byte address of the referenced record or byte
/// @return zero for a null or foreign address
template <typename Owner>
[[nodiscard]] oa_ref32 window_reference(const Owner& owner, const void* byte) {
    const auto offset = reinterpret_cast<uintptr_t>(byte) - reinterpret_cast<uintptr_t>(&owner);
    return offset < sizeof(Owner) ? static_cast<oa_ref32>(offset + 1) : 0;
}

/// Binds the toolkit to the live records of a single owner.
/// @param[in,out] owner stable storage for the lifetime of the open panel
/// @return the store with both directions of reference lookup bound
template <typename Owner>
[[nodiscard]] gui::ToolkitStore window_store(Owner& owner) {
    gui::ToolkitStore store{};
    store.context = &owner;
    store.bytes = [](void* context, oa_ref32 id) -> uint8_t* {
        return id && id <= sizeof(Owner) ? static_cast<uint8_t*>(context) + (id - 1) : nullptr;
    };
    store.reference_of = [](void* context, const void* byte) {
        return window_reference(*static_cast<Owner*>(context), byte);
    };
    return store;
}

} // namespace oa::kingdoms::ui::screens_skirmish
