// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a windowed Brain Lab match keeps of each seat while it plays: the
// lines the seat printed, its brain log's lines and its stop, each stamped
// with its tick, and one sample of the seat a tick (its resources, units,
// army, orders, refusals, instructions, bank and Lua memory), folded into a
// timeline of bounded length, with marks for stops, suspends, refused
// orders and brain.section labels, the newest order lines each unit was given, the
// shapes each seat's last brain turn drew with brain.debug, and the
// brain.debug.pause calls not yet acted on. An order line is also kept in
// words a person reads (units and types by name, places in map units), and a
// hook the seat is called on again and again, such as onTick each tick, is
// kept as one line that counts its calls. The console, the
// seat bar, the timeline, the unit inspector and the battlefield's drawing
// read it. Nothing here reads the match: the app hands each line and sample
// over, and names units and types through BrainLabNames.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// The seats a Brain Lab match keeps streams for: the game's ten players.
inline constexpr std::size_t brain_lab_stream_seats = 10;

/// What a console line is.
enum class BrainLabLineKind : uint8_t {
    print,   ///< a line the brain printed
    call,    ///< a hook the seat was called on: `call` in the brain log
    order,   ///< an order the seat gave: `order`, `move`, `build` and the other order lines
    refused, ///< an order the engine refused: `refused`
    section, ///< a `brain.section` label: `section`
    draw,    ///< a random draw: `draw`, `own-draw`, and a `resync`
    stop,    ///< the brain stopped: the error, and each line of its traceback
    debug,   ///< a `brain.debug` shape, or the shapes a turn left out: `debug`
};

/// How many kinds a console line has.
inline constexpr std::size_t brain_lab_line_kinds = 8;

/// A set of line kinds: bit `1 << kind` for each kind it holds.
using BrainLabKinds = uint8_t;

/// Every kind of line.
inline constexpr BrainLabKinds brain_lab_every_kind = (1U << brain_lab_line_kinds) - 1U;

/// The kinds the console shows until the person changes them: every kind
/// but the hook calls and the draws, which a built-in seat writes many of
/// each tick, and the debug shapes, which the battlefield draws.
inline constexpr BrainLabKinds brain_lab_shown_kinds =
    brain_lab_every_kind & static_cast<BrainLabKinds>(
                               ~((1U << static_cast<unsigned>(BrainLabLineKind::call)) |
                                 (1U << static_cast<unsigned>(BrainLabLineKind::draw)) |
                                 (1U << static_cast<unsigned>(BrainLabLineKind::debug)))
                           );

/// A set of seats: bit `1 << seat` for each seat it holds.
using BrainLabSeats = uint16_t;

/// Every seat.
inline constexpr BrainLabSeats brain_lab_every_seat = (1U << brain_lab_stream_seats) - 1U;

/// Returns a kind's bit in a set of kinds.
///
/// @param kind the kind
/// @return its bit
[[nodiscard]] constexpr BrainLabKinds brain_lab_kind_bit(BrainLabLineKind kind) noexcept {
    return static_cast<BrainLabKinds>(1U << static_cast<unsigned>(kind));
}

/// One line of the console.
struct BrainLabLine {
    /// The line's place among every line the streams took, from 1: later
    /// lines have larger numbers.
    uint64_t number{};
    uint32_t tick{};         ///< the match tick it was written on
    uint8_t seat{};          ///< the engine player index, 0 to 9
    BrainLabLineKind kind{}; ///< what it is
    bool traceback{};        ///< a line of a stop's traceback, under the stop
    std::string text{};      ///< the line, without the tick and the seat
    /// A brain log order line in words a person reads: its units and types
    /// by name and its places in map units (brain_lab_order_words). Empty
    /// for any other line, a refusal line of reasons and counts among them,
    /// and for an order line the words could not be made of.
    std::string words{};
    /// More calls of the same hook folded into this `call` line, one after
    /// another; 0 for a line that stands alone.
    uint32_t repeats{};
    /// The tick of the first call folded into this line; `tick` is the last's.
    uint32_t first_tick{};
};

