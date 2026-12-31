// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab over a running game (BrainLabDesk): the setup screen, the match
// it asks the game for, the panels over the battlefield, the clock with its
// pause, step, run to a tick and replay to a tick, the unit inspector, the
// editor and its Workbench copies, the reload of a brain in the running
// match, and what the brains draw. The game answers the questions of
// BrainLabHooks and tells the desk what happens in the match; nothing here
// knows which game it is.
#pragma once

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab/editor.hpp"
#include "oa/app/brain_lab_desk/hooks.hpp"
#include "oa/app/brain_lab_desk/state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// Brain Lab in one run of a game, from its setup screen to its replays.
///
/// The game makes one and keeps it for the run. It calls `advance` once a
/// frame, and hands over each tick's end while `collecting` holds.
class BrainLabDesk {
  public:

    /// Makes the desk with no match and no setup.
    ///
    /// @param hooks the game's answers, which outlive the desk
    explicit BrainLabDesk(const BrainLabHooks& hooks) : hooks_(hooks) {}

    BrainLabDesk(const BrainLabDesk&) = delete;
    BrainLabDesk& operator=(const BrainLabDesk&) = delete;

    /// Returns what the desk keeps between frames.
    ///
    /// @return the state
    [[nodiscard]] BrainLabState& state() noexcept { return state_; }

    /// Returns what the desk keeps between frames.
    ///
    /// @return the state
    [[nodiscard]] const BrainLabState& state() const noexcept { return state_; }

    /// Returns the game's answers.
    ///
    /// @return the hooks
    [[nodiscard]] const BrainLabHooks& hooks() const noexcept { return hooks_; }

    /// Runs once a frame: starts a match that is due once the main menu is
    /// free, and in a running one takes the folders' changes, the reloads,
    /// the run to a tick and the pauses, and ends the match when its end
    /// rule holds or the game's own rules ended it, logging the end on
    /// standard error.
    void advance();

    /// Notes that a match of a setup is on screen, once the game has built
    /// it and its seats are filled.
    void match_started() noexcept;

    /// Reads the seats of the running match.
    ///
    /// @return one entry a seat; empty without a match
    [[nodiscard]] std::vector<BrainLabSeatReading> readings() const;

    // -- Starting ---------------------------------------------------------------

    /// Asks for a match that starts once the main menu shows and
    /// stays, with no dialog or modal screen over it.
    ///
    /// @param setup the setup
    void start_when_free(BrainLabSetup setup);

    /// Opens the Brain Lab setup on the OA layer, over the Library.
    ///
    /// It opens on the last setup of this run, else on two built-in players
    /// on the skirmish's map. A brain named here takes the first seat at its
    /// first level, and an empty one puts the built-in player there. Refused
    /// during a match, while a front-end dialog is up, without the layer's
    /// fonts, or while the setup is already open.
    ///
    /// @param first_brain the first seat's brain: an installed brain's id,
    ///     or empty for the built-in player
    /// @return false when the setup cannot open
    bool open_setup(std::string_view first_brain);

    /// Hands the Brain Lab setup the map the browser chose; the setup takes
    /// it on its next tick.
    ///
    /// @param map the map, as the skirmish map list names it
    void choose_map(std::string map);

    /// Plays the running match's setup again from its start.
    void restart();

    // -- The match on screen ----------------------------------------------------

    /// Tells whether the match on screen is a Brain Lab match.
    ///
    /// @return true while one runs
    [[nodiscard]] bool running() const noexcept;

    /// Tells whether a windowed match is being built or plays, so
    /// that its seats' prints, stops and brain log go to its streams.
    ///
    /// @return true while they do
    [[nodiscard]] bool collecting() const noexcept;

    /// Notes that no match is on screen. The match's teardown calls it.
    void forget_match() noexcept;

    // -- What the match hands over ----------------------------------------------

    /// Empties Brain Lab's streams for a match of `seats` seats, puts the
    /// console's filters and the clock's run back as a new match has them,
    /// closes the unit inspector, and starts collecting unless the run is
    /// headless.
    ///
    /// @param seats the match's seats
    void start_streams(std::size_t seats);

    /// Notes each Brain Lab seat's folder as its code was read, at the
    /// match's start: a later change offers a reload. No reload is offered
    /// or asked for then. A match built from its setup keeps the code each
    /// seat started with and its seed, for a replay, and has made no
    /// reload; a replay starts from what the match it replays kept, its
    /// reloads still to be made.
    ///
    /// @param replay the match replays the one before it
    void stamp_seats(bool replay);

