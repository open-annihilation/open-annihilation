// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/ui/key_bindings/held_keys.hpp"
#include "oa/ui/key_bindings/resolver.hpp"

#include <array>
#include <cstdint>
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

namespace oa::kingdoms::app {

/// @param code Kingdoms control code
/// @param state host query for the physical key
/// @param context keyboard owner
/// @return whether the key is held, false for an unrecognised code
[[nodiscard]] bool held_key(int32_t code, oa::ui::key_bindings::AsyncKeyState state, void* context);

/// The arrow keys, space and both sides of Shift, Control and Alt. Events update
/// the same state for the window and the input script.
struct BattleKeyboard {
    /// @param keycode key delivered by the input device
    /// @param down true on a press, false on release
    void update(int32_t keycode, bool down) noexcept;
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
};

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
/// @param rows the table's rows
/// @return the table and the words, in the table's order
[[nodiscard]] oa::app::GameKeys game_keys(std::span<const TableRow> rows);

/// Returns the commands a fired action runs.
///
/// A chord the installed table bound runs that row, so two keys of one action
/// keep their own commands. Any other chord runs the action's plain command,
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

/// Tells what Kingdoms does with an action of the registry.
///
/// The battle's commands, its camera's and the engine's own screens answer the
/// keys a layout gives them. The battle reads the keys of some others itself:
/// the arrows, Escape, Enter, the held modifiers and the mouse buttons. What
/// only Total Annihilation has, Kingdoms does not.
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
    std::string text{}; ///< the commands to run, or empty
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

  private:

    /// Finds the first command among the actions that fired.
    ///
    /// @param fed what the dispatcher made of an event or of the time
    /// @param defaults read the engine's defaults, and not the other steps
    /// @return the answer, not taken when no such action fired
    [[nodiscard]] KeyAnswer fired(const oa::ui::key_bindings::Fed& fed, bool defaults) const;

    oa::ui::key_bindings::KeyResolver resolver_{};
    std::vector<TableRow> rows_{};
    uint64_t generation_{};
    uint64_t now_ms_{};
    /// Positions of held keys whose press the player's layout took.
    std::vector<uint16_t> layout_held_{};
};

} // namespace oa::kingdoms::app
