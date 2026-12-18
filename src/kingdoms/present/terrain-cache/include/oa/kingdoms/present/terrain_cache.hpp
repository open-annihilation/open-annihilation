// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms terrain kept ready to draw.
//
// castle.tnt is 8,704 by 8,704 pixels. A 16-bit picture of the whole map is
// castle_whole_picture_bytes. The view asks for graphic units of 32 pixels,
// each unit is decoded from the JPEG that unit names, and the cache keeps a
// platform-sized set of those units.
#pragma once

#include "oa/kingdoms/core/game/terrain.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace oa::kingdoms::present::terrain_cache {

/// Pixels on a side of one graphic unit.
inline constexpr uint32_t graphic_unit_pixels = 32;

/// Graphic units in one 256-pixel ground section: eight along each edge.
inline constexpr uint32_t graphic_units_per_section = 64;

/// Samples stored for one graphic unit.
inline constexpr uint32_t samples_per_unit = graphic_unit_pixels * graphic_unit_pixels;

/// Bytes of the 16-bit samples of one graphic unit.
inline constexpr uint32_t sample_bytes_per_unit = samples_per_unit * sizeof(uint16_t);

/// Most graphic units a cache will reserve. Past this the program ends.
inline constexpr uint32_t max_cache_units = 65536;

/// Bytes of a 16-bit picture of castle.tnt (8,704 by 8,704).
inline constexpr uint64_t castle_whole_picture_bytes = 8704ull * 8704ull * 2ull;

/// Seats in the heavy scenario, the session's player limit.
inline constexpr uint32_t scenario_players = 8;

/// Units each seat may field in that scenario.
inline constexpr uint32_t scenario_units_per_player = 500;

/// Unit slots the heavy scenario reserves.
inline constexpr uint32_t scenario_unit_slots = scenario_players * scenario_units_per_player;

/// Bytes reserved for one unit slot: the unit, its script and its picture.
inline constexpr uint32_t scenario_bytes_per_unit = 8192;

/// Bytes reserved for every unit slot of the heavy scenario.
inline constexpr uint64_t scenario_unit_bytes =
    static_cast<uint64_t>(scenario_unit_slots) * scenario_bytes_per_unit;

/// Width of the frame the budgets include, in pixels.
inline constexpr uint32_t presentation_width = 1920;

/// Height of the frame the budgets include, in pixels.
inline constexpr uint32_t presentation_height = 1080;

/// Bytes of that frame: 16-bit samples plus the 32-bit pixels handed to the window.
inline constexpr uint64_t presentation_bytes =
    static_cast<uint64_t>(presentation_width) * presentation_height * 6ull;

/// Bytes of one decoded terrain JPEG at the largest size the game ships (1,024 square,
/// red, green and blue). The cache holds one such picture while it cuts graphic units
/// out of it, then drops it.
inline constexpr uint64_t jpeg_scratch_bytes = 1024ull * 1024ull * 3ull;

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

/// Frame time, the time to fill one new view, the process peak and the terrain cache.
///
/// `frame_microseconds` is a drawn frame whose graphic units are already in the cache
/// (30 frames a second is 33,333 microseconds). `view_decode_microseconds` is the time
/// to decode the graphic units of one new 1,024 by 768 window of castle.tnt.
/// `cache_bytes` is the most the cache of `cache_units` may reserve.
/// `peak_bytes` is the most the process may hold in a 500-unit battle on that map:
/// the cache, the unit slots, the frame, one JPEG scratch and the map's grids, with
/// the rest left for simulation, sound and the menus.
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
    /// Graphic units the cache keeps.
    uint32_t cache_units = 0;
    /// Most bytes that cache may reserve.
    uint64_t cache_bytes = 0;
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

/// Test-only. Later calls to host_platform report this row for the rest of the process.
///
/// @param platform a named budget row
void force_host_platform_for_test(Platform platform) noexcept;

/// Test-only. The next ground load uploads every section instead of the machine's row.
void upload_whole_map_for_test() noexcept;

/// @return whether upload_whole_map_for_test was called in this process
[[nodiscard]] bool whole_map_upload_for_test() noexcept;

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

/// How many graphic units a view may keep on this machine.
///
/// A view that asks for more than the machine's cache is cut to that cache.
///
/// @param asked graphic units the view wants
/// @return `asked`, or the machine's cache when `asked` is larger
[[nodiscard]] uint32_t slots_for(uint32_t asked) noexcept;

using GraphicCell = KingdomsGraphicCell;

/// Copies the JPEG named by `texture_name` into `bytes`.
///
/// Returns false when that picture is not there. A null source with a non-empty
/// request ends the program.
using TextureSource = bool (*)(void* context, uint32_t texture_name, std::vector<uint8_t>& bytes);

