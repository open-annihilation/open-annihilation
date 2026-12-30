// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lines written while a recording plays, or while a live match is played:
// one JSON object a line, so a later pass can label builds, moves, fights and
// outcomes without playing the game again, and a reader following the file
// can show the match as it goes.
#pragma once

#include "oa/base/layout/types.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa {

struct Projectile;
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
    /// Other players this one is allied with, in slot order, not including itself.
    std::vector<uint8_t> allies;
};

/// One unit slot as the export last saw it.
struct DemoExportWatch {
    uint16_t id{};
    uint16_t type{};
    uint8_t owner{};
    bool occupied = false;
    bool unfinished = false;
    /// This occupant already has a killed line, so leaving writes nothing more.
    bool killed = false;
    /// This occupant has finished, or was already finished when it was first seen.
    bool finished = false;
};

/// One player's economy for an economy line.
///
/// Stored amounts and capacities are what the player holds. Income and
/// spending are per economy settlement, which comes every 30 ticks: what the
/// player made, and what its units asked for, at the last settlement.
struct DemoExportEconomy {
    uint8_t slot{};
    float metal{};           ///< metal stored
    float metal_storage{};   ///< metal the player can store
    float metal_income{};    ///< metal made at the last settlement
    float metal_spending{};  ///< metal asked for at the last settlement
    float energy{};          ///< energy stored
    float energy_storage{};  ///< energy the player can store
    float energy_income{};   ///< energy made at the last settlement
    float energy_spending{}; ///< energy asked for at the last settlement
};

/// When the export writes the lines it holds to its file.
enum class DemoExportFlush : uint8_t {
    /// Whenever 64 KiB of lines are held, and when the file closes: a playback.
    by_size,
    /// Only when flush_lines is called, and when the file closes: a live match,
    /// which flushes between ticks so that no write falls inside one.
    by_caller,
};

/// The ticks between two tracks lines when nothing else is asked for.
inline constexpr uint32_t demo_export_tracks_ticks = 30;

/// Tells whether a tick gets a tracks line, and the economy line beside it.
///
/// @param tick the tick just played
/// @param spacing the ticks between two tracks lines; 0 writes none
/// @return true when `tick` is a nonzero multiple of `spacing`
[[nodiscard]] constexpr bool demo_export_tracks_due(uint32_t tick, uint32_t spacing) noexcept {
    return spacing != 0 && tick != 0 && tick % spacing == 0;
}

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

/// One header player from the lobby block playback bound.
///
/// A watcher is named "watcher". Arm and core keep those names. Any other
/// side is its number. `name` is the player chunk's name, still in the
/// game's code page; the header line maps it as the .oademo manifest does.
///
/// @param slot the player's place in the recording
/// @param side the lobby block's side
/// @param colour the lobby block's colour
/// @param watcher whether the lobby block marks a watcher
/// @param name the player chunk's name
/// @return the player the header writes
[[nodiscard]] DemoExportPlayer
header_player(uint8_t slot, uint8_t side, uint8_t colour, bool watcher, std::string_view name);

/// The unit table's SHA-256 a recording of a live match names.
///
/// A recording of a skirmish or campaign mission keeps one unit check for each
/// unit type the match loaded, in table order: its FBI hash and its content
/// checksum. This is the digest of those checks, as a playback's header line
/// gives it.
///
/// @param world the match
/// @return the digest in lowercase hex
[[nodiscard]] std::string match_unit_table_sha256(const World& world);

/// Writes the export file, one compact JSON object a line.
///
/// The file is replaced when it already exists. Lines are held and written
/// to the file in whole lines, all those held in one write, either in chunks
/// or when the caller says (DemoExportFlush). Nothing here changes the match
/// the lines describe.
///
/// A playback feeds it the records it admits (admit_record) and the world
/// after each frame (note_frame). A live match feeds it the match's own
/// reports of units created, finished, given and dying and of shots placed
/// (note_created and the other note_ calls), and the world after each tick.
class DemoExport {
  public:

