// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A game's own key table under the player's layout: the order of the steps,
// the keys the table takes from the registry's defaults, the keys it keeps
// for the game, the four-chord limit, a layout that starts from no base, and
// a key of the table matched as that key alone. With an empty table every
// resolution is what it is with none.
#include "oa/test/check.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/key_bindings/key_codes.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "resolving.hpp"

#include "oa/data/input_actions/actions.hpp"

#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace keys = oa::ui::key_bindings;
namespace acts = oa::data::input_actions;

using keys::Bound;
using keys::Chord;
using keys::Lost;
using keys::LostReason;
using keys::ReservedChord;
using keys::Resolved;
using keys::Step;
using resolving::binding;
using resolving::context_bit;
using resolving::find_bound;
using resolving::fresh;

/// Reports whether the action's chords are exactly these texts, in order.
///
/// @param resolved the result
/// @param id the action id
/// @param texts the texts
/// @return true when they match
bool chords_are(
    const Resolved& resolved, std::string_view id, std::initializer_list<std::string_view> texts
) {
    const Bound* bound = find_bound(resolved, id);
    const bool same = resolving::chords_are(bound, texts);
    if (!same) {
        std::fprintf(stderr, "%.*s has", static_cast<int>(id.size()), id.data());
        if (bound != nullptr) {
            for (const keys::BoundChord& held : bound->chords)
                std::fprintf(stderr, " %s", keys::chord_text(held.chord).c_str());
        }
        std::fprintf(stderr, "\n");
    }
    return same;
}

/// Reports whether every chord of the action came from one step.
///
/// @param resolved the result
/// @param id the action id
/// @param step the step
/// @return true when the action has a chord and each is that step's
bool bound_by(const Resolved& resolved, std::string_view id, Step step) {
    const Bound* bound = find_bound(resolved, id);
    if (bound == nullptr || bound->chords.empty())
        return false;
    for (const keys::BoundChord& held : bound->chords) {
        if (held.step != step)
            return false;
    }
    return true;
}

/// Reports whether a lost chord has this reason and winner.
///
/// @param resolved the result
/// @param action the action, or the table's row, that lost
/// @param text the chord
/// @param reason why
/// @param winner what kept the key
/// @return true when such a loss is listed
bool lost_to(
    const Resolved& resolved,
    std::string_view action,
    std::string_view text,
    LostReason reason,
    std::string_view winner
) {
    for (const Lost& lost : resolved.lost) {
        if (lost.action == action && lost.reason == reason && lost.winner == winner &&
            keys::chord_text(lost.chord) == text)
            return true;
    }
    return false;
}

/// Finds a chord the table keeps for the game.
///
/// @param resolved the result
/// @param text the chord
/// @return the reserved chord, or null
const ReservedChord* find_reserved(const Resolved& resolved, std::string_view text) {
    for (const ReservedChord& reserved : resolved.reserved) {
        if (keys::chord_text(reserved.chord) == text)
            return &reserved;
    }
    return nullptr;
}