    /// Hands the match's streams the brain log's text. Does nothing
    /// unless collecting holds.
    ///
    /// @param text one turn's lines, or the log's first line
    void take_log(std::string_view text) noexcept;

    /// Hands the match's streams a line a seat printed. Does nothing
    /// unless collecting holds.
    ///
    /// @param player player index, 0 to 9
    /// @param tick the match tick
    /// @param line the line
    void take_print(uint8_t player, uint32_t tick, std::string_view line) noexcept;

    /// Hands the match's streams a seat's stop. Does nothing unless
    /// collecting holds.
    ///
    /// @param player player index, 0 to 9
    /// @param tick the match tick
    /// @param error the script error, its traceback included
    void take_brain_stop(
        uint8_t player, uint32_t tick, const oa::data::script_host::ScriptError& error
    ) noexcept;

    /// Asks the match to pause where a seat's brain stopped, as a
    /// brain.debug.pause does. Does nothing unless collecting
    /// holds.
    ///
    /// @param player player index, 0 to 9
    /// @param tick the match tick
    /// @param error the script error that stopped the brain
    void pause_for_stop(
        uint8_t player, uint32_t tick, const oa::data::script_host::ScriptError& error
    ) noexcept;

    /// Hands the match's streams a seat's turn cut short: its error
    /// and where the turn was. Does nothing unless collecting holds.
    ///
    /// @param player player index, 0 to 9
    /// @param tick the match tick
    /// @param error why the turn was cut, its traceback included
    void take_cut(
        uint8_t player, uint32_t tick, const oa::data::script_host::ScriptError& error
    ) noexcept;

    /// Posts Brain Lab's debt notice for each brain that owes time or
    /// instructions, or had a turn cut short or skipped, once every
    /// brain_debt_notice_ticks. Does nothing unless collecting holds.
    void note_debts();

    /// Samples every seat of a windowed match as a tick ends: its
    /// resources, units and army, the instructions its brain used,
    /// the bank and the Lua memory; forgets the order lines of units whose
    /// slots emptied, and reads the inspected unit again. It only reads the
    /// match. Does nothing unless collecting holds.
    void sample_tick();

    /// Acts on the brain.debug.pause calls the match's brains made
    /// since the last look, at a tick's end: unless the person ignores
    /// pauses or the match replays to a tick, the match pauses there, a run
    /// to a tick stops, the steps left this frame are not played, and the
    /// editor opens at the first call's line with every call listed (from
    /// the next frame, outside the step). Ignored calls only keep their
    /// console lines. Nothing here changes the match but its pause.
    void note_pauses();

    /// Tells whether a brain.debug.pause stopped the running Brain Lab
    /// match since the last ask, so that the frame's remaining steps are
    /// not played, and forgets it.
    ///
    /// @return true once after such a stop
    [[nodiscard]] bool take_stop() noexcept;

    /// Makes again the reloads of the match a Brain Lab replay plays, as it
    /// reaches their ticks. A step of the match calls it before each tick.
    void replay_reloads();

    // -- The clock and the views ------------------------------------------------

    /// Opens the Brain Lab panels over a windowed match's battlefield: the
    /// seat bar, the clock, the console and the timeline. Does nothing
    /// headless, without the layer's fonts, or while they are open.
    void open_panels();

    /// Takes one of Brain Lab's own keys (`watch.lab-` and the rest): pause,
    /// step one tick, run to a tick, show or hide the panels or the brains'
    /// drawing, and the views.
    ///
    /// @param id the action
    /// @return true when a match runs and the id is one of its keys
    bool action(std::string_view id);

    /// Tells whether the running match is paused.
    ///
    /// @return true while its pause holds
    [[nodiscard]] bool paused() const noexcept;

    /// Pauses the running match, or lets it run on, as the game's
    /// own pause does. A run to a tick stops with either.
    ///
    /// @param paused true to pause
    void set_paused(bool paused);

    /// Pauses the running match and plays exactly one tick.
    ///
    /// @return true when a tick ran
    bool step();

    /// Pauses the running match and plays it on to a later tick,
    /// a batch of ticks each frame, where it stays paused.
    ///
    /// @param tick the tick to stop at
    /// @return empty when the run started; otherwise why it did not
    std::string run_to(uint32_t tick);

    /// Plays the running match again from tick 0 to a tick, at
    /// full speed, and pauses there: the seed it played, the code each seat
    /// started with, and its reloads made again at their ticks, so the
    /// match reaches the state it had. The setup stays as it is, for a
    /// Restart.
    ///
    /// @param tick the tick to stop at
    /// @return why it did not start; empty when it did
    std::string replay_to(uint32_t tick);

