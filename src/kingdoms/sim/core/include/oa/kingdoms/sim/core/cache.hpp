// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A circular buffer of variable blocks. Each block names the slot that holds
// its usable bytes, then its own length, and the usable bytes follow.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::cache {

/// One block's prefix. The usable bytes begin immediately after it.
///
/// The prefix is eight bytes on every host. The length sits in the four bytes
/// before the usable bytes, which is what `sim_cache_block_size` reads. The
/// owner word is the name of the slot that holds the usable bytes, or 0 for a
/// block with no owner; the cache's `resolve_slot` turns it into the slot.
#pragma pack(push, 1)

struct CacheBlock {
    oa_ref32 owner{};
    int32_t bytes{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(CacheBlock, 8);
OA_ASSERT_OFFSET(CacheBlock, owner, 0);
OA_ASSERT_OFFSET(CacheBlock, bytes, 4);

/// Bytes in front of the usable bytes.
///
/// The carve adds this to the request, the usable bytes begin this far into
/// the block, and a remainder this short is not split off as its own block.
inline constexpr int32_t cache_block_header = 8;

/// Turns the owner word of a block into the slot it names.
///
/// `context` is `ObjectCache::context`. The slot holds the distance of the
/// block's usable bytes from the buffer's base, or 0.
using ResolveSlot = oa_ref32* (*)(void* context, oa_ref32 owner) noexcept;

/// The buffer a carve, a clear, and a rebuild share.
///
/// `capacity` is the byte count of the buffer at `base`. `cursor` is the
/// distance from `base` of the place the next carve starts. `held` is the slot
/// a rebuild fills and then clears, and `held_name` is the owner word that
/// names it. A slot holds the distance of a block's usable bytes from `base`
/// (never less than 8), or 0 for none. `resolve_slot` is supplied by the
/// cache's owner and must resolve every owner word the buffer can hold,
/// including `held_name`; a block with an owner word, met while `resolve_slot`
/// is unset, ends the program naming the call.
struct ObjectCache {
    int32_t capacity{};
    uint8_t* base{};
    int32_t cursor{};
    oa_ref32 held{};
    oa_ref32 held_name{};
    void* context{};
    ResolveSlot resolve_slot{};
};

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> cache_not_implemented = {};

/// Names the cache routines that have no body yet.
///
/// @return an empty list; each routine of this unit has a body
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Length of the block that holds `user`, or 0 when `user` is 0.
///
/// The length is the signed dword immediately before the usable bytes at
/// `user` bytes from the base. The whole value is returned, including a
/// negative length. `user` is never checked against the buffer.
///
/// @param cache buffer the block lies in
/// @param user distance of a block's usable bytes from the base, or 0
/// @return the block's byte count, or 0
[[nodiscard]] int32_t sim_cache_block_size(const ObjectCache& cache, oa_ref32 user) noexcept;

/// Carves `bytes` of usable storage from `cache` into `slot`.
///
/// Returns 0 and stores 0 when `bytes` is not positive, and when the buffer
/// is shorter than the block. Returns 1 without writing when `slot` already
/// holds a block at least that long. Otherwise takes a span from the cursor.
/// Positions are compared as signed numbers. When the cursor is too close to
/// the end of the buffer, writes `*** Cache Wrap ***` to the standard error
/// stream and starts at the base. A block whose owner slot still holds that
/// block's usable bytes is cleared as the span covers it; the owner is
/// cleared before the block's length is read again. A remainder longer than
/// the prefix is left as an ownerless block; a shorter remainder stays in the
/// carved block. The cursor then stands on the next free byte, or on the base
/// when that byte is at or past the end.
///
/// @param[in,out] cache buffer the block is taken from
/// @param[in,out] slot receives the usable bytes' distance from the base, or 0 when the carve fails
/// @param slot_name owner word that names `slot`, written into the carved block
/// @param bytes usable bytes requested
/// @return 1 when `slot` holds a block, 0 when it holds 0
/// @quirk A request the buffer cannot hold stores 0 even when `slot` was 0.
int32_t sim_carve_cache_block(
    ObjectCache& cache, oa_ref32& slot, oa_ref32 slot_name, int32_t bytes
) noexcept;

/// Drops the held block.
///
/// When the buffer has a capacity, first asks the carve for a block that
/// many bytes shorter than the capacity, using `held` and `held_name` as the
/// slot. Always stores 0 in `held` afterwards, including when the carve
/// stored a distance there.
///
/// @param[in,out] cache buffer whose held slot is cleared
void sim_rebuild_object_cache(ObjectCache& cache) noexcept;

/// Clears the owner of every block that names a slot.
///
/// Walks from the base, adding each block's length, and stops once the sum
/// reaches the capacity. A capacity of 0 or less walks nothing. The slot's
/// own value is left as it is; only the block's owner word is cleared, and
/// only when that word equals `slot_name`.
///
/// @param[in,out] cache buffer whose blocks are walked
/// @param slot_name owner word a matching block forgets
void sim_clear_cache_user(ObjectCache& cache, oa_ref32 slot_name) noexcept;

} // namespace oa::kingdoms::sim::core::cache