/// The registry's defaults, then the game's table, the chosen layout, the
/// mod's letters and the player's own changes: each alone over the ones
/// before it gives order.move its key.
void steps_apply_in_order() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::ResolveInput input = fresh(us);
    const Resolved defaults = keys::resolve(input);
    OA_CHECK(chords_are(defaults, "order.move", {"M"}));
    OA_CHECK(bound_by(defaults, "order.move", Step::base));

    keys::Layout table;
    table.bindings.push_back(binding("order.move", {"G"}));
    input.game = &table;
    const Resolved with_table = keys::resolve(input);
    OA_CHECK(chords_are(with_table, "order.move", {"G"}));
    OA_CHECK(bound_by(with_table, "order.move", Step::game));

    keys::ModData mod;
    keys::GuiKey move;
    move.action = "gui.ridge.move";
    move.gadget = "ARMMOVE";
    move.letter = U'J';
    mod.keys.push_back(move);
    input.mod = &mod;
    const Resolved with_mod = keys::resolve(input);
    OA_CHECK(chords_are(with_mod, "order.move", {"J"}));
    OA_CHECK(bound_by(with_mod, "order.move", Step::mod));

    // The layout names the action, so the mod's letter does not move it, and
    // the table's key for it is gone.
    keys::Layout layout;
    layout.bindings.push_back(binding("order.move", {"K"}));
    input.chosen = &layout;
    const Resolved with_layout = keys::resolve(input);
    OA_CHECK(chords_are(with_layout, "order.move", {"K"}));
    OA_CHECK(bound_by(with_layout, "order.move", Step::layout));

    keys::Layout own;
    own.bindings.push_back(binding("order.move", {"H"}));
    input.own = &own;
    const Resolved with_own = keys::resolve(input);
    OA_CHECK(chords_are(with_own, "order.move", {"H"}));
    OA_CHECK(bound_by(with_own, "order.move", Step::own));

    // The table alone under the layout: the layout's key, not the table's.
    input.mod = nullptr;
    input.own = nullptr;
    const Resolved layout_over_table = keys::resolve(input);
    OA_CHECK(chords_are(layout_over_table, "order.move", {"K"}));
}

/// A key of the table leaves every registry default that binds it, whether
/// the table gives the key to an action or keeps it for the game. A default
/// in a layer the table's key does not meet stays.
void table_takes_its_keys_from_the_defaults() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::ResolveInput input = fresh(us);
    const Resolved defaults = keys::resolve(input);
    OA_CHECK(chords_are(defaults, "build.page-1", {"@Digit1", "Numpad1"}));
    OA_CHECK(chords_are(defaults, "select.factories", {"Ctrl+F"}));
    OA_CHECK(chords_are(defaults, "game.speed-up", {"=", "+", "NumpadAdd"}));
    OA_CHECK(chords_are(defaults, "pointer.hold-left", {"NumpadAdd"}));
    OA_CHECK(chords_are(defaults, "ui.screen-yes", {"Y"}));
    OA_CHECK(defaults.reserved.empty());

    keys::Layout table;
    table.bindings.push_back(binding("group.select-1", {"@Digit1"}));
    table.bindings.push_back(binding("SaveGame", {"Ctrl+F"}));
    table.bindings.push_back(binding("order.stop", {"NumpadAdd"}));
    table.bindings.push_back(binding("Briefing", {"Y"}));
    input.game = &table;
    const Resolved resolved = keys::resolve(input);

    // Mapped: the squad key is the table's, and the build page gives it up.
    OA_CHECK(chords_are(resolved, "group.select-1", {"@Digit1"}));
    OA_CHECK(chords_are(resolved, "build.page-1", {"Numpad1"}));
    OA_CHECK(
        lost_to(resolved, "build.page-1", "@Digit1", LostReason::later_step, "group.select-1")
    );

    // Reserved: no action has Ctrl+F, and the table's row keeps it.
    OA_CHECK(chords_are(resolved, "select.factories", {}));
    OA_CHECK(lost_to(resolved, "select.factories", "Ctrl+F", LostReason::later_step, "SaveGame"));
    const ReservedChord* save = find_reserved(resolved, "Ctrl+F");
    OA_CHECK(save != nullptr);
    OA_CHECK(save != nullptr && save->name == "SaveGame");
    OA_CHECK(save != nullptr && save->action.empty());
    OA_CHECK(save != nullptr && save->contexts == context_bit("match"));
    for (const Bound& bound : resolved.actions) {
        for (const keys::BoundChord& held : bound.chords)
            OA_CHECK(keys::chord_text(held.chord) != "Ctrl+F");
    }

    // Every default: both actions that had NumpadAdd give it up.
    OA_CHECK(chords_are(resolved, "order.stop", {"NumpadAdd"}));
    OA_CHECK(chords_are(resolved, "game.speed-up", {"=", "+"}));
    OA_CHECK(chords_are(resolved, "pointer.hold-left", {}));

    // Y on OA's own screens is in a layer the match's table does not meet.
    OA_CHECK(find_reserved(resolved, "Y") != nullptr);
    OA_CHECK(chords_are(resolved, "ui.screen-yes", {"Y"}));
    OA_CHECK(resolved.reserved.size() == 2);
}

