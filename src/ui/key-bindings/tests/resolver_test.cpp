// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The resolver between frames: facts that did not change do no work, the
// game's own keys are read only when the bindings are resolved anew, other
// files on screen keep a latch that new bindings drop, the game's table and
// the loaded layouts reach the dispatcher, and an action the game latches
// itself never latches there.
#include "oa/test/check.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/key_bindings/key_codes.hpp"
#include "oa/ui/key_bindings/loader.hpp"
#include "oa/ui/key_bindings/resolver.hpp"
#include "resolving.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace keys = oa::ui::key_bindings;

using Change = keys::KeyResolver::Change;
using resolving::context_bit;

/// The contexts of a match being played.
///
/// @return the contexts
keys::Contexts playing() {
    keys::Contexts contexts;
    contexts.active = context_bit("global") | context_bit("match") | context_bit("play");
    return contexts;
}

/// A layout that gives one action one chord.
///
/// @param action the action id
/// @param text the chord
/// @return the layout
keys::Layout one_binding(std::string action, std::string_view text) {
    keys::Layout layout;
    layout.bindings.push_back(resolving::binding(std::move(action), {text}));
    return layout;
}

/// A key of the US keyboard going down or up.
///
/// @param code the UI Events code of its position
/// @param key_code the code the key prints
/// @param down the key went down
/// @param time_ms when it happened
/// @return the event
keys::InputEvent key_event(std::string_view code, uint32_t key_code, bool down, uint64_t time_ms) {
    const std::optional<uint16_t> place = keys::scancode_of(code);
    OA_CHECK(place.has_value());
    keys::InputEvent event;
    event.kind = keys::InputKind::key;
    event.down = down;
    event.scancode = place.value_or(0);
    event.key_code = key_code;
    event.time_ms = time_ms;
    return event;
}

/// The first chord the bindings in use give an action, and the step that bound it.
///
/// @param resolver the resolver
/// @param action the action id
/// @return the chord, or nothing when the action has none
std::optional<keys::BoundChord>
first_chord(const keys::KeyResolver& resolver, std::string_view action) {
    for (const keys::Bound& bound : resolver.dispatcher().bindings().actions) {
        if (bound.id == action && !bound.chords.empty())
            return bound.chords.front();
    }
    return std::nullopt;
}

/// What a game hands the resolver, and how often it was asked.
struct Game {
    keys::Layout table{};  ///< its own key table
    int reads{};           ///< the calls of game_keys
    std::string latches{}; ///< the one action it latches itself, or empty
};

/// ResolverFacts::game_keys over a Game.
///
/// @param context the Game
/// @param[out] table the game's table
/// @param[out] menus left empty
void read_game(void* context, keys::Layout& table, keys::ModData& menus) {
    auto& game = *static_cast<Game*>(context);
    ++game.reads;
    table = game.table;
    menus = {};
}

/// ResolverFacts::game_latches over a Game.
///
/// @param context the Game
/// @param action the action id
/// @return true for the action the game latches
bool game_latches(void* context, std::string_view action) {
    return static_cast<const Game*>(context)->latches == action;
}

/// The facts of a first update over a game.
///
/// @param game the game
/// @param map the keyboard, which the facts keep a pointer to
/// @return the facts
keys::ResolverFacts first_facts(Game& game, const keys::KeyboardMap& map) {
    keys::ResolverFacts facts;
    facts.keyboard = &map;
    facts.game_generation = 1;
    facts.game_context = &game;
    facts.game_keys = read_game;
    facts.game_latches = game_latches;
    facts.now_ms = 1;
    return facts;
}