/// What the streams ask of the match to name the units and types an order
/// line gives by number. A hook left null names nothing, and the line keeps
/// its numbers.
struct BrainLabNames {
    void* context{}; ///< passed back to every hook
    /// Returns the unit name of the type of the unit in a slot, such as
    /// ARMCOM; empty for an empty slot. Null names no unit.
    std::string (*unit_type)(void* context, uint16_t slot){};
    /// Returns a type's unit name by its index, such as ARMSOLAR; empty for
    /// no such type. Null names no type.
    std::string (*type_name)(void* context, uint16_t type){};
};

/// One seat at the end of one tick, as the app reads it.
struct BrainLabSample {
    uint32_t tick{};  ///< the tick that ended
    int64_t metal{};  ///< metal stored, whole
    int64_t energy{}; ///< energy stored, whole
    uint32_t units{}; ///< units, nanoframes included
    /// The metal cost of the seat's finished units that move: what its army
    /// is worth.
    int64_t army{};
    /// A brain plays the seat: the instructions, the bank and the memory
    /// are its own. The built-in player has none of them.
    bool brain{};
    /// The brain's sandbox is open: it has not stopped, so the bank and the
    /// memory are read.
    bool sandbox{};
    uint64_t instructions{}; ///< instructions the brain used this tick
    uint64_t budget{};       ///< instructions one tick allows the brain
    uint64_t bank{};         ///< instructions the bank holds after the tick
    uint64_t bank_limit{};   ///< the most the bank may hold
    uint64_t memory{};       ///< bytes of Lua memory the brain holds
    /// Orders the seat gave this tick, from its brain log. The streams
    /// fill it as the sample is taken.
    uint32_t orders{};
    /// Orders the engine refused this tick, from its brain log. The streams
    /// fill it as the sample is taken.
    uint32_t refused{};
};

/// What a mark on the timeline tells.
enum class BrainLabMarkKind : uint8_t {
    stop,    ///< the brain stopped
    refusal, ///< the engine refused one or more of the seat's orders
    section, ///< the seat entered a `brain.section` it was not in the turn before
    reload,  ///< the seat's brain was reloaded: the match no longer repeats from its setup
    suspend, ///< an error suspended the brain (Stop on errors), for the person to choose
};

/// A mark on the timeline.
struct BrainLabMark {
    uint32_t tick{};         ///< the tick it marks
    uint8_t seat{};          ///< the engine player index, 0 to 9
    BrainLabMarkKind kind{}; ///< what it tells
    /// The section's name, the first refused order's name or reason, or the error.
    std::string label{};
    uint32_t count{1}; ///< how many refusals the tick had; 1 otherwise
};

/// One point of a seat's timeline: one tick, or several folded together.
struct BrainLabPoint {
    uint32_t first_tick{};   ///< the first tick it covers
    uint32_t last_tick{};    ///< the last tick it covers
    int64_t metal{};         ///< metal stored at the last tick
    int64_t energy{};        ///< energy stored at the last tick
    uint32_t units{};        ///< units at the last tick
    uint64_t instructions{}; ///< the most instructions one tick of it used
    /// One of its ticks called the brain's `fits` or `start`: its opening,
    /// or a reload's, which may use many times a tick's budget. The
    /// instructions graph leaves these out of its scale.
    bool opening{};
};

/// What a `brain.debug` shape is.
enum class BrainLabShapeKind : uint8_t {
    line,   ///< a line between two points: `brain.debug.line`
    circle, ///< a circle around a point: `brain.debug.circle`
    text,   ///< text at a point: `brain.debug.text`
    mark,   ///< a ring round a unit, with text over it: `brain.debug.mark`
};