/// The chosen layout and the player's own changes take a key from the
/// table's action and from the keys the table keeps, chord by chord. What
/// they leave alone is still the table's.
void later_steps_take_a_key_from_the_table() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout table;
    table.bindings.push_back(binding("order.move", {"G"}));
    table.bindings.push_back(binding("order.stop", {"H"}));
    table.bindings.push_back(binding("SaveGame", {"Ctrl+F"}));
    table.bindings.push_back(binding("LoadGame", {"Ctrl+G"}));

    keys::Layout layout;
    layout.bindings.push_back(binding("order.patrol", {"G", "Ctrl+F"}));
    keys::ResolveInput input = fresh(us);
    input.game = &table;
    input.chosen = &layout;
    const Resolved chosen = keys::resolve(input);
    OA_CHECK(chords_are(chosen, "order.patrol", {"G", "Ctrl+F"}));
    OA_CHECK(chords_are(chosen, "order.move", {}));
    OA_CHECK(lost_to(chosen, "order.move", "G", LostReason::later_step, "order.patrol"));
    OA_CHECK(chords_are(chosen, "order.stop", {"H"}));
    OA_CHECK(bound_by(chosen, "order.stop", Step::game));
    OA_CHECK(find_reserved(chosen, "Ctrl+F") == nullptr);
    OA_CHECK(lost_to(chosen, "SaveGame", "Ctrl+F", LostReason::later_step, "order.patrol"));
    OA_CHECK(find_reserved(chosen, "Ctrl+G") != nullptr);

    keys::Layout own;
    own.bindings.push_back(binding("order.attack", {"H", "Ctrl+G"}));
    input.own = &own;
    const Resolved changed = keys::resolve(input);
    OA_CHECK(chords_are(changed, "order.attack", {"H", "Ctrl+G"}));
    OA_CHECK(chords_are(changed, "order.stop", {}));
    OA_CHECK(lost_to(changed, "order.stop", "H", LostReason::later_step, "order.attack"));
    OA_CHECK(changed.reserved.empty());
    OA_CHECK(lost_to(changed, "LoadGame", "Ctrl+G", LostReason::later_step, "order.attack"));
}

/// Primary is Ctrl on a PC and Cmd on a Mac. A Ctrl key of the table takes a
/// default, and gives way to a layout, written with Primary where Primary is
/// Ctrl; on a Mac they are two keys and each keeps its own.
void primary_is_the_key_the_platform_presses() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout table;
    table.bindings.push_back(binding("Briefing", {"Ctrl+/"}));
    table.bindings.push_back(binding("order.move", {"Ctrl+G"}));
    table.bindings.push_back(binding("SaveGame", {"Ctrl+S"}));
    keys::Layout layout;
    layout.bindings.push_back(binding("order.patrol", {"Primary+G", "Primary+S"}));

    keys::ResolveInput input = fresh(us);
    OA_CHECK(chords_are(keys::resolve(input), "ui.keys-overlay", {"Primary+/"}));
    input.game = &table;
    const Resolved on_pc = keys::resolve(input);
    OA_CHECK(chords_are(on_pc, "ui.keys-overlay", {}));
    OA_CHECK(find_reserved(on_pc, "Ctrl+/") != nullptr);
    input.chosen = &layout;
    const Resolved chosen_on_pc = keys::resolve(input);
    OA_CHECK(chords_are(chosen_on_pc, "order.patrol", {"Primary+G", "Primary+S"}));
    OA_CHECK(chords_are(chosen_on_pc, "order.move", {}));
    OA_CHECK(find_reserved(chosen_on_pc, "Ctrl+S") == nullptr);

    input.platform.primary_is_meta = true;
    const Resolved on_mac = keys::resolve(input);
    OA_CHECK(chords_are(on_mac, "ui.keys-overlay", {"Primary+/"}));
    OA_CHECK(chords_are(on_mac, "order.move", {"Ctrl+G"}));
    OA_CHECK(find_reserved(on_mac, "Ctrl+S") != nullptr);
}

