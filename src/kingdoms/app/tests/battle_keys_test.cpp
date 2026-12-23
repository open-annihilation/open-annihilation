// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's keys: with no layout chosen every press runs the row the key
// table numbers it with, and a layout moves its own actions and nothing else.
// With --installed the table is the installed keys.tdf.

#include "match_keys.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/ui/key_bindings/key_codes.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace app = oa::kingdoms::app;
namespace console = oa::kingdoms::ui::console;
namespace keys = oa::ui::key_bindings;
using keys::Modifier;

constexpr uint64_t apart_ms = 5000; ///< far enough that two presses are not one gesture

/// A key of the US keyboard: what it prints and its place.
struct Key {
    uint32_t code{};
    uint16_t scancode{};
};

/// Every key a table row can name, by what the key's events carry.
std::vector<Key> all_keys() {
    std::vector<Key> all;
    for (const auto& named : keys::named_keys())
        all.push_back({named.key_code, named.scancode});
    constexpr uint16_t place_a = 4, place_1 = 30, place_0 = 39, elsewhere = 100;
    for (uint32_t code = '!'; code <= 0xff; ++code) {
        if (code >= 'A' && code <= 'Z')
            continue;
        uint16_t place = elsewhere;
        if (code >= 'a' && code <= 'z')
            place = static_cast<uint16_t>(place_a + code - 'a');
        else if (code >= '1' && code <= '9')
            place = static_cast<uint16_t>(place_1 + code - '1');
        else if (code == '0')
            place = place_0;
        all.push_back({code, place});
    }
    return all;
}

/// The contexts of a battle being played with a unit selected.
keys::Contexts playing() {
    namespace actions = oa::data::input_actions;
    keys::Contexts open;
    const auto contexts = actions::contexts();
    for (std::size_t i = 0; i < contexts.size(); ++i)
        if (contexts[i].name == "global" || contexts[i].name == "match" ||
            contexts[i].name == "play")
            open.active |= 1U << i;
    const auto conditions = actions::conditions();
    for (std::size_t i = 0; i < conditions.size(); ++i)
        if (conditions[i] == "selection" || conditions[i] == "single-player")
            open.conditions |= 1U << i;
    return open;
}

/// One battle's keys and its clock.
struct Battle {
    std::unique_ptr<app::BattleKeys> battle{std::make_unique<app::BattleKeys>()};
    uint64_t now{};

    /// @param table the key table
    /// @param bindings the chosen layout, or empty for none
    explicit Battle(
        const console::UnitKeys& table,
        std::initializer_list<std::pair<const char*, const char*>> bindings = {}
    ) {
        keys::LoadedKeys loaded;
        if (bindings.size()) {
            loaded.chosen.emplace();
            loaded.chosen->id = "test";
        }
        for (const auto& [action, text] : bindings) {
            keys::ChordError error;
            const auto chord = keys::parse_chord(text, error);
            OA_CHECK(chord.has_value());
            if (chord)
                loaded.chosen->bindings.push_back({.action = action, .chords = {*chord}});
        }
        battle->use(std::move(loaded), {}, table);
    }

    static keys::InputEvent event(Key key, uint8_t modifiers) {
        keys::InputEvent made;
        made.kind = keys::InputKind::key;
        made.key_code = key.code;
        made.scancode = key.scancode;
        made.modifiers = modifiers;
        made.down = true;
        return made;
    }

    app::KeyAnswer down(Key key, uint8_t modifiers = 0, bool repeat = false) {
        auto made = event(key, modifiers);
        made.repeat = repeat;
        return battle->take(made, playing());
    }

    app::KeyAnswer up(Key key, uint8_t modifiers = 0) {
        auto made = event(key, modifiers);
        made.down = false;
        return battle->take(made, playing());
    }

    app::KeyAnswer wait(uint64_t milliseconds) {
        now += milliseconds;
        return battle->advance(now, playing());
    }

    /// Presses and releases a key, and returns the commands the press ran.
    std::string press(Key key, uint8_t modifiers = 0) {
        const auto answer = down(key, modifiers);
        const auto later = up(key, modifiers);
        OA_CHECK(later.text.empty());
        OA_CHECK(wait(apart_ms).text.empty());
        return answer.text;
    }
};

Key letter(char name) {
    return {static_cast<uint32_t>(name), static_cast<uint16_t>(4 + name - 'a')};
}