    /// Opens `path`, replacing the file when it is already there.
    ///
    /// @param path the file the lines are written to
    /// @param flush when the lines held are written to the file
    /// @throws std::runtime_error when the file cannot be opened
    explicit DemoExport(
        const std::filesystem::path& path, DemoExportFlush flush = DemoExportFlush::by_size
    );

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

    /// Writes one economy line: each player's stored metal and energy, what
    /// each can store, and its income and spending at the last settlement.
    ///
    /// @param tick the tick the figures stand at
    /// @param players one entry per player, in header order
    void write_economy(uint32_t tick, std::span<const DemoExportEconomy> players);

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
    /// Once for an instance. An assist or a repair does not write another.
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

    /// Writes one alliance line: the other slots this player counts as allies.
    ///
    /// The list is in slot order and does not include the player. An empty
    /// list is a player allied with nobody. The line does not change the
    /// row `note_alliances` remembers.
    ///
    /// @param tick the tick the allies stand as named
    /// @param slot the player
    /// @param allies the other slots, in slot order
    void write_alliance(uint32_t tick, uint8_t slot, std::span<const uint8_t> allies);

    /// Writes an alliance line for each recorded player the first time, and
    /// again whenever that player's allies differ from the last line written.
    ///
    /// The first call is the alliances at the start of the export, including
    /// a player allied with nobody. A later call writes only the slots whose
    /// list changed. Allies are the other slots that player's row names, in
    /// slot order, not including the player.
    ///
    /// @param tick the tick the rows are read at
    /// @param world the match the rows are read from
    /// @param players how many recorded players to write, from slot 0
    void note_alliances(uint32_t tick, const World& world, uint8_t players);

    /// Writes the end line.
    ///
    /// @param tick the tick playback reached
    /// @param seats one entry per recorded player, in header order
    /// @param summary the playback's `demo summary:` line, including that prefix
    void write_end(uint32_t tick, std::span<const DemoExportSeat> seats, std::string_view summary);

    /// Writes the line for one record the playback admitted, before it is applied.
    ///
    /// A create that repeats the live unit's type, owner and position is not
    /// written, whichever recorder protocol played it. A create that lands on
    /// a live unit writes that unit's killed line first, then the new unit.
    /// A kill of an empty slot, or of a unit that already has a killed line,
    /// is not written. A gift of sight is not written. A create or a kill this
    /// writes is remembered until `note_frame`, so that check does not write
    /// it again.
    ///
    /// @param world the match before the record is applied
    /// @param sender_id the record's sender
    /// @param recorder_protocol the playback's recorder protocol
    /// @param record the record, type byte first
    /// @param size its length
    void admit_record(
        const World& world,
        uint32_t sender_id,
        uint8_t recorder_protocol,
        const uint8_t* record,
        std::size_t size
    );

    /// Remembers the units already on the field.
    ///
    /// A later `note_frame` tells which of them finished, left or were replaced.
    /// A unit that is already finished here does not become a finished line.
    ///
    /// @param world the match
    /// @param seen one entry per unit slot; replaced
    void remember_units(const World& world, std::vector<DemoExportWatch>& seen) const;

    /// After a frame, writes the lines the records did not already write.
    ///
    /// A unit whose build reached full gets one finished line for that
    /// instance. A unit that left or was replaced gets a killed line, unless
    /// that instance already has one, and a unit that arrived gets a created
    /// line, unless a record this frame already wrote it. A killed line for
    /// an id comes before the created line that reuses it.
    ///
    /// @param world the match after the frame
    /// @param seen the previous frame's units; updated
    void note_frame(const World& world, std::vector<DemoExportWatch>& seen);

    /// Writes a created line for every unit already on the field, lowest slot
    /// first, at the world's tick, and remembers them as remember_units does.
    ///
    /// A live match opens its export after its first units are placed: they
    /// get their created lines here. A unit that is already finished does not
    /// get a finished line later.
    ///
    /// @param world the match
    /// @param seen one entry per unit slot; replaced
    void introduce_units(const World& world, std::vector<DemoExportWatch>& seen);

    /// Writes the created line for a unit the live match just created.
    ///
    /// The unit's id, owner, type and position are read from its record.
    /// An empty slot writes nothing. note_frame does not write it again.
    ///
    /// @param world the match, with the unit in place
    /// @param unit the unit's slot
    void note_created(const World& world, uint16_t unit);