    /// Returns the seat whose view the running match shows.
    ///
    /// @return the seat, from 0; -1 for the whole map or without a match
    [[nodiscard]] int32_t viewed() const noexcept;

    /// Shows a seat's view in the running match, with its sight,
    /// radar and resources, or the whole map. A seat's view moves the camera
    /// to the seat.
    ///
    /// @param seat the seat, from 0; -1 for the whole map
    void show_view(int32_t seat);

    /// Returns the rows of the battlefield, in canvas pixels, the Brain Lab
    /// panels cover along its top and its bottom while they show: the seat
    /// bar's and the dock's.
    ///
    /// @return the rows covered at the top and at the bottom; 0 and 0 while
    ///     no panels show
    [[nodiscard]] std::array<int32_t, 2> panel_rows() const noexcept;

    /// Keeps how the Brain Lab panels were left in the preferences
    /// (brain_lab_panels::memory_key), and saves them.
    void remember_panels();

    // -- The unit inspector -----------------------------------------------------

    /// Shows a unit in the running match's unit inspector, read
    /// from the match as it is now, or closes the inspector.
    ///
    /// @param unit the unit's slot; 0, or a slot that holds no live unit,
    ///     closes the inspector
    void inspect(uint16_t unit);

    /// Reads the inspected unit from the match again, as each tick's end
    /// does: its record, order queues, route, weapons, and its script's
    /// threads and pieces. A unit its slot no longer holds keeps its last
    /// reading, marked gone. It only reads the match.
    void read_unit();

    /// Returns the unit the running match's inspector shows.
    ///
    /// @return its slot; 0 while none is, or without a match
    [[nodiscard]] uint16_t inspected() const noexcept;

    /// Tells whether the battlefield marks a unit as Brain Lab's inspected
    /// one, with the box a selected unit has.
    ///
    /// @param unit the unit's slot
    /// @return true for the inspected unit while a match runs
    [[nodiscard]] bool marks(uint16_t unit) const noexcept;

    // -- What the brains draw ---------------------------------------------------

    /// Tells whether the running match's battlefield shows what
    /// the brains draw.
    ///
    /// @return true while a match runs and its drawing is not hidden
    [[nodiscard]] bool drawing_shown() const noexcept;

    /// Shows or hides what the brains of the running match draw.
    ///
    /// @param shown true to show it
    void show_drawing(bool shown);

    /// Draws the brain.debug shapes of the running match over a battlefield
    /// frame: what each seat the console shows drew on its last brain turn,
    /// on the ground, after the fog and under the panels. A mark follows its
    /// unit while its slot holds it. Does nothing while the drawing is
    /// hidden.
    ///
    /// @param canvas how the frame takes them
    /// @return the shapes drawn
    std::size_t draw(const BrainLabCanvas& canvas) const;

    // -- The editor -------------------------------------------------------------

    /// Opens Brain Lab's editor on a seat's brain, the keys left to the
    /// match until a press in its lines takes them.
    ///
    /// The seat asked for when a brain plays it, else the seat whose view
    /// shows, else the first seat a brain plays. A seat that plays from a
    /// folder opens that folder. An installed brain is copied to
    /// Brains/Workbench/<id> first, unless a copy is there, and this
    /// setup's seats of that brain play the copy from the next Restart on.
    /// The match goes on with the code it was started with.
    ///
    /// @param seat the seat, from 0; -1 for none in particular
    /// @return true when the editor shows; otherwise the clock says why
    bool open_editor(int32_t seat);

    /// Closes Brain Lab's editor. Its files stay open, with their changes,
    /// for when it opens on the same folder again.
    void close_editor();

    /// Tells whether Brain Lab's editor shows.
    ///
    /// @return true while a match runs and the editor is open
    [[nodiscard]] bool editor_shown() const noexcept;

    /// Shows a file of the editor's folder, its caret at a line.
    ///
    /// @param path the file's path in the folder, with `/` separators
    /// @param line the line, from 1; 0 keeps the file's caret where it was
    /// @return true when the file shows; otherwise the status says why
    bool open_file(std::string_view path, int32_t line);

    /// Opens Brain Lab's editor on a seat's brain at a source line a console
    /// line names, as a click on a traceback line does: the file whose path
    /// is the one named, or the one file whose path ends with it.
    ///
    /// @param seat the seat whose line it is, from 0
    /// @param path the file's path as the line names it
    /// @param line the line, from 1
    /// @return true when the file shows; otherwise the clock or the status says why
    bool open_source(uint8_t seat, std::string_view path, int32_t line);

