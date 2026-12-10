// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Resolution: oa-default clashes with nothing, on the US keyboard, AZERTY,
// QWERTZ and Dvorak, a layout and a mod and a player's own changes combine
// in order, and the pairs that share a key without clashing stay listed as
// shadows. Primary clashes with Ctrl or Cmd on the platforms that press them
// as one key.
#include "keyboards.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/key_bindings/tags.hpp"

#include "oa/data/input_actions/actions.hpp"

#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace keys = oa::ui::key_bindings;
namespace acts = oa::data::input_actions;

using keys::Bound;
using keys::Chord;
using keys::Clash;
using keys::Lost;
using keys::LostReason;
using keys::Resolved;
using keys::Shadow;
using keys::ShadowKind;

/// Parses a chord the test expects to accept.
///
/// @param text the chord text
/// @return the chord, or a default when it was refused
Chord must_parse(std::string_view text) {
    keys::ChordError error;
    const std::optional<Chord> chord = keys::parse_chord(text, error);
    if (!chord) {
        std::fprintf(
            stderr, "parse failed: \"%.*s\"\n", static_cast<int>(text.size()), text.data()
        );
    }
    OA_CHECK(chord.has_value());
    if (!chord)
        return {};
    return *chord;
}

/// One layout line.
///
/// @param action the action id
/// @param texts the chord texts
/// @param line the line in the file
/// @param column the column in the file
/// @return the binding
keys::LayoutBinding binding(
    std::string action,
    std::initializer_list<std::string_view> texts,
    uint32_t line,
    uint32_t column
) {
    keys::LayoutBinding out;
    out.action = std::move(action);
    out.line = line;
    out.column = column;
    for (const std::string_view text : texts)
        out.chords.push_back(must_parse(text));
    return out;
}

/// A resolution from the OA default on the US map.
///
/// @param map the keyboard, which the input keeps a pointer to
/// @return the input
keys::ResolveInput fresh(const keys::KeyboardMap& map) {
    keys::ResolveInput input;
    input.base = keys::Base::oa_default;
    input.keyboard = &map;
    return input;
}

/// Finds an action in a result.
///
/// @param resolved the result
/// @param id the action id
/// @return the action, or null
const Bound* find_bound(const Resolved& resolved, std::string_view id) {
    for (const Bound& bound : resolved.actions) {
        if (bound.id == id)
            return &bound;
    }
    return nullptr;
}

/// Reports whether the action's chords are exactly these texts, in order.
///
/// @param bound the action, or null
/// @param texts the texts
/// @return true when they match
bool chords_are(const Bound* bound, std::initializer_list<std::string_view> texts) {
    if (bound == nullptr || bound->chords.size() != texts.size())
        return false;
    std::size_t index = 0;
    for (const std::string_view text : texts) {
        if (keys::chord_text(bound->chords[index].chord) != text)
            return false;
        ++index;
    }
    return true;
}

/// Reports whether a lost chord has this reason and winner.
///
/// @param resolved the result
/// @param action the action that lost
/// @param reason why
/// @param winner the action that kept it
/// @return true when such a loss is listed
bool lost_to(
    const Resolved& resolved, std::string_view action, LostReason reason, std::string_view winner
) {
    for (const Lost& lost : resolved.lost) {
        if (lost.action == action && lost.reason == reason && lost.winner == winner)
            return true;
    }
    return false;
}

/// Reports whether the two actions clash.
///
/// @param clashes the list
/// @param first one id
/// @param second the other id
/// @return true when the pair is listed, in either order
bool clash_of(const std::vector<Clash>& clashes, std::string_view first, std::string_view second) {
    for (const Clash& clash : clashes) {
        const bool forward = clash.a == first && clash.b == second;
        const bool reverse = clash.a == second && clash.b == first;
        if (forward || reverse)
            return true;
    }
    return false;
}

/// Finds a shadow between two actions.
///
/// @param listed the shadows
/// @param winner the action that takes the key
/// @param shadowed the action that waits
/// @return the shadow, or null
const Shadow*
shadow_of(const std::vector<Shadow>& listed, std::string_view winner, std::string_view shadowed) {
    for (const Shadow& shadow : listed) {
        if (shadow.winner == winner && shadow.shadowed == shadowed)
            return &shadow;
    }
    return nullptr;
}

/// Prints the first clashes so a failure names the pair.
///
/// @param input the resolution that produced them
/// @param clashes the clashes
void print_clashes(const keys::ResolveInput& input, const std::vector<Clash>& clashes) {
    std::fprintf(
        stderr,
        "clashes %zu, scheme %u swap %d hacks",
        clashes.size(),
        static_cast<unsigned>(input.scheme),
        input.number_keys_select_groups ? 1 : 0
    );
    for (const std::string& hack : input.hacks_on)
        std::fprintf(stderr, " %s", hack.c_str());
    std::fprintf(stderr, "\n");
    const std::size_t shown = clashes.size() < 12 ? clashes.size() : 12;
    for (std::size_t index = 0; index < shown; ++index) {
        const std::string text = keys::chord_text(clashes[index].chord);
        std::fprintf(
            stderr,
            "  %s / %s %s\n",
            clashes[index].a.c_str(),
            clashes[index].b.c_str(),
            text.c_str()
        );
    }
}

/// Fails when the resolution clashes.
///
/// @param input the resolution
void expect_no_clash(const keys::ResolveInput& input) {
    const Resolved resolved = keys::resolve(input);
    const std::vector<Clash> clashes = keys::find_clashes(resolved, input);
    if (!clashes.empty())
        print_clashes(input, clashes);
    OA_CHECK(clashes.empty());
}

/// The bit of a context.
///
/// @param name the context id
/// @return the bit, or 0
uint32_t context_bit(std::string_view name) {
    const std::span<const acts::Context> table = acts::contexts();
    for (std::size_t index = 0; index < table.size(); ++index) {
        if (table[index].name == name)
            return uint32_t{1} << static_cast<uint32_t>(index);
    }
    return 0;
}

/// The bit of a condition.
///
/// @param name the condition id
/// @return the bit, or 0
uint32_t condition_bit(std::string_view name) {
    const std::span<const std::string_view> table = acts::conditions();
    for (std::size_t index = 0; index < table.size(); ++index) {
        if (table[index] == name)
            return uint32_t{1} << static_cast<uint32_t>(index);
    }
    return 0;
}

/// Reports whether the action's source names the hack.
///
/// @param action the registry row, or null
/// @param hack the hack id
/// @return true when the source lists it
bool source_has(const acts::Action* action, std::string_view hack) {
    if (action == nullptr)
        return false;
    for (const std::string_view source : action->source) {
        if (source == hack)
            return true;
    }
    return false;
}