/// One shape a seat's brain drew, as its brain log line gives it. Places
/// are whole world units.
struct BrainLabShape {
    BrainLabShapeKind kind{}; ///< what it is
    bool seat_colour{true};   ///< drawn in the seat's colour
    uint32_t colour{};        ///< 0xRRGGBB, when not in the seat's colour
    int32_t x{};              ///< the point, a line's first end or a circle's centre
    int32_t z{};              ///< the same, down the map
    int32_t to_x{};           ///< a line's second end
    int32_t to_z{};           ///< the same, down the map
    int32_t radius{};         ///< a circle's radius
    uint16_t unit{};          ///< a mark's unit, by its slot
    uint32_t generation{};    ///< the units its slot had made when it was marked
    std::string text{};       ///< a text's or a mark's words; may be empty for a mark
};

/// What one seat's last brain turn drew.
struct BrainLabDrawing {
    std::vector<BrainLabShape> shapes{}; ///< the shapes, in the order drawn
    uint32_t tick{};                     ///< the turn's tick
    uint32_t dropped{};                  ///< shapes the turn drew past the log's limit
    bool drawn{};                        ///< a brain turn of the seat has been read
};

/// A `brain.debug.pause` a seat's brain called, as its brain log line,
/// `debug pause <path>:<line> [<message>]`, gives it.
struct BrainLabPause {
    uint8_t seat{};  ///< the engine player index
    uint32_t tick{}; ///< the tick of the turn that called it
    /// The file that called it, as the package names it, such as
    /// `lua/attack.lua`; `?` when Lua could not tell.
    std::string path{};
    int32_t line{};        ///< the line that called it, from 1; 0 when Lua could not tell
    std::string message{}; ///< the message; empty for none

    /// Tells whether two are the same.
    ///
    /// @return true when every field is
    bool operator==(const BrainLabPause&) const = default;
};

/// An error that suspended a seat's brain in Brain Lab, as its turn's
/// script error gives it.
struct BrainLabSuspend {
    uint8_t seat{};  ///< the engine player index
    uint32_t tick{}; ///< the tick of the turn that failed
    /// The file the traceback names first in the brain's own code, as the
    /// package names it, such as `lua/attack.lua`.
    std::string path{};
    int32_t line{};        ///< the line in it, from 1
    std::string message{}; ///< what went wrong, without the file and the line
    /// The traceback, its lines ended by newlines, `stack traceback:`
    /// first; may be empty.
    std::string traceback{};

    /// Tells whether two are the same.
    ///
    /// @return true when every field is
    bool operator==(const BrainLabSuspend&) const = default;
};

/// What one seat's row of the seat bar reads.
struct BrainLabSeatTotals {
    BrainLabSample latest{}; ///< the last sample taken; tick 0 before any
    bool sampled{};          ///< a sample has been taken
    /// The most instructions one tick used among the last
    /// BrainLabStreams::instruction_window ticks sampled, the opening's
    /// ticks left out: what a brain that works in bursts costs.
    uint64_t recent_instructions{};
    uint64_t refused{};   ///< orders refused since the match started
    uint64_t orders{};    ///< orders given since the match started
    bool stopped{};       ///< the brain stopped
    uint32_t stop_tick{}; ///< the tick it stopped on
    bool suspended{};     ///< an error suspended the brain, until the person chooses
};

/// Every seat's console lines, samples, timeline and marks.
///
/// Each seat keeps the newest lines_per_kind lines of each kind, so a
/// built-in seat's many draws never push a brain's prints out. The
/// timeline keeps at most timeline_points points a seat: when a seat's
/// timeline is full, each two neighbouring points fold into one, and each
/// point covers twice as many ticks from then on. The newest marks_kept
/// marks are kept.
class BrainLabStreams {
  public:

    /// Lines kept of each kind for each seat.
    static constexpr std::size_t lines_per_kind = 1024;
    /// The most points a seat's timeline holds.
    static constexpr std::size_t timeline_points = 1024;
    /// Marks kept.
    static constexpr std::size_t marks_kept = 2048;
    /// The longest line kept, in bytes; a longer one is cut there.
    static constexpr std::size_t line_bytes = 512;
    /// New `brain.section` labels marked for one seat's turn at most.
    static constexpr std::size_t section_marks_a_turn = 8;
    /// Order lines kept for each unit.
    static constexpr std::size_t unit_orders_kept = 32;
    /// Shapes kept of one seat's turn: the most its brain log holds.
    static constexpr std::size_t shapes_a_turn = 256;
    /// The ticks the seat bar's instructions look back over: a second at
    /// normal speed.
    static constexpr std::size_t instruction_window = 30;