    /// Saves the file the editor shows and checks its syntax, as Ctrl+S
    /// does; the status line tells how it went, and a mistake's line is
    /// marked and brought into view.
    ///
    /// @return saved, mistake, or unwritten (also with no file shown)
    BrainLabSaved save_editor();

    /// Takes a key while Brain Lab's editor's lines or its find field take
    /// the keys: editing, Ctrl+S, Ctrl+F, Ctrl+V, F3, Escape, and the fold
    /// keys of the key registry (watch.lab-fold, watch.lab-unfold and
    /// watch.lab-unfold-all) as the player bound them. A key that types
    /// text is taken here and its text comes to editor_text.
    /// Function keys and other command keys pass (brain_lab_take_key).
    ///
    /// @param sdl_key the key
    /// @param modifiers the modifiers held
    /// @return true when the editor took the key
    bool editor_key(uint32_t sdl_key, uint16_t modifiers);

    /// Takes typed text while Brain Lab's editor's lines or its find field
    /// take the keys.
    ///
    /// @param utf8 the text
    /// @return true when the editor took it
    bool editor_text(std::string_view utf8);

    /// Tells whether the running match runs past every
    /// brain.debug.pause: the clock strip's Ignore pauses, kept in the
    /// preferences (open-annihilation.brain-lab.ignore-pauses).
    ///
    /// @return true while pauses are ignored
    [[nodiscard]] bool ignores_pauses();

    /// Sets whether Brain Lab runs past every brain.debug.pause, and keeps
    /// it in the preferences. It never changes the match.
    ///
    /// @param ignored true to run past them
    void ignore_pauses(bool ignored);

    // -- Reloads ----------------------------------------------------------------

    /// Returns the folder a Brain Lab seat's brain plays from.
    ///
    /// @param seat the seat, from 0
    /// @return the folder, or none for the built-in player or an installed brain
    [[nodiscard]] std::optional<std::filesystem::path> folder_of(std::size_t seat) const;

    /// Looks at the folders the running match's seats play from,
    /// at most twice a second unless asked now: a seat whose files changed
    /// since its code was read is offered a reload. The editor's files
    /// changed in another editor are read again, unless they have changes
    /// of their own.
    ///
    /// @param now true to look whenever it was last looked
    void watch_folders(bool now);

    /// Asks for every seat offered a reload to be reloaded before the next
    /// tick, as Reload brain and its key do.
    ///
    /// @return true when a seat was offered one
    bool ask_reload();

    /// Reloads one Brain Lab seat's brain from its folder now, between two
    /// ticks: the running code's save, the folder's code seated, and
    /// start(saved). The console, the timeline and the report note it, and
    /// from then on the match no longer repeats from its setup. New code
    /// that is not seated leaves the seat to the built-in player, its
    /// mistake shown as a stop.
    ///
    /// @param seat the seat, from 0
    /// @return true when the new code was seated
    bool reload_seat(uint8_t seat);

    /// Returns the reloads the running match has made, in order.
    ///
    /// @return each reload's seat and tick
    [[nodiscard]] std::vector<BrainLabReload> reloads_made() const;

    /// Makes one reload in the running match now, from the code it keeps:
    /// the person's, or one a replay makes again at its tick.
    ///
    /// @param made the reload: its seat and tick, its code, its level and
    ///     options, and its folder as the code was read
    /// @return true when the code was seated
    bool make_reload(const BrainLabMadeReload& made);

  private:

    /// Hands the match's streams the orders a seat's brain had
    /// refused since its last sample, by reason.
    ///
    /// @param player player index, 0 to 9, whose brain is seated or was
    /// @param tick the tick that ended
    /// @param read the seat as that tick left it
    void note_refusals(uint8_t player, uint32_t tick, const BrainLabSeatReading& read);

    /// Plays this frame's batch of a run to a tick, and ends the run once it
    /// is there, the match has ended or its pause was taken back.
    void advance_run();

    /// Opens the editor at the brain.debug.pause that stopped the match, as
    /// note_pauses asked for, with every call of that tick listed.
    void show_pauses();

    /// Reloads the seats a reload was asked for. The match calls it between
    /// two ticks.
    void apply_reloads();

    /// Keeps a value in the preferences.
    ///
    /// @param key the preference
    /// @param value its text; empty takes it away
    /// @param what what could not be kept, for the report when it fails
    void keep(std::string_view key, const std::string& value, std::string_view what);

    BrainLabHooks hooks_{}; ///< the game's answers
    BrainLabState state_{}; ///< what is kept between frames
};

} // namespace oa::app
