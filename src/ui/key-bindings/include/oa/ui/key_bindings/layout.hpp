// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How a game's own key table, a layout, a mod's letters and a player's own
// changes become the bindings in use, and which of those bindings clash.
#pragma once

#include "oa/data/input_actions/actions.hpp"
#include "oa/ui/key_bindings/chord.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::key_bindings {

/// Which step of resolution bound a chord.
enum class Step {
    base,   ///< the base layout, or a fixed chord put back
    game,   ///< the game's own key table
    layout, ///< the chosen layout
    mod,    ///< the loaded mod's letters
    own,    ///< the player's own changes
};

/// One action as a layout file names it, in file order.
struct LayoutBinding {
    std::string action{};        ///< the action id, or a name this build does not know
    std::vector<Chord> chords{}; ///< the chords the line gives that action
    uint32_t line{};             ///< the line in the file, for a chord that loses
    uint32_t column{};           ///< the column in the file, for a chord that loses
};

/// Which base a resolution starts from.
enum class Base {
    oa_default, ///< the registry's defaults
    none,       ///< no base chords, apart from a fixed action's own chord
};

/// A layout: an id, the base it starts from, and its bindings in file order.
struct Layout {
    std::string id{};                      ///< the layout's id
    Base base{Base::oa_default};           ///< the base it names
    std::vector<LayoutBinding> bindings{}; ///< bindings in the file's order
};

/// One quick key gathered from a mod's GUI.
struct GuiKey {
    std::string action{}; ///< the made action id, `gui.` and the rest
    std::string gadget{}; ///< the gadget name, which may hold a registry word
    char32_t letter{};    ///< the quick key
    std::string help{};   ///< the help the mod gives, unused by resolution
    /// The text the button draws, in the player's language, stages separated
    /// by `|`. Empty when the button draws no words.
    std::string caption{};
    /// The screen's title, as its title gadget draws it, or the screen's name
    /// when it has none. Empty when the gather did not name a screen.
    std::string menu{};
};

/// The mod data resolution reads. Gathering it is another ticket's work.
struct ModData {
    std::vector<GuiKey> keys{};      ///< the GUI quick keys, in the mod's order
    std::string categories{};        ///< the category letters the loaded units use
    std::vector<std::string> tags{}; ///< category words, as the data spells them
};

/// Which pointer scheme the player is using.
enum class PointerScheme {
    right_click, ///< the right button commands
    left_click,  ///< the left button commands, where an action has that default
};

/// What a game does with an action of the registry.
enum class ActionUse : uint8_t {
    none,  ///< nothing answers it there, so no resolution has it
    fixed, ///< the game reads its default keys itself, so no layout moves it
    bound, ///< the game answers whatever keys a layout gives it
};

/// Tells what a game does with one action under a pointer scheme. Null is a
/// game that answers every action by its bindings, all but those of Kingdoms alone.
using ActionUseHook = ActionUse (*)(void* context, std::string_view action, PointerScheme scheme);

/// Returns what a game does with an action.
///
/// @param hook the game's answer, or null
/// @param context passed to the hook
/// @param action the action's id
/// @param scheme the pointer scheme
/// @return the hook's answer, or without one what null means
[[nodiscard]] ActionUse
action_use(ActionUseHook hook, void* context, std::string_view action, PointerScheme scheme);

/// Reports whether what reads an action can take a chord. A mouse action is
/// read from a button and a wheel action from a turn, so any other chord of
/// one does nothing. A gamepad's chord is not judged here.
///
/// @param action the action
/// @param chord the chord
/// @return false for a chord that would do nothing
[[nodiscard]] bool
takes_chord(const oa::data::input_actions::Action& action, const Chord& chord) noexcept;

/// A command only the game's own key table has: no action of the registry
/// does the same.
struct GameCommand {
    std::string id{};   ///< the command, as the table's rows name it
    std::string name{}; ///< the name players see
};