/// Two rows of the table on one key: the earlier row keeps it. Two rows for
/// one action both give it their keys.
void table_rows_among_themselves() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout table;
    table.bindings.push_back(binding("order.move", {"G"}));
    table.bindings.push_back(binding("order.stop", {"G"}));
    table.bindings.push_back(binding("SaveGame", {"Ctrl+F"}));
    table.bindings.push_back(binding("order.patrol", {"Ctrl+F"}));
    table.bindings.push_back(binding("LoadGame", {"G"}));
    table.bindings.push_back(binding("order.move", {"Shift+G"}));
    keys::ResolveInput input = fresh(us);
    input.game = &table;
    const Resolved resolved = keys::resolve(input);
    OA_CHECK(chords_are(resolved, "order.move", {"G", "Shift+G"}));
    OA_CHECK(chords_are(resolved, "order.stop", {}));
    OA_CHECK(lost_to(resolved, "order.stop", "G", LostReason::earlier_in_file, "order.move"));
    OA_CHECK(chords_are(resolved, "order.patrol", {}));
    OA_CHECK(lost_to(resolved, "order.patrol", "Ctrl+F", LostReason::earlier_in_file, "SaveGame"));
    OA_CHECK(lost_to(resolved, "LoadGame", "G", LostReason::earlier_in_file, "order.move"));
    OA_CHECK(resolved.reserved.size() == 1);
}

/// A fifth key the table gives an action is kept for the game as that
/// action's, and is not lost. It goes with the first four when the player
/// moves the action. Escape's fixed job on the chat line is not the table's
/// to give.
void a_key_past_the_fourth_is_reserved() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout table;
    table.bindings.push_back(binding("game.health-bars", {"F5", "F6", "F7"}));
    table.bindings.push_back(binding("game.health-bars", {"F8", "F9", "F10"}));
    keys::ResolveInput input = fresh(us);
    input.game = &table;
    const Resolved resolved = keys::resolve(input);
    OA_CHECK(chords_are(resolved, "game.health-bars", {"F5", "F6", "F7", "F8"}));
    OA_CHECK(resolved.reserved.size() == 2);
    for (const std::string_view text : {"F9", "F10"}) {
        const ReservedChord* over = find_reserved(resolved, text);
        OA_CHECK(over != nullptr);
        OA_CHECK(over != nullptr && over->action == "game.health-bars");
        OA_CHECK(over != nullptr && over->name == "game.health-bars");
        OA_CHECK(over != nullptr && over->contexts == context_bit("match"));
    }
    for (const Lost& lost : resolved.lost)
        OA_CHECK(lost.reason != LostReason::too_many);

    // A layout's fifth chord is still one too many.
    keys::Layout layout;
    layout.bindings.push_back(binding("order.move", {"F1", "F2", "F3", "F4", "F11"}));
    input.chosen = &layout;
    const Resolved with_layout = keys::resolve(input);
    OA_CHECK(lost_to(with_layout, "order.move", "F11", LostReason::too_many, ""));
    OA_CHECK(find_reserved(with_layout, "F11") == nullptr);
    OA_CHECK(with_layout.reserved.size() == 2);

    // The player moves the action: none of the table's keys for it is left.
    keys::Layout own;
    own.bindings.push_back(binding("game.health-bars", {"Ctrl+H"}));
    input.chosen = nullptr;
    input.own = &own;
    const Resolved moved = keys::resolve(input);
    OA_CHECK(chords_are(moved, "game.health-bars", {"Ctrl+H"}));
    OA_CHECK(moved.reserved.empty());

    // game.clear-messages answers on the chat line too, where Escape is
    // fixed: the table's fifth key for it cannot be Escape.
    keys::Layout escape;
    escape.bindings.push_back(
        binding("game.clear-messages", {"F5", "F6", "F7", "F8", "Escape", "F9"})
    );
    keys::ResolveInput fixed = fresh(us);
    fixed.game = &escape;
    const Resolved kept = keys::resolve(fixed);
    OA_CHECK(chords_are(kept, "game.clear-messages", {"F5", "F6", "F7", "F8"}));
    OA_CHECK(find_reserved(kept, "Escape") == nullptr);
    OA_CHECK(find_reserved(kept, "F9") != nullptr);
    OA_CHECK(chords_are(kept, "chat.cancel", {"Escape"}));
}