/// The first update makes the bindings; the same facts again do nothing, and
/// each fact that resolution reads makes them anew.
void facts_decide_the_work() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    Game game;
    keys::KeyResolver resolver;
    OA_CHECK(!resolver.ready());
    keys::ResolverFacts facts = first_facts(game, us);
    OA_CHECK(resolver.update(facts) == Change::replaced);
    OA_CHECK(resolver.ready());
    OA_CHECK(game.reads == 1);
    const std::optional<keys::BoundChord> move = first_chord(resolver, "order.move");
    OA_CHECK(move.has_value() && keys::chord_text(move->chord) == "M");

    facts.keyboard = nullptr;
    OA_CHECK(resolver.update(facts) == Change::none);
    OA_CHECK(game.reads == 1);

    facts.scheme = keys::PointerScheme::left_click;
    OA_CHECK(resolver.update(facts) == Change::replaced);
    OA_CHECK(resolver.scheme() == keys::PointerScheme::left_click);
    OA_CHECK(game.reads == 2);

    facts.hacks_on = {"ui.selection-shortcuts"};
    OA_CHECK(resolver.update(facts) == Change::replaced);
    OA_CHECK(resolver.hacks_on() == std::vector<std::string>{"ui.selection-shortcuts"});
    OA_CHECK(game.reads == 3);

    facts.number_keys_select_groups = true;
    OA_CHECK(resolver.update(facts) == Change::replaced);
    facts.pointer_keys = true;
    OA_CHECK(resolver.update(facts) == Change::replaced);
    facts.platform.primary_is_meta = true;
    OA_CHECK(resolver.update(facts) == Change::replaced);
    OA_CHECK(resolver.platform().primary_is_meta);
    facts.keyboard = &us;
    OA_CHECK(resolver.update(facts) == Change::replaced);
    facts.keyboard = nullptr;
    OA_CHECK(resolver.update(facts) == Change::none);
    OA_CHECK(game.reads == 7);

    // Layouts just loaded are resolved at the next update.
    keys::LoadedKeys loaded;
    loaded.chosen = one_binding("order.move", "Z");
    loaded.base_id = "lefty";
    resolver.set_layouts(std::move(loaded));
    OA_CHECK(!resolver.ready());
    OA_CHECK(resolver.layout_id() == "lefty");
    OA_CHECK(resolver.chosen() != nullptr);
    OA_CHECK(resolver.own() == nullptr);
    OA_CHECK(resolver.update(facts) == Change::replaced);
    const std::optional<keys::BoundChord> rebound = first_chord(resolver, "order.move");
    OA_CHECK(rebound.has_value() && keys::chord_text(rebound->chord) == "Z");
    OA_CHECK(rebound.has_value() && rebound->step == keys::Step::layout);
}

/// The game's table is a step of the resolution, read again only when the
/// game says its keys changed.
void the_games_table_is_resolved() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    Game game;
    game.table = one_binding("order.move", "Z");
    keys::KeyResolver resolver;
    keys::ResolverFacts facts = first_facts(game, us);
    OA_CHECK(resolver.update(facts) == Change::replaced);
    const std::optional<keys::BoundChord> from_table = first_chord(resolver, "order.move");
    OA_CHECK(from_table.has_value() && keys::chord_text(from_table->chord) == "Z");
    OA_CHECK(from_table.has_value() && from_table->step == keys::Step::game);

    // The table changes, and nothing says so: the kept bindings stay.
    facts.keyboard = nullptr;
    game.table = one_binding("order.move", "X");
    OA_CHECK(resolver.update(facts) == Change::none);
    OA_CHECK(game.reads == 1);
    const std::optional<keys::BoundChord> kept = first_chord(resolver, "order.move");
    OA_CHECK(kept.has_value() && keys::chord_text(kept->chord) == "Z");

    facts.game_generation = 2;
    OA_CHECK(resolver.update(facts) == Change::replaced);
    OA_CHECK(game.reads == 2);
    const std::optional<keys::BoundChord> again = first_chord(resolver, "order.move");
    OA_CHECK(again.has_value() && keys::chord_text(again->chord) == "X");

    // The player's own changes take the key from the table.
    keys::LoadedKeys loaded;
    loaded.own = one_binding("order.stop", "X");
    resolver.set_layouts(std::move(loaded));
    OA_CHECK(resolver.own() != nullptr);
    OA_CHECK(resolver.update(facts) == Change::replaced);
    const std::optional<keys::BoundChord> stop = first_chord(resolver, "order.stop");
    OA_CHECK(stop.has_value() && keys::chord_text(stop->chord) == "X");
    OA_CHECK(!first_chord(resolver, "order.move").has_value());

    // A game that names no reader has no table.
    keys::KeyResolver bare;
    keys::ResolverFacts no_game;
    no_game.keyboard = &us;
    OA_CHECK(bare.update(no_game) == Change::replaced);
    const std::optional<keys::BoundChord> by_default = first_chord(bare, "order.move");
    OA_CHECK(by_default.has_value() && keys::chord_text(by_default->chord) == "M");
}