/// Everything resolution is allowed to read.
struct ResolveInput {
    Base base{Base::oa_default}; ///< which base to start from
    /// The game's own key table, or null. A binding of it that names an
    /// action this resolution has gives that action its chords; any other
    /// binding keeps its chords for the game (`Resolved::reserved`). A base of
    /// `Base::none` drops the table with the registry's defaults.
    const Layout* game{};
    /// Commands of the game's table to list as actions, each read in `match`,
    /// or null. The table's rows give them their keys, so those keys are not
    /// reserved. A layout cannot name one. A battle runs the rows themselves
    /// and passes none.
    const std::vector<GameCommand>* game_commands{};
    const Layout* chosen{};              ///< the chosen layout, or null
    const ModData* mod{};                ///< the mod's letters, or null
    const Layout* own{};                 ///< the player's own changes, or null
    std::vector<std::string> hacks_on{}; ///< the hacks that are on; order does not matter
    PointerScheme scheme{PointerScheme::right_click}; ///< the pointer scheme
    bool number_keys_select_groups{}; ///< 3.1c's SwitchAlt, applied last and not stored
    Platform platform{};              ///< which key Primary means
    const KeyboardMap* keyboard{};    ///< the map a letter and a place are compared on
    /// What the game does with each action. An action it does not have is left
    /// out as an unknown hack's is: it takes no key, and a layout that names it
    /// binds nothing. A layout's keys for a fixed action are passed over.
    ActionUseHook action_use{};
    void* action_context{}; ///< passed to `action_use`
};

/// One chord of a resolved action, and the step that bound it.
struct BoundChord {
    Chord chord{}; ///< the chord
    Step step{};   ///< the step that bound it
};

/// Says how well a bound chord matches one event.
///
/// A chord of the game's own table is that key and no other: held with one
/// more modifier it is another row of the table, or none, so it matches
/// exactly or not at all. Any other chord matches as `match` says.
///
/// @param bound the chord and the step that bound it
/// @param event the event
/// @param keyboard the map a shifted glyph is read from
/// @param platform which key Primary means
/// @return how well the event matches
[[nodiscard]] Match match_bound(
    const BoundChord& bound, const InputEvent& event, const KeyboardMap& keyboard, Platform platform
);

/// One action that exists for this resolution, with the chords it kept.
///
/// `entry` is null for a made `gui.` or category action. Its contexts and
/// its kind come from its family.
struct Bound {
    std::string id{};                               ///< the action id
    const oa::data::input_actions::Action* entry{}; ///< the registry row, or null
    uint32_t contexts{};                            ///< context bits, after a hack's change
    uint32_t when{};                                ///< condition bits, after a hack's change
    bool hack{};                      ///< exists, or was changed, because a hack is on
    bool fixed{};                     ///< the game reads these keys itself (`ActionUse::fixed`)
    std::vector<BoundChord> chords{}; ///< the chords it kept, at most four
};

/// Why a chord did not stay bound.
enum class LostReason {
    later_step,      ///< a later step took the chord
    earlier_in_file, ///< the same file bound the chord earlier
    moved_by_layout, ///< the layout, or the base it kept, already had the chord
    fixed,           ///< the chord is a fixed action's key, in a layer it meets
    too_many,        ///< a fifth chord or later
    number_swap,     ///< the number-key swap flipped Alt onto this chord
};

/// A chord that resolution dropped.
///
/// `step` is the step that had bound the chord, or the step that offered it
/// when it never stayed. `line` and `column` are the binding's, or 0.
struct Lost {
    std::string action{}; ///< the action that lost the chord
    Chord chord{};        ///< the chord
    Step step{};          ///< the step the chord came from
    LostReason reason{};  ///< why it lost
    std::string winner{}; ///< the action that kept the chord, or empty
    uint32_t line{};      ///< the line of the binding that lost, or 0
    uint32_t column{};    ///< the column of the binding that lost, or 0
};

/// A chord the game's own key table keeps for itself: no action of this
/// resolution has it, and the game runs its own row when the key is pressed.
///
/// Either the table's row names no action that exists, or the action it
/// names already kept four chords. The chosen layout, or the player's own
/// changes, takes it by binding the same key in a layer the chord's contexts
/// meet, and it is then not listed. A mod's letter, a swapped number key and a
/// fixed key leave it listed: the action bound to the key answers first.
struct ReservedChord {
    Chord chord{};      ///< the chord
    std::string name{}; ///< the row as the table names it, or the action a fifth chord was for
    /// The action whose fifth chord or later this is. Empty for a row that
    /// names no action.
    std::string action{};
    uint32_t contexts{}; ///< the context bits the chord is the game's in
};