/// Graphic units kept as 16-bit samples, ready to draw.
///
/// The cache reserves its slots when it is created. A unit the view asks for is
/// decoded from its JPEG when it is not already kept. One JPEG is decoded once
/// per request and then dropped. Asking for more units than the cache holds
/// drops the units least recently asked for.
class Cache {
  public:

    /// What one request did.
    struct Result {
        /// JPEGs decoded for units that were not kept.
        uint32_t decoded_pictures = 0;
        /// Units written into the cache.
        uint32_t units_stored = 0;
        /// Units that were already kept.
        uint32_t units_reused = 0;
        /// Units whose picture was missing, refused, or would not fit a cache of no slots.
        uint32_t units_refused = 0;
        /// Units kept after the request.
        uint32_t resident_units = 0;
        /// Bytes of the samples of the units kept.
        uint64_t resident_bytes = 0;
        /// Bytes reserved for the slots, whether or not a unit sits there.
        uint64_t reserved_bytes = 0;
    };

    /// Reserves `capacity_units` slots. Above `max_cache_units` the program ends.
    ///
    /// @param capacity_units graphic units the cache keeps
    explicit Cache(uint32_t capacity_units);

    Cache(const Cache&) = delete;
    Cache& operator=(const Cache&) = delete;
    Cache(Cache&&) = delete;
    Cache& operator=(Cache&&) = delete;
    ~Cache() = default;

    /// Decodes and keeps the graphic units in `cells`.
    ///
    /// Cells are taken in order. A cell already kept is not decoded again. A JPEG
    /// is decoded once for the cells of that request that name it and were missing.
    /// A picture the source does not have, a picture the decoder refuses, or a
    /// picture that is not grey or red-green-blue, refuses those cells and keeps
    /// going. A cache of no slots refuses every cell and does not call the source.
    ///
    /// With a palette, each JPEG is drawn as the game draws a map's ground: every
    /// pixel becomes one of the palette's colours, with Floyd-Steinberg dithering
    /// over the whole picture, and a unit keeps the samples of those colours. A
    /// grey picture is refused then. A kept unit is not drawn again, so one cache
    /// serves one palette.
    ///
    /// @param cells the units the view is asking for
    /// @param source reads one JPEG; null with a non-empty `cells` ends the program
    /// @param context passed to `source`
    /// @param palette empty, or the map's 256 colours as 768 bytes of red, green, blue
    /// @return the counts and the memory after the request
    [[nodiscard]] Result fill(
        std::span<const GraphicCell> cells,
        TextureSource source,
        void* context,
        std::span<const uint8_t> palette = {}
    );

    /// The samples of a kept unit, `samples_per_unit` of them, or null when it is not kept.
    ///
    /// @param cell the unit
    /// @return the samples, or null
    [[nodiscard]] const uint16_t* find(GraphicCell cell) const noexcept;

    /// @return graphic units the cache can keep
    [[nodiscard]] uint32_t capacity() const noexcept;

    /// @return graphic units currently kept
    [[nodiscard]] uint32_t resident_units() const noexcept;

    /// @return bytes of the samples of the units kept
    [[nodiscard]] uint64_t resident_bytes() const noexcept;

    /// @return bytes reserved for the slots
    [[nodiscard]] uint64_t reserved_bytes() const noexcept;

    /// @return bytes of one slot, samples included
    [[nodiscard]] static uint32_t slot_bytes() noexcept;

  private:

    /// One kept graphic unit. The five unused bytes keep the slot at 2,064 bytes,
    /// which is what the platform cache ceilings were sized for.
    struct Slot {
        uint16_t samples[samples_per_unit]{};
        uint32_t texture = 0;
        uint32_t stamp = 0;
        uint8_t column = 0;
        uint8_t row = 0;
        uint8_t occupied = 0;
        uint8_t unused[5]{};
    };

    static_assert(sizeof(Slot) == 2064, "a slot is the samples plus 16 bytes");

    /// The slot that keeps this unit, or -1 when it is not kept.
    [[nodiscard]] int32_t locate(uint32_t texture, uint8_t column, uint8_t row) const noexcept;
    /// The next stamp. Stamps increase for the life of the cache.
    [[nodiscard]] uint32_t next_stamp() noexcept;
    /// Marks a kept unit as just asked for.
    void touch(uint32_t slot_index) noexcept;
    /// A free slot, or the unit least recently asked for.
    [[nodiscard]] uint32_t acquire();
    /// Writes one graphic unit's samples into a slot and records it.
    void install(
        uint32_t slot_index,
        GraphicCell cell,
        const uint8_t* pixels,
        int32_t width,
        int32_t height,
        int32_t row_bytes,
        uint32_t components,
        std::span<const uint8_t> palette
    );
    /// Copies the units kept and the reservation into a result.
    void finish(Result& result) const noexcept;

    uint32_t capacity_{};
    uint32_t resident_{};
    uint32_t next_stamp_{};
    std::vector<Slot> slots_{};
};

} // namespace oa::kingdoms::present::terrain_cache