/// A chosen layout that starts from no base drops the game's table with the
/// registry's defaults.
void no_base_drops_the_table() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout table;
    table.bindings.push_back(binding("order.move", {"G"}));
    table.bindings.push_back(binding("SaveGame", {"Ctrl+F"}));
    keys::Layout layout;
    layout.base = keys::Base::none;
    layout.bindings.push_back(binding("order.stop", {"Ctrl+F"}));

    keys::ResolveInput input = fresh(us);
    input.game = &table;
    input.chosen = &layout;
    const Resolved based = keys::resolve(input);
    OA_CHECK(chords_are(based, "order.move", {"G"}));

    input.base = layout.base;
    const Resolved bare = keys::resolve(input);
    OA_CHECK(chords_are(bare, "order.move", {}));
    OA_CHECK(chords_are(bare, "order.stop", {"Ctrl+F"}));
    OA_CHECK(bare.reserved.empty());
    for (const Lost& lost : bare.lost)
        OA_CHECK(lost.step != Step::game);
}

/// Reports whether two results are the same, field by field.
///
/// @param left one result
/// @param right the other
/// @return true when every action, chord, step, loss and name agrees
bool same_result(const Resolved& left, const Resolved& right) {
    if (left.actions.size() != right.actions.size() || left.lost.size() != right.lost.size() ||
        left.unknown.size() != right.unknown.size() ||
        left.reserved.size() != right.reserved.size())
        return false;
    for (std::size_t index = 0; index < left.actions.size(); ++index) {
        const Bound& a = left.actions[index];
        const Bound& b = right.actions[index];
        if (a.id != b.id || a.entry != b.entry || a.contexts != b.contexts || a.when != b.when ||
            a.hack != b.hack || a.chords.size() != b.chords.size())
            return false;
        for (std::size_t chord = 0; chord < a.chords.size(); ++chord) {
            if (!(a.chords[chord].chord == b.chords[chord].chord) ||
                a.chords[chord].step != b.chords[chord].step)
                return false;
        }
    }
    for (std::size_t index = 0; index < left.lost.size(); ++index) {
        const Lost& a = left.lost[index];
        const Lost& b = right.lost[index];
        if (a.action != b.action || !(a.chord == b.chord) || a.step != b.step ||
            a.reason != b.reason || a.winner != b.winner || a.line != b.line ||
            a.column != b.column)
            return false;
    }
    for (std::size_t index = 0; index < left.unknown.size(); ++index) {
        if (left.unknown[index].action != right.unknown[index].action)
            return false;
    }
    return true;
}