/// Layers, conditions and same-key, the pieces the clash rule is made of.
void layers_conditions_and_same_key() {
    const uint32_t play = context_bit("play");
    const uint32_t watch = context_bit("watch");
    const uint32_t match = context_bit("match");
    const uint32_t chat = context_bit("chat");
    const uint32_t global = context_bit("global");
    const uint32_t menus = context_bit("menus");
    OA_CHECK(play != 0);
    OA_CHECK(watch != 0);
    OA_CHECK(!keys::layers_meet(play, watch));
    OA_CHECK(keys::layers_meet(play, match));
    OA_CHECK(keys::layers_meet(watch, match));
    OA_CHECK(!keys::layers_meet(chat, play));
    OA_CHECK(keys::layers_meet(chat, chat));
    OA_CHECK(keys::layers_meet(global, play));
    OA_CHECK(keys::layers_meet(global, chat));
    OA_CHECK(!keys::layers_meet(menus, play));
    OA_CHECK(!keys::layers_meet(0, play));

    const uint32_t single = condition_bit("single-player");
    const uint32_t multi = condition_bit("multiplayer");
    OA_CHECK(single != 0);
    OA_CHECK(multi != 0);
    OA_CHECK(!keys::conditions_meet(single, multi));
    OA_CHECK(keys::conditions_meet(0, single));
    OA_CHECK(keys::conditions_meet(single, single));

    const keys::KeyboardMap us = keys::KeyboardMap::us();
    const Chord letter = must_parse("Ctrl+B");
    const Chord place = must_parse("Ctrl+@KeyB");
    OA_CHECK(keys::same_key(letter, place, &us));
    OA_CHECK(!keys::same_key(letter, place, nullptr));
    OA_CHECK(keys::same_key(must_parse("="), must_parse("@Equal"), &us));
    OA_CHECK(!keys::same_key(must_parse("B"), must_parse("@KeyB"), nullptr));
    OA_CHECK(!keys::same_key(letter, must_parse("B"), &us));

    // A letter is the key whose events carry it. A PC's AZERTY 6 key prints
    // - and its events carry 6, so - is not that key and 6 is. A Mac's
    // AZERTY has = where a US keyboard has /, and - where it has =.
    const keys::KeyboardMap pc = keyboards::pc_azerty();
    OA_CHECK(!keys::same_key(must_parse("-"), must_parse("@Digit6"), &pc));
    OA_CHECK(keys::same_key(must_parse("6"), must_parse("@Digit6"), &pc));
    OA_CHECK(keys::same_key(must_parse("="), must_parse("@Equal"), &pc));
    const keys::KeyboardMap mac = keyboards::mac_azerty();
    OA_CHECK(keys::same_key(must_parse("="), must_parse("@Slash"), &mac));
    OA_CHECK(!keys::same_key(must_parse("="), must_parse("@Equal"), &mac));
    OA_CHECK(keys::same_key(must_parse("-"), must_parse("@Equal"), &mac));
    OA_CHECK(!keys::same_key(must_parse("-"), must_parse("@Minus"), &mac));
}

/// oa-default clashes with nothing on one platform and one keyboard, for
/// every hack combination.
///
/// @param platform which key Primary means
/// @param keyboard the keyboard
void oa_default_has_no_clash_on(keys::Platform platform, const keys::KeyboardMap& keyboard) {
    const keys::PointerScheme schemes[] = {
        keys::PointerScheme::right_click, keys::PointerScheme::left_click
    };
    const bool swaps[] = {false, true};

    keys::ResolveInput input = fresh(keyboard);
    input.platform = platform;
    for (const keys::PointerScheme scheme : schemes) {
        input.scheme = scheme;
        for (const bool swap : swaps) {
            input.number_keys_select_groups = swap;
            input.hacks_on.clear();
            expect_no_clash(input);
        }
    }

    for (const std::string_view id : acts::hack_ids()) {
        input.hacks_on = {std::string{id}};
        for (const keys::PointerScheme scheme : schemes) {
            input.scheme = scheme;
            for (const bool swap : swaps) {
                input.number_keys_select_groups = swap;
                expect_no_clash(input);
            }
        }
    }

    std::vector<std::string> all;
    for (const std::string_view id : acts::hack_ids())
        all.emplace_back(id);
    input.hacks_on = all;
    for (const keys::PointerScheme scheme : schemes) {
        input.scheme = scheme;
        for (const bool swap : swaps) {
            input.number_keys_select_groups = swap;
            expect_no_clash(input);
        }
    }
}

/// oa-default clashes with nothing, for every hack combination the registry
/// names, where Primary is Ctrl and where it is the command key, on the US
/// keyboard and on AZERTY, QWERTZ and Dvorak. The speed keys follow what a
/// key types, so a PC's AZERTY - stays apart from the 6 key's page.
void oa_default_has_no_clash() {
    struct Tried {
        const char* name;
        keys::KeyboardMap keyboard;
    };

    const Tried tried[] = {
        {"US", keys::KeyboardMap::us()},
        {"Mac AZERTY", keyboards::mac_azerty()},
        {"PC AZERTY", keyboards::pc_azerty()},
        {"QWERTZ", keyboards::qwertz()},
        {"Dvorak", keyboards::dvorak()},
    };
    for (const Tried& one : tried) {
        const int failed_before = oa::test::failed_checks();
        for (const bool primary_is_meta : {false, true}) {
            keys::Platform platform;
            platform.primary_is_meta = primary_is_meta;
            oa_default_has_no_clash_on(platform, one.keyboard);
        }
        if (oa::test::failed_checks() != failed_before)
            std::fprintf(stderr, "those clashes are on the %s keyboard\n", one.name);
    }
}

/// With no base, only a fixed action has a chord.
void base_none_binds_only_fixed() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::ResolveInput input = fresh(us);
    input.base = keys::Base::none;
    const Resolved resolved = keys::resolve(input);
    const Bound* cancel = find_bound(resolved, "chat.cancel");
    OA_CHECK(cancel != nullptr);
    OA_CHECK(chords_are(cancel, {"Escape"}));
    const Bound* attack = find_bound(resolved, "order.attack");
    OA_CHECK(attack != nullptr && attack->chords.empty());
    const Bound* settings = find_bound(resolved, "ui.settings");
    OA_CHECK(settings != nullptr && settings->chords.empty());
    for (const Bound& bound : resolved.actions) {
        if (bound.chords.empty())
            continue;
        OA_CHECK(bound.entry != nullptr && bound.entry->fixed);
    }
}

/// A chosen layout replaces, keeps what it omits, drops a repeated chord and keeps an unknown name.
void chosen_layout() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout layout;
    layout.id = "ridge";
    layout.bindings.push_back(binding("order.attack", {"F"}, 3, 1));
    layout.bindings.push_back(binding("select.all", {"F"}, 8, 5));
    layout.bindings.push_back(binding("order.fight", {"Q"}, 9, 2));
    keys::ResolveInput input = fresh(us);
    input.chosen = &layout;
    const Resolved resolved = keys::resolve(input);

    OA_CHECK(chords_are(find_bound(resolved, "order.attack"), {"F"}));
    OA_CHECK(chords_are(find_bound(resolved, "order.reclaim"), {"E"}));
    OA_CHECK(chords_are(find_bound(resolved, "select.all"), {}));
    OA_CHECK(lost_to(resolved, "select.all", LostReason::earlier_in_file, "order.attack"));
    bool line_kept = false;
    for (const Lost& lost : resolved.lost) {
        if (lost.action == "select.all" && lost.reason == LostReason::earlier_in_file &&
            lost.line == 8 && lost.column == 5) {
            line_kept = true;
        }
    }
    OA_CHECK(line_kept);
    OA_CHECK(resolved.unknown.size() == 1);
    OA_CHECK(resolved.unknown[0].action == "order.fight");
    OA_CHECK(resolved.unknown[0].chords.size() == 1);
    OA_CHECK(keys::chord_text(resolved.unknown[0].chords[0]) == "Q");
    OA_CHECK(find_bound(resolved, "order.fight") == nullptr);
}