    /// Sets how order lines name units and types from the next line on.
    ///
    /// @param names the hooks; empty ones leave the numbers
    void set_names(BrainLabNames names) noexcept { names_ = names; }

    /// brain.debug.pause calls kept until they are taken.
    static constexpr std::size_t pauses_kept = 64;

    /// Empties every stream for a match of `seats` seats.
    ///
    /// @param seats the match's seats, up to brain_lab_stream_seats
    void reset(std::size_t seats);

    /// Returns the seats the streams are kept for.
    ///
    /// @return the match's seats
    [[nodiscard]] std::size_t seats() const noexcept { return seats_; }

    /// Takes text the brain log handed over: a turn's lines under their
    /// `tick <t> seat <p> builtin|brain` heading, or the log's first line.
    ///
    /// Each line becomes a console line of the seat and tick its heading
    /// names, its kind read from its first word. An order line counts
    /// toward that seat's orders, and a `refused` line (a shadow's) toward
    /// its refusals, until its next sample; both are kept too among the
    /// lines of the unit they name. When a seat's turn ends, a `section`
    /// the seat's turn before did not have marks the tick, and a brain
    /// turn's `debug` shapes replace the seat's drawing, even with none.
    /// Text for a seat outside the match is dropped.
    ///
    /// @param text one or more lines, each ended by a newline
    void take_log(std::string_view text);

    /// Takes a line a brain printed.
    ///
    /// @param seat the engine player index
    /// @param tick the match tick
    /// @param line the line
    void take_print(uint8_t seat, uint32_t tick, std::string_view line);

    /// Takes a brain's stop: the error as one line, then each line of the
    /// traceback, and a mark. A stop that follows a suspend, whose lines
    /// the suspend wrote, writes no lines again.
    ///
    /// @param seat the engine player index
    /// @param tick the match tick
    /// @param error the error, as one line
    /// @param traceback the traceback, its lines ended by newlines; may be empty
    /// @param lines false to leave the console's lines out: only the mark
    ///     and the seat bar's stop are taken
    void take_stop(
        uint8_t seat,
        uint32_t tick,
        std::string_view error,
        std::string_view traceback,
        bool lines = true
    );

    /// Takes the error that suspended a seat's brain: the console's lines
    /// a stop has, the error and its traceback, a suspend's mark, and the
    /// seat bar's mark until take_continue, take_reload or take_stop.
    ///
    /// @param seat the engine player index
    /// @param tick the match tick
    /// @param error the error, as one line
    /// @param traceback the traceback, its lines ended by newlines; may be empty
    void
    take_suspend(uint8_t seat, uint32_t tick, std::string_view error, std::string_view traceback);

    /// Takes a suspended brain let play on with its code: one console line
    /// among the sections; the seat bar no longer marks the suspend.
    ///
    /// @param seat the engine player index
    /// @param tick the match tick
    /// @param line the line, such as `Continued at tick 900.`
    void take_continue(uint8_t seat, uint32_t tick, std::string_view line);

    /// Takes a reload of a seat's brain: one console line among the
    /// sections, and a mark. A brain seated anew plays again: the seat bar
    /// no longer marks its stop.
    ///
    /// @param seat the engine player index
    /// @param tick the match tick
    /// @param line the line, such as `Reloaded at tick 900.`
    /// @param seated the new code was seated
    void take_reload(uint8_t seat, uint32_t tick, std::string_view line, bool seated);

    /// Takes orders the engine refused a seat's brain: one console line,
    /// `refused` and the reasons, counted toward the seat's refusals until
    /// its next sample. The line keeps the reasons as the brain API spells
    /// them, `refused not_seen 2 dead 1`: they are not an order's words.
    ///
    /// @param seat the engine player index
    /// @param tick the match tick
    /// @param count how many orders were refused
    /// @param reasons each reason's word and count, such as `not_seen 2`
    void take_refusals(uint8_t seat, uint32_t tick, uint32_t count, std::string_view reasons);

