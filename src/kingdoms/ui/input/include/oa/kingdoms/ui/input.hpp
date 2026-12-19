// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The fallback cursor and the ring of posted interface events.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <cstdint>

namespace oa::kingdoms::ui::input {

/// Posted events live in the service object from this byte onward.
inline constexpr uint32_t posted_capacity_at = 0x54;
inline constexpr uint32_t posted_slots_at = 0x58;
inline constexpr uint32_t posted_write_at = 0xd0;
inline constexpr uint32_t posted_read_at = 0xd4;
/// The ring holds at most this many events. A larger limit is stored as this.
inline constexpr int32_t posted_slot_limit = 30;
/// Bytes a service object must provide for the ring fields.
inline constexpr uint32_t posted_service_bytes = 0xd8;

/// Stores the fallback cursor when `index` is from -1 through 31.
///
/// Other values leave the handler unchanged. The fallback is used while no
/// loaded cursor is selected.
///
/// @param handler the cursor handler
/// @param index the fallback slot, or a value outside the table
void choose_cursor(KingdomsCursorHandler& handler, int32_t index) noexcept;

/// A filter for a posted event. A low byte other than zero rejects the event.
/// The pointer is valid only for the call.
using PostedFilter = int32_t (*)(int32_t event, void* context);

/// Returns the next posted event the filter keeps, without removing it.
///
/// A null filter keeps every event. A rejected event is dropped. An empty
/// ring returns 0.
///
/// @param service the service object, at least posted_service_bytes
/// @param filter the filter, or null
/// @param context passed to the filter
/// @return the event, or 0 when none remains
/// @quirk A kept event whose value is 0 is not dropped and is not returned,
///        so the same slot is read again.
[[nodiscard]] int32_t peek_posted(uint8_t* service, PostedFilter filter, void* context) noexcept;

/// Removes and returns the next posted event the filter keeps.
///
/// The slot is dropped before the filter runs. A null filter keeps a nonzero
/// event. An empty ring returns 0.
///
/// @param service the service object, at least posted_service_bytes
/// @param filter the filter, or null
/// @param context passed to the filter
/// @return the event, or 0 when none remains
[[nodiscard]] int32_t read_posted(uint8_t* service, PostedFilter filter, void* context) noexcept;

/// Sets how many posted slots the ring uses, then clears both cursors.
///
/// A limit of 31 or more is stored as posted_slot_limit. A negative limit is stored as given.
///
/// @param service the service object, at least posted_service_bytes
/// @param limit the requested slot count
void set_posted_limit(uint8_t* service, int32_t limit) noexcept;

} // namespace oa::kingdoms::ui::input