constexpr Key equals{'=', 46}, minus{'-', 45}, one{'1', 30}, two{'2', 31};

/// Every press runs the row its number has in the table, as with no layout
/// machinery at all, and a held key runs it again.
///
/// @param table the key table
/// @param whole the table names every action, so no other key does anything
void every_press(const console::UnitKeys& table, bool whole) {
    Battle battle(table);
    std::size_t ran = 0;
    std::vector<int32_t> reached;
    for (const Key key : all_keys())
        for (unsigned modifiers = 0; modifiers < 8; ++modifiers) {
            const bool shift = modifiers & 1, control = modifiers & 2, alt = modifiers & 4;
            const auto held = static_cast<uint8_t>(
                (shift ? Modifier::shift : 0) | (control ? Modifier::ctrl : 0) |
                (alt ? Modifier::alt : 0)
            );
            const int32_t code = oa::kingdoms::ui::screens_options::battle_binding_code(
                static_cast<int32_t>(key.code), shift, control, alt
            );
            const std::string expected(table.find(code));
            const auto first = battle.down(key, held);
            const auto again = battle.down(key, held, true);
            const auto last = battle.up(key, held);
            const auto idle = battle.wait(apart_ms);
            if (expected.empty() && !whole)
                continue;
            const bool same = first.text == expected && again.text == expected &&
                              last.text.empty() && idle.text.empty();
            if (!same)
                std::fprintf(
                    stderr,
                    "key %#x shift %d ctrl %d alt %d ran '%s' then '%s', not '%s'\n",
                    key.code,
                    shift,
                    control,
                    alt,
                    first.text.c_str(),
                    again.text.c_str(),
                    expected.c_str()
                );
            OA_CHECK(same);
            const auto* row = battle.battle->row_for(Battle::event(key, held));
            OA_CHECK((row ? row->text : std::string{}) == expected);
            if (expected.empty())
                continue;
            ++ran;
            if (std::find(reached.begin(), reached.end(), code) == reached.end())
                reached.push_back(code);
        }
    std::printf("%zu rows, %zu presses\n", reached.size(), ran);
    OA_CHECK(reached.size() == table.count);
}

/// A moved action leaves all its keys, and the rest of the table stays.
void moved_actions(const console::UnitKeys& table) {
    Battle speed(table, {{"game.speed-up", "J"}});
    OA_CHECK(speed.press(letter('j')) == "IncreaseSpeed");
    OA_CHECK(speed.press(equals).empty());
    OA_CHECK(speed.press(equals, Modifier::shift).empty());
    OA_CHECK(speed.battle->row_for(Battle::event(equals, 0)) == nullptr);
    OA_CHECK(speed.press(minus) == "DecreaseSpeed");
    OA_CHECK(speed.press(minus, Modifier::shift) == "DecreaseSpeed");

    // The chosen layout wins a key of the table, and only that key.
    Battle stop(table, {{"order.stop", "N"}});
    OA_CHECK(stop.press(letter('n')) == "UnitCommand Stop");
    OA_CHECK(stop.press(letter('n'), Modifier::shift) == "MoveToNextUnit");
    OA_CHECK(stop.press(letter('s')).empty());
    OA_CHECK(stop.press(letter('s'), Modifier::shift).empty());
    OA_CHECK(stop.press(letter('s'), Modifier::ctrl) == "SaveGame");
    OA_CHECK(stop.press(letter('m')) == "UnitCommand Move");

    // Words the table selects by, and a row that runs more than its action.
    Battle words(table, {{"select.tag-factory", "J"}, {"select.tag-monarch", "I"}});
    OA_CHECK(words.press(letter('j')) == "SelectUnits FACTORY");
    OA_CHECK(words.press(letter('f'), Modifier::ctrl).empty());
    OA_CHECK(words.press(letter('f'), Modifier::ctrl | Modifier::shift).empty());
    OA_CHECK(words.press(letter('i')) == "SelectUnits Monarch, TrackUnit");

    // The numbered actions run the plain command, not the formation's.
    Battle squads(table, {{"group.assign-1", "J"}});
    OA_CHECK(squads.press(letter('j')) == "CreateSquad 1");
    OA_CHECK(squads.press(one, Modifier::ctrl).empty());
    OA_CHECK(squads.press(one, Modifier::alt).empty());
    OA_CHECK(squads.press(two, Modifier::alt) == "CreateSquad 2 formation");
    OA_CHECK(squads.press(one) == "RetrieveSquad 1");
}