/// A gadget word moves the registry action, unless the layout names it. A gui key that clashes is moved.
void mod_letters() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::ModData mod;
    keys::GuiKey attack;
    attack.action = "gui.ridge.attack";
    attack.gadget = "ARMATTACK";
    attack.letter = U'T';
    mod.keys.push_back(attack);

    keys::ResolveInput input = fresh(us);
    input.mod = &mod;
    const Resolved moved = keys::resolve(input);
    OA_CHECK(chords_are(find_bound(moved, "order.attack"), {"T"}));

    keys::Layout layout;
    layout.bindings.push_back(binding("order.attack", {"F"}, 1, 1));
    input.chosen = &layout;
    const Resolved named = keys::resolve(input);
    OA_CHECK(chords_are(find_bound(named, "order.attack"), {"F"}));

    keys::ModData build;
    keys::GuiKey tab;
    tab.action = "gui.ridge.build";
    tab.gadget = "CORBUILD";
    tab.letter = U'B';
    build.keys.push_back(tab);
    keys::ResolveInput build_input = fresh(us);
    build_input.mod = &build;
    const Resolved built = keys::resolve(build_input);
    const Bound* gui = find_bound(built, "gui.ridge.build");
    OA_CHECK(gui != nullptr);
    OA_CHECK(gui != nullptr && gui->chords.empty());
    OA_CHECK(chords_are(find_bound(built, "panel.build-tab"), {"B"}));
    OA_CHECK(lost_to(built, "gui.ridge.build", LostReason::moved_by_layout, "panel.build-tab"));
}

/// Own changes take a chord from the action that had it.
void own_changes_take_the_chord() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout player;
    player.bindings.push_back(binding("select.all", {"Ctrl+B"}, 4, 2));
    keys::ResolveInput input = fresh(us);
    input.own = &player;
    const Resolved resolved = keys::resolve(input);
    OA_CHECK(chords_are(find_bound(resolved, "select.all"), {"Ctrl+B"}));
    OA_CHECK(chords_are(find_bound(resolved, "select.builders"), {}));
    OA_CHECK(lost_to(resolved, "select.builders", LostReason::later_step, "select.all"));
}

/// A hack that replaces an action takes the chord the player gave the replaced id.
void replaces_follows_the_player() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout player;
    player.bindings.push_back(binding("select.builders", {"Ctrl+Q"}, 2, 1));

    keys::ResolveInput on = fresh(us);
    on.own = &player;
    on.hacks_on = {"ui.selection-shortcuts"};
    const Resolved replaced = keys::resolve(on);
    OA_CHECK(find_bound(replaced, "select.builders") == nullptr);
    OA_CHECK(chords_are(find_bound(replaced, "select.idle-builders"), {"Ctrl+Q"}));

    keys::ResolveInput off = fresh(us);
    off.own = &player;
    const Resolved plain = keys::resolve(off);
    OA_CHECK(chords_are(find_bound(plain, "select.builders"), {"Ctrl+Q"}));
    OA_CHECK(find_bound(plain, "select.idle-builders") == nullptr);
}

/// A hack's default replaces the base, and a hack can add a chord.
void hack_defaults() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::ResolveInput remaps = fresh(us);
    remaps.hacks_on = {"console.key-remaps"};
    const Resolved remapped = keys::resolve(remaps);
    OA_CHECK(chords_are(find_bound(remapped, "game.repeat-command"), {"Insert"}));

    keys::ResolveInput modes = fresh(us);
    modes.hacks_on = {"ui.display-modes"};
    const Resolved displayed = keys::resolve(modes);
    OA_CHECK(chords_are(find_bound(displayed, "game.screenshot"), {"Ctrl+F9", "PrintScreen"}));
}

/// The left-click scheme and the number-key swap.
void scheme_and_swap() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    // The minimap's jump and scroll are on the button that gives no orders,
    // together and without a clash: the command button there gives the order.
    keys::ResolveInput right = fresh(us);
    right.scheme = keys::PointerScheme::right_click;
    const Resolved right_resolved = keys::resolve(right);
    OA_CHECK(chords_are(find_bound(right_resolved, "pointer.minimap-jump"), {"MouseLeft"}));
    OA_CHECK(chords_are(find_bound(right_resolved, "pointer.minimap-scroll"), {"MouseLeft"}));
    OA_CHECK(chords_are(find_bound(right_resolved, "pointer.command"), {"MouseRight"}));
    const std::vector<Clash> right_clashes = keys::find_clashes(right_resolved, right);
    OA_CHECK(!clash_of(right_clashes, "pointer.minimap-jump", "pointer.minimap-scroll"));

    keys::ResolveInput left = fresh(us);
    left.scheme = keys::PointerScheme::left_click;
    const Resolved left_resolved = keys::resolve(left);
    OA_CHECK(chords_are(find_bound(left_resolved, "pointer.minimap-jump"), {"MouseRight"}));
    OA_CHECK(chords_are(find_bound(left_resolved, "pointer.minimap-scroll"), {"MouseRight"}));
    OA_CHECK(chords_are(find_bound(left_resolved, "pointer.select"), {"MouseLeft"}));
    OA_CHECK(chords_are(find_bound(left_resolved, "pointer.command"), {"MouseLeft"}));
    const std::vector<Clash> left_clashes = keys::find_clashes(left_resolved, left);
    OA_CHECK(!clash_of(left_clashes, "pointer.select", "pointer.command"));
    OA_CHECK(!clash_of(left_clashes, "pointer.minimap-jump", "pointer.minimap-scroll"));

    keys::ResolveInput swapped = fresh(us);
    swapped.number_keys_select_groups = true;
    const Resolved after = keys::resolve(swapped);
    const Bound* select = find_bound(after, "group.select-3");
    const Bound* page = find_bound(after, "build.page-3");
    OA_CHECK(chords_are(select, {"@Digit3", "Numpad3"}));
    OA_CHECK(
        chords_are(page, {"Alt+@Digit3", "Alt+Numpad3", "Alt+Shift+@Digit3", "Alt+Shift+Numpad3"})
    );
    OA_CHECK(select != nullptr && select->chords[0].step == keys::Step::base);
    OA_CHECK(page != nullptr && page->chords[0].step == keys::Step::base);

    keys::Layout layout;
    layout.bindings.push_back(binding("group.select-3", {"F5"}, 1, 1));
    const Chord before = layout.bindings[0].chords[0];
    swapped.chosen = &layout;
    const Resolved written = keys::resolve(swapped);
    OA_CHECK(layout.bindings[0].chords[0] == before);
    OA_CHECK(chords_are(find_bound(written, "build.page-3"), {"F5"}));
    OA_CHECK(chords_are(find_bound(written, "group.select-3"), {"@Digit3", "Numpad3"}));
}