    /// Takes one seat's sample at the end of a tick. Its orders are the ones
    /// the brain log gave the seat since its last sample, and its refusals
    /// the ones the log and take_refusals gave; refusals mark the tick.
    ///
    /// @param seat the engine player index
    /// @param sample the seat as the tick left it
    void take_sample(uint8_t seat, BrainLabSample sample);

    /// Returns what a seat's row of the seat bar reads.
    ///
    /// @param seat the engine player index
    /// @return its totals; empty for a seat outside the match
    [[nodiscard]] BrainLabSeatTotals totals(uint8_t seat) const noexcept;

    /// Counts the lines kept of some seats and kinds.
    ///
    /// @param seats the seats
    /// @param kinds the kinds
    /// @return how many there are
    [[nodiscard]] std::size_t count(BrainLabSeats seats, BrainLabKinds kinds) const noexcept;

    /// Counts the lines kept of some seats and kinds that came after a line.
    ///
    /// @param seats the seats
    /// @param kinds the kinds
    /// @param number the line's number (BrainLabLine::number)
    /// @return how many of them have a larger number
    [[nodiscard]] std::size_t
    newer_than(BrainLabSeats seats, BrainLabKinds kinds, uint64_t number) const noexcept;

    /// Returns some of the lines kept of some seats and kinds, oldest first:
    /// the newest `count` of them once the newest `skip` are left out.
    ///
    /// @param seats the seats
    /// @param kinds the kinds
    /// @param skip how many of the newest to leave out
    /// @param count how many to return at most
    /// @return the lines; they stay valid until the streams next take something
    [[nodiscard]] std::vector<const BrainLabLine*>
    lines(BrainLabSeats seats, BrainLabKinds kinds, std::size_t skip, std::size_t count) const;

    /// Returns a seat's timeline, oldest point first.
    ///
    /// @param seat the engine player index
    /// @return its points; empty for a seat outside the match
    [[nodiscard]] const std::vector<BrainLabPoint>& timeline(uint8_t seat) const noexcept;

    /// Returns how many ticks one point of the timelines covers now: 1,
    /// then 2, 4 and on as they fold.
    ///
    /// @return the ticks a point
    [[nodiscard]] uint32_t ticks_a_point() const noexcept { return ticks_a_point_; }

    /// Returns the marks kept, oldest first.
    ///
    /// @return the marks
    [[nodiscard]] const std::deque<BrainLabMark>& marks() const noexcept { return marks_; }

    /// Returns the first tick sampled, or 0 before any.
    ///
    /// @return the tick
    [[nodiscard]] uint32_t first_tick() const noexcept { return first_tick_; }

    /// Returns the last tick sampled, or 0 before any.
    ///
    /// @return the tick
    [[nodiscard]] uint32_t last_tick() const noexcept { return last_tick_; }

    /// Returns the newest order lines a unit was given, oldest first: the
    /// brain log's order lines that name it (`move <unit> …`,
    /// `order <name> <unit> …` and the rest) and its `refused <name> <unit>`
    /// lines, unit_orders_kept at most.
    ///
    /// @param unit the unit's slot
    /// @return its lines; empty for a unit given none, or forgotten
    [[nodiscard]] const std::deque<BrainLabLine>& unit_orders(uint16_t unit) const noexcept;

    /// Returns the units that have order lines kept.
    ///
    /// @return their slots, in ascending order
    [[nodiscard]] std::vector<uint16_t> ordered_units() const;

    /// Forgets a unit's order lines, as its slot is emptied: a unit that
    /// takes the slot later starts with none.
    ///
    /// @param unit the unit's slot
    void forget_unit(uint16_t unit);

    /// Returns what a seat's last brain turn drew.
    ///
    /// @param seat the engine player index
    /// @return its drawing; empty for a seat outside the match or one no
    ///     brain plays
    [[nodiscard]] const BrainLabDrawing& drawing(uint8_t seat) const noexcept;

