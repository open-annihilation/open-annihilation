// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/key_bindings/held_keys.hpp"
#include "oa/ui/key_bindings/helpers.hpp"
#include "oa/ui/key_bindings/resolver.hpp"

#include <array>
#include <bitset>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {
struct GameKeys;
}

namespace oa::kingdoms::ui::console {
struct UnitKeys;
}

namespace oa::ui::key_editor {
struct ActionWords;
}

namespace oa::ui::engine_settings {
enum class GroupKeysCentre : uint8_t;
}

namespace oa::kingdoms::app {

/// @param code Kingdoms control code
/// @param state host query for the physical key
/// @param context keyboard owner
/// @return whether the key is held, false for an unrecognised code
[[nodiscard]] bool held_key(int32_t code, oa::ui::key_bindings::AsyncKeyState state, void* context);

/// The keys held. Events update the same state for the window and the input script.
struct BattleKeyboard {
    /// @param keycode key delivered by the input device
    /// @param down true on a press, false on release
    /// @param scancode the key's position, or 0 to take the one the key has on a US keyboard
    void update(int32_t keycode, bool down, uint16_t scancode = 0) noexcept;

    /// Holds Shift and Control for the touch overlay's QUEUE, ADD and FORCE, whatever
    /// keys the player's layout gives those three.
    ///
    /// @param shift QUEUE or ADD is on for what the next touch does
    /// @param control FORCE is on
    void hold_touch(bool shift, bool control) noexcept;

    /// @return whether QUEUE or ADD of the touch overlay is held
    [[nodiscard]] bool touch_shift() const noexcept { return touch_shift_; }

    /// @return whether FORCE of the touch overlay is held
    [[nodiscard]] bool touch_control() const noexcept { return touch_control_; }

    /// @return the modifier keys held, as `oa::ui::key_bindings::Modifier` numbers them
    [[nodiscard]] uint8_t modifiers() const noexcept;

    /// @return the keys held, by their positions; it reads this keyboard, which outlives it
    [[nodiscard]] oa::ui::key_bindings::HeldKeys positions() const noexcept;

    /// @return whether either Alt key is down for a system chord
    [[nodiscard]] bool alt_down() const noexcept;
    /// @param code Kingdoms control code
    /// @return whether either side of that control is down
    [[nodiscard]] bool held(int32_t code);

  private:

    /// @param key physical key shared by left and right device codes
    /// @return whether any device code for this key is currently pressed
    [[nodiscard]] bool pressed_key(oa::ui::key_bindings::VirtualKey key) const noexcept;
    std::array<bool, 11> pressed{};
    std::bitset<512> places_{}; ///< the keys held, by scancode
    bool touch_shift_{};
    bool touch_control_{};
};

/// Returns the key the installed table numbers a press by.
///
/// The table numbers the characters a keyboard types, so on a US one Shift
/// with 1 is the `!` row and not the `1` row. Control and Alt type nothing,
/// and the table numbers their keys without Shift's symbol.
///
/// @param event the key, whose code is the one it carries without Shift
/// @param keyboard what the player's keys print
/// @return the symbol Shift types on the key, else the key's own code
[[nodiscard]] int32_t table_key(
    const oa::ui::key_bindings::InputEvent& event, const oa::ui::key_bindings::KeyboardMap& keyboard
);

/// One row of the installed key table, and the action a layout moves it by.
struct TableRow {
    int32_t code{};                      ///< the key as the table numbers it
    oa::ui::key_bindings::Chord chord{}; ///< the key as a layout names it
    /// The action the row's first command is, or the command itself where no
    /// action does the same. A layout cannot move those rows.
    std::string action{};
    std::string text{}; ///< the row's commands, as the table writes them
    /// The table still has the key: no layout moved the row's action or took
    /// its key.
    bool kept{};
    /// The row is a capital letter whose small letter runs the same commands. The two
    /// are one key to a layout and the editor: it moves with the small letter, and
    /// Shift with the new key does what Shift with this one did.
    bool capital{};
};

/// Finds the small letter of a table's capital: the same key without Shift.
///
/// @param chord a key as a layout names it
/// @return the key, or nothing for a chord that is no capital letter
[[nodiscard]] std::optional<oa::ui::key_bindings::Chord>
small_letter(const oa::ui::key_bindings::Chord& chord);

/// Finds the key the installed table numbers with a code: the one with the
/// fewest modifiers, since the numbering passes over some of them.
///
/// @param code the number
/// @return the key, or nothing for a number no key of a keyboard gives
[[nodiscard]] std::optional<oa::ui::key_bindings::Chord> table_chord(int32_t code);

/// Returns the action a row's first command is, or the row's commands
/// themselves where no action does the same.
///
/// @param command the commands, as the table writes them
/// @return the action's id
[[nodiscard]] std::string command_action(std::string_view command);

/// Reads the rows a layout can stand over: those whose key a keyboard has.
///
/// @param table the installed key table
/// @return the rows, in the table's order, each marked as kept
[[nodiscard]] std::vector<TableRow> table_rows(const ui::console::UnitKeys& table);

/// Returns Kingdoms' own words for the actions the engine names otherwise: the
/// special weapon, and the units the installed table selects by a tag.
///
/// @return the words, in English, for the Keys screen and the keys panel
[[nodiscard]] std::span<const oa::ui::key_editor::ActionWords> action_words();

/// Returns the installed key table as the step of key resolution that lies
/// under the player's layout, and the words its rows select units by.
///
/// A capital letter that does what its small letter does is left out: the table has
/// the two for one key, and one key is what a player moves.
///
/// @param rows the table's rows
/// @return the table and the words, in the table's order
[[nodiscard]] oa::app::GameKeys game_keys(std::span<const TableRow> rows);

/// Returns the commands a fired action runs.
///
/// A chord the installed table has for the action runs that row, so two keys of one
/// action keep their own commands when a layout names both. Any other chord runs the action's plain command,
/// or the table's first such row where that row runs more commands with it.
///
/// @param rows the table's rows
/// @param action the action
/// @param chord the chord that fired it, and the step that bound the chord
/// @return the commands, or empty for an action Kingdoms does not have
[[nodiscard]] std::string battle_command(
    std::span<const TableRow> rows,
    std::string_view action,
    const oa::ui::key_bindings::BoundChord& chord
);

/// Tells whether a battle's camera reads the keys of an action.
///
/// @param action the action's id
/// @return true for the actions of the camera Kingdoms has
[[nodiscard]] bool camera_reads(std::string_view action);

/// Tells whether photo mode answers an action.
///
/// The shutter, a step back and the jumps of a recording are among these.
/// A press that cannot act says why.
///
/// @param action the action's id
/// @return true for the photo commands Kingdoms has
[[nodiscard]] bool photo_command(std::string_view action);

/// Tells what Kingdoms does with an action of the registry.
///
/// The battle's commands, its camera's, photo mode's and the engine's own
/// screens answer the keys a layout gives them. The battle reads the keys of
/// some others itself: the arrows, Escape, Enter, the held modifiers and the
/// mouse buttons. What only Total Annihilation has, Kingdoms does not.
///
/// @param rows the installed table's rows, which spell the tags units are selected by
/// @param action the action
/// @return how the action's keys are answered, if they are
[[nodiscard]] oa::ui::key_bindings::ActionUse
action_use(std::span<const TableRow> rows, std::string_view action);

/// What the battle does with one key.
struct KeyAnswer {
    bool taken{};       ///< the key means something here, so nothing else reads it
    bool layout{};      ///< the player's layout gave the key its action
    bool swallowed{};   ///< slow keys or bounce keys kept this key from the battle
    std::string text{}; ///< the commands to run, or empty
};

/// The accessibility helpers a battle and its menus apply.
struct KeyAccess {
    bool sticky_modifiers{false}; ///< a tapped Shift, Ctrl or Alt holds for the next key
    bool hold_to_confirm{false};  ///< a dangerous command waits for the long press
    bool pointer_keys{false};     ///< the numpad moves the pointer and clicks
    /// 0 leaves the mouse buttons alone, 1 holds the right button, 2 the middle.
    int order_wheel{0};
    uint32_t slow_keys_ms{0};    ///< a key counts only after it is held this long
    uint32_t bounce_keys_ms{0};  ///< a second press this soon is ignored
    uint32_t double_press_ms{0}; ///< 0 asks for the system's double-click time
    uint32_t long_press_ms{500}; ///< how long a hold waits
    uint32_t repeat_delay_ms{0}; ///< 0 keeps the system's delay
    uint32_t repeat_rate{0};     ///< 0 keeps the system's rate
    uint32_t drag_threshold{32}; ///< how far a press may move and still be a click
    /// Snaps the hold ring to quarters. Nothing in Settings sets this; it is off
    /// unless a caller turns the still form on.
    bool reduced_motion{false};
};

/// One button the battle HUD can focus.
struct HudStop {
    int x{0};            ///< the button's left, in the frame's pixels
    int y{0};            ///< the button's top
    int width{0};        ///< the button's width
    int height{0};       ///< the button's height
    std::string name{};  ///< the button's name
    std::string panel{}; ///< UnitMenu or BuildMenu, when the battle named it
};

/// Where the numpad pointer last was, in the picture's pixels.
struct PointerPlace {
    float x{};          ///< the column
    float y{};          ///< the row
    bool known{false};  ///< x and y have been placed
    uint32_t buttons{}; ///< the buttons already down
};

/// The hold ring while a dangerous command waits.
struct HoldMark {
    bool show{false};           ///< a hold is waiting and has not fired
    int32_t done{0};            ///< how far it has filled, in thousandths
    bool reduced_motion{false}; ///< the fill snaps to a quarter
};

/// What a watched mouse button has become.
struct WheelNotice {
    bool swallow{false};    ///< the battle does not see this event
    bool open{false};       ///< the long press opened the order ring
    bool give{false};       ///< the button came up on an open ring
    bool aim{false};        ///< the pointer moved over an open ring
    bool pass_click{false}; ///< a short press inside the drag threshold
    bool pass_drag{false};  ///< the pointer moved past the drag threshold
    int x{0};               ///< where the press went down, or where it is now
    int y{0};
};

/// The keys of a battle: the installed table under the player's layout.
class BattleKeys {
  public:

    /// Takes the layouts a load chose, over the battle's own key table.
    ///
    /// @param loaded a load without a refusal
    /// @param platform which key Primary means
    /// @param table the installed key table
    /// @param scheme which mouse button gives orders
    /// @param keyboard what the player's keys print
    void use(
        oa::ui::key_bindings::LoadedKeys loaded,
        oa::ui::key_bindings::Platform platform,
        const ui::console::UnitKeys& table,
        oa::ui::key_bindings::PointerScheme scheme = {},
        const oa::ui::key_bindings::KeyboardMap& keyboard = oa::ui::key_bindings::KeyboardMap::us()
    );

    /// @return true once the keys were given
    [[nodiscard]] bool ready() const noexcept;

    /// @return the bindings in use
    [[nodiscard]] const oa::ui::key_bindings::Resolved& bindings() const;

    /// @return the resolver the bindings are kept in
    [[nodiscard]] oa::ui::key_bindings::KeyResolver& resolver() noexcept { return resolver_; }

    /// @return the rows of the installed table a layout can stand over
    [[nodiscard]] std::span<const TableRow> rows() const noexcept { return rows_; }

    /// Says which mouse button gives orders, which the stock keys of the pointer
    /// follow. The same scheme again changes nothing.
    ///
    /// @param scheme the scheme the battle plays by now
    /// @return true when the bindings changed
    bool set_scheme(oa::ui::key_bindings::PointerScheme scheme);

    /// Tells whether an event is a press of an action, without feeding it.
    ///
    /// @param action the action's id
    /// @param event the event
    /// @param contexts what is open in the battle
    /// @return true when the player's keys give the event that action
    [[nodiscard]] bool presses(
        std::string_view action,
        const oa::ui::key_bindings::InputEvent& event,
        const oa::ui::key_bindings::Contexts& contexts
    ) const;