/// A key of the layout repeats only where its action does.
void held_keys(const console::UnitKeys& table) {
    Battle battle(
        table, {{"order.stop", "J"}, {"game.speed-down", "I:hold"}, {"game.speed-up", "U"}}
    );
    OA_CHECK(battle.down(letter('j')).text == "UnitCommand Stop");
    const auto again = battle.down(letter('j'), 0, true);
    OA_CHECK(again.taken && again.text.empty());
    OA_CHECK(!battle.up(letter('j')).taken);
    OA_CHECK(battle.down(letter('j')).text == "UnitCommand Stop");
    (void)battle.up(letter('j'));

    OA_CHECK(battle.down(letter('u')).text == "IncreaseSpeed");
    OA_CHECK(battle.down(letter('u'), 0, true).text == "IncreaseSpeed");
    (void)battle.up(letter('u'));

    // A held chord fires as time passes, unless the keyboard went elsewhere.
    OA_CHECK(battle.down(letter('i')).text.empty());
    OA_CHECK(battle.wait(apart_ms).text == "DecreaseSpeed");
    (void)battle.up(letter('i'));
    OA_CHECK(battle.down(letter('i')).text.empty());
    battle.battle->release();
    OA_CHECK(battle.wait(apart_ms).text.empty());
}

/// Six keys of one action, two more than an action keeps: all run while the
/// table has them, and all go quiet with the action.
void more_keys_than_an_action_keeps() {
    const auto table = std::make_unique<console::UnitKeys>();
    constexpr char codes[] = {'!', '#', '*', '<', '>', '~'};
    for (const char code : codes) {
        auto& row = table->rows[table->count++];
        row.code = code;
        std::strcpy(row.command, "ToggleDamageBars");
    }
    every_press(*table, false);
    Battle moved(*table, {{"game.health-bars", "J"}});
    for (const char code : codes)
        OA_CHECK(moved.press({static_cast<uint32_t>(code), 100}).empty());
    OA_CHECK(moved.press(letter('j')) == "ToggleDamageBars");
}

/// An action the table leaves out keeps the engine's own key.
void actions_the_table_leaves_out(const console::UnitKeys& table) {
    constexpr Key pause{0x40000048, 72};
    Battle battle(table);
    OA_CHECK(table.find(407).empty());
    OA_CHECK(battle.press(pause) == "TogglePause");
}

/// Adds a row; the rows go in by rising number.
void add(console::UnitKeys& table, int32_t code, const char* command) {
    auto& row = table.rows[table.count++];
    row.code = code;
    std::strcpy(row.command, command);
}

/// The rows the checks above press, numbered as the table numbers them.
std::unique_ptr<console::UnitKeys> small_table() {
    auto table = std::make_unique<console::UnitKeys>();
    add(*table, '-', "DecreaseSpeed");
    add(*table, '1', "RetrieveSquad 1");
    add(*table, '=', "IncreaseSpeed");
    add(*table, 'N', "MoveToNextUnit");
    add(*table, 'S', "UnitCommand Stop");
    add(*table, 'm', "UnitCommand Move");
    add(*table, 'n', "MoveToNextUnit");
    add(*table, 's', "UnitCommand Stop");
    add(*table, 310, "SelectUnits FACTORY");
    add(*table, 317, "SelectUnits Monarch, TrackUnit");
    add(*table, 323, "SaveGame");
    add(*table, 336, "SelectUnitsAdd FACTORY");
    add(*table, 358, "CreateSquad 1");
    add(*table, 378, "CreateSquad 1 formation");
    add(*table, 379, "CreateSquad 2 formation");
    return table;
}
} // namespace

int main(int argc, char** argv) {
    auto table = small_table();
    const bool installed = argc > 1 && std::string_view(argv[1]) == "--installed";
    if (installed) {
        const auto folder = oa::test::require_kingdoms_game_directory("the installed key table");
        const oa::AssetStore store(folder);
        *table = {};
        console::tdf_load_keys(*table, store);
        OA_CHECK(table->count == 152);
    } else {
        more_keys_than_an_action_keeps();
        actions_the_table_leaves_out(*table);
    }
    every_press(*table, installed);
    moved_actions(*table);
    held_keys(*table);
    return oa::test::check_exit_status();
}