    /// Takes the brain.debug.pause calls the brain log gave since the last
    /// take, oldest first; pauses_kept at most, the rest counted.
    ///
    /// @param[out] dropped the calls left out since the last take: past
    ///     pauses_kept here, and those the brain log counted in a
    ///     `debug pauses dropped` line
    /// @return the calls
    [[nodiscard]] std::vector<BrainLabPause> take_pauses(uint32_t& dropped);

    /// Returns a number that changes whenever the streams take something.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const noexcept { return revision_; }

  private:

    /// One seat's lines of one kind, oldest first.
    using Lines = std::deque<BrainLabLine>;

    /// What one seat keeps.
    struct Seat {
        std::array<Lines, brain_lab_line_kinds> lines{}; ///< its lines, by kind
        std::vector<BrainLabPoint> timeline{};           ///< its timeline
        uint32_t folded{};                               ///< samples in the timeline's last point
        BrainLabSeatTotals totals{};                     ///< what its seat bar row reads
        uint32_t orders{};                               ///< orders since its last sample
        uint32_t refused{};                              ///< refusals since its last sample
        std::string refused_name{}; ///< the first refused order's name or reason since then
        /// The sections of its last turn, sorted.
        std::vector<std::string> sections{};
        BrainLabDrawing drawing{}; ///< what its last brain turn drew
        /// The instructions of its last instruction_window samples, a ring.
        std::array<uint64_t, instruction_window> recent{};
        std::size_t recent_next{}; ///< where the ring's next sample goes
        /// Its brain was called on `fits` or `start` since its last sample.
        bool opening{};
    };

    /// A turn of the brain log being read.
    struct Turn {
        bool open{};                         ///< a heading has been read
        uint8_t seat{};                      ///< the seat it names
        uint32_t tick{};                     ///< the tick it names
        bool brain{};                        ///< a brain's turn, not the built-in player's
        std::vector<std::string> sections{}; ///< its section labels
        std::vector<BrainLabShape> shapes{}; ///< its debug shapes
        uint32_t dropped{};                  ///< the shapes it left out
    };

    /// Keeps a line and counts the revision.
    ///
    /// @param seat the engine player index, inside the match
    /// @param tick the match tick
    /// @param kind what it is
    /// @param text the line
    /// @param traceback a line of a stop's traceback
    void
    keep(uint8_t seat, uint32_t tick, BrainLabLineKind kind, std::string_view text, bool traceback);

    /// Keeps a stop's lines: the error, then each line of its traceback.
    ///
    /// @param seat the engine player index, inside the match
    /// @param tick the match tick
    /// @param error the error, as one line
    /// @param traceback the traceback, its lines ended by newlines; may be empty
    void keep_stop_lines(
        uint8_t seat, uint32_t tick, std::string_view error, std::string_view traceback
    );

    /// Ends the turn being read: marks its new sections.
    void end_turn();

    /// Keeps a mark, dropping the oldest past marks_kept.
    ///
    /// @param mark the mark
    void mark(BrainLabMark mark);

    /// Folds each seat's timeline to half its points.
    void fold_timelines();

    std::size_t seats_{};                             ///< the match's seats
    std::array<Seat, brain_lab_stream_seats> seat_{}; ///< each seat's streams
    std::deque<BrainLabMark> marks_{};                ///< the marks, oldest first
    std::map<uint16_t, Lines> unit_orders_{};         ///< each unit's order lines, by slot
    Turn turn_{};                                     ///< the log's turn being read
    uint64_t next_number_{1};                         ///< the next line's number
    uint32_t ticks_a_point_{1};                       ///< ticks a timeline point covers
    uint32_t first_tick_{};                           ///< the first tick sampled
    uint32_t last_tick_{};                            ///< the last tick sampled
    bool sampled_{};                                  ///< a sample has been taken
    uint64_t revision_{};                             ///< changes with every take
    BrainLabNames names_{};                           ///< how order lines name units and types
    std::vector<BrainLabPause> pauses_{};             ///< pauses not taken yet
    uint32_t pauses_dropped_{};                       ///< pauses left out since the last take
};

