// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match clock: the autostop switch, one tick, and match start.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/effect_slot.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/movement/path_grids.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::tick {

/// Value the shared seeder takes when the autostop switch is set.
///
/// The tick, the frame pump, and match start pass it. The match holds the
/// generator state.
inline constexpr uint32_t autostop_seed = 0x4d2;

/// Pause bit set while the furthest body is at least 120 steps behind.
inline constexpr uint16_t pause_lag_bit = 0x0002u;

/// Pause bit set while that lag, after the 3600 cap, is at least 450.
inline constexpr uint16_t pause_heavy_bit = 0x0004u;

/// Pause bit set while the live speed is below its target.
inline constexpr uint16_t pause_pace_bit = 0x0008u;

/// Loaded-gate bit set when the wait for the other seats ends.
inline constexpr uint8_t loaded_gate_open_bit = 0x02u;

/// Loaded-gate bit the wait loop polls. Someone else sets it.
inline constexpr uint8_t loaded_gate_ready_bit = 0x08u;

/// Seat status the behind-seat walk keeps.
inline constexpr uint8_t behind_seat_status = 3;

/// Seat status that stores the local seat and the periodic seat.
inline constexpr uint8_t seat_mode_local = 1;

/// Seat status that sets a seat up as the second mode.
inline constexpr uint8_t seat_mode_remote = 2;

/// Generator, autostop switch, lock, and the resend deadline.
///
/// These sit beside the match, not in its record. The lock ratio starts at 2
/// and is used only while the lock byte is set. The command line is read
/// once, on the first autostop query. The sync gate starts at 1 and is only
/// ever cleared, by the code that leaves the networked game.
///
/// The C runtime generator has one state for the whole game, which the caller
/// owns and names here: the wind draws from it, and the autostop seed and
/// match start write it. Its value starts at 1. A clock that names no state
/// ends the program when the generator is used.
struct MatchClock {
    uint32_t generator{};
    uint32_t* runtime_seed{};
    uint8_t autostop_seen{};
    uint32_t autostop_count{};
    uint8_t lock_step{};
    int32_t lock_ratio{2};
    int32_t resend_due{};
    int32_t sync_gate{1};
    const char* command_line{};
    /// Initial generator input, retained even when the generator has advanced.
    uint32_t match_seed{};
};

/// The byte the frame pump reads from the input record.
///
/// The match stores a reference. The byte at quiet is the one a nonzero
/// value uses to skip the key dispatch and the edge scroll. The bytes in
/// front of it are carried and not read here.
struct InputHold {
    uint8_t carried[0x20]{};
    uint8_t quiet{};
};

OA_ASSERT_OFFSET(InputHold, quiet, 0x20);

/// Two halves of the counter sampled when a match starts. Their sum, wrapped
/// at 32 bits, seeds the shared generator.
struct CounterParts {
    uint32_t low{};
    uint32_t high{};
};

struct MissionSetup;

/// Records for the selected mission, sight refill and movement refresh.
struct MatchStartArgs {
    const KingdomsMatchSettings* settings{};
    MissionSetup* mission{};
    const visibility::SightBuffers* sight{};
    visibility::SightQueue* sight_queue{};
    const visibility::SightHooks* sight_hooks{};
    data::defs_movement::MovementClass* classes{};
    const movement::PathGridHooks* path_hooks{};
    /// Match, units and calls of the occupied-seat walk. Its match is the one
    /// being started.
    units::UnitEnv* units{};
    /// Both generators use this seed when given, including zero.
    std::optional<uint32_t> seed{};
    /// An interactive start can report the first unavailable mission service
    /// and discard this match. Without a destination, a missing call is fatal.
    std::string_view* missing_service{};

    /// Runs a loading operation or reports the first missing service to the caller.
    /// @param operation service to call
    /// @param context owner of the service
    /// @param name name to report when the service is unavailable
    /// @return true when loading can continue
    [[nodiscard]] bool
    run(void (*operation)(void*), void* context, std::string_view name) const noexcept;
};

