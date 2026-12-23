// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A game's cursor as the system pointer. The game colours one cursor frame
// to 32-bit ARGB and names it with an identity of its own; the system
// cursor made from it is kept in the caller's cache, so the same identity
// is the same system cursor for as long as the cache holds it. Which
// cursor to show, and when the game draws its own instead, stay the game's.
#pragma once

#include <cstdint>
#include <map>
#include <span>

struct SDL_Cursor;

namespace oa::app {

/// One cursor frame as the system pointer takes it.
struct HardwareCursorPicture {
    int32_t width{};  ///< pixels in a row
    int32_t height{}; ///< rows
    int32_t hot_x{};  ///< column of the picture that lies on the pointer's point
    int32_t hot_y{};  ///< row of the picture that lies on the pointer's point
    /// 32-bit ARGB pixels, `width` to a row; alpha 0 is a clear pixel.
    std::span<const uint32_t> argb{};
};

/// The system cursors a caller has had made, one for each identity. The
/// caller owns it and empties it before the window's video closes.
class HardwareCursorCache {
  public:

    HardwareCursorCache() = default;
    HardwareCursorCache(const HardwareCursorCache&) = delete;
    HardwareCursorCache& operator=(const HardwareCursorCache&) = delete;
    /// Frees every cursor, as clear() does.
    ~HardwareCursorCache();

    /// Tells whether a cursor was made for an identity, so a caller need not
    /// colour its picture again.
    ///
    /// @param identity the caller's name for one cursor frame and its colours
    /// @return true when set_hardware_cursor() would reuse a kept cursor
    [[nodiscard]] bool holds(uint64_t identity) const noexcept;

    /// Frees every cursor. The system's default cursor returns when the
    /// one shown was among them.
    void clear() noexcept;

    /// Returns the cursor kept for an identity.
    ///
    /// @param identity the caller's name for one cursor frame and its colours
    /// @return the cursor, which the cache still owns; null when none was made
    [[nodiscard]] SDL_Cursor* kept(uint64_t identity) const noexcept;

    /// Takes a cursor made for an identity that has none, and frees it with
    /// the others.
    ///
    /// @param identity the caller's name for one cursor frame and its colours
    /// @param cursor the cursor SDL made
    void keep(uint64_t identity, SDL_Cursor* cursor);

  private:

    std::map<uint64_t, SDL_Cursor*> made_{};
};

/// Shows a game cursor frame as the system pointer, or hides the pointer.
///
/// A cursor the cache holds for `identity` is shown again as it is, and
/// `picture`'s pixels are not read. Otherwise one is made from `picture`
/// and kept. Standard output gets one line, `SDL cursor set: picture
/// <identity>, made` or `..., kept`, only when the system's current cursor
/// changes: a frame that asks for the cursor already set writes nothing.
///
/// @param[in,out] cache the caller's cursors
/// @param identity the caller's name for this frame and its colours
/// @param picture the frame; null hides the system pointer and keeps the cache
/// @return true when the system pointer now shows this cursor; false when it
///     was hidden or the system refused the cursor, and the game draws its own
bool set_hardware_cursor(
    HardwareCursorCache& cache, uint64_t identity, const HardwareCursorPicture* picture
);

} // namespace oa::app
