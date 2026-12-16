// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The owner of the records the toolkit access reads: it resolves and issues
// their 32-bit references. Kept apart from the access so a unit can carry it
// in its own hooks without the toolkit's headers.
#pragma once

#include "oa/kingdoms/core/ui.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::gui {

/// Where the records live. The owner issues every reference and resolves it;
/// 0 is never a record.
///
/// A reference is a byte address in the owner's space: a block's reference
/// plus an offset inside the block names that byte, so a vector's begin, end
/// and capacity are byte positions four apart per entry. An unset call ends
/// the program and names the call.
struct ToolkitStore {
    void* context{};
    /// Returns the byte a reference names inside a live block.
    uint8_t* (*bytes)(void* context, oa_ref32 reference){};
    /// Returns the reference of a byte inside a live block; 0 for none.
    oa_ref32 (*reference_of)(void* context, const void* byte){};
    /// Returns a new block of the given size, or 0 when none is left.
    oa_ref32 (*allocate)(void* context, uint32_t bytes){};
    /// Frees a block. 0 is ignored.
    void (*release)(void* context, oa_ref32 block){};
    /// Returns the text of a live name.
    char* (*name_text)(void* context, oa_ref32 name){};
    /// Records a name the C library allocated and returns its reference, 0 for
    /// null. `previous` is the record's old name, already freed: forget it.
    oa_ref32 (*adopt_name)(void* context, char* text, oa_ref32 previous){};
    /// For an arena, supply this instead of adopt_name. Copies text into the
    /// arena. Old names live until the arena is discarded.
    oa_ref32 (*copy_name)(void* context, const char* text){};
};

} // namespace oa::kingdoms::ui::gui