/// The bindings in use, the names kept unknown, and the chords that lost.
struct Resolved {
    std::vector<Bound> actions{}; ///< every action that exists, registry order then made ones
    std::vector<LayoutBinding>
        unknown{};            ///< names neither the registry nor a family makes, chords kept
    std::vector<Lost> lost{}; ///< chords that did not stay
    /// The chords the game's own table keeps for itself, in the table's order,
    /// then each action's chords past the fourth.
    std::vector<ReservedChord> reserved{};
    /// Actions that need a hold when Hold to confirm is on. Unset means every
    /// confirmable action. Set, even when empty, means only these ids. The
    /// layout's helpers supply it; resolution itself does not.
    std::optional<std::vector<std::string>> hold_to_confirm{};
};

/// Resolves the bindings in use.
///
/// The order is the base, the game's own table, the chosen layout, the mod's
/// letters, the player's own changes, the number-key swap, then fixed keys
/// and the four-chord limit.
///
/// The game's table is a layout under the player's. An action it names keeps
/// the table's chords in place of the registry's. Each chord of the table,
/// bound to an action or reserved, is taken from every base chord that is the
/// same key in a layer the table's key meets; a reserved chord lies in
/// `match`. The table's keys are compared as the platform presses them, so
/// Ctrl and Primary are one modifier on a PC. An earlier row of the table
/// keeps a key a later row repeats. The chosen layout and the player's own
/// changes take a key from the table's action, and from the reserved chords,
/// as they take one from each other. A chord of the table past an action's
/// fourth is reserved for that action and not lost. With no table, or an
/// empty one, nothing of this applies.
///
/// The swap exchanges `group.select-n` with `build.page-n` and flips Alt on
/// `group.add-n`, dropping any chord that flip lands on. The result does not
/// depend on the order of `hacks_on`. Nothing is written back into a layout.
///
/// @param input the base, the game's table, the layouts, the mod, the hacks
///        and the scheme
/// @return the actions, the unknown names, the chords that lost and the
///         chords the game's table keeps
[[nodiscard]] Resolved resolve(const ResolveInput& input);

/// The GUI files on screen, which the `gui.` actions' contexts follow.
///
/// Each stem is folded as a gui id's piece (`armbuild1` for ARMBUILD1.GUI).
struct ShownGuis {
    std::string_view panel{};             ///< the match's side panel on screen, or empty
    std::span<const std::string> menus{}; ///< the menu files on screen
};

/// The bindings the dispatcher searches: what `resolve` returned, for the GUI
/// files on screen and pointer keys.
///
/// The side panel's `gui.` actions answer in play and on panels, and every
/// unit info file's on the unit info panel only. A gathered file's letters
/// answer in the menus only while that file is on screen, so a letter presses
/// the button the player sees. Then `pointer_keys_bindings` sets aside the
/// chords pointer keys take. Nothing else is read, so a new page or new menus
/// can start again from one kept resolution and get what resolving anew gives.
///
/// @param resolved what `resolve` returned, which is left unchanged
/// @param shown the files on screen
/// @param pointer_keys true while pointer keys are on
/// @return the bindings in use
[[nodiscard]] Resolved
bindings_for_screen(const Resolved& resolved, const ShownGuis& shown, bool pointer_keys);

/// Reports whether two context masks can be active together.
///
/// `global` meets every context. An overlay meets only itself. `play` and
/// `watch` do not meet; each meets `match`. `menus` and `oa-screens` meet
/// only themselves.
///
/// @param contexts_a one action's context bits
/// @param contexts_b the other action's context bits
/// @return true when some context of each shares a layer
[[nodiscard]] bool layers_meet(uint32_t contexts_a, uint32_t contexts_b);