/// Records the simulation step passes to the unit routines it calls.
///
/// An unset one ends the program and names the routine that needed it.
struct TickRecords {
    /// Match, units and calls of the occupied-seat walk. Its match is the one
    /// being stepped.
    units::UnitEnv* units{};
    /// Calls of the unit step and state send.
    const walk::WalkHooks* walk{};
    /// Sight records waiting for their deadline.
    visibility::SightQueue* sight_queue{};
    /// Calls of the sight expiry.
    const visibility::SightHooks* sight_hooks{};
};

/// Calls this clock makes into other modules.
///
/// An unset call ends the program and names the call. It does not skip.
/// A result is read as a whole 32-bit value unless the comment says only its
/// low byte is read.
struct TickHooks {
    void* context{};

    /// Milliseconds. The whole 32-bit result is the sample. Called once while a
    /// frame is prepared, again around a stalled network send, and once
    /// after a picture is written.
    int32_t (*milliseconds)(void* context){};

    /// Counter halves sampled once at match start, before the time of day.
    void (*counter)(void* context, CounterParts& parts){};

    /// Seconds. Called twice around match start, and the second result minus
    /// the first is the load time.
    double (*seconds)(void* context){};

    /// Opens the named file with the given mode, writes the count of bytes of
    /// the load-time text, and closes it. The count excludes the terminating
    /// NUL. The name is `c:\\TAKTimings.txt` and the mode `a+`. A false
    /// result is a failed open: nothing is written.
    bool (*append_timing)(
        void* context, const char* name, const char* mode, const char* bytes, uint32_t count
    ){};

    /// Sleeps the calling thread for the given milliseconds.
    void (*sleep)(void* context, uint32_t milliseconds){};

    /// Phase-sample hooks. Forwarded whenever phase marks are on.
    /// The sample reads the cycle counter only when sampling is nonzero.
    /// An unset read then ends the program and names `read_cycles`.
    phases::PhaseClockHooks phase{};

    /// Network record dispatch. No arguments. The result is ignored.
    void (*dispatch_records)(void* context){};

    /// Optional call before each step advances the tick count. An order given
    /// here carries the count of the steps completed so far.
    void (*before_tick)(void* context){};

    /// Optional observation after advancing the tick and before the unit scan.
    void (*sample_tick)(void* context){};

    /// Optional answer, after each step, to whether the work that follows a
    /// frame's steps is due: sight, the message ring and the radar's plot. When
    /// it is set, that work does not depend on how many steps a frame takes.
    /// Without it, the work is done once at the end of each frame.
    bool (*ends_frame)(void* context){};

    /// Scans live units. No arguments. The result is ignored.
    void (*scan_units)(void* context){};

    /// Steps shot records. No arguments. The result is ignored.
    void (*step_shots)(void* context){};

    /// Destroys one fixed object that is not the match. No arguments.
    void (*destroy_fixed)(void* context){};

    /// Player-status step. The first argument is the original iteration
    /// count. The second is how many iterations remain after this one
    /// starts. Match start passes 1 and 0. Stays a call until the seat
    /// advance of the network match has a body: today that routine ends the
    /// program, so every step would end it.
    void (*tick_player_status)(void* context, int32_t original, int32_t remaining){};

    /// Map-feature step. No arguments.
    void (*tick_map_features)(void* context){};

    /// Animation playbacks. No arguments.
    void (*tick_anim_plays)(void* context){};

    /// Chase camera. No arguments.
    void (*chase_focus)(void* context){};

    /// Effect prune. No arguments.
    void (*prune_effects)(void* context){};

    /// Smoke emitter. The object is a fixed emitter, not the match.
    /// The result is ignored.
    void (*step_smoke)(void* context){};

    /// Advances effect nodes. No arguments.
    void (*advance_effects)(void* context){};

    /// Effect object, made on first use. A null result ends the program.
    EffectSlot* (*effect_slot)(void* context){};

    /// Virtual call on a fixed object. The body returns without reading.
    /// The result is ignored.
    void (*virtual_slot)(void* context){};