/// With an empty table a resolution is what it is with no table: the
/// defaults, each hack, both schemes, the number-key swap, a layout, a mod's
/// letters and the player's own changes.
void an_empty_table_changes_nothing() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    const keys::Layout empty;

    keys::Layout layout;
    layout.bindings.push_back(binding("order.move", {"F5", "F6", "F7", "F8", "F9"}));
    layout.bindings.push_back(binding("select.all", {"Ctrl+B"}));
    layout.bindings.push_back(binding("a.name.nobody.knows", {"F10"}));
    keys::Layout bare = layout;
    bare.base = keys::Base::none;
    keys::Layout own;
    own.bindings.push_back(binding("order.stop", {"M", "Ctrl+B"}));
    keys::ModData mod;
    keys::GuiKey attack;
    attack.action = "gui.ridge.attack";
    attack.gadget = "ARMATTACK";
    attack.letter = U'T';
    mod.keys.push_back(attack);
    mod.categories = "bk";
    mod.tags = {"COMMANDER"};

    std::vector<keys::ResolveInput> inputs;
    inputs.push_back(fresh(us));
    for (const std::string_view hack : acts::hack_ids()) {
        keys::ResolveInput one = fresh(us);
        one.hacks_on = {std::string(hack)};
        inputs.push_back(one);
    }
    keys::ResolveInput left_click = fresh(us);
    left_click.scheme = keys::PointerScheme::left_click;
    inputs.push_back(left_click);
    keys::ResolveInput swapped = fresh(us);
    swapped.number_keys_select_groups = true;
    inputs.push_back(swapped);
    keys::ResolveInput chosen = fresh(us);
    chosen.chosen = &layout;
    inputs.push_back(chosen);
    keys::ResolveInput none = fresh(us);
    none.base = keys::Base::none;
    none.chosen = &bare;
    inputs.push_back(none);
    keys::ResolveInput all = fresh(us);
    all.chosen = &layout;
    all.mod = &mod;
    all.own = &own;
    all.number_keys_select_groups = true;
    inputs.push_back(all);

    OA_CHECK(inputs.size() > 8);
    for (keys::ResolveInput& input : inputs) {
        input.game = nullptr;
        const Resolved without = keys::resolve(input);
        input.game = &empty;
        const Resolved with_empty = keys::resolve(input);
        OA_CHECK(same_result(without, with_empty));
        OA_CHECK(with_empty.reserved.empty());
        for (const Bound& bound : with_empty.actions) {
            for (const keys::BoundChord& held : bound.chords)
                OA_CHECK(held.step != Step::game);
        }
    }

    // The comparison can fail: a table with one row is another result.
    keys::Layout one_row;
    one_row.bindings.push_back(binding("order.move", {"G"}));
    keys::ResolveInput input = fresh(us);
    const Resolved without = keys::resolve(input);
    input.game = &one_row;
    OA_CHECK(!same_result(without, keys::resolve(input)));
}

/// A command only the table has is an action where the caller asks for it. It
/// holds the keys the table would otherwise keep for the game, loses them to
/// the same steps, and no layout can name it.
void a_command_of_the_table_is_an_action() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout table;
    table.bindings.push_back(binding("order.move", {"G"}));
    table.bindings.push_back(binding("SaveGame", {"Ctrl+S"}));
    table.bindings.push_back(binding("SaveGame", {"J"}));
    table.bindings.push_back(binding("LoadGame", {"P"}));
    keys::Layout own;
    own.bindings.push_back(binding("order.stop", {"J"}));
    own.bindings.push_back(binding("LoadGame", {"K"}));
    const std::vector<keys::GameCommand> commands{
        {"SaveGame", "Save"}, {"LoadGame", "Load"}, {"Briefing", "Briefing"}
    };

    keys::ResolveInput input = fresh(us);
    input.game = &table;
    const Resolved kept = keys::resolve(input);
    OA_CHECK(kept.reserved.size() == 3);
    OA_CHECK(find_bound(kept, "SaveGame") == nullptr);

    input.game_commands = &commands;
    const Resolved listed = keys::resolve(input);
    OA_CHECK(listed.reserved.empty());
    OA_CHECK(chords_are(listed, "SaveGame", {"Ctrl+S", "J"}));
    OA_CHECK(bound_by(listed, "SaveGame", Step::game));
    OA_CHECK(chords_are(listed, "Briefing", {}));
    OA_CHECK(find_bound(listed, "LoadGame")->contexts == context_bit("match"));
    // Every other action is as the table leaves it without the list.
    for (const Bound& bound : kept.actions) {
        const Bound* same = find_bound(listed, bound.id);
        OA_CHECK(same != nullptr && same->chords.size() == bound.chords.size());
        for (std::size_t at = 0; same != nullptr && at < bound.chords.size(); ++at)
            OA_CHECK(same->chords[at].chord == bound.chords[at].chord);
    }

    input.own = &own;
    const Resolved moved = keys::resolve(input);
    OA_CHECK(chords_are(moved, "SaveGame", {"Ctrl+S"}));
    OA_CHECK(lost_to(moved, "SaveGame", "J", LostReason::later_step, "order.stop"));
    OA_CHECK(chords_are(moved, "LoadGame", {"P"}));
    OA_CHECK(moved.unknown.size() == 1 && moved.unknown[0].action == "LoadGame");
}