    /// @return the modifier Primary means here: Command on a Mac, Control elsewhere
    [[nodiscard]] uint8_t primary_modifier() const noexcept;

    /// Tells whether a modifier action is held: by its keys, by a latch, or by a
    /// sticky modifier that waits for the next click.
    ///
    /// @param action the action's id, such as order.queue-modifier
    /// @param keyboard the keys held
    /// @return true while the action is held
    [[nodiscard]] bool role_held(std::string_view action, const BattleKeyboard& keyboard) const;

    /// Tells whether a key of an action is held. While the battle HUD has the
    /// focus, the arrow keys move that and count for nothing here.
    ///
    /// @param action the action's id, such as camera.pan-up
    /// @param keyboard the keys held
    /// @return true while one of its keys is down
    [[nodiscard]] bool key_held(std::string_view action, const BattleKeyboard& keyboard) const;

    /// Takes a mouse button's or the wheel's event, for the actions a layout binds to one.
    ///
    /// A sticky modifier the press uses up holds until the button comes up, since a
    /// click acts there.
    ///
    /// @param event the event, whose time is filled here
    /// @param contexts what is open in the battle
    /// @return the commands to run; taken only where a layout's chord runs some
    [[nodiscard]] KeyAnswer take_pointer(
        oa::ui::key_bindings::InputEvent event, const oa::ui::key_bindings::Contexts& contexts
    );

    /// @return the sticky modifiers the mouse button that is down took up
    [[nodiscard]] uint8_t click_sticky() const noexcept { return click_sticky_; }

    /// Ends the hold of a sticky modifier a click used, once the click has acted.
    void click_done() noexcept { click_sticky_ = 0; }

    /// @return a count that moves each time keys were given
    [[nodiscard]] uint64_t generation() const noexcept { return generation_; }

    /// @return the keyboard the bindings are read on
    [[nodiscard]] const oa::ui::key_bindings::KeyboardMap& keyboard() const;

    /// Finds the row of the installed table a key still runs.
    ///
    /// The table's own numbering decides (table_key), so a modifier it does
    /// not look at changes nothing: Alt with `=` is the `=` row. A chord of
    /// the player's layout that matches such a looser press comes first.
    ///
    /// @param event the key
    /// @return the row, or null when no row has the key or a layout took it
    [[nodiscard]] const TableRow* row_for(const oa::ui::key_bindings::InputEvent& event) const;

    /// Takes one key's press, repeat or release.
    ///
    /// The player's layout answers first, then the installed table, then the
    /// engine's default for an action the table leaves out. A held key runs
    /// its row again at each repeat, as the table's keys do.
    ///
    /// @param event the key, whose time is filled here
    /// @param contexts what is open in the battle
    /// @return what the battle does with it
    [[nodiscard]] KeyAnswer
    take(oa::ui::key_bindings::InputEvent event, const oa::ui::key_bindings::Contexts& contexts);

    /// Moves the clock, which starts the actions bound to a held key.
    ///
    /// @param now_ms the clock, in milliseconds
    /// @param contexts what is open in the battle
    /// @return the commands to run, or none
    [[nodiscard]] KeyAnswer
    advance(uint64_t now_ms, const oa::ui::key_bindings::Contexts& contexts);

    /// Lets every held key go, as something else takes the keyboard.
    void release();

    /// Puts the accessibility helpers in effect.
    ///
    /// A battle that has no keys yet keeps them until `use`. Calling it again
    /// after `use` keeps the helpers.
    ///
    /// @param access the player's settings
    void apply_access(const KeyAccess& access);

    /// @return the helpers last applied
    [[nodiscard]] const KeyAccess& access() const noexcept { return access_; }

    /// Drops a press that waits for the order wheel.
    void cancel_wheel();

    /// @return the mouse button the order wheel watches, or 0 when it is off
    [[nodiscard]] int wheel_button() const noexcept;

