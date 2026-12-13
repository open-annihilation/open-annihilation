// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A circular buffer of variable blocks. Each block names the slot that holds
// its usable bytes, then its own length, and the usable bytes follow.
#pragma once

#include "oa/base/layout.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::cache {

/// One block's prefix. The usable bytes begin immediately after it.
///
/// The length sits in the four bytes before those usable bytes, which is
/// what `sim_cache_block_size` reads. A pointer is four bytes wide in the
/// game, so this prefix is eight bytes there.
#pragma pack(push, 1)

struct CacheBlock {
    void** owner{};
    int32_t bytes{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(CacheBlock, sizeof(void*) + sizeof(int32_t));
OA_ASSERT_OFFSET(CacheBlock, owner, 0);
OA_ASSERT_OFFSET(CacheBlock, bytes, sizeof(void*));

/// Bytes in front of the usable bytes.
///
/// The carve adds this to the request, the usable pointer is this far into
/// the block, and a remainder this short is not split off as its own block.
inline constexpr int32_t cache_block_header = static_cast<int32_t>(sizeof(void*) + sizeof(int32_t));

/// The buffer a carve, a clear, and a rebuild share.
///
/// `capacity` is the byte count of the buffer at `base`. `cursor` is where
/// the next carve starts. `held` is the slot a rebuild fills and then clears.
/// The game packs these four fields into sixteen bytes.
struct ObjectCache {
    int32_t capacity{};
    CacheBlock* base{};
    CacheBlock* cursor{};
    void* held{};
};

static_assert(sizeof(void*) != 8 || sizeof(ObjectCache) == 32);
static_assert(sizeof(void*) != 8 || offsetof(ObjectCache, capacity) == 0);
static_assert(sizeof(void*) != 8 || offsetof(ObjectCache, base) == 8);
static_assert(sizeof(void*) != 8 || offsetof(ObjectCache, cursor) == 16);
static_assert(sizeof(void*) != 8 || offsetof(ObjectCache, held) == 24);

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> cache_not_implemented = {};

/// Names the cache routines that have no body yet.
///
/// @return an empty list; each routine of this unit has a body
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Length of the block that holds `user`, or 0 when `user` is null.
///
/// The length is the signed dword immediately before `user`. The whole
/// value is returned, including a negative length.
///
/// @param user usable bytes of a block, or null
/// @return the block's byte count, or 0
[[nodiscard]] int32_t sim_cache_block_size(const void* user) noexcept;

/// Carves `bytes` of usable storage from `cache` into `slot`.
///
/// Returns 0 and stores null when `bytes` is not positive, and when the
/// buffer is shorter than the block. Returns 1 without writing when `slot`
/// already holds a block at least that long. Otherwise takes a span from
/// the cursor. When the cursor is too close to the end of the buffer, writes
/// `*** Cache Wrap ***` to the standard error stream and starts at the base.
/// A block whose owner still points at its usable bytes is cleared as the
/// span covers it. A remainder longer than the prefix is left as an
/// ownerless block; a shorter remainder stays in the carved block. The
/// cursor then stands on the next free byte, or on the base when that byte
/// is at or past the end.
///
/// @param[in,out] cache buffer the block is taken from
/// @param[in,out] slot receives the usable pointer, or null when the carve fails
/// @param bytes usable bytes requested
/// @return 1 when `slot` holds a block, 0 when it holds null
/// @quirk A request the buffer cannot hold stores null even when `slot` was null.
int32_t sim_carve_cache_block(ObjectCache& cache, void*& slot, int32_t bytes) noexcept;

/// Drops the held block.
///
/// When the buffer has a capacity, first asks the carve for a block that
/// many bytes shorter than the capacity, using `held` as the slot. Always
/// stores null in `held` afterwards, including when the carve stored a
/// pointer there.
///
/// @param[in,out] cache buffer whose held slot is cleared
void sim_rebuild_object_cache(ObjectCache& cache) noexcept;

/// Clears the owner of every block that names `slot`.
///
/// Walks from the base, adding each block's length, and stops once the sum
/// reaches the capacity. A capacity of 0 or less walks nothing. The slot's
/// own pointer is left as it is; only the block's owner word is cleared,
/// and only when that word is the address of `slot`.
///
/// @param[in,out] cache buffer whose blocks are walked
/// @param slot owner a matching block forgets
void sim_clear_cache_user(ObjectCache& cache, void*& slot) noexcept;

} // namespace oa::kingdoms::sim::core::cache