    /// Fixed-object call used when the network flag and the sync gate are
    /// both set. The argument is 0. The result is ignored.
    void (*sync_object)(void* context, int32_t argument){};

    /// Message ring. No arguments.
    void (*advance_messages)(void* context){};

    /// Plots visible units. The object is the effect slot from effect_slot.
    void (*plot_visible)(void* context, EffectSlot& slot){};

    /// Key dispatch. Called when the input byte is zero. No arguments.
    void (*dispatch_keys)(void* context){};

    /// Edge scroll. Called in that same case, after the keys. No arguments.
    void (*edge_scroll)(void* context){};

    /// Playfield unit list. No arguments.
    void (*list_units)(void* context){};

    /// Desktop refresh. Both arguments are 1.
    void (*refresh_desktop)(void* context, int32_t first, int32_t second){};

    /// Picture write. The directory is the match movie directory. The prefix
    /// is the four characters F, R, A, M. The result is ignored.
    void (*write_picture)(void* context, const char* directory, const char* prefix){};

    /// Ping send. No arguments.
    void (*send_ping)(void* context){};

    /// Countdown step. No arguments.
    void (*step_countdown)(void* context){};

    /// Seat setup. The arguments are the seat index, the mode, -1, and 0.
    /// The result is ignored.
    void (*init_seat)(void* context, int32_t seat, int32_t mode, int32_t marker, int32_t extra){};

    /// Opens an account. Takes the mission script and the account name.
    /// The result is ignored.
    void (*open_account)(void* context, oa_ref32 script, const char* name){};

    /// Whether the named key is in the current section. Takes the script and
    /// the key. The whole 32-bit result is 0 when the key is absent.
    int32_t (*section_has_key)(void* context, oa_ref32 script, const char* key){};

    /// Loads seat controllers. Takes the script.
    void (*load_controllers)(void* context, oa_ref32 script){};

    /// First dword of the mission object. The whole 32-bit result is the
    /// session kind. Takes the mission reference stored on the match.
    int32_t (*session_kind)(void* context, oa_ref32 mission){};

    /// Address of the name stored on the mission object. Takes the mission
    /// reference.
    const char* (*mission_name)(void* context, oa_ref32 mission){};

    /// Low byte of the result is nonzero when the named mission file is
    /// already available. Takes the mission and the name.
    uint32_t (*mission_ready)(void* context, oa_ref32 mission, const char* name){};

    /// Writes a variant path into the buffer. The arguments are 0, the
    /// buffer, the maps directory, the mission name, and the suffix.
    void (*build_path)(
        void* context,
        int32_t root,
        char* buffer,
        const char* directory,
        const char* name,
        const char* suffix
    ){};

    /// Host seat. The low byte is the seat index.
    uint32_t (*host_seat)(void* context){};

    /// File request. The arguments are the path buffer and the host seat.
    void (*request_file)(void* context, char* path, KingdomsPlayer& seat){};

    /// Low byte is 1 while a file request is still pending.
    uint32_t (*file_pending)(void* context){};

    /// Low byte is the progress stored on the match.
    uint32_t (*file_progress)(void* context){};

    /// Resolves a mission. Takes the mission and the name. The whole 32-bit
    /// result is 0 when the download failed.
    int32_t (*resolve_mission)(void* context, oa_ref32 mission, const char* name){};

    /// Looks up a text key. The result is the text passed to the failure
    /// report. The whole pointer is the result.
    const char* (*lookup_text)(void* context, const char* key){};

    /// Reports a failed download. The program does not return after this.
    void (*report_failure)(void* context, const char* text){};

    /// Spawns mission units. No arguments.
    void (*spawn_units)(void* context){};

    /// Moves the camera to the start. No arguments.
    void (*camera_start)(void* context){};

    /// Loads campaign session state. Takes the script.
    void (*load_campaign)(void* context, oa_ref32 script){};

    /// Frees an account. Takes the script.
    void (*free_account)(void* context, oa_ref32 script){};

    /// Releases the script object. Takes the script.
    void (*release_script)(void* context, oa_ref32 script){};