    /// @return how many display ticks a drag of the current threshold may last
    [[nodiscard]] uint32_t drag_ticks() const noexcept;

    /// Tells the order wheel about one pointer event.
    ///
    /// @param button 1 left, 2 middle, 3 right
    /// @param phase 0 moved, 1 went down, 2 came up
    /// @param x the pointer column
    /// @param y the pointer row
    /// @return what the battle should do with the event
    [[nodiscard]] WheelNotice note_wheel(int button, int phase, int x, int y);

    /// Advances a press the wheel is still holding.
    ///
    /// @return an open ring when the long press has passed, otherwise nothing
    [[nodiscard]] WheelNotice tick_wheel();

    /// Lets the next press be watched again, after a click or a drag passed through.
    void wheel_passed() noexcept { wheel_passthrough_ = false; }

    /// @return true while the order ring the wheel opened is up
    [[nodiscard]] bool wheel_open() const noexcept { return wheel_open_; }

    /// Replaces the buttons Focus the panel's buttons walks.
    ///
    /// An index that no longer falls on a button leaves the focus.
    ///
    /// @param stops the buttons, in the order Tab walks them
    void set_hud_stops(std::vector<HudStop> stops);

    /// @return the focused button's index, or -1 when the focus is on the battlefield
    [[nodiscard]] int hud_focus() const noexcept { return focus_; }

    /// @return the focused button, or nothing when the focus is on the battlefield
    [[nodiscard]] std::optional<HudStop> focused_stop() const;

    /// @return the hold ring, empty when no command is waiting
    [[nodiscard]] HoldMark hold_mark() const;

    /// @return the numpad pointer's place, kept between steps
    [[nodiscard]] PointerPlace& pointer_place() noexcept { return place_; }

    /// Takes the button Return pressed, once.
    ///
    /// @return that button, or nothing when Return has not pressed one
    [[nodiscard]] std::optional<HudStop> take_hud_press();

    /// Movement and button edges the pointer keys produced since the last call.
    ///
    /// @return the steps, in the order they happened
    [[nodiscard]] std::vector<oa::ui::key_bindings::PointerStep> drain_pointer();

    /// Names the hacks that are on. While one is on, its keys go before the game's own.
    ///
    /// The bindings are resolved again when the hacks change. While ui.whiteboard
    /// is on, the installed table's row on the backslash key, which runs the last
    /// debug command again, is left out.
    ///
    /// @param hacks the hacks' ids
    void set_hacks(std::vector<std::string> hacks);

    /// The action events the last `take` or `advance` published.
    ///
    /// A command that is waiting for a hold is left out until the hold finishes.
    ///
    /// @return the events
    [[nodiscard]] std::span<const oa::ui::key_bindings::ActionEvent> published() const noexcept {
        return published_;
    }

  private:

    /// Finds the first command among the actions that fired.
    ///
    /// @param fed what the dispatcher made of an event or of the time
    /// @param defaults read the engine's defaults, and not the other steps
    /// @return the answer, not taken when no such action fired
    [[nodiscard]] KeyAnswer fired(const oa::ui::key_bindings::Fed& fed, bool defaults) const;

    /// Fills the rows from the installed ones, without those a hack takes over.
    void take_rows();

    /// Resolves the bindings again, including whether pointer keys are on.
    void resolve_current();

    /// Points the resolver at this battle's rows and at whether pointer keys are on.
    ///
    /// @param facts the resolve about to run
    void watch_rows(oa::ui::key_bindings::ResolverFacts& facts);

    /// Marks each installed row a layout has not taken.
    void mark_kept();

    /// Puts the stored helpers on the dispatcher.
    void finish_access();

    /// Adds the pointer-keys condition while pointer keys are on.
    ///
    /// @param contexts what is open
    /// @return the same contexts, with that condition when the pointer keys need it
    [[nodiscard]] oa::ui::key_bindings::Contexts
    open_for(oa::ui::key_bindings::Contexts contexts) const;