/// Other files on screen keep the keys held and the latches; new bindings
/// drop them. The game's keys are not read for a change of screen.
void a_change_of_screen_keeps_a_latch() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    Game game;
    keys::KeyResolver resolver;
    keys::LoadedKeys loaded;
    loaded.toggle = {"game.status-strip"};
    resolver.set_layouts(std::move(loaded));
    OA_CHECK(resolver.toggle() == std::vector<std::string>{"game.status-strip"});
    keys::ResolverFacts facts = first_facts(game, us);
    OA_CHECK(resolver.update(facts) == Change::replaced);
    facts.keyboard = nullptr;

    (void)resolver.feed(key_event("Space", ' ', true, 1000), playing());
    (void)resolver.feed(key_event("Space", ' ', false, 1100), playing());
    OA_CHECK(resolver.dispatcher().latches().latched("game.status-strip"));

    facts.shown_panel = "armgen";
    facts.shown_menus = {"mainmenu"};
    OA_CHECK(resolver.update(facts) == Change::shown);
    OA_CHECK(game.reads == 1);
    OA_CHECK(resolver.dispatcher().latches().latched("game.status-strip"));
    OA_CHECK(resolver.update(facts) == Change::none);

    facts.game_generation = 2;
    OA_CHECK(resolver.update(facts) == Change::replaced);
    OA_CHECK(!resolver.dispatcher().latches().latched("game.status-strip"));
}

/// An action the game latches itself is left out of the dispatcher's
/// latches; with no such action the loaded list latches as written.
void the_game_keeps_its_own_latches() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    Game game;
    game.latches = "game.status-strip";
    keys::KeyResolver resolver;
    keys::LoadedKeys loaded;
    loaded.toggle = {"game.status-strip"};
    resolver.set_layouts(std::move(loaded));
    keys::ResolverFacts facts = first_facts(game, us);
    OA_CHECK(resolver.update(facts) == Change::replaced);
    (void)resolver.feed(key_event("Space", ' ', true, 1000), playing());
    (void)resolver.feed(key_event("Space", ' ', false, 1100), playing());
    OA_CHECK(!resolver.dispatcher().latches().latched("game.status-strip"));

    // Helpers set for this run reach the bindings at the next change.
    resolver.set_helpers({}, std::vector<std::string>{"order.self-destruct"});
    OA_CHECK(resolver.toggle().empty());
    facts.keyboard = nullptr;
    facts.game_generation = 2;
    OA_CHECK(resolver.update(facts) == Change::replaced);
    const std::optional<std::vector<std::string>>& holds =
        resolver.dispatcher().bindings().hold_to_confirm;
    OA_CHECK(holds.has_value() && *holds == std::vector<std::string>{"order.self-destruct"});
    OA_CHECK(resolver.hold_to_confirm() == holds);
}

/// The contexts given with an event decide what it reaches, and the clock
/// moves under the contexts given with it.
void a_feed_reads_the_contexts_given() {
    const keys::KeyboardMap us = keys::KeyboardMap::us();
    Game game;
    keys::KeyResolver resolver;
    OA_CHECK(resolver.update(first_facts(game, us)) == Change::replaced);
    keys::Contexts menus;
    menus.active = context_bit("global") | context_bit("menus");
    const keys::Fed on_menus = resolver.feed(key_event("KeyM", 'm', true, 1000), menus);
    OA_CHECK(on_menus.events.empty());
    (void)resolver.feed(key_event("KeyM", 'm', false, 1010), menus);
    const keys::Fed in_play = resolver.feed(key_event("KeyM", 'm', true, 2000), playing());
    bool moved = false;
    for (const keys::ActionEvent& fired : in_play.events)
        moved = moved || (fired.action == "order.move" && fired.phase == keys::Phase::pressed);
    OA_CHECK(moved);
    const keys::Fed later = resolver.advance(2001, playing());
    OA_CHECK(later.admitted.empty());
}

} // namespace

int main() {
    facts_decide_the_work();
    the_games_table_is_resolved();
    a_change_of_screen_keeps_a_latch();
    the_game_keeps_its_own_latches();
    a_feed_reads_the_contexts_given();
    return oa::test::check_exit_status();
}