/// The action one key down produces, or empty when it produces none.
///
/// @param resolved the bindings
/// @param map the keyboard
/// @param scancode the key's position
/// @param key_code the key code the event carries
/// @param modifiers the physical modifiers
/// @return the action id
std::string played(
    const Resolved& resolved,
    const keys::KeyboardMap& map,
    uint16_t scancode,
    uint32_t key_code,
    uint8_t modifiers
) {
    keys::Dispatcher dispatcher;
    dispatcher.set_bindings(keys::Resolved{resolved});
    dispatcher.set_keyboard(map);
    keys::Contexts contexts;
    const std::span<const acts::Context> table = acts::contexts();
    for (std::size_t index = 0; index < table.size() && index < 32; ++index) {
        if (table[index].name == "global" || table[index].name == "match" ||
            table[index].name == "play") {
            contexts.active |= uint32_t{1} << static_cast<uint32_t>(index);
        }
    }
    dispatcher.set_contexts(contexts);
    keys::InputEvent event;
    event.kind = keys::InputKind::key;
    event.down = true;
    event.scancode = scancode;
    event.key_code = key_code;
    event.modifiers = modifiers;
    const keys::Fed fed = dispatcher.feed(event);
    if (fed.events.size() != 1)
        return {};
    return std::string{fed.events[0].action};
}

/// With the swap on, Alt+Shift+1 is a page and Shift+1 adds the group.
///
/// oa-default clashes neither way: oa_default_has_no_clash covers that. The
/// keypad follows the digit row. The damage-bar chords on those digits yield.
void number_swap_moves_add_and_pages() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::ResolveInput swapped = fresh(us);
    swapped.number_keys_select_groups = true;
    const Resolved after = keys::resolve(swapped);
    OA_CHECK(chords_are(find_bound(after, "group.add-1"), {"Shift+@Digit1", "Shift+Numpad1"}));
    OA_CHECK(chords_are(
        find_bound(after, "build.page-1"),
        {"Alt+@Digit1", "Alt+Numpad1", "Alt+Shift+@Digit1", "Alt+Shift+Numpad1"}
    ));
    OA_CHECK(chords_are(find_bound(after, "group.select-1"), {"@Digit1", "Numpad1"}));
    OA_CHECK(lost_to(after, "game.health-bars-mode-1", LostReason::number_swap, "group.add-1"));
    OA_CHECK(lost_to(after, "game.health-bars-mode-2", LostReason::number_swap, "group.add-3"));
    OA_CHECK(lost_to(after, "game.health-bars-mode-3", LostReason::number_swap, "group.add-8"));
    OA_CHECK(chords_are(find_bound(after, "game.health-bars-mode-1"), {}));
    OA_CHECK(chords_are(find_bound(after, "game.health-bars-mode-4"), {"Shift+@Backquote"}));

    keys::ResolveInput plain = fresh(us);
    const Resolved before = keys::resolve(plain);
    OA_CHECK(
        chords_are(find_bound(before, "group.add-1"), {"Alt+Shift+@Digit1", "Alt+Shift+Numpad1"})
    );
    OA_CHECK(chords_are(find_bound(before, "build.page-1"), {"@Digit1", "Numpad1"}));
    OA_CHECK(chords_are(find_bound(before, "game.health-bars-mode-1"), {"Shift+@Digit1"}));

    const std::optional<uint16_t> digit = keys::scancode_of("Digit1");
    OA_CHECK(digit.has_value());
    const keys::NamedKeySpec* pad = nullptr;
    for (const keys::NamedKeySpec& key : keys::named_keys()) {
        if (key.name == "Numpad1")
            pad = &key;
    }
    OA_CHECK(pad != nullptr);
    const uint8_t alt_shift = static_cast<uint8_t>(keys::alt | keys::shift);
    const uint8_t shift_only = static_cast<uint8_t>(keys::shift);
    const uint16_t digit_place = digit.value_or(0);
    const uint16_t pad_place = pad != nullptr ? pad->scancode : 0;
    const uint32_t pad_code = pad != nullptr ? pad->key_code : 0;
    OA_CHECK(played(after, us, digit_place, 0, alt_shift) == "build.page-1");
    OA_CHECK(played(after, us, digit_place, 0, shift_only) == "group.add-1");
    OA_CHECK(played(after, us, pad_place, pad_code, alt_shift) == "build.page-1");
    OA_CHECK(played(after, us, pad_place, pad_code, shift_only) == "group.add-1");
}

/// Each kit key but backspace and delete_forward is one ui.screen action.
/// The chords are the ones layer_key maps, and paste is the one layer_paste
/// accepts: Primary+V, and Ctrl+V where that chord is not the same press.
void screen_keys_follow_layer_key() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    const Resolved resolved = keys::resolve(fresh(us));
    // layer_key: Enter, Escape, Up, Down, Left, Right, Space, Tab, Shift+Tab,
    // PageUp, PageDown, Home, End, Y, N and F1. Not Backspace or Delete.
    const std::pair<const char*, const char*> rows[] = {
        {"ui.screen-accept", "Enter"},
        {"ui.screen-cancel", "Escape"},
        {"ui.screen-up", "Up"},
        {"ui.screen-down", "Down"},
        {"ui.screen-left", "Left"},
        {"ui.screen-right", "Right"},
        {"ui.screen-press", "Space"},
        {"ui.screen-focus-next", "Tab"},
        {"ui.screen-focus-previous", "Shift+Tab"},
        {"ui.screen-page-up", "PageUp"},
        {"ui.screen-page-down", "PageDown"},
        {"ui.screen-home", "Home"},
        {"ui.screen-end", "End"},
        {"ui.screen-yes", "Y"},
        {"ui.screen-no", "N"},
        {"ui.screen-info", "F1"},
    };
    for (const auto& row : rows)
        OA_CHECK(chords_are(find_bound(resolved, row.first), {row.second}));
    // layer_paste accepts Primary+V and Ctrl+V.
    OA_CHECK(chords_are(find_bound(resolved, "ui.screen-paste"), {"Primary+V", "Ctrl+V"}));
    OA_CHECK(chords_are(find_bound(resolved, "ui.screen-find"), {"Primary+F", "/"}));
    OA_CHECK(chords_are(find_bound(resolved, "ui.screen-refresh"), {"F5"}));
    OA_CHECK(chords_are(find_bound(resolved, "ui.screen-next-tab"), {"Ctrl+Tab"}));
    OA_CHECK(chords_are(find_bound(resolved, "ui.screen-previous-tab"), {"Ctrl+Shift+Tab"}));
    const Bound* cancel = find_bound(resolved, "ui.screen-cancel");
    OA_CHECK(cancel != nullptr && cancel->entry != nullptr && cancel->entry->fixed);
    const Bound* menu_cancel = find_bound(resolved, "ui.menu-cancel");
    OA_CHECK(menu_cancel != nullptr && menu_cancel->entry != nullptr && !menu_cancel->entry->fixed);
}