    /// Copies sticky modifiers onto a key the installed table is about to read.
    ///
    /// @param event the key
    /// @return the key, with a tapped modifier held for it
    [[nodiscard]] oa::ui::key_bindings::InputEvent
    with_sticky(oa::ui::key_bindings::InputEvent event) const;

    /// @return true when the player's repeat delay or rate replaces the system's
    [[nodiscard]] bool repeats_itself() const;

    /// Holds a dangerous command back until the long press finishes.
    ///
    /// @param answer the command the key would run now
    /// @param action the action that command is
    /// @return the answer, with the command cleared while the hold runs
    [[nodiscard]] KeyAnswer confirm(KeyAnswer answer, std::string_view action);

    /// Notes pointer-key actions and Focus the panel's buttons.
    ///
    /// @param fed what the dispatcher made
    /// @param event the key, when this came from one
    /// @param have_event true when `event` is that key
    /// @return an answer when the focus took the key, otherwise not taken
    [[nodiscard]] KeyAnswer note_helpers(
        const oa::ui::key_bindings::Fed& fed,
        const oa::ui::key_bindings::InputEvent& event,
        bool have_event
    );

    /// Publishes the action events, leaving out a command a hold has not finished.
    ///
    /// @param fed what the dispatcher made
    void publish(const oa::ui::key_bindings::Fed& fed);

    /// Steps the pointer keys and a hold.
    ///
    /// @param fed what the clock made
    /// @return the commands to run
    [[nodiscard]] KeyAnswer from_clock(const oa::ui::key_bindings::Fed& fed);

    /// Decides a press the order wheel is holding.
    ///
    /// @param notice the notice so far
    /// @return the notice, filled in when the press has become a click, a drag or a ring
    [[nodiscard]] WheelNotice decide_wheel(WheelNotice notice);

    /// Moves the HUD focus by one button.
    ///
    /// @param direction 1 for the next button, -1 for the previous
    void move_hud_tab(int direction);

    /// Moves the HUD focus toward a direction.
    ///
    /// @param dx -1 left, 1 right, 0 neither
    /// @param dy -1 up, 1 down, 0 neither
    void move_hud_toward(int dx, int dy);

    /// Presses the focused button and returns to the battlefield.
    void press_focused();

    /// Turns Focus the panel's buttons on, or returns to the battlefield.
    void toggle_hud_focus();

    oa::ui::key_bindings::KeyResolver resolver_{};
    /// The hacks that are on, as `set_hacks` was told.
    std::vector<std::string> hacks_{};
    std::vector<TableRow> installed_rows_{}; ///< the installed table's rows
    std::vector<TableRow> rows_{};           ///< those rows, less the ones a hack takes over
    uint64_t generation_{};
    uint64_t now_ms_{};
    /// Positions of held keys whose press the player's layout took.
    std::vector<uint16_t> layout_held_{};
    /// The sticky modifiers the mouse button that is down took up.
    uint8_t click_sticky_{};
    KeyAccess access_{};
    oa::ui::key_bindings::Platform platform_{};
    oa::ui::key_bindings::PointerScheme scheme_{};
    oa::ui::key_bindings::KeyboardMap keyboard_{oa::ui::key_bindings::KeyboardMap::us()};
    oa::ui::key_bindings::HoldConfirm hold_{};
    oa::ui::key_bindings::PointerKeys pointer_keys_{};
    oa::ui::key_bindings::WheelButton wheel_{};
    std::string held_action_{};
    uint16_t hold_scancode_{};
    uint16_t fed_scancode_{};
    bool hold_sent_{false};
    bool text_entry_{false};
    bool wheel_down_{false};
    bool wheel_open_{false};
    bool wheel_passthrough_{false};
    std::vector<HudStop> stops_{};
    int focus_{-1};
    std::optional<HudStop> hud_press_{};
    std::vector<oa::ui::key_bindings::PointerStep> nudges_{};
    std::vector<oa::ui::key_bindings::ActionEvent> published_{};
    PointerPlace place_{};
};

} // namespace oa::kingdoms::app