/// A key event for a letter of the US keyboard.
///
/// @param letter the letter, in lower case
/// @param modifiers the physical modifiers
/// @return the key going down
keys::InputEvent letter_down(char letter, uint8_t modifiers) {
    const std::string code = std::string("Key") + static_cast<char>(letter - 'a' + 'A');
    const std::optional<uint16_t> place = keys::scancode_of(code);
    OA_CHECK(place.has_value());
    keys::InputEvent event;
    event.kind = keys::InputKind::key;
    event.down = true;
    event.scancode = place.value_or(0);
    event.key_code = static_cast<uint32_t>(letter);
    event.modifiers = modifiers;
    event.time_ms = 1;
    return event;
}

/// The actions one key press fires while a match is played.
///
/// @param resolved the bindings
/// @param map the keyboard
/// @param event the key
/// @param active the open contexts
/// @return the ids of the actions pressed
std::vector<std::string> pressed_by(
    const Resolved& resolved,
    const keys::KeyboardMap& map,
    const keys::InputEvent& event,
    uint32_t active
) {
    keys::Dispatcher dispatcher;
    dispatcher.set_bindings(Resolved{resolved});
    dispatcher.set_keyboard(map);
    keys::Contexts contexts;
    contexts.active = active;
    dispatcher.set_contexts(contexts);
    std::vector<std::string> ids;
    for (const keys::ActionEvent& fired : dispatcher.feed(event).events) {
        if (fired.phase == keys::Phase::pressed)
            ids.emplace_back(fired.action);
    }
    return ids;
}

/// A key of the table is that key alone. A default on the plain letter does
/// not take the table's Shift row, and the table's own plain letter does not
/// answer with Shift held. A chord of a layout still answers with a modifier
/// to spare, and so does a default the table does not touch.
void a_table_key_matches_exactly() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    const uint32_t playing = context_bit("global") | context_bit("match") | context_bit("play");
    const std::vector<std::string> nothing;

    keys::ResolveInput input = fresh(us);
    const Resolved defaults = keys::resolve(input);
    OA_CHECK(chords_are(defaults, "camera.next-unit", {"N"}));
    OA_CHECK(
        pressed_by(defaults, us, letter_down('n', keys::shift), playing) ==
        std::vector<std::string>{"camera.next-unit"}
    );

    // Shift+N is a row of the table with no action: nothing fires for it,
    // and plain N is still the default's.
    keys::Layout table;
    table.bindings.push_back(binding("UnitCommand Heal", {"Shift+N"}));
    table.bindings.push_back(binding("order.move", {"Z"}));
    input.game = &table;
    const Resolved with_table = keys::resolve(input);
    OA_CHECK(chords_are(with_table, "camera.next-unit", {"N"}));
    OA_CHECK(pressed_by(with_table, us, letter_down('n', keys::shift), playing) == nothing);
    OA_CHECK(
        pressed_by(with_table, us, letter_down('n', 0), playing) ==
        std::vector<std::string>{"camera.next-unit"}
    );
    // On a screen of OA's own the match's table has no say: Shift+Y is a
    // row of the table, and Y still answers a question there with Shift held.
    const uint32_t on_screen = context_bit("global") | context_bit("oa-screens");
    OA_CHECK(
        pressed_by(defaults, us, letter_down('y', keys::shift), on_screen) ==
        std::vector<std::string>{"ui.screen-yes"}
    );
    keys::Layout yes_row;
    yes_row.bindings.push_back(binding("Briefing", {"Shift+Y"}));
    keys::ResolveInput yes_input = fresh(us);
    yes_input.game = &yes_row;
    const Resolved with_yes = keys::resolve(yes_input);
    OA_CHECK(find_reserved(with_yes, "Shift+Y") != nullptr);
    OA_CHECK(
        pressed_by(with_yes, us, letter_down('y', keys::shift), on_screen) ==
        std::vector<std::string>{"ui.screen-yes"}
    );

    // Z is the table's key for order.move: Z moves, Shift+Z does not.
    OA_CHECK(
        pressed_by(with_table, us, letter_down('z', 0), playing) ==
        std::vector<std::string>{"order.move"}
    );
    OA_CHECK(pressed_by(with_table, us, letter_down('z', keys::shift), playing) == nothing);

    // The same key from a layout answers with Shift held, as every chord a
    // layout binds does.
    keys::Layout layout;
    layout.bindings.push_back(binding("order.move", {"Z"}));
    keys::ResolveInput chosen = fresh(us);
    chosen.chosen = &layout;
    const Resolved with_layout = keys::resolve(chosen);
    OA_CHECK(
        pressed_by(with_layout, us, letter_down('z', keys::shift), playing) ==
        std::vector<std::string>{"order.move"}
    );
}