/// A layout can move a screen key, a menu key and Settings, and Escape stays
/// on ui.screen-cancel.
void moved_screen_menu_and_settings() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout layout;
    layout.bindings.push_back(binding("ui.screen-focus-next", {"F6"}, 1, 1));
    layout.bindings.push_back(binding("ui.menu-accept", {"Space"}, 2, 1));
    layout.bindings.push_back(binding("ui.settings", {"F9"}, 3, 1));
    keys::ResolveInput input = fresh(us);
    input.chosen = &layout;
    const Resolved resolved = keys::resolve(input);
    OA_CHECK(chords_are(find_bound(resolved, "ui.screen-focus-next"), {"F6"}));
    OA_CHECK(chords_are(find_bound(resolved, "ui.menu-accept"), {"Space"}));
    OA_CHECK(chords_are(find_bound(resolved, "ui.settings"), {"F9"}));

    keys::Layout cancel_only;
    cancel_only.bindings.push_back(binding("ui.screen-cancel", {"F10"}, 1, 1));
    keys::ResolveInput cancel_input = fresh(us);
    cancel_input.chosen = &cancel_only;
    const Resolved kept = keys::resolve(cancel_input);
    OA_CHECK(chords_are(find_bound(kept, "ui.screen-cancel"), {"Escape", "F10"}));

    keys::Layout stolen;
    stolen.bindings.push_back(binding("ui.screen-accept", {"Escape"}, 1, 1));
    keys::ResolveInput stolen_input = fresh(us);
    stolen_input.chosen = &stolen;
    const Resolved lost = keys::resolve(stolen_input);
    OA_CHECK(chords_are(find_bound(lost, "ui.screen-accept"), {}));
    OA_CHECK(lost_to(lost, "ui.screen-accept", LostReason::fixed, "ui.screen-cancel"));
    OA_CHECK(chords_are(find_bound(lost, "ui.screen-cancel"), {"Escape"}));
}

/// Escape stays on chat.cancel. Nothing else is held back.
void fixed_escape() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout layout;
    layout.bindings.push_back(binding("chat.cancel", {"F9"}, 1, 1));
    layout.bindings.push_back(binding("chat.send", {"Escape"}, 2, 4));
    keys::ResolveInput input = fresh(us);
    input.chosen = &layout;
    const Resolved resolved = keys::resolve(input);
    const Bound* cancel = find_bound(resolved, "chat.cancel");
    OA_CHECK(chords_are(cancel, {"Escape", "F9"}));
    OA_CHECK(cancel != nullptr && cancel->chords[0].step == keys::Step::base);
    OA_CHECK(cancel != nullptr && cancel->chords[1].step == keys::Step::layout);
    OA_CHECK(chords_are(find_bound(resolved, "chat.send"), {}));
    OA_CHECK(lost_to(resolved, "chat.send", LostReason::fixed, "chat.cancel"));

    keys::Layout settings_layout;
    settings_layout.bindings.push_back(binding("ui.settings", {"F9"}, 1, 1));
    keys::ResolveInput settings_input = fresh(us);
    settings_input.chosen = &settings_layout;
    const Resolved settings = keys::resolve(settings_input);
    OA_CHECK(chords_are(find_bound(settings, "ui.settings"), {"F9"}));
    OA_CHECK(chords_are(find_bound(settings, "chat.cancel"), {"Escape"}));

    keys::Layout back;
    back.bindings.push_back(binding("game.back", {"@KeyJ"}, 1, 1));
    back.bindings.push_back(binding("order.stop", {"Escape"}, 2, 1));
    keys::ResolveInput back_input = fresh(us);
    back_input.chosen = &back;
    const Resolved backed = keys::resolve(back_input);
    OA_CHECK(chords_are(find_bound(backed, "game.back"), {"@KeyJ"}));
    OA_CHECK(chords_are(find_bound(backed, "order.stop"), {"Escape"}));
    OA_CHECK(chords_are(find_bound(backed, "chat.cancel"), {"Escape"}));
    const std::vector<Clash> clashes = keys::find_clashes(backed, back_input);
    OA_CHECK(!clash_of(clashes, "order.stop", "chat.cancel"));
}

/// Pairs that share a key and are not clashes, including a category letter the registry already uses.
void shared_without_a_clash() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::ResolveInput input = fresh(us);
    const Resolved resolved = keys::resolve(input);
    const std::vector<Clash> clashes = keys::find_clashes(resolved, input);
    OA_CHECK(!clash_of(clashes, "order.queue-modifier", "select.add-modifier"));
    OA_CHECK(!clash_of(clashes, "order.queue-modifier", "build.queue-modifier"));
    OA_CHECK(!clash_of(clashes, "select.add-modifier", "build.queue-modifier"));
    OA_CHECK(!clash_of(clashes, "debug.refill", "game.speed-up"));
    OA_CHECK(!clash_of(clashes, "chat.send", "chat.open"));
    OA_CHECK(!clash_of(clashes, "select.next-primary", "game.team-menu"));
    OA_CHECK(!clash_of(clashes, "pointer.select", "build.add"));

    const std::vector<Shadow> listed = keys::shadows(resolved, input);
    const Shadow* refill = shadow_of(listed, "debug.refill", "game.speed-up");
    OA_CHECK(refill != nullptr);
    if (refill != nullptr)
        OA_CHECK(refill->kind == ShadowKind::while_conditions);
    const Shadow* chat = shadow_of(listed, "chat.send", "chat.open");
    OA_CHECK(chat != nullptr);
    if (chat != nullptr)
        OA_CHECK(chat->kind == ShadowKind::while_overlay);

    keys::ResolveInput mega = fresh(us);
    mega.hacks_on = {"ui.megamap"};
    const Resolved megamap = keys::resolve(mega);
    const std::vector<Clash> mega_clashes = keys::find_clashes(megamap, mega);
    OA_CHECK(!clash_of(mega_clashes, "megamap.toggle", "select.next-primary"));
    OA_CHECK(!clash_of(mega_clashes, "camera.zoom-in", "megamap.close-wheel"));
    OA_CHECK(chords_are(find_bound(megamap, "megamap.toggle"), {"Tab"}));
    OA_CHECK(chords_are(find_bound(megamap, "select.next-primary"), {"Tab"}));
    const std::vector<Shadow> mega_shadows = keys::shadows(megamap, mega);
    const Shadow* taken = shadow_of(mega_shadows, "megamap.toggle", "select.next-primary");
    OA_CHECK(taken != nullptr);
    if (taken != nullptr) {
        OA_CHECK(taken->kind == ShadowKind::taken_by_hack);
        const Bound* toggle = find_bound(megamap, taken->winner);
        OA_CHECK(toggle != nullptr && source_has(toggle->entry, "ui.megamap"));
    }
    // The toggle answers whatever Mouse wheel zoom is, so it holds no
    // condition. A toggle moved to the wheel down is a press, and the zoom
    // out it shares the turn with is aimed at the battlefield: no clash.
    const Bound* any_zoom = find_bound(megamap, "megamap.toggle");
    OA_CHECK(any_zoom != nullptr && any_zoom->when == 0);
    const Bound* opens = find_bound(megamap, "megamap.open-wheel");
    OA_CHECK(opens != nullptr && opens->when == condition_bit("no-wheel-zoom"));
    OA_CHECK(keys::clashes_with(megamap, mega, "megamap.toggle", must_parse("WheelDown")).empty());
    OA_CHECK(
        keys::clashes_with(megamap, mega, "megamap.toggle", must_parse("Shift+WheelUp")).empty()
    );

    keys::ModData mod;
    mod.categories = "VE";
    keys::ResolveInput letters = fresh(us);
    letters.mod = &mod;
    const Resolved categorised = keys::resolve(letters);
    OA_CHECK(find_bound(categorised, "select.category-v") == nullptr);
    OA_CHECK(chords_are(find_bound(categorised, "select.category-e"), {"Ctrl+E"}));
}