/// Tells a brain log line's kind by its first word.
///
/// @param line the line, without its newline
/// @param[out] kind its kind
/// @return false for a tick heading, the log's first line and an empty line,
///     which are not console lines
[[nodiscard]] bool brain_lab_log_kind(std::string_view line, BrainLabLineKind& kind) noexcept;

/// Reads a brain log turn's heading, `tick <t> seat <p> builtin|brain`.
///
/// @param line the line, without its newline
/// @param[out] tick the tick
/// @param[out] seat the engine player index
/// @return true when the line is a heading
[[nodiscard]] bool
brain_lab_log_heading(std::string_view line, uint32_t& tick, uint8_t& seat) noexcept;

/// Reads a brain log `debug` line's shape: `debug line <colour> <x> <z>
/// <to-x> <to-z>`, `debug circle <colour> <x> <z> <radius>`, `debug text
/// <colour> <x> <z> <text>` or `debug mark <colour> <unit> <generation>
/// [<text>]`, where the colour is `seat` or `#rrggbb`.
///
/// @param line the line, without its newline
/// @param[out] shape the shape
/// @return false for any other line, `debug dropped` among them
[[nodiscard]] bool brain_lab_debug_shape(std::string_view line, BrainLabShape& shape);

/// Reads a brain log `debug pause <path>:<line> [<message>]` line: the file
/// and the line that called brain.debug.pause, and its message. The seat
/// and the tick are not on the line.
///
/// @param line the line, without its newline
/// @param[out] pause the call
/// @return false for any other line
[[nodiscard]] bool brain_lab_debug_pause(std::string_view line, BrainLabPause& pause);

/// Reads the calls a `debug pauses dropped <n>` line says a turn left out.
///
/// @param line the line, without its newline
/// @param[out] dropped the count
/// @return false for any other line
[[nodiscard]] bool
brain_lab_debug_pauses_dropped(std::string_view line, uint32_t& dropped) noexcept;

/// Reads the shapes a `debug dropped <n>` line says a turn left out.
///
/// @param line the line, without its newline
/// @param[out] dropped the count
/// @return false for any other line
[[nodiscard]] bool brain_lab_debug_dropped(std::string_view line, uint32_t& dropped) noexcept;

/// Reads the unit a brain log order or `refused` line names: the second
/// word of an order line, the third of an `order <name> …` or a
/// `refused <name> …` line.
///
/// @param line the line, without its newline
/// @param[out] unit the unit's slot
/// @return false for a line of another kind, or one whose word there is
///     not a slot
[[nodiscard]] bool brain_lab_order_unit(std::string_view line, uint16_t& unit) noexcept;

/// Returns a brain log order line, or the log's `refused <order> <unit>`
/// line, in words a person reads: its first word, then each unit as
/// `#<slot>` and its type's unit name, each type by its unit name, each
/// place as `x, z` in whole map units (the log's 16.16 values over 65536),
/// and the rest after them:
/// `move #12 ARMPW -> 1024, 768`, `build #1 ARMCOM: ARMSOLAR @ 2080, 2144`,
/// `queue #30 ARMLAB: ARMPW x5`, `attack #7 ARMFLASH -> #251 CORAK`,
/// `stance #251 CORAK: move hold · fire at_will`, `refused build #1 ARMCOM`.
/// A queued order ends with ` queue`. A name the hooks do not give is left
/// out, leaving `#<slot>` or the type's number.
///
/// @param line the line, without its newline
/// @param names how units and types are named
/// @return the words; empty for any other line, or one whose numbers cannot be read
[[nodiscard]] std::string brain_lab_order_words(std::string_view line, const BrainLabNames& names);

/// Returns a console line as the console and the inspector show it: an
/// order line's words, a `call` line that folds repeats with the count and
/// the first and last ticks (`call onTick x38 (4613-4650)`), and any other
/// line's text.
///
/// @param line the line
/// @return the text shown
[[nodiscard]] std::string brain_lab_shown_text(const BrainLabLine& line);

} // namespace oa::app
