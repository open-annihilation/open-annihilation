// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The frame policy both games size their window and their battle by: how the
// window opens from the stored Screen size, the remembered place and
// --resolution, the frame a battle is drawn at for the size the game shows
// at, and the two ranges --resolution is held to. A game supplies only its
// traits: its menu canvas, the smallest and the longest battle frame it
// draws, and whether a phone's battle keeps its own size. Its menus keep
// their canvas and are scaled to the window as the Menu scaling setting says
// (frame_fit); this policy sizes nothing of theirs.
//
// The header names no window system type, so a build without the platform
// layer sizes its battle by the same rule; only window_start needs the
// window's library (oa-app-shell-screen).
#pragma once

#include "oa/platform/display_modes.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/touch_hud.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <optional>

namespace oa::app {

struct WindowStart;                 // oa/app/shell/screen_size.hpp
struct WindowStartRequest;          // oa/app/shell/screen_size.hpp
enum class PlaceOverride : uint8_t; // oa/app/shell/full_screen.hpp

/// The smallest window --resolution opens; a smaller size named opens this.
inline constexpr oa::platform::display_modes::Size smallest_window_resolution{640, 480};
/// The largest window --resolution opens; a larger size named opens this.
inline constexpr oa::platform::display_modes::Size largest_window_resolution{7680, 4320};

/// The shortest short side of a phone's battle, in points.
inline constexpr int32_t phone_battle_shortest_side = 393;

/// Returns the window a --resolution size opens for a game whose menus the
/// shell sizes: each side held between smallest_window_resolution and
/// largest_window_resolution. Nothing is refused; a battle larger than its
/// game draws is scaled into the window (FramePolicy::battle_frame).
///
/// @param asked the size --resolution names
/// @return the size the window opens at
[[nodiscard]] constexpr oa::platform::display_modes::Size
window_resolution_limit(oa::platform::display_modes::Size asked) noexcept {
    return {
        std::clamp(asked.width, smallest_window_resolution.width, largest_window_resolution.width),
        std::clamp(
            asked.height, smallest_window_resolution.height, largest_window_resolution.height
        )
    };
}

/// Tells whether a battle size is a phone's: shorter than a tablet
/// (oa::ui::touch_hud::phone_short_side_points), phone_battle_shortest_side
/// or more on its short side and at least twice as long as it is short. 852
/// by 393 is one; 800 by 479 is not.
///
/// @param width the battle's width
/// @param height the battle's height
/// @return true for a phone-sized battle
[[nodiscard]] constexpr bool phone_battle_size(int32_t width, int32_t height) noexcept {
    const int32_t short_side = std::min(width, height);
    const int32_t long_side = std::max(width, height);
    return short_side < oa::ui::touch_hud::phone_short_side_points &&
           short_side >= phone_battle_shortest_side && long_side >= short_side * 2;
}

/// What differs between the games in how a frame is sized. It is data only:
/// the policy has no branch on the game, and where a game places its own
/// interface in a frame is that game's.
struct GameFrameTraits {
    /// The canvas the game's menus are drawn on: the size its window opens
    /// at with nothing stored and no size given, and the size a game without
    /// a window shows at.
    oa::ui::engine_settings::ScreenSize menu_canvas{};
    /// The smallest battle frame, a side at a time; none where a battle is
    /// drawn at any size.
    std::optional<oa::platform::display_modes::Size> min_frame{};
    /// The longest side of a battle frame, past which the frame is scaled
    /// down in proportion; none where a battle is drawn at any size.
    std::optional<int32_t> longest_side{};
    /// A battle launched at a phone's size (phone_battle_size) keeps it,
    /// though it is under min_frame.
    bool phone_sizes_allowed{};
};

/// What a start knows of its window before it opens.
struct FrameStartInputs {
    /// The preferences file that remembers the window's place; empty
    /// remembers none.
    std::filesystem::path preferences{};
    /// The stored Screen size; desktop_screen_size for none.
    oa::ui::engine_settings::ScreenSize stored{};
    /// The size --resolution names for this run. It is never stored: the run
    /// takes no stored size either, for its window or for full screen.
    std::optional<oa::platform::display_modes::Size> resolution{};
    /// The size the window opens at when nothing is stored;
    /// desktop_screen_size for the game's menu canvas.
    oa::ui::engine_settings::ScreenSize fallback{};
    /// Full screen or a window named by the command line for this run; no
    /// value named is PlaceOverride::none.
    PlaceOverride command_line{};
    /// The game's first start, and a named full screen, open full screen.
    bool start_full_screen{};
};

/// One game's frame policy: the shared rules over that game's traits.
struct FramePolicy {
    GameFrameTraits traits{}; ///< what the game supplies