/// A play binding clashes with match and with global, and a letter clashes with its place.
void where_layers_meet() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout home;
    home.bindings.push_back(binding("order.move", {"Home"}, 1, 1));
    keys::ResolveInput home_input = fresh(us);
    home_input.chosen = &home;
    const Resolved home_resolved = keys::resolve(home_input);
    const std::vector<Clash> home_clashes = keys::find_clashes(home_resolved, home_input);
    OA_CHECK(clash_of(home_clashes, "order.move", "camera.centre"));
    const Chord home_chord = must_parse("Home");
    const std::vector<Clash> editor =
        keys::clashes_with(home_resolved, home_input, "order.patrol", home_chord);
    OA_CHECK(clash_of(editor, "order.patrol", "camera.centre"));

    keys::Layout full;
    full.bindings.push_back(binding("order.move", {"Alt+Enter"}, 1, 1));
    keys::ResolveInput full_input = fresh(us);
    full_input.chosen = &full;
    const Resolved full_resolved = keys::resolve(full_input);
    OA_CHECK(
        clash_of(keys::find_clashes(full_resolved, full_input), "order.move", "ui.full-screen")
    );

    keys::Layout place;
    place.bindings.push_back(binding("select.all", {"Ctrl+@KeyB"}, 1, 1));
    keys::ResolveInput place_input = fresh(us);
    place_input.chosen = &place;
    const Resolved place_resolved = keys::resolve(place_input);
    OA_CHECK(
        clash_of(keys::find_clashes(place_resolved, place_input), "select.all", "select.builders")
    );
    place_input.keyboard = nullptr;
    OA_CHECK(
        !clash_of(keys::find_clashes(place_resolved, place_input), "select.all", "select.builders")
    );

    keys::ResolveInput plain = fresh(us);
    const Resolved plain_resolved = keys::resolve(plain);
    OA_CHECK(!clash_of(keys::find_clashes(plain_resolved, plain), "pointer.select", "build.add"));
    OA_CHECK(chords_are(find_bound(plain_resolved, "pointer.select"), {"MouseLeft"}));
    OA_CHECK(chords_are(find_bound(plain_resolved, "build.add"), {"MouseLeft"}));
}

/// The same hacks in two orders resolve to the same chords.
void hacks_on_order_does_not_matter() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    std::vector<std::string> forward;
    for (const std::string_view id : acts::hack_ids())
        forward.emplace_back(id);
    std::vector<std::string> reverse = forward;
    for (std::size_t index = 0; index < reverse.size() / 2; ++index)
        std::swap(reverse[index], reverse[reverse.size() - 1 - index]);

    keys::ResolveInput first = fresh(us);
    first.hacks_on = forward;
    first.scheme = keys::PointerScheme::left_click;
    first.number_keys_select_groups = true;
    keys::ResolveInput second = first;
    second.hacks_on = std::move(reverse);
    const Resolved a = keys::resolve(first);
    const Resolved b = keys::resolve(second);
    OA_CHECK(a.actions.size() == b.actions.size());
    const std::size_t count =
        a.actions.size() < b.actions.size() ? a.actions.size() : b.actions.size();
    for (std::size_t index = 0; index < count; ++index) {
        OA_CHECK(a.actions[index].id == b.actions[index].id);
        OA_CHECK(a.actions[index].when == b.actions[index].when);
        OA_CHECK(a.actions[index].hack == b.actions[index].hack);
        OA_CHECK(a.actions[index].chords.size() == b.actions[index].chords.size());
        const std::size_t chords = a.actions[index].chords.size() < b.actions[index].chords.size()
                                       ? a.actions[index].chords.size()
                                       : b.actions[index].chords.size();
        for (std::size_t chord_index = 0; chord_index < chords; ++chord_index) {
            OA_CHECK(
                a.actions[index].chords[chord_index].chord ==
                b.actions[index].chords[chord_index].chord
            );
            OA_CHECK(
                a.actions[index].chords[chord_index].step ==
                b.actions[index].chords[chord_index].step
            );
        }
    }
}

/// A fifth chord is too many. The four before it stay.
void fifth_chord_is_too_many() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout layout;
    layout.bindings.push_back(binding("order.move", {"F5", "F6", "F7", "F8", "F9"}, 1, 1));
    keys::ResolveInput input = fresh(us);
    input.chosen = &layout;
    const Resolved resolved = keys::resolve(input);
    OA_CHECK(chords_are(find_bound(resolved, "order.move"), {"F5", "F6", "F7", "F8"}));
    bool dropped = false;
    for (const Lost& lost : resolved.lost) {
        if (lost.action == "order.move" && lost.reason == LostReason::too_many &&
            keys::chord_text(lost.chord) == "F9") {
            dropped = true;
        }
    }
    OA_CHECK(dropped);
}

/// Two buttons of one GUI file share a letter and clash. The same letter on
/// two files does not, unless one file is the order panel and the other is
/// the build menu on screen.
void gui_files_clash_only_when_shown_together() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::ModData mod;
    const auto add = [&](const char* action, char32_t letter) {
        keys::GuiKey key;
        key.action = action;
        key.letter = letter;
        mod.keys.push_back(std::move(key));
    };
    add("gui.ridge.defend", U'K');
    add("gui.ridge.blast", U'K');
    add("gui.other.ok", U'K');
    // A gadget without a name, as 3.1c's BRIEF.GUI has one, is still its file's.
    add("gui.brief.", U'K');
    keys::ResolveInput input = fresh(us);
    input.mod = &mod;
    Resolved resolved = keys::resolve(input);
    OA_CHECK(chords_are(find_bound(resolved, "gui.ridge.defend"), {"K"}));
    OA_CHECK(chords_are(find_bound(resolved, "gui.ridge.blast"), {"K"}));
    OA_CHECK(chords_are(find_bound(resolved, "gui.other.ok"), {"K"}));
    const std::vector<Clash> apart = keys::find_clashes(resolved, input);
    OA_CHECK(clash_of(apart, "gui.ridge.defend", "gui.ridge.blast"));
    OA_CHECK(!clash_of(apart, "gui.ridge.defend", "gui.other.ok"));
    OA_CHECK(!clash_of(apart, "gui.ridge.blast", "gui.other.ok"));
    OA_CHECK(!clash_of(apart, "gui.brief.", "gui.ridge.defend"));
    OA_CHECK(!clash_of(apart, "gui.brief.", "gui.other.ok"));

    const uint32_t play = context_bit("play");
    const uint32_t panel = context_bit("panel");
    OA_CHECK(play != 0 && panel != 0);
    for (Bound& bound : resolved.actions) {
        if (bound.id == "gui.ridge.defend")
            bound.contexts = play;
        if (bound.id == "gui.other.ok")
            bound.contexts = play | panel;
    }
    OA_CHECK(clash_of(keys::find_clashes(resolved, input), "gui.ridge.defend", "gui.other.ok"));

    // Two order files are both play, and neither is the menu on screen.
    for (Bound& bound : resolved.actions) {
        if (bound.id == "gui.ridge.defend" || bound.id == "gui.other.ok")
            bound.contexts = play;
    }
    OA_CHECK(!clash_of(keys::find_clashes(resolved, input), "gui.ridge.defend", "gui.other.ok"));
}