/// A game that has no photo mode, opens its chat line by a set key, and has
/// mouse look in the left-click scheme only.
///
/// @param action the action
/// @param scheme the pointer scheme
/// @return what the game does with it
keys::ActionUse use_of(void*, std::string_view action, keys::PointerScheme scheme) {
    if (action.starts_with("photo.") ||
        (action == "pointer.mouse-look" && scheme != keys::PointerScheme::left_click))
        return keys::ActionUse::none;
    return action == "chat.open" ? keys::ActionUse::fixed : keys::ActionUse::bound;
}

/// An action the game does not have is in no resolution and takes no key, not
/// even from a layout that names it. One whose keys the game reads itself keeps
/// them under every layout.
void only_the_games_actions_are_resolved() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout own;
    own.bindings.push_back(binding("photo.capture", {"M"}));
    own.bindings.push_back(binding("chat.open", {"J"}));
    keys::ResolveInput input = fresh(us);
    input.own = &own;
    const Resolved every = keys::resolve(input);
    OA_CHECK(find_bound(every, "photo.capture") != nullptr);
    OA_CHECK(chords_are(every, "chat.open", {"J"}));

    input.action_use = use_of;
    const Resolved some = keys::resolve(input);
    for (const Bound& bound : some.actions)
        OA_CHECK(!bound.id.starts_with("photo.") && bound.fixed == (bound.id == "chat.open"));
    OA_CHECK(some.unknown.empty());
    OA_CHECK(chords_are(some, "order.move", {"M"}));
    OA_CHECK(chords_are(some, "chat.open", {"Enter"}));

    // An action of one pointer scheme comes and goes with it.
    OA_CHECK(find_bound(some, "pointer.mouse-look") == nullptr);
    input.scheme = keys::PointerScheme::left_click;
    OA_CHECK(find_bound(keys::resolve(input), "pointer.mouse-look") != nullptr);
    OA_CHECK(bound_by(some, "chat.open", Step::base));
}

} // namespace

int main() {
    steps_apply_in_order();
    only_the_games_actions_are_resolved();
    table_takes_its_keys_from_the_defaults();
    later_steps_take_a_key_from_the_table();
    primary_is_the_key_the_platform_presses();
    table_rows_among_themselves();
    a_key_past_the_fourth_is_reserved();
    no_base_drops_the_table();
    an_empty_table_changes_nothing();
    a_command_of_the_table_is_an_action();
    a_table_key_matches_exactly();
    return oa::test::check_exit_status();
}