/// Reports whether two condition masks can hold at once.
///
/// @param when_a one action's condition bits
/// @param when_b the other action's condition bits
/// @return false when the masks split an exclusive pair
[[nodiscard]] bool conditions_meet(uint32_t when_a, uint32_t when_b);

/// Reports whether two chords are one key.
///
/// Equal chords are one key. A letter and a place are one key when the map
/// says that place's events carry the letter, which is the key the letter
/// matches. With no map, only equal chords match.
///
/// @param first one chord
/// @param second the other chord
/// @param keyboard the map, or null
/// @return true when a player would call them the same key
[[nodiscard]] bool same_key(const Chord& first, const Chord& second, const KeyboardMap* keyboard);

/// Returns a chord as a platform presses it.
///
/// Primary becomes Ctrl, or Meta where Primary is the command key, as
/// matching reads it. A chord that names no Primary is returned unchanged.
///
/// @param chord the chord
/// @param platform which key Primary means
/// @return the chord, naming no Primary
[[nodiscard]] Chord pressed_chord(const Chord& chord, Platform platform);

/// Reports whether two chords are one key as a platform presses them.
///
/// As `same_key`, with each chord read as `pressed_chord` reads it: Primary+5
/// and Ctrl+5 are one key where Primary is Ctrl, and Primary+5 and Meta+5
/// where it is the command key.
///
/// @param first one chord
/// @param second the other chord
/// @param keyboard the map, or null
/// @param platform which key Primary means
/// @return true when a player on that platform presses them as one key
[[nodiscard]] bool same_key_on(
    const Chord& first, const Chord& second, const KeyboardMap* keyboard, Platform platform
);

/// Two actions whose chords clash.
struct Clash {
    std::string a{}; ///< one action
    std::string b{}; ///< the other action
    Chord chord{};   ///< the shared key, as the first action binds it
};

/// Why the editor lists a pair as a shadow instead of a clash.
///
/// A hack's precedence and an overlay are the two the editor names. A third,
/// `while_conditions`, is a binding whose conditions include another's and
/// more: it takes the key while they hold, and it is not a clash either.
enum class ShadowKind {
    taken_by_hack,    ///< a hack that is on takes the chord; the other chord stays
    while_overlay,    ///< an overlay is open over the match
    while_conditions, ///< one binding's conditions include the other's and more
};

/// A pair the editor lists as a shadow.
struct Shadow {
    std::string winner{};   ///< the action that takes the key
    std::string shadowed{}; ///< the action that waits
    Chord chord{};          ///< the shared key, as the winner binds it
    ShadowKind kind{};      ///< why it is a shadow
};

/// Lists the clashes in a resolved layout.
///
/// A hack's precedence and an overlay's shadow are not clashes, and neither
/// is a binding whose conditions include another's. Chords are compared as
/// the input's platform presses them (`same_key_on`), so Primary+5 clashes
/// with Ctrl+5 where Primary is Ctrl. Resolution keeps both chords.
///
/// @param resolved the bindings
/// @param input the scheme, the hacks, the keyboard and the platform the
///        resolution used
/// @return each clashing pair, in action order
[[nodiscard]] std::vector<Clash> find_clashes(const Resolved& resolved, const ResolveInput& input);

/// Lists what binding one more chord on an action would clash with.
///
/// The chords are compared as the input's platform presses them.
///
/// @param resolved the bindings
/// @param input the scheme, the hacks, the keyboard and the platform
/// @param action the action the chord would be bound to
/// @param chord the chord
/// @return the clashes, and not the shadows
[[nodiscard]] std::vector<Clash> clashes_with(
    const Resolved& resolved, const ResolveInput& input, std::string_view action, const Chord& chord
);

/// Lists each shadowed pair, for the editor.
///
/// The chords are compared as the input's platform presses them.
///
/// @param resolved the bindings
/// @param input the scheme, the hacks, the keyboard and the platform the
///        resolution used
/// @return each pair a hack, an overlay or a stricter condition takes
[[nodiscard]] std::vector<Shadow> shadows(const Resolved& resolved, const ResolveInput& input);

} // namespace oa::ui::key_bindings