/// A Category word maps to one action, and a tag the data lacks stays unknown.
void tag_words_resolve() {
    OA_CHECK(keys::tag_action_id("KBOT") == "select.tag-kbot");
    OA_CHECK(keys::tag_action_id("LEVEL1") == "select.tag-level1");
    OA_CHECK(keys::tag_action_id("CTRL_W") == "select.category-w");
    OA_CHECK(keys::tag_action_id("CTRL_B") == "select.builders");
    OA_CHECK(keys::tag_action_id("CTRL_C") == "select.commander");
    OA_CHECK(keys::tag_action_id("CTRL_F") == "select.factories");
    OA_CHECK(keys::tag_action_id("CTRL_V") == "select.aircraft");
    OA_CHECK(keys::tag_action_id("CTRL_S") == "select.tag-ctrl-s");
    OA_CHECK(keys::tag_action_id("RIDGE_SCOUT") == "select.tag-ridge-scout");
    OA_CHECK(keys::tag_action_id("A.B").empty());
    OA_CHECK(keys::tag_action_id("_X").empty());

    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::ModData mod;
    mod.tags = {"KBOT", "CTRL_W", "CTRL_B"};
    keys::ResolveInput input = fresh(us);
    input.mod = &mod;
    const Resolved made = keys::resolve(input);
    const Bound* kbot = find_bound(made, "select.tag-kbot");
    OA_CHECK(kbot != nullptr && kbot->chords.empty());
    int tag_rows = 0;
    for (const Bound& bound : made.actions) {
        if (bound.id.starts_with("select.tag-"))
            ++tag_rows;
    }
    OA_CHECK(tag_rows == 1);
    OA_CHECK(find_bound(made, "select.category-w") == nullptr);
    OA_CHECK(find_bound(made, "select.builders") != nullptr);

    keys::Layout missing;
    missing.bindings.push_back(binding("select.tag-ridge-scout", {"Y"}, 1, 1));
    keys::ResolveInput missing_input = fresh(us);
    missing_input.chosen = &missing;
    const Resolved unknown = keys::resolve(missing_input);
    OA_CHECK(find_bound(unknown, "select.tag-ridge-scout") == nullptr);
    OA_CHECK(unknown.unknown.size() == 1);
    if (unknown.unknown.size() == 1) {
        OA_CHECK(unknown.unknown[0].action == "select.tag-ridge-scout");
        OA_CHECK(unknown.unknown[0].chords.size() == 1);
        if (unknown.unknown[0].chords.size() == 1)
            OA_CHECK(unknown.unknown[0].chords[0] == must_parse("Y"));
    }

    keys::ModData present;
    present.tags = {"RIDGE_SCOUT"};
    keys::ResolveInput present_input = fresh(us);
    present_input.mod = &present;
    present_input.chosen = &missing;
    const Resolved bound_scout = keys::resolve(present_input);
    OA_CHECK(chords_are(find_bound(bound_scout, "select.tag-ridge-scout"), {"Y"}));
    OA_CHECK(bound_scout.unknown.empty());
}

/// Both resource-row double-clicks stay bound. Precedence does not delete a chord.
void resource_rows_keep_both_chords() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::ResolveInput input = fresh(us);
    input.hacks_on = {"ui.resource-panel"};
    const Resolved resolved = keys::resolve(input);
    OA_CHECK(chords_are(find_bound(resolved, "watch.player-view"), {"MouseLeft:double"}));
    OA_CHECK(chords_are(find_bound(resolved, "watch.lock-view"), {"MouseLeft:double"}));
    OA_CHECK(
        !clash_of(keys::find_clashes(resolved, input), "watch.player-view", "watch.lock-view")
    );
}

/// A platform a layout is played on, and whether Primary is its command key.
struct NamedPlatform {
    const char* name{};     ///< the platform, for a failing line
    bool primary_is_meta{}; ///< Primary is the command key there
};

/// Windows, Linux and the Steam Deck read Primary as Ctrl, and a Mac as Cmd.
constexpr NamedPlatform kPlatforms[] = {
    {"Windows", false},
    {"Linux", false},
    {"Steam Deck", false},
    {"macOS", true},
};