    /// Host id. The whole 32-bit result is compared with -1.
    int32_t (*host_id)(void* context){};
};

/// Reads the autostop switch.
///
/// The first call searches the command line. A later call returns the stored
/// count and does not read the line again. Finding the switch stores 60.
/// An equals sign right after it reads a decimal: white space is skipped,
/// then an optional sign, then digits gathered in 32 bits that wrap. No
/// digits leaves 60. The switch is matched with its case.
///
/// @param clock switch byte, stored count, and the command line
/// @return the stored count, which is zero until the switch is found
/// @quirk A command line that is null on the first call ends the program.
[[nodiscard]] uint32_t sim_read_autostop(MatchClock& clock) noexcept;

/// Rewrites the wind when the simulation step has passed the next sample.
///
/// While the step is at or before the deadline, the changed bit is cleared
/// and nothing is drawn. Otherwise the speed is the minimum plus a bounded
/// draw of the span, the heading moves when the speed is not zero, and the
/// components are the scaled sine and cosine. The next deadline is the step
/// plus a multiple of 30 drawn from the runtime generator.
///
/// @param game wind fields and the simulation step
/// @param clock shared generator and the runtime generator
/// @quirk The deadline compare is unsigned, so a wrapped step is not held
/// by a deadline that has not wrapped.
/// @quirk A maximum below the minimum asks for a span that is negative
/// as a signed count. That draw returns 0 and does not advance.
void sim_step_wind(KingdomsGame& game, MatchClock& clock) noexcept;

/// Turns one clock sample into an iteration count.
///
/// The step is the new sample minus the previous one. A lock with a nonzero
/// ratio replaces that step. The pace bit follows the live speed against its
/// target. The seat furthest behind, among occupied seats of status 3 with
/// a nonzero unit limit, is stored as its offset within the match, or zero
/// when none qualifies. A lag of 120 or more slows the product and sets the
/// lag bit; 450 or more after the 3600 cap sets the heavy bit. The fraction
/// left after the whole steps is stored before a negative count is replaced
/// with zero. A pause stores zero iterations and leaves the streak. More
/// than five iterations clamp to five and may lower the live speed. Five or
/// fewer may raise it.
///
/// @param game clock fields and the seats
/// @param clock lock byte, lock ratio, and the millisecond call
/// @param speed live game speed and its target
/// @param hooks millisecond sample
void sim_prepare_tick(
    KingdomsGame& game, MatchClock& clock, commands::GameSpeed& speed, const TickHooks& hooks
) noexcept;

/// Advances the simulation by the prepared iteration count.
///
/// A count of zero runs only the calls after the loop. Each iteration may
/// reseed both generators, increments the simulation step, and runs the
/// unit, shot, wind, effect countdown and presentation calls. The network
/// argument selects the record dispatch at the start of an iteration and the
/// sync call at the end. After the loop the occupied seats are walked and the
/// sight records past their deadline expire. Phase marks are taken whenever
/// phase marks are on.
///
/// @param game match stepped
/// @param clock generators, autostop, and the sync gate
/// @param network nonzero when this frame is sending
/// @param records records of the unit walk, the unit step and the sight expiry
/// @param hooks the calls in the iteration and the calls after it
void sim_tick(
    KingdomsGame& game,
    MatchClock& clock,
    int32_t network,
    const TickRecords& records,
    const TickHooks& hooks
) noexcept;

/// Prepares and runs the ticks for one frame, then the frame-end calls.
///
/// A set autostop count reseeds both generators first. The send bit selects
/// a networked tick or a local one. A pause or a zero iteration count skips
/// the tick. A paused networked frame with a zero count may ping. The input
/// byte skips the key dispatch and the edge scroll when it is not zero.
/// A recording whose due step has arrived writes one picture and advances
/// the due step by 30 divided by the rate.
///
/// @param game frame fields, including the send bit and the recording
/// @param clock generators, autostop, the sync gate, and the resend deadline
/// @param speed passed to the prepare step
/// @param input the byte that skips keys and the edge scroll
/// @param records passed to the simulation step
/// @param hooks the frame's calls
void sim_pump_frame(
    KingdomsGame& game,
    MatchClock& clock,
    commands::GameSpeed& speed,
    const InputHold& input,
    const TickRecords& records,
    const TickHooks& hooks
) noexcept;