    /// Decides how the game's window opens, before any window does: the
    /// stored size where the display can show it (shown_screen_size), none
    /// in a run whose size --resolution names, and the size, place and full
    /// screen plan_window_start gives for them, which alone reads the
    /// remembered place. SDL's video must be initialised.
    ///
    /// @param inputs what the start knows
    /// @param display what the display the window opens on reports of itself
    /// @param[out] request what the start asked, which take_start_screen
    ///     reads once the window is open
    /// @return how to open the window
    [[nodiscard]] WindowStart window_start(
        const FrameStartInputs& inputs,
        const oa::platform::display_modes::DisplayReport& display,
        WindowStartRequest& request
    ) const;

    /// Returns the frame a battle is drawn at. The size --resolution names
    /// wins over the size shown; a size with a side over the traits' longest
    /// is scaled down in proportion, each side rounded down; each side is
    /// then at least the traits' smallest; and a battle launched at a
    /// phone's size keeps that size where the traits allow it.
    ///
    /// @param current the size the game shows at now, which the caller
    ///     measures: its window's, the frame scaled to the screen, or
    ///     without a window the stored size or the traits' menu canvas
    /// @param launch_size the size the battle was launched at; none for a
    ///     battle the menus started
    /// @param resolution the size --resolution names for this run
    /// @return the battle's frame
    [[nodiscard]] constexpr oa::platform::display_modes::Size battle_frame(
        oa::platform::display_modes::Size current,
        std::optional<oa::platform::display_modes::Size> launch_size,
        std::optional<oa::platform::display_modes::Size> resolution
    ) const noexcept {
        if (traits.phone_sizes_allowed && launch_size &&
            phone_battle_size(launch_size->width, launch_size->height))
            return *launch_size;
        oa::platform::display_modes::Size frame = resolution.value_or(current);
        if (traits.longest_side) {
            const int64_t limit = *traits.longest_side;
            const int64_t extent = std::max<int64_t>({limit, frame.width, frame.height});
            frame.width = static_cast<int32_t>(frame.width * limit / extent);
            frame.height = static_cast<int32_t>(frame.height * limit / extent);
        }
        if (traits.min_frame) {
            frame.width = std::max(frame.width, traits.min_frame->width);
            frame.height = std::max(frame.height, traits.min_frame->height);
        }
        return frame;
    }

    /// Tells whether a scripted battle may be drawn at a size: no side over
    /// the traits' longest, and each side at least the traits' smallest or,
    /// where the traits allow it, a phone's size. The caller reports a
    /// refusal in its own words.
    ///
    /// @param width the width --resolution names
    /// @param height the height --resolution names
    /// @return true when the battle is drawn at exactly that size
    [[nodiscard]] constexpr bool
    scripted_battle_allowed(int32_t width, int32_t height) const noexcept {
        if (width <= 0 || height <= 0)
            return false;
        if (traits.longest_side && (width > *traits.longest_side || height > *traits.longest_side))
            return false;
        if (traits.phone_sizes_allowed && phone_battle_size(width, height))
            return true;
        return !traits.min_frame ||
               (width >= traits.min_frame->width && height >= traits.min_frame->height);
    }
};

} // namespace oa::app