/// Primary+5 against Ctrl+5 or Cmd+5, as the Left hand layout writes its keys
/// overlay and Settings beside its group keys: a clash wherever the platform
/// presses them as one key, and resolution keeping every chord everywhere.
void primary_clashes_as_pressed() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    keys::Layout left;
    left.bindings.push_back(binding("group.assign-5", {"Ctrl+@Digit5"}, 1, 1));
    left.bindings.push_back(binding("group.assign-6", {"Ctrl+@Digit6"}, 2, 1));
    left.bindings.push_back(binding("ui.keys-overlay", {"Primary+@Digit5"}, 3, 1));
    left.bindings.push_back(binding("ui.settings", {"Primary+@Digit6"}, 4, 1));
    keys::Layout command;
    command.bindings.push_back(binding("group.assign-5", {"Meta+@Digit5"}, 1, 1));
    command.bindings.push_back(binding("ui.keys-overlay", {"Primary+@Digit5"}, 2, 1));
    keys::Layout overlay;
    overlay.bindings.push_back(binding("chat.open", {"Ctrl+@KeyJ"}, 1, 1));
    overlay.bindings.push_back(binding("chat.send", {"Primary+@KeyJ"}, 2, 1));

    for (const NamedPlatform& named : kPlatforms) {
        const bool ctrl = !named.primary_is_meta;
        keys::ResolveInput input = fresh(us);
        input.platform.primary_is_meta = named.primary_is_meta;
        input.chosen = &left;
        const Resolved resolved = keys::resolve(input);
        OA_CHECK(chords_are(find_bound(resolved, "group.assign-5"), {"Ctrl+@Digit5"}));
        OA_CHECK(chords_are(find_bound(resolved, "group.assign-6"), {"Ctrl+@Digit6"}));
        OA_CHECK(chords_are(find_bound(resolved, "ui.keys-overlay"), {"Primary+@Digit5"}));
        OA_CHECK(chords_are(find_bound(resolved, "ui.settings"), {"Primary+@Digit6"}));
        OA_CHECK(resolved.lost.empty());
        const std::vector<Clash> clashes = keys::find_clashes(resolved, input);
        const bool five = clash_of(clashes, "group.assign-5", "ui.keys-overlay");
        const bool six = clash_of(clashes, "group.assign-6", "ui.settings");
        if (five != ctrl || six != ctrl || clashes.size() != (ctrl ? 2u : 0u)) {
            std::fprintf(stderr, "Primary against Ctrl on %s\n", named.name);
            print_clashes(input, clashes);
        }
        OA_CHECK(five == ctrl);
        OA_CHECK(six == ctrl);
        OA_CHECK(clashes.size() == (ctrl ? 2u : 0u));
        const std::vector<Clash> asked =
            keys::clashes_with(resolved, input, "ui.keys-overlay", must_parse("Primary+@Digit5"));
        OA_CHECK(clash_of(asked, "ui.keys-overlay", "group.assign-5") == ctrl);
        const std::vector<Clash> held =
            keys::clashes_with(resolved, input, "group.assign-6", must_parse("Ctrl+@Digit6"));
        OA_CHECK(clash_of(held, "group.assign-6", "ui.settings") == ctrl);

        keys::ResolveInput command_input = fresh(us);
        command_input.platform.primary_is_meta = named.primary_is_meta;
        command_input.chosen = &command;
        const Resolved command_resolved = keys::resolve(command_input);
        OA_CHECK(chords_are(find_bound(command_resolved, "group.assign-5"), {"Meta+@Digit5"}));
        OA_CHECK(chords_are(find_bound(command_resolved, "ui.keys-overlay"), {"Primary+@Digit5"}));
        const std::vector<Clash> command_clashes =
            keys::find_clashes(command_resolved, command_input);
        const bool cmd = clash_of(command_clashes, "group.assign-5", "ui.keys-overlay");
        if (cmd != named.primary_is_meta) {
            std::fprintf(stderr, "Primary against Cmd on %s\n", named.name);
            print_clashes(command_input, command_clashes);
        }
        OA_CHECK(cmd == named.primary_is_meta);
        OA_CHECK(command_clashes.size() == (named.primary_is_meta ? 1u : 0u));

        // The chat line over a match takes the key it shares while it is open.
        keys::ResolveInput overlay_input = fresh(us);
        overlay_input.platform.primary_is_meta = named.primary_is_meta;
        overlay_input.chosen = &overlay;
        const Resolved overlay_resolved = keys::resolve(overlay_input);
        OA_CHECK(
            !clash_of(keys::find_clashes(overlay_resolved, overlay_input), "chat.open", "chat.send")
        );
        const std::vector<Shadow> overlay_shadows = keys::shadows(overlay_resolved, overlay_input);
        const Shadow* chat = shadow_of(overlay_shadows, "chat.send", "chat.open");
        OA_CHECK((chat != nullptr) == ctrl);
        if (chat != nullptr)
            OA_CHECK(chat->kind == ShadowKind::while_overlay);
    }
}

/// Replay keys clash only with an action that can answer during a replay.
void replay_keys_clash_only_where_they_meet() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    const keys::ResolveInput defaults = fresh(us);
    const Resolved resolved = keys::resolve(defaults);
    const std::vector<Clash> clashes = keys::find_clashes(resolved, defaults);
    OA_CHECK(!clash_of(clashes, "watch.replay-forward", "order.load"));
    OA_CHECK(!clash_of(clashes, "watch.replay-pause", "order.cloak"));
    OA_CHECK(!clash_of(clashes, "watch.replay-bar", "panel.build-tab"));
    OA_CHECK(!clash_of(clashes, "watch.replay-next-marker", "build.page-next"));
    OA_CHECK(!clash_of(clashes, "watch.replay-previous-marker", "build.page-previous"));
    OA_CHECK(!clash_of(clashes, "watch.replay-pause", "game.pause"));
    OA_CHECK(!clash_of(clashes, "watch.next-player-view", "megamap.toggle"));
    OA_CHECK(!clash_of(clashes, "watch.previous-player-view", "select.previous-primary"));
    OA_CHECK(!clash_of(clashes, "watch.camera-mode", "order.capture"));
    OA_CHECK(!clash_of(clashes, "watch.whole-view", "order.capture"));

    keys::Layout home;
    home.bindings.push_back(binding("watch.replay-back", {"Home"}, 1, 1));
    keys::ResolveInput rebound = fresh(us);
    rebound.chosen = &home;
    const Resolved home_resolved = keys::resolve(rebound);
    const std::vector<Clash> home_clashes = keys::find_clashes(home_resolved, rebound);
    OA_CHECK(clash_of(home_clashes, "watch.replay-back", "camera.centre"));

    keys::Layout shared;
    shared.bindings.push_back(binding("watch.replay-forward", {"J"}, 2, 1));
    keys::ResolveInput both = fresh(us);
    both.chosen = &shared;
    const Resolved both_resolved = keys::resolve(both);
    const std::vector<Clash> both_clashes = keys::find_clashes(both_resolved, both);
    OA_CHECK(clash_of(both_clashes, "watch.replay-forward", "watch.replay-back"));

    keys::Layout same_view;
    same_view.bindings.push_back(binding("watch.whole-view", {"C"}, 1, 1));
    keys::ResolveInput view_keys = fresh(us);
    view_keys.chosen = &same_view;
    const Resolved view_resolved = keys::resolve(view_keys);
    const std::vector<Clash> view_clashes = keys::find_clashes(view_resolved, view_keys);
    OA_CHECK(clash_of(view_clashes, "watch.whole-view", "watch.camera-mode"));

    keys::Layout bar_on_camera;
    bar_on_camera.bindings.push_back(binding("watch.replay-bar", {"C"}, 3, 1));
    keys::ResolveInput bar_keys = fresh(us);
    bar_keys.chosen = &bar_on_camera;
    const Resolved bar_resolved = keys::resolve(bar_keys);
    const std::vector<Clash> bar_clashes = keys::find_clashes(bar_resolved, bar_keys);
    OA_CHECK(clash_of(bar_clashes, "watch.replay-bar", "watch.camera-mode"));

    keys::Layout map_on_tab;
    map_on_tab.bindings.push_back(binding("megamap.toggle", {"Tab"}, 4, 1));
    keys::ResolveInput map_keys = fresh(us);
    map_keys.chosen = &map_on_tab;
    const Resolved map_resolved = keys::resolve(map_keys);
    const std::vector<Clash> map_clashes = keys::find_clashes(map_resolved, map_keys);
    OA_CHECK(!clash_of(map_clashes, "megamap.toggle", "watch.next-player-view"));
}

} // namespace

int main() {
    layers_conditions_and_same_key();
    oa_default_has_no_clash();
    replay_keys_clash_only_where_they_meet();
    base_none_binds_only_fixed();
    chosen_layout();
    mod_letters();
    own_changes_take_the_chord();
    replaces_follows_the_player();
    hack_defaults();
    scheme_and_swap();
    number_swap_moves_add_and_pages();
    screen_keys_follow_layer_key();
    moved_screen_menu_and_settings();
    fixed_escape();
    shared_without_a_clash();
    where_layers_meet();
    hacks_on_order_does_not_matter();
    fifth_chord_is_too_many();
    gui_files_clash_only_when_shown_together();
    tag_words_resolve();
    resource_rows_keep_both_chords();
    primary_clashes_as_pressed();
    return oa::test::check_exit_status();
}