    /// Writes the builder line for a unit of the live match whose build
    /// reached full: the unit and the unit whose work finished it.
    ///
    /// The line is the one a recording of the match carries for that unit, so
    /// a building created finished names itself. The finished line itself
    /// comes from note_frame, after the tick.
    ///
    /// @param world the match
    /// @param unit the finished unit's slot
    /// @param builder the slot of the unit whose work finished it
    void note_finished(const World& world, uint16_t unit, uint16_t builder);

    /// Writes the killed line for a unit of the live match whose death starts.
    ///
    /// A unit that already has a killed line, and an empty slot, write nothing.
    ///
    /// @param world the match, the unit still in its slot
    /// @param unit the dying unit's slot
    void note_died(const World& world, uint16_t unit);

    /// Writes the shot line for a shot a unit's weapon fired in the live match.
    ///
    /// @param world the match
    /// @param shot the shot as it was placed
    /// @param aim the point it was aimed at; null takes the shot's own target point
    /// @param target_unit the unit it was aimed at; 0 for the ground
    void note_shot(
        const World& world, const Projectile& shot, const FixedVec3* aim, uint16_t target_unit
    );

    /// Writes the gift line for a unit one player gave another in the live match.
    ///
    /// @param world the match
    /// @param from the giving player's slot
    /// @param to the receiving player's slot
    void note_given(const World& world, uint8_t from, uint8_t to);

    /// Counts a player's live units and whether that player's commander still stands.
    ///
    /// @param world the match
    /// @param slot the player slot
    /// @return the seat for an end line
    [[nodiscard]] static DemoExportSeat seat_of(const World& world, uint8_t slot);

    /// Reads a player's economy from its record, as the match settled it.
    ///
    /// @param world the match
    /// @param slot the player slot; a slot past the table reads zeros
    /// @return the figures for an economy line
    [[nodiscard]] static DemoExportEconomy economy_of(const World& world, uint8_t slot);

    /// Writes every line held to the file now, in one write, and flushes it.
    ///
    /// Between two calls the file ends with a whole line.
    ///
    /// @throws std::runtime_error when the file could not be written
    void flush_lines();

    /// Writes every line still held and closes the file.
    ///
    /// @throws std::runtime_error when the file could not be written
    void close();

  private:

    /// Appends one line; under DemoExportFlush::by_size, flushes when the
    /// held lines are past a chunk.
    ///
    /// @param line the JSON object, without its newline
    void emit(std::string line);

    /// Writes the held lines to the file in one write and flushes it.
    void flush();

    /// Whether this frame's records already wrote a created line for `id`.
    ///
    /// @param id the unit
    /// @return true when a created line was written
    [[nodiscard]] bool wrote_created(uint32_t id) const;

    /// Whether this frame's records already wrote a killed line for `id`.
    ///
    /// @param id the unit
    /// @return true when a killed line was written
    [[nodiscard]] bool wrote_killed(uint32_t id) const;

    /// Remembers that a created or killed line was written for `id`.
    ///
    /// @param created true for a created line, false for a killed line
    /// @param id the unit
    void remember_line(bool created, uint32_t id);

    /// Forgets the created and killed lines of the frame just written.
    void clear_frame();

    /// Forgets a killed line for `id`, so the next instance can have its own.
    ///
    /// @param id the unit
    void clear_dead(uint32_t id);

    /// The file. Its own buffer holds a flush of up to 1 MiB, so such a
    /// flush reaches the system as one write.
    std::FILE* out_ = nullptr;
    DemoExportFlush flush_ = DemoExportFlush::by_size;
    std::string pending_;
    bool closed_ = false;
    std::vector<uint32_t> created_ids_;
    std::vector<uint32_t> killed_ids_;
    /// Ids whose current instance already has a killed line.
    std::vector<uint32_t> dead_ids_;
    /// Allies last written for each slot. Empty until that slot's first line.
    std::vector<std::optional<std::vector<uint8_t>>> alliance_rows_;
};

} // namespace app
} // namespace oa