/// Chooses whether a local replay presents each frame or only updates the match.
enum class ReplayOutput { desktop, simulation };

/// The match must stay in the selected session for the entire replay.
enum class ReplaySession { local, network };

/// Runs a bounded replay at normal speed. A frame takes the two startup
/// steps, and a short last frame finishes an odd count. The sight pass runs
/// once after the frame. Stops on a closed gate, session change, pause, speed
/// change or stalled frame.
/// The display clock is still sampled. The previous lock settings are restored.
/// @param[in,out] game match after placement
/// @param[in,out] clock match clock and generators
/// @param[in,out] speed normal play speed
/// @param records active units and sight queue
/// @param hooks frame and simulation services
/// @param count maximum number of simulation ticks
/// @param output simulation keeps the visible unit list but draws no frames
/// @param session whether the frame also dispatches remote records
/// @param input local desktop controls, quiet for unattended replays
/// @return number of completed ticks
[[nodiscard]] std::size_t pump_match_ticks(
    KingdomsGame& game,
    MatchClock& clock,
    commands::GameSpeed& speed,
    const TickRecords& records,
    const TickHooks& hooks,
    std::size_t count,
    ReplayOutput output,
    ReplaySession session,
    InputHold input = {.quiet = 1}
) noexcept;

/// Sets up each of the ten seats from its status byte.
///
/// Status 1 uses mode 1 and stores the index as the local seat and the
/// periodic seat. Status 2 uses mode 2. Any other status uses mode 0.
/// The other two arguments are -1 and 0. The eleventh seat is not visited.
///
/// @param game seats, local seat, and periodic seat
/// @param hooks seat setup
void sim_apply_seat_modes(KingdomsGame& game, const TickHooks& hooks) noexcept;

/// Starts a match.
///
/// The forwarded value is the one the load timer passes and is not read.
/// The counter sum seeds the shared generator, then the time of day seeds
/// the runtime generator. An explicit seed replaces both clock samples.
/// A set autostop count replaces both with the
/// autostop seed. The simulation step is cleared. A mission script without
/// the `BetweenMissions` key loads the seat controllers, and session kind 2
/// then sets up seats. Session kind 3 may download a map. The load percent
/// ends at 100. The sight grid is refilled. A mission script selects the
/// campaign path or the spawn path. The occupied seats are walked. The
/// loaded gate then waits until its ready bit is set, or until a download
/// session has no host.
///
/// Three things differ from the original on purpose: a host seat of 11 or
/// more ends the program; a failed download ends the program after the
/// failure report, where the original reports it and exits with status 1;
/// and a fault during the start is not caught, where the original runs the
/// start under a handler that reports `Load Thread`.
///
/// @param game match being started
/// @param clock generators and the autostop switch
/// @param forwarded value from the load timer; not read
/// @param start sight records and movement classes the start calls need
/// @param hooks the start calls, including the counter and the sleeps
void sim_start_match(
    KingdomsGame& game,
    MatchClock& clock,
    int32_t forwarded,
    const MatchStartArgs& start,
    const TickHooks& hooks
) noexcept;

/// Times match start and, when autostop is set, appends the load time.
///
/// The two second samples bracket the start. The forwarded value is passed
/// through to match start.
///
/// @param game match being started
/// @param clock generators and the autostop switch
/// @param forwarded value passed on to match start
/// @param start records match start needs
/// @param hooks second samples, the start calls, and the timing append
void sim_time_match_load(
    KingdomsGame& game,
    MatchClock& clock,
    int32_t forwarded,
    const MatchStartArgs& start,
    const TickHooks& hooks
) noexcept;

/// Names the match startup operations that still require an implementation.
///
/// @return the outstanding services in load order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::core::tick
