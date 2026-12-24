// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' ground sections kept ready to draw, within the machine's terrain
// budget (oa/present/gpu_world/terrain_pictures.hpp), and the time and memory
// each machine allows a battle.
#pragma once

#include "oa/kingdoms/core/game/terrain.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace oa::kingdoms::present::terrain_cache {

/// Bytes a ground section takes: 256 by 256 palette indices.
inline constexpr uint64_t section_bytes = 256 * 256;

/// Bytes of one 32-pixel square of a section, the unit the reports count in.
inline constexpr uint64_t square_bytes = 32 * 32;

/// A machine the budgets name.
enum class Platform : int32_t {
    macos,
    windows_x64,
    windows_x86,
    windows_arm64,
    windows_xp,
    linux_x64,
    raspberry_pi_4,
    raspberry_pi_2,
    ios,
    ipados,
    steam_deck,
    count
};

/// Frame time, the time to fill one new view and the process peak.
///
/// `frame_microseconds` is a drawn frame whose sections are already kept
/// (30 frames a second is 33,333 microseconds). `view_decode_microseconds` is the time
/// to decode the sections of one new 1,024 by 768 window of castle.tnt.
/// `peak_bytes` is the most the process may hold in a 500-unit battle on that map.
struct Budget {
    /// The machine.
    Platform platform = Platform::macos;
    /// Short name of the machine.
    const char* name = "";
    /// Most bytes the process may hold.
    uint64_t peak_bytes = 0;
    /// Most microseconds for a frame whose terrain is already cached.
    uint32_t frame_microseconds = 0;
    /// Most microseconds to decode one new 1,024 by 768 window.
    uint32_t view_decode_microseconds = 0;
};

/// Every platform's budget, in Platform order.
///
/// @return the budgets, one per platform except count
[[nodiscard]] std::span<const Budget> budgets() noexcept;

/// The budget of one platform. A value outside the named platforms ends the program.
///
/// @param platform the machine
/// @return that machine's budget
[[nodiscard]] const Budget& budget_for(Platform platform) noexcept;

/// The budget row for the machine the game is running on.
///
/// Windows before Vista uses the Windows XP row. A Raspberry Pi 2, Pi 3 or Zero uses the
/// small row; a later Pi uses the Raspberry Pi 4 row. An iPhone and an iPad both use the
/// iOS row, whose numbers are the iPadOS row's.
///
/// @return that machine's platform
[[nodiscard]] Platform host_platform() noexcept;

/// Which Raspberry Pi row a board's model name uses.
///
/// @param model the model's text, as the board reports it; a NUL and whatever follows it are ignored
/// @return the small row for a Pi 2, Pi 3, Zero, Pi 1 or Compute Module 3, otherwise the Pi 4 row
[[nodiscard]] Platform platform_for_pi_model(std::string_view model) noexcept;

/// The Linux budget row for a Steam Deck, a Raspberry Pi, or any other Linux machine.
///
/// A Steam Deck wins when both flags are set. A Raspberry Pi uses platform_for_pi_model.
///
/// @param steam_deck the machine is a Steam Deck
/// @param raspberry_pi the board is a Raspberry Pi
/// @param model the board's model text when raspberry_pi is set
/// @return the row those facts select
[[nodiscard]] Platform
platform_for_linux(bool steam_deck, bool raspberry_pi, std::string_view model) noexcept;

/// The terrain budget of the machine the game is running on.
///
/// @return bytes, `oa::present::gpu_world::terrain_budget` of its memory
[[nodiscard]] uint64_t machine_terrain_budget() noexcept;

/// How a cache gets a section's texture and gives it back.
struct SectionHooks {
    void* context{};
    /// Makes a section's texture. Zero: the game has no such picture.
    oa_ref32 (*load)(void* context, const KingdomsTerrainTile& section){};
    /// Releases a texture `load` made.
    void (*release)(void* context, oa_ref32 texture){};
};

/// Keeps a map's sections loaded as they are drawn.
///
/// The textures stay in the map's own section list, which the game draws from.
/// Past its budget the cache drops the section used longest ago, but never one
/// of the view being drawn: a view larger than the budget is kept whole.
class SectionCache {
  public:

    /// Starts on a map. Sections that hold a texture already count as kept.
    ///
    /// @param sections the map's sections, which stay where they are
    /// @param budget most bytes of sections to keep
    /// @param hooks what loads and releases a texture
    void open(std::span<KingdomsTerrainTile> sections, uint64_t budget, SectionHooks hooks);

    /// Starts a new view: the sections of the one before may be dropped.
    void begin_view() noexcept;

    /// Loads a section the view draws and holds it until the next view.
    ///
    /// The first section of a map that is not there or has no picture is named
    /// on the error stream.
    ///
    /// @param section its place in the list
    /// @return its texture, or zero for a section that is not there
    oa_ref32 keep(uint32_t section);

    /// Loads a section to be read at once. A later call may drop it.
    ///
    /// @param section its place in the list
    /// @return its texture, or zero for a section that is not there
    oa_ref32 borrow(uint32_t section);

    /// @return bytes of the sections kept
    [[nodiscard]] uint64_t kept_bytes() const noexcept { return kept_ * section_bytes; }

    /// @return most bytes of sections kept, but for the view's own
    [[nodiscard]] uint64_t budget() const noexcept { return budget_; }

    /// @return sections loaded since the map was opened
    [[nodiscard]] uint32_t loads() const noexcept { return loads_; }

    /// @return sections dropped since the map was opened
    [[nodiscard]] uint32_t drops() const noexcept { return drops_; }

  private:

    /// When a section was last used, and the last view that held it.
    struct Use {
        uint64_t at{};
        uint64_t view{};
    };

    /// Drops one section. False when the view holds every one kept.
    bool drop_oldest();

    std::span<KingdomsTerrainTile> sections_{};
    std::vector<Use> uses_{};
    SectionHooks hooks_{};
    uint64_t budget_{};
    uint64_t kept_{};
    uint64_t clock_{};
    uint64_t view_{1};
    uint32_t loads_{};
    uint32_t drops_{};
    bool reported_{}; ///< a section without a picture was named
};

} // namespace oa::kingdoms::present::terrain_cache
