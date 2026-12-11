// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lines written while a recording plays: one JSON object a line, so a later
// pass can label builds, moves, fights and outcomes without playing it again.
#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa {

struct World;

namespace app {

/// One recorded player, in the order the recording lists them.
struct DemoExportPlayer {
    uint8_t slot{};
    std::string side;
    uint8_t colour{};
    std::string name;
};

/// A mod the recording was played with. The base game is not a mod.
struct DemoExportMod {
    std::string id;
    std::string version;
};

/// The first line: the map, the recorder, the unit table and the players.
struct DemoExportHeader {
    std::string map;
    std::string recorder;
    std::string unit_table_sha256;
    std::optional<DemoExportMod> mod;
    std::vector<DemoExportPlayer> players;
};

/// One player at the end of the exported stretch.
struct DemoExportSeat {
    uint8_t slot{};
    uint32_t units{};
    bool commander = false;
};

/// Reads one unit's velocity in world units per tick, times 65536.
///
/// Called only for a unit that has a movement object. A null function writes
/// no velocity.
using DemoExportVelocity = void (*)(void* context, uint16_t id, int32_t& along_x, int32_t& along_z);

/// The word for a gift of stored metal or energy.
///
/// Subtype 1 is energy and 2 is metal. Subtype 3 shares sight and is not
/// written: a gift of a unit is a unit transfer, and that line says "unit".
///
/// @param subtype the resource-give subtype
/// @return "energy", "metal", or empty when that subtype is not exported
[[nodiscard]] inline std::string_view resource_gift(uint32_t subtype) noexcept {
    if (subtype == 1)
        return "energy";
    if (subtype == 2)
        return "metal";
    return {};
}

/// Writes the export file, one compact JSON object a line.
///
/// The file is replaced when it already exists. Lines are buffered and
/// flushed in chunks. Nothing here changes the match the lines describe.
class DemoExport {
  public:

    /// Opens `path`, replacing the file when it is already there.
    ///
    /// @param path the file the lines are written to
    explicit DemoExport(const std::filesystem::path& path);

    /// Flushes any lines still held. A failure while closing is not raised here.
    ~DemoExport();

    DemoExport(const DemoExport&) = delete;
    DemoExport& operator=(const DemoExport&) = delete;

    /// Writes the header line.
    ///
    /// @param described the map, the recorder, the unit table and the players
    void write_header(const DemoExportHeader& described);

    /// Writes one tracks line for every live unit, sorted by id.
    ///
    /// A live unit has a type. Positions are whole world units. Health and
    /// build progress count 65536 as full. Velocity comes from `velocity`
    /// when the unit has a movement object, and is zero otherwise.
    ///
    /// @param tick the tick the sample belongs to
    /// @param world the match the units are read from
    /// @param velocity reads one unit's velocity; null writes zeros
    /// @param velocity_context passed to `velocity`
    void write_tracks(
        uint32_t tick, const World& world, DemoExportVelocity velocity, void* velocity_context
    );

    /// Writes a created line.
    ///
    /// @param tick the tick the unit was created
    /// @param id the unit
    /// @param slot the owner's slot
    /// @param type the unit's type name
    /// @param x the east-west position, in whole world units
    /// @param z the north-south position, in whole world units
    void write_created(
        uint32_t tick, uint32_t id, uint8_t slot, std::string_view type, int32_t x, int32_t z
    );

    /// Writes a builder line.
    ///
    /// @param tick the tick the link was made
    /// @param id the unit being built
    /// @param builder the unit building it
    void write_builder(uint32_t tick, uint32_t id, uint32_t builder);

    /// Writes a finished line.
    ///
    /// @param tick the tick the unit's build reached full
    /// @param id the unit
    void write_finished(uint32_t tick, uint32_t id);

    /// Writes a killed line.
    ///
    /// @param tick the tick the unit died
    /// @param id the unit
    /// @param slot the owner's slot
    /// @param type the unit's type name
    void write_killed(uint32_t tick, uint32_t id, uint8_t slot, std::string_view type);

    /// Writes a shot line.
    ///
    /// @param tick the tick the shot was fired
    /// @param id the unit that fired
    /// @param weapon the weapon's name
    /// @param target the unit aimed at, or nothing when the shot aims at the ground
    /// @param x the aim point's east-west position, in whole world units
    /// @param z the aim point's north-south position, in whole world units
    void write_shot(
        uint32_t tick,
        uint32_t id,
        std::string_view weapon,
        std::optional<uint32_t> target,
        int32_t x,
        int32_t z
    );

    /// Writes a gift line.
    ///
    /// @param tick the tick of the gift
    /// @param from the giving player's slot
    /// @param to the receiving player's slot
    /// @param what "metal", "energy" or "unit"
    /// @param amount how much was given; one for a unit
    void write_give(uint32_t tick, uint8_t from, uint8_t to, std::string_view what, float amount);

    /// Writes the end line.
    ///
    /// @param tick the tick playback reached
    /// @param seats one entry per recorded player, in header order
    /// @param summary the playback's `demo summary:` line, including that prefix
    void write_end(uint32_t tick, std::span<const DemoExportSeat> seats, std::string_view summary);

    /// Counts a player's live units and whether that player's commander still stands.
    ///
    /// @param world the match
    /// @param slot the player slot
    /// @return the seat for an end line
    [[nodiscard]] static DemoExportSeat seat_of(const World& world, uint8_t slot);

    /// Writes every line still held and closes the file.
    ///
    /// @throws std::runtime_error when the file could not be written
    void close();

  private:

    /// Appends one line and flushes when the buffer is past a chunk.
    ///
    /// @param line the JSON object, without its newline
    void emit(std::string line);

    /// Writes the buffer to the file.
    void flush();

    std::ofstream out_;
    std::string pending_;
    bool closed_ = false;
};

} // namespace app
} // namespace oa
