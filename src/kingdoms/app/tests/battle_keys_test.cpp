// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's keys: with no layout chosen every press runs the row the key
// table numbers it with, and a layout moves its own actions and nothing else.
// With --installed the table is the installed keys.tdf.

#include "match_keys.hpp"
#include "oa/app/shell/away.hpp"
#include "oa/app/shell/battle_camera.hpp"
#include "oa/app/shell/battle_camera_state.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/group_keys.hpp"
#include "oa/app/shell/hud_scale.hpp"
#include "oa/app/shell/past_edge.hpp"
#include "oa/app/shell/sticky_edge.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/key_bindings/key_codes.hpp"
#include "oa/ui/key_editor/model.hpp"
#include "oa/ui/key_editor/text.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {
namespace app = oa::kingdoms::app;
namespace console = oa::kingdoms::ui::console;
namespace keys = oa::ui::key_bindings;
using keys::Modifier;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/app/tests/cases/battle_keys_test.txt"
};

struct QueueKeyDownCase {
    const char* name{};
    uint32_t key{};
    uint32_t system{};
    uint32_t key_state_slot{};
    uint32_t result{};
    bool key_state_slot_written{};
    uint32_t key_state_slot_after{};
    /// Index into queue_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum QueueKeyDownCalled : uint8_t {
    queue_key_down_calls_key_state,
    queue_key_down_calls_queue_key
};

inline const auto& queue_key_down_cases =
    reference_file.cases<QueueKeyDownCase, 32>("queue_key_down");
inline const auto& queue_key_down_calls =
    reference_file.calls<QueueKeyDownCalled, 1, 112>("queue_key_down");

struct QueueCharacterCase {
    const char* name{};
    uint32_t window{};
    uint32_t message{};
    uint32_t character{};
    uint32_t details{};
    uint32_t key_state_slot{};
    uint32_t result{};
    bool key_state_slot_written{};
    uint32_t key_state_slot_after{};
    /// Index into queue_character_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum QueueCharacterCalled : uint8_t {
    queue_character_calls_key_state,
    queue_character_calls_queue_key
};

inline const auto& queue_character_cases =
    reference_file.cases<QueueCharacterCase, 16>("queue_character");
inline const auto& queue_character_calls =
    reference_file.calls<QueueCharacterCalled, 1, 32>("queue_character");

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

/// The contexts of a battle whose typed line is open.
keys::Contexts typing() {
    auto open = playing();
    open.active |= oa::data::input_actions::context_bit("chat");
    open.text_entry = true;
    return open;
}

/// Reports whether the battle asks for an action by its press or as a held key, where it
/// takes the keys and the typed line, and runs no command of the table for it.
bool asked_by_the_battle(std::string_view id) {
    static const std::set<std::string_view> asked{
        "build.queue-modifier",
        "camera.pan-down",
        "camera.pan-left",
        "camera.pan-right",
        "camera.pan-up",
        "chat.cancel",
        "chat.open",
        "chat.send",
        "game.back",
        "order.force-modifier",
        "order.queue-modifier",
        "select.add-modifier",
    };
    return asked.contains(id);
}

/// Adds a row; the rows go in by rising number.
void add(console::UnitKeys& table, int32_t code, const char* command) {
    auto& row = table.rows[table.count++];
    row.code = code;
    std::snprintf(row.command, sizeof row.command, "%s", command);
}

/// One battle's keys and its clock.
struct Battle {
    std::unique_ptr<app::BattleKeys> battle{std::make_unique<app::BattleKeys>()};
    uint64_t now{};

    /// @param table the key table
    /// @param bindings the chosen layout, or empty for none
    /// @param keyboard what the keys print
    explicit Battle(
        const console::UnitKeys& table,
        std::initializer_list<std::pair<const char*, const char*>> bindings = {},
        const keys::KeyboardMap& keyboard = keys::KeyboardMap::us()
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
        battle->use(std::move(loaded), {}, table, {}, keyboard);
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

    /// Tells whether an action the battle asks for itself answers a key.
    [[nodiscard]] bool asks(std::string_view action, Key key, uint8_t modifiers = 0) const {
        if (action.starts_with("camera.pan-") || action.ends_with("-modifier")) {
            app::BattleKeyboard held;
            held.update(static_cast<int32_t>(key.code), true, key.scancode);
            return action.starts_with("camera.") ? battle->key_held(action, held)
                                                 : battle->role_held(action, held);
        }
        const bool in_chat = action == "chat.cancel" || action == "chat.send";
        return battle->presses(action, event(key, modifiers), in_chat ? typing() : playing());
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

/// A named key, or a zero key when the name is not on this keyboard.
Key named_key(std::string_view name) {
    for (const auto& key : keys::named_keys())
        if (key.name == name)
            return {key.key_code, key.scancode};
    OA_CHECK(false);
    return {};
}

/// A key by its position code. Modifier keys have no character code.
Key placed_key(std::string_view code) {
    for (const auto& key : keys::key_positions())
        if (key.code == code)
            return {0, key.scancode};
    OA_CHECK(false);
    return {};
}

/// What Shift with 0 to 9 types on a US keyboard.
constexpr std::string_view shifted_digits = ")!@#$%^&*(";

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
            const bool digit = key.code >= '0' && key.code <= '9';
            const bool types_symbol = digit && shift && !control && !alt;
            const int32_t code = types_symbol
                                     ? shifted_digits[key.code - '0']
                                     : oa::kingdoms::ui::screens_options::battle_binding_code(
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

/// Returns the number the original game looks a digit's press up by. A press it
/// queues nothing for goes on as the character the keyboard types.
///
/// @param pressed the recorded press
/// @param shift Shift is held
/// @param both Control and Alt are held
/// @return the number, or 0 when the game queues neither
int32_t queued_number(const QueueKeyDownCase& pressed, bool shift, bool both) {
    for (uint32_t i = 0; i < pressed.call_count; ++i) {
        const auto& call = queue_key_down_calls[pressed.first_call + i];
        if (call.called == queue_key_down_calls_queue_key)
            return static_cast<int32_t>(call.arguments[0].offset);
    }
    std::string typed(
        1, shift ? shifted_digits[pressed.key - '0'] : static_cast<char>(pressed.key)
    );
    if (both)
        typed += " ctrl alt";
    for (const auto& character : queue_character_cases)
        for (uint32_t i = 0; character.name == typed && i < character.call_count; ++i) {
            const auto& call = queue_character_calls[character.first_call + i];
            if (call.called == queue_character_calls_queue_key)
                return static_cast<int32_t>(call.arguments[0].offset);
        }
    return 0;
}

/// A digit runs the row the original game looks its press up by, with every
/// modifier: Shift with 1 is the `!` row, and Control and Alt together run none.
void digits_as_the_original() {
    struct Press {
        Key key{};
        uint8_t held{};
        int32_t number{};
    };

    std::vector<Press> presses;
    std::set<int32_t> numbers;
    std::size_t unanswered = 0;
    for (const auto& recorded : queue_key_down_cases) {
        const std::string_view name = recorded.name;
        const auto has = [&](std::string_view word) { return name.find(word) != name.npos; };
        const auto held = static_cast<uint8_t>(
            (has("shift") ? Modifier::shift : 0) | (has("ctrl") ? Modifier::ctrl : 0) |
            (has("alt") ? Modifier::alt : 0)
        );
        constexpr uint32_t place_1 = 30;
        const Key key{recorded.key, static_cast<uint16_t>(place_1 + recorded.key - '1')};
        const bool both = has("ctrl") && has("alt");
        const int32_t number = queued_number(recorded, has("shift"), both);
        OA_CHECK((number == 0) == both);
        presses.push_back({key, held, number});
        if (number != 0)
            numbers.insert(number);
        else
            ++unanswered;
    }
    OA_CHECK(unanswered == 8 && numbers.size() + unanswered == presses.size());
    const auto table = std::make_unique<console::UnitKeys>();
    for (const int32_t number : numbers) {
        auto& row = table->rows[table->count++];
        row.code = number;
        std::snprintf(row.command, sizeof(row.command), "Row %d", number);
    }
    Battle battle(*table);
    for (const auto& press : presses)
        OA_CHECK(
            battle.press(press.key, press.held) ==
            (press.number != 0 ? "Row " + std::to_string(press.number) : std::string{})
        );
}

/// Shift types what the player's own keyboard has on the key: on a German one
/// `*` is over `+`, and Shift with 3 is a character the table has no row for.
void symbols_of_another_keyboard() {
    constexpr uint16_t place_3 = 32, place_plus = 48;
    auto german = keys::KeyboardMap::us();
    german.set(place_3, '3', U'3', U'\u00a7');
    german.set(place_plus, '+', U'+', U'*');
    const auto table = std::make_unique<console::UnitKeys>();
    for (const auto& [code, command] : {
             std::pair{'#', "ToggleDamageBars"},
             std::pair{'*', "ToggleDamageBars"},
             std::pair{'+', "IncreaseSpeed"},
             std::pair{'3', "RetrieveSquad 3"},
         }) {
        auto& row = table->rows[table->count++];
        row.code = code;
        std::snprintf(row.command, sizeof row.command, "%s", command);
    }
    Battle battle(*table, {}, german);
    OA_CHECK(battle.press({'3', place_3}) == "RetrieveSquad 3");
    OA_CHECK(battle.press({'3', place_3}, Modifier::shift).empty());
    OA_CHECK(battle.press({'+', place_plus}) == "IncreaseSpeed");
    OA_CHECK(battle.press({'+', place_plus}, Modifier::shift) == "ToggleDamageBars");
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

    // The chosen layout wins a key of the table, and with Shift the key does what it does
    // alone, as every key a layout has.
    Battle stop(table, {{"order.stop", "N"}});
    OA_CHECK(stop.press(letter('n')) == "UnitCommand Stop");
    OA_CHECK(stop.press(letter('n'), Modifier::shift) == "UnitCommand Stop");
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

    // The special order is Kingdoms' special weapon.
    Battle special(table, {{"order.dgun", "J"}});
    OA_CHECK(special.press(letter('j')) == "UnitCommand SpecialWeapon");

    // Kingdoms' own commands are actions too, so a layout carries their keys.
    Battle own(
        table,
        {{"order.heal", "J"}, {"game.save", "I"}, {"game.full-map", "U"}, {"order.gate", "Y"}}
    );
    OA_CHECK(own.press(letter('j')) == "UnitCommand Heal");
    OA_CHECK(own.press(letter('h')).empty());
    OA_CHECK(own.press(letter('i')) == "SaveGame");
    OA_CHECK(own.press(letter('s'), Modifier::ctrl).empty());
    OA_CHECK(own.press(letter('y')) == "UnitCommand ToggleGateOpen");
    OA_CHECK(!own.press(letter('u')).empty());

    // A group and the group in formation are two actions, each with its own key.
    Battle squads(table, {{"group.assign-1", "J"}});
    OA_CHECK(squads.press(letter('j')) == "CreateSquad 1");
    OA_CHECK(squads.press(one, Modifier::ctrl).empty());
    OA_CHECK(squads.press(one, Modifier::alt) == "CreateSquad 1 formation");
    OA_CHECK(squads.press(two, Modifier::alt) == "CreateSquad 2 formation");
    OA_CHECK(squads.press(one) == "RetrieveSquad 1");
    Battle formation(table, {{"group.formation-10", "J"}});
    OA_CHECK(formation.press(letter('j')) == "CreateSquad 10 formation");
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
        std::snprintf(row.command, sizeof row.command, "%s", "ToggleDamageBars");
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

/// Every tag the installed table selects by has a name of Kingdoms' own, and
/// the special weapon has its name and the table's key.
void named_actions(const console::UnitKeys& table) {
    const auto name_of = [](std::string_view action) -> std::string_view {
        for (const auto& own : app::action_words())
            if (own.action == action)
                return own.name;
        return {};
    };
    std::vector<std::string> tags;
    bool special = false;
    for (const auto& row : app::table_rows(table)) {
        if (row.action.starts_with("select.tag-")) {
            if (name_of(row.action).empty())
                std::fprintf(stderr, "%s has no name\n", row.action.c_str());
            OA_CHECK(!name_of(row.action).empty());
            if (std::find(tags.begin(), tags.end(), row.action) == tags.end())
                tags.push_back(row.action);
        }
        special =
            special || (row.action == "order.dgun" && row.text == "UnitCommand SpecialWeapon");
    }
    OA_CHECK(tags.size() == 11);
    OA_CHECK(special);
    OA_CHECK(name_of("order.dgun") == "Special weapon");
    OA_CHECK(name_of("select.tag-attack") == "Select attackers");
    // The usual name is right for every order both games have.
    OA_CHECK(name_of("order.attack").empty());
}

/// Every action the bindings name is one Kingdoms answers. Each that a layout
/// moves is bound to J here and must run a command, apart from those the
/// camera and the engine's own screens read, which are named one by one: a new
/// one has to be given to what answers it first. The key editor and the keys
/// panel list these bindings and no others.
///
/// @param table the key table
void every_listed_action_is_answered(const console::UnitKeys& table) {
    static const std::set<std::string_view> read_elsewhere{
        "camera.classic-view",
        "camera.unlocked",
        "camera.zoom-in",
        "camera.zoom-in-key",
        "camera.zoom-out",
        "camera.zoom-out-key",
        "camera.zoom-reset",
        "build.add",
        "build.remove",
        "chat.cancel",
        "pointer.camera-orbit",
        "pointer.camera-pan",
        "pointer.command",
        "pointer.minimap-jump",
        "pointer.minimap-scroll",
        "pointer.pan",
        "pointer.select",
        "pointer.select-type",
        "ui.full-screen",
        "ui.keys-overlay",
        "ui.settings",
    };
    const Battle stock(table);
    std::set<std::string_view> elsewhere, screens;
    std::size_t moved = 0;
    for (const auto& bound : stock.battle->bindings().actions) {
        const std::string_view id = bound.id;
        OA_CHECK(!bound.fixed);
        if (id.starts_with("ui.screen-")) {
            screens.insert(id);
            continue;
        }
        if (read_elsewhere.contains(id)) {
            elsewhere.insert(id);
            continue;
        }
        // Photo mode answers these once it is open. The battle's table does not.
        if (app::photo_command(id))
            continue;
        Battle battle(table, {{bound.id.c_str(), "J"}});
        bool answered = asked_by_the_battle(id) ? battle.asks(id, letter('j'))
                                                : !battle.press(letter('j')).empty();
        const bool pointer_helper = id.starts_with("pointer.move-") ||
                                    id.starts_with("pointer.click-") || id == "pointer.hold-left" ||
                                    id == "pointer.let-go";
        if (!answered && (pointer_helper || id == "ui.hud-focus")) {
            app::KeyAccess access;
            access.pointer_keys = pointer_helper;
            battle.battle->apply_access(access);
            if (id == "ui.hud-focus") {
                battle.battle->set_hud_stops({app::HudStop{0, 0, 8, 8, "One"}});
                answered = battle.down(letter('j')).taken && battle.battle->hud_focus() == 0;
            } else {
                const auto down = battle.down(letter('j'));
                battle.wait(100);
                const auto steps = battle.battle->drain_pointer();
                const bool pointed = std::any_of(steps.begin(), steps.end(), [](const auto& step) {
                    return step.dx != 0.F || step.dy != 0.F || step.down.has_value() ||
                           step.up.has_value();
                });
                answered = down.taken || pointed;
            }
        }
        if (!answered)
            std::fprintf(stderr, "%s is listed and nothing answers it\n", bound.id.c_str());
        OA_CHECK(answered);
        ++moved;
    }
    if (elsewhere != read_elsewhere) {
        for (const auto& id : elsewhere)
            if (!read_elsewhere.contains(id))
                std::fprintf(stderr, "extra binding %s\n", std::string(id).c_str());
        for (const auto& id : read_elsewhere)
            if (!elsewhere.contains(id))
                std::fprintf(stderr, "missing binding %s\n", std::string(id).c_str());
    }
    OA_CHECK(elsewhere == read_elsewhere);
    OA_CHECK(!screens.empty());
    OA_CHECK(moved > 40);

    // What only Total Annihilation has. Photo mode's own commands are Kingdoms'.
    for (const auto& bound : stock.battle->bindings().actions) {
        const std::string_view id = bound.id;
        const bool other_game = (id.starts_with("photo.") && !app::photo_command(id)) ||
                                id.starts_with("watch.") || id == "select.clear" ||
                                id == "chat.open-allies" || id == "game.options-dialog" ||
                                id == "ui.quit";
        if (other_game)
            std::fprintf(stderr, "%s is listed\n", bound.id.c_str());
        OA_CHECK(!other_game);
    }

    // A layout that names a command this game has not got takes no key from
    // Kingdoms' commands.
    Battle layout(table, {{"watch.pause", "M"}, {"chat.open", "S"}});
    OA_CHECK(layout.press(letter('m')) == "UnitCommand Move");
    OA_CHECK(layout.asks("chat.open", letter('s')));
    OA_CHECK(layout.press(letter('s')).empty());
}

/// No key of Kingdoms is out of a layout's reach but the ones no game moves: the registry
/// marks those, such as Escape closing the typed line.
///
/// @param table the key table
void nothing_is_locked(const console::UnitKeys& table) {
    const auto rows = app::table_rows(table);
    for (const auto& action : oa::data::input_actions::actions()) {
        const bool locked = app::action_use(rows, action.id) == keys::ActionUse::fixed;
        if (locked)
            std::fprintf(stderr, "%s is locked\n", std::string(action.id).c_str());
        OA_CHECK(!locked);
    }
}

/// The keys the battle asks for itself: the installed ones with no layout, and the
/// player's alone once a layout moves them.
///
/// @param table the key table
void what_the_battle_reads_moves(const console::UnitKeys& table) {
    using keys::Modifier;
    const Key enter = named_key("Enter"), escape = named_key("Escape"), up = named_key("Up");
    const Key shift = placed_key("ShiftLeft"), control = placed_key("ControlLeft");
    const Battle stock(table);
    OA_CHECK(stock.asks("camera.pan-up", up));
    OA_CHECK(stock.asks("chat.open", enter));
    OA_CHECK(stock.asks("chat.open", enter, Modifier::shift));
    OA_CHECK(stock.asks("chat.send", enter));
    OA_CHECK(stock.asks("game.back", escape));
    OA_CHECK(stock.asks("game.back", escape, Modifier::shift));

    const Battle moved(
        table,
        {{"camera.pan-up", "W"},
         {"chat.open", "Y"},
         {"chat.send", "Tab"},
         {"game.back", "B"},
         {"order.queue-modifier", "Z"},
         {"order.force-modifier", "Shift"}}
    );
    const std::array<std::tuple<const char*, Key, Key>, 4> pairs{{
        {"camera.pan-up", letter('w'), up},
        {"chat.open", letter('y'), enter},
        {"chat.send", named_key("Tab"), enter},
        {"game.back", letter('b'), escape},
    }};
    for (const auto& [action, now, before] : pairs) {
        OA_CHECK(moved.asks(action, now));
        OA_CHECK(!moved.asks(action, before));
    }

    // The modifiers, with one key held at a time.
    const auto held = [](const Battle& battle, std::string_view role, int32_t code, Key key) {
        app::BattleKeyboard board;
        board.update(code, true, key.scancode);
        return battle.battle->role_held(role, board);
    };
    namespace menu_keys = app::menu_keys;
    const Key z = letter('z');
    for (const char* role : {"order.queue-modifier", "select.add-modifier", "build.queue-modifier"})
        OA_CHECK(held(stock, role, menu_keys::left_shift, shift));
    OA_CHECK(held(stock, "order.force-modifier", menu_keys::left_ctrl, control));
    OA_CHECK(!held(stock, "order.force-modifier", menu_keys::left_shift, shift));
    OA_CHECK(held(moved, "order.queue-modifier", 'z', z));
    OA_CHECK(!held(moved, "order.queue-modifier", menu_keys::left_shift, shift));
    OA_CHECK(held(moved, "order.force-modifier", menu_keys::left_shift, shift));
    OA_CHECK(!held(moved, "order.force-modifier", menu_keys::left_ctrl, control));
    OA_CHECK(held(moved, "select.add-modifier", menu_keys::left_shift, shift));

    // The touch screen's own buttons hold the same roles wherever the keys are.
    app::BattleKeyboard touch;
    touch.hold_touch(true, false);
    OA_CHECK(moved.battle->role_held("order.queue-modifier", touch));
    OA_CHECK(!moved.battle->role_held("order.force-modifier", touch));
    touch.hold_touch(false, true);
    OA_CHECK(moved.battle->role_held("order.force-modifier", touch));
    OA_CHECK(!moved.battle->role_held("order.queue-modifier", touch));
}

/// A table with a row for the small and the capital letter has one key for a player: the
/// editor shows it once, a move takes both, and Shift with the new key does what Shift
/// with the old one did. Two rows that differ stay two keys.
///
/// @param table the key table, with Move on both letters
void a_letter_and_its_capital_are_one_key(const console::UnitKeys& table) {
    using keys::Modifier;
    const auto chords = [](const Battle& battle, std::string_view action) {
        for (const auto& bound : battle.battle->bindings().actions)
            if (bound.id == action)
                return bound.chords.size();
        return std::size_t{0};
    };
    Battle stock(table);
    OA_CHECK(chords(stock, "order.stop") == 1);
    OA_CHECK(stock.press(letter('s')) == "UnitCommand Stop");
    OA_CHECK(stock.press(letter('s'), Modifier::shift) == "UnitCommand Stop");
    Battle moved(table, {{"order.stop", "J"}});
    OA_CHECK(chords(moved, "order.stop") == 1);
    OA_CHECK(moved.press(letter('j')) == "UnitCommand Stop");
    OA_CHECK(moved.press(letter('j'), Modifier::shift) == "UnitCommand Stop");
    OA_CHECK(moved.press(letter('s')).empty());
    OA_CHECK(moved.press(letter('s'), Modifier::shift).empty());

    auto apart = std::make_unique<console::UnitKeys>();
    add(*apart, 'T', "TrackUnitReverse");
    add(*apart, 't', "TrackUnit");
    Battle split(*apart, {{"camera.follow", "J"}});
    OA_CHECK(split.press(letter('j')) == "TrackUnit");
    OA_CHECK(split.press(letter('t')).empty());
    OA_CHECK(split.press(letter('t'), Modifier::shift) == "TrackUnitReverse");
}

/// The interface setting says which button gives orders until a layout does.
///
/// @param table the key table
void the_interface_moves_the_order_button(const console::UnitKeys& table) {
    constexpr uint8_t left = 1, right = 2, middle = 3;
    const auto command = [](const Battle& battle) {
        for (const auto& bound : battle.battle->bindings().actions)
            if (bound.id == "pointer.command" && !bound.chords.empty())
                return bound.chords.front().chord.button;
        return uint8_t{0};
    };
    Battle stock(table);
    (void)stock.battle->set_scheme(keys::PointerScheme::right_click);
    OA_CHECK(command(stock) == right);
    OA_CHECK(stock.battle->set_scheme(keys::PointerScheme::left_click));
    OA_CHECK(command(stock) == left);
    OA_CHECK(!stock.battle->set_scheme(keys::PointerScheme::left_click));
    Battle moved(table, {{"pointer.command", "MouseMiddle"}});
    (void)moved.battle->set_scheme(keys::PointerScheme::left_click);
    OA_CHECK(command(moved) == middle);
}

/// A sticky Shift lasts for the whole of one click, from its press to its release.
///
/// @param table the key table
void sticky_shift_lasts_one_click(const console::UnitKeys& table) {
    Battle battle(table);
    app::KeyAccess access;
    access.sticky_modifiers = true;
    battle.battle->apply_access(access);
    const Key shift = placed_key("ShiftLeft");
    (void)battle.down(shift);
    (void)battle.wait(40);
    (void)battle.up(shift);
    (void)battle.wait(40);
    const app::BattleKeyboard none;
    const auto queued = [&] { return battle.battle->role_held("order.queue-modifier", none); };
    OA_CHECK(queued());
    keys::InputEvent click;
    click.kind = keys::InputKind::button;
    click.button = 1;
    click.clicks = 1;
    click.down = true;
    OA_CHECK(!battle.battle->take_pointer(click, playing()).taken);
    OA_CHECK(queued());
    click.down = false;
    OA_CHECK(!battle.battle->take_pointer(click, playing()).taken);
    OA_CHECK(queued());
    battle.battle->click_done();
    OA_CHECK(!queued());
}

/// An order a layout puts on a mouse button runs by its press alone.
///
/// @param table the key table
void an_order_on_a_button_runs(const console::UnitKeys& table) {
    Battle battle(table, {{"order.stop", "MouseMiddle"}});
    keys::InputEvent press;
    press.kind = keys::InputKind::button;
    press.button = 3;
    press.clicks = 1;
    press.down = true;
    OA_CHECK(battle.battle->take_pointer(press, playing()).text == "UnitCommand Stop");
    press.down = false;
    OA_CHECK(!battle.battle->take_pointer(press, playing()).taken);
}

/// A battlefield for the shared camera, which reads the commands the battle's
/// table does not.
struct Field {
    [[nodiscard]] oa::app::CameraAdapter adapter() {
        oa::app::CameraAdapter made;
        made.context = this;
        made.play_area = [](void*) { return oa::app::CameraArea{0, 0, 800, 600}; };
        made.shown_map = [](void*) { return std::array<int32_t, 2>{2000, 1500}; };
        made.height_at = [](void*, int32_t, int32_t) { return 0.0F; };
        made.scroll_distance = [](void*, uint64_t) { return 0.0; };
        made.start_view = [](void*) { return std::optional<std::array<int32_t, 2>>{{300, 200}}; };
        return made;
    }
};

/// Presses what a layout gives a command and reports whether the battle runs
/// a command for it or its camera answers.
///
/// @param table the key table
/// @param id the command
/// @param text the key, button or turn it has
/// @return true when something answered
bool battle_answers(const console::UnitKeys& table, const std::string& id, const char* text) {
    Battle battle(table, {{id.c_str(), text}});
    keys::ChordError error;
    const auto chord = keys::parse_chord(text, error);
    OA_CHECK(chord.has_value());
    Field field;
    oa::app::BattleCamera camera(field.adapter());
    camera.configure({});
    camera.use_renderer({.turned_drawable = true});
    camera.use_layout(battle.battle->bindings(), {});
    camera.start_battle();
    // Photo mode reads these. The battle's table and the camera do not.
    // photo.pan is a mouse button; the picture drag reads whichever button it has.
    if (app::photo_command(id)) {
        const auto kind = chord->kind;
        return kind == keys::TriggerKind::character || kind == keys::TriggerKind::named ||
               kind == keys::TriggerKind::place || kind == keys::TriggerKind::mouse;
    }
    if (chord->kind == keys::TriggerKind::mouse)
        return camera.role_button(id) == chord->button;
    if (chord->kind == keys::TriggerKind::wheel) {
        keys::InputEvent turn;
        turn.kind = keys::InputKind::wheel;
        turn.wheel_y = chord->wheel;
        turn.modifiers = chord->modifiers;
        oa::app::CameraPointer pointer;
        pointer.x = 400;
        pointer.y = 300;
        pointer.wheel = turn.wheel_y;
        const float before = camera.state().zoom_target;
        (void)camera.take_wheel(turn, pointer);
        return camera.state().zoom_target != before;
    }
    const bool pointer_helper = id.starts_with("pointer.move-") ||
                                id.starts_with("pointer.click-") || id == "pointer.hold-left" ||
                                id == "pointer.let-go";
    if (pointer_helper) {
        app::KeyAccess access;
        access.pointer_keys = true;
        battle.battle->apply_access(access);
        const auto down = battle.down(letter('j'));
        battle.wait(100);
        const auto steps = battle.battle->drain_pointer();
        if (id.starts_with("pointer.move-"))
            return std::any_of(steps.begin(), steps.end(), [](const auto& step) {
                return step.dx != 0.F || step.dy != 0.F;
            });
        return down.taken;
    }
    if (asked_by_the_battle(id))
        return battle.asks(id, letter('j'));
    return !battle.press(letter('j')).empty() || camera.take_action(id, nullptr);
}

/// Every command the editor offers for the battle is given a new key, or a
/// button or a turn where it takes no key, and answers it. The windows'
/// commands are pressed in the windows (oa_screens_test.cpp).
///
/// @param table the key table
void editor_keys(const console::UnitKeys& table) {
    namespace editor = oa::ui::key_editor;
    namespace actions = oa::data::input_actions;
    editor::EditorInputs inputs;
    auto rows = app::table_rows(table);
    auto game = app::game_keys(rows);
    inputs.game = std::move(game.table);
    inputs.mod = std::move(game.menus);
    inputs.action_context = &rows;
    inputs.action_use = [](void* context, std::string_view id, keys::PointerScheme) {
        return app::action_use(*static_cast<std::vector<app::TableRow>*>(context), id);
    };
    const editor::Editor stock(inputs);
    // Queue orders can be a key that stays on, as any modifier of Total Annihilation can.
    OA_CHECK(stock.details("order.queue-modifier").latch_offered);
    std::size_t pressed = 0;
    for (const auto& row : stock.rows("all", editor::Filter::all, "")) {
        if (row.read_only || row.id.starts_with("ui."))
            continue;
        bool taken = false;
        for (const char* text : {"J", "MouseBack", "Alt+WheelUp", "Alt+WheelDown"}) {
            keys::ChordError error;
            const auto chord = keys::parse_chord(text, error);
            OA_CHECK(chord.has_value());
            const auto* action = actions::find(row.id);
            // A command a key works may take a button or a turn as well.
            if (taken && (!action || action->kind != actions::Kind::wheel))
                break;
            editor::Editor draft(stock);
            // Escape stays on Cancel chat beside a key of the player's.
            std::vector<keys::Chord> chords{chord.value()};
            if (row.id == "chat.cancel")
                chords.insert(chords.begin(), keys::parse_chord("Escape", error).value());
            if (!draft.set_chords(row.id, chords))
                continue;
            taken = true;
            const bool answered = battle_answers(table, row.id, text);
            if (!answered)
                std::fprintf(stderr, "No answer for %s on %s\n", row.id.c_str(), text);
            OA_CHECK(answered);
        }
        if (!taken)
            std::fprintf(stderr, "%s takes nothing\n", row.id.c_str());
        OA_CHECK(taken);
        ++pressed;
    }
    OA_CHECK(pressed > 40);

    // Take photo, the shutter and a step back are Kingdoms' commands, on the
    // same keys as the shared layout. Information is not a screen here.
    OA_CHECK(stock.accepts_binding("photo.capture"));
    OA_CHECK(stock.accepts_binding("photo.shutter-back"));
    OA_CHECK(stock.accepts_binding("photo.step-back"));
    OA_CHECK(!stock.accepts_binding("ui.screen-info"));
    const auto capture = stock.details("photo.capture");
    OA_CHECK(capture.chords.size() == 2);

    // A layout shared between the games moves Open chat here too. Selecting the
    // type on screen is a Kingdoms command, so a mouse button for it is kept.
    // A key is not: that command takes a button. A command only the other
    // game has is not kept. Take photo is already Kingdoms', so this paste
    // does not name it.
    constexpr std::string_view text = "# oakeys bindings, base oa-default\n"
                                      "order.stop: [J]\n"
                                      "order.move: [K]\n"
                                      "chat.open: [T]\n"
                                      "pointer.select-type-on-screen: [\"MouseBack:double\"]\n"
                                      "ui.screen-info: [F3]\n";
    const auto preview =
        editor::paste_preview(stock, {reinterpret_cast<const uint8_t*>(text.data()), text.size()});
    OA_CHECK(preview.problems.empty());
    OA_CHECK(preview.changes == 4);
    OA_CHECK(preview.rows.size() == 4);

    // A saved key for a command no longer offered survives an unrelated edit.
    keys::ChordError error;
    const auto original = keys::parse_chord("F3", error).value();
    inputs.own.bindings.push_back({.action = "ui.screen-info", .chords = {original}});
    editor::Editor saved(inputs);
    const auto changed = keys::parse_chord("J", error).value();
    OA_CHECK(saved.set_chords("order.stop", {changed}));
    const auto result = saved.result();
    OA_CHECK(std::ranges::any_of(result.manifest.bindings, [](const auto& binding) {
        return binding.action == "ui.screen-info" && binding.chords.size() == 1 &&
               binding.chords.front().text == "F3";
    }));
}

/// A group's key centres on a second press of that same group, and on every
/// press only when the group is already the selection.
void a_group_key_centres_only_when_asked() {
    using Centre = oa::ui::engine_settings::GroupKeysCentre;
    using Move = oa::app::GroupViewMove;
    oa::app::GroupKeyMemory memory;
    // Group 1 then group 2 within the time leaves the view where it is.
    OA_CHECK(
        oa::app::decide_group_view_move(Centre::double_press, 1, 1000, 500, memory) == Move::never
    );
    OA_CHECK(
        oa::app::decide_group_view_move(Centre::double_press, 2, 1200, 500, memory) == Move::never
    );
    OA_CHECK(!oa::app::group_view_moves(Move::never, true));
    memory = {};
    OA_CHECK(
        oa::app::decide_group_view_move(Centre::double_press, 1, 2000, 500, memory) == Move::never
    );
    OA_CHECK(memory.squad == 1);
    OA_CHECK(
        oa::app::decide_group_view_move(Centre::double_press, 1, 2400, 500, memory) == Move::always
    );
    OA_CHECK(oa::app::group_view_moves(Move::always, false));
    OA_CHECK(memory.squad == 0);
    OA_CHECK(
        oa::app::decide_group_view_move(Centre::double_press, 1, 2500, 500, memory) == Move::never
    );
    // Zero is 500 ms. The press on that limit moves; the next millisecond does not.
    memory = {};
    OA_CHECK(oa::app::decide_group_view_move(Centre::double_press, 3, 0, 0, memory) == Move::never);
    OA_CHECK(
        oa::app::decide_group_view_move(Centre::double_press, 3, 500, 0, memory) == Move::always
    );
    memory = {};
    OA_CHECK(oa::app::decide_group_view_move(Centre::double_press, 3, 0, 0, memory) == Move::never);
    OA_CHECK(
        oa::app::decide_group_view_move(Centre::double_press, 3, 501, 0, memory) == Move::never
    );
    memory = {};
    OA_CHECK(
        oa::app::decide_group_view_move(Centre::double_press, 4, 1000, 200, memory) == Move::never
    );
    OA_CHECK(
        oa::app::decide_group_view_move(Centre::double_press, 4, 1201, 200, memory) == Move::never
    );
    memory = {7, 50};
    OA_CHECK(
        oa::app::decide_group_view_move(Centre::every_press, 4, 9000, 500, memory) ==
        Move::when_selected
    );
    OA_CHECK(memory.squad == 0);
    OA_CHECK(oa::app::group_view_moves(Move::when_selected, true));
    OA_CHECK(!oa::app::group_view_moves(Move::when_selected, false));
    memory = {1, 1};
    OA_CHECK(oa::app::decide_group_view_move(Centre::never, 1, 2, 500, memory) == Move::never);
    OA_CHECK(memory.squad == 0 && memory.time_ms == 0);
}

/// The battle panels, the black past the map, the window's edge and a lost
/// focus follow the rows.
void the_rows_move_the_view_and_the_pointer() {
    OA_CHECK(oa::app::hud_panel_scale(640, 480, true) == 1);
    OA_CHECK(oa::app::hud_panel_scale(640, 480, false) == 1);
    OA_CHECK(oa::app::hud_panel_scale(1920, 1080, true) == 2);
    OA_CHECK(oa::app::hud_panel_scale(1920, 1080, false) == 1);
    OA_CHECK(oa::app::hud_panel_scale(1280, 960, true) == 2);

    const auto twice = oa::app::hud_window(1920, 1080, true);
    OA_CHECK(twice.scale == 2);
    OA_CHECK(twice.layout_width == 960 && twice.layout_height == 540);
    OA_CHECK(twice.layout_width >= 640 && twice.layout_height >= 480);
    OA_CHECK(twice.play_width == 1920 - 256 && twice.play_height == 1080 - 96);
    const auto unchanged = oa::app::hud_window(640, 480, true);
    OA_CHECK(unchanged.scale == 1);
    OA_CHECK(unchanged.layout_width == 640 && unchanged.layout_height == 480);
    OA_CHECK(unchanged.play_width == 640 - 128 && unchanged.play_height == 480 - 48);
    const auto mid = oa::app::hud_window(1280, 960, true);
    OA_CHECK(mid.scale == 2);
    OA_CHECK(mid.layout_width == 640 && mid.layout_height == 480);

    // A press on an enlarged build picture, an order and the small map lands
    // in that control. The battle maps the pointer this way before the build
    // picture, the order and the small map act.
    struct Box {
        int32_t x;
        int32_t y;
        int32_t width;
        int32_t height;

        [[nodiscard]] bool holds(int32_t column, int32_t row) const noexcept {
            return column >= x && row >= y && column < x + width && row < y + height;
        }
    };

    const Box build{100, 400, 32, 32};
    const Box order{800, 500, 40, 24};
    const Box small_map{833, 1, 126, 126};
    const auto drawn = [&](int32_t column, int32_t row) {
        return build.holds(column, row) || order.holds(column, row) || small_map.holds(column, row);
    };
    int32_t x = build.x * 2 + 3;
    int32_t y = build.y * 2 + 5;
    OA_CHECK(oa::app::map_laid_hud_pointer(x, y, twice, drawn));
    OA_CHECK(build.holds(x, y));
    OA_CHECK(!order.holds(x, y) && !small_map.holds(x, y));
    x = order.x * 2 + 7;
    y = order.y * 2 + 4;
    OA_CHECK(oa::app::map_laid_hud_pointer(x, y, twice, drawn));
    OA_CHECK(order.holds(x, y));
    x = small_map.x * 2 + 11;
    y = small_map.y * 2 + 9;
    OA_CHECK(oa::app::map_laid_hud_pointer(x, y, twice, drawn));
    OA_CHECK(small_map.holds(x, y));
    x = 40;
    y = 40;
    OA_CHECK(!oa::app::map_laid_hud_pointer(x, y, twice, drawn));
    OA_CHECK(x == 40 && y == 40);
    x = build.x * 2 + 3;
    y = build.y * 2 + 5;
    OA_CHECK(!oa::app::map_laid_hud_pointer(x, y, unchanged, drawn));
    OA_CHECK(x == build.x * 2 + 3 && y == build.y * 2 + 5);

    const auto held = oa::app::past_edge_margin(0, 0, 0, 0, 1.0F);
    OA_CHECK(held.left == 0 && held.top == 0 && held.right == 0 && held.bottom == 0);
    const auto past = oa::app::past_edge_margin(-10, 0, 0, 0, 1.0F);
    OA_CHECK(past.left == 10 && past.top == 0 && past.right == 0 && past.bottom == 0);
    // The same gap at zoom 2 is twice the screen pixels, so the band stays
    // the same fraction of the battlefield.
    const auto zoomed = oa::app::past_edge_margin(-10, 0, 0, 0, 2.0F);
    OA_CHECK(zoomed.left == 20 && zoomed.top == 0 && zoomed.right == 0 && zoomed.bottom == 0);
    // The ground moves away from the black side, whichever side that is.
    OA_CHECK(zoomed.across() == 20 && zoomed.down() == 0);
    const auto far_corner = oa::app::past_edge_margin(110, 215, 100, 200, 2.0F);
    OA_CHECK(far_corner.right == 20 && far_corner.bottom == 30);
    OA_CHECK(far_corner.across() == -20 && far_corner.down() == -30);

    using Edge = oa::ui::engine_settings::WindowEdge;
    oa::app::WindowEdgeAsk ask{.mode = Edge::free, .battlefield = true};
    OA_CHECK(oa::app::window_edge_grab(ask) == oa::app::EdgeGrab::none);
    ask.mode = Edge::capture;
    OA_CHECK(oa::app::window_edge_grab(ask) == oa::app::EdgeGrab::capture);
    ask.waiting_for_click = true;
    OA_CHECK(oa::app::window_edge_grab(ask) == oa::app::EdgeGrab::none);
    ask = {.mode = Edge::sticky, .battlefield = true, .stickiness = 10, .sticky_holding = true};
    OA_CHECK(oa::app::window_edge_grab(ask) == oa::app::EdgeGrab::confine);
    ask.stickiness = 0;
    OA_CHECK(oa::app::window_edge_grab(ask) == oa::app::EdgeGrab::none);
    ask.stickiness = 10;
    ask.sticky_holding = false;
    OA_CHECK(oa::app::window_edge_grab(ask) == oa::app::EdgeGrab::none);
    ask.sticky_holding = true;
    ask.battlefield = false;
    OA_CHECK(oa::app::window_edge_grab(ask) == oa::app::EdgeGrab::none);

    oa::app::AwayFacts solo{.pause_chosen = true, .match_shown = true};
    OA_CHECK(oa::app::away_action(solo) == oa::app::AwayAction::pause);
    solo.pause_chosen = false;
    OA_CHECK(oa::app::away_action(solo) == oa::app::AwayAction::keep_playing);
    solo.pause_chosen = true;
    solo.network = true;
    OA_CHECK(oa::app::away_action(solo) == oa::app::AwayAction::none);
}

/// Slow keys hold a command back until the key has been down long enough.
void slow_keys_wait(const console::UnitKeys& table) {
    Battle battle(table);
    app::KeyAccess access;
    access.slow_keys_ms = 200;
    battle.battle->apply_access(access);
    OA_CHECK(battle.down(letter('s')).text.empty());
    OA_CHECK(battle.wait(199).text.empty());
    OA_CHECK(battle.wait(1).text == "UnitCommand Stop");
}

/// Bounce keys ignore a second press that follows too soon.
void bounce_keys_drop_the_second_press(const console::UnitKeys& table) {
    Battle battle(table);
    app::KeyAccess access;
    access.bounce_keys_ms = 300;
    battle.battle->apply_access(access);
    OA_CHECK(battle.down(letter('s')).text == "UnitCommand Stop");
    OA_CHECK(battle.up(letter('s')).text.empty());
    OA_CHECK(battle.down(letter('s')).text.empty());
    OA_CHECK(battle.up(letter('s')).text.empty());
    OA_CHECK(battle.wait(301).text.empty());
    OA_CHECK(battle.down(letter('s')).text == "UnitCommand Stop");
}

/// A tapped Shift applies to the next key, which is not itself held with Shift.
void sticky_shift_applies_to_the_next_key(const console::UnitKeys& table) {
    Battle battle(table, {{"game.speed-up", "Shift+A"}});
    app::KeyAccess access;
    access.sticky_modifiers = true;
    battle.battle->apply_access(access);
    const Key shift = placed_key("ShiftLeft");
    OA_CHECK(battle.down(shift).text.empty());
    OA_CHECK(battle.wait(40).text.empty());
    OA_CHECK(battle.up(shift).text.empty());
    OA_CHECK(battle.wait(40).text.empty());
    OA_CHECK(battle.press(letter('a')) == "IncreaseSpeed");
}

/// Hold to confirm waits out the long press before self-destruct runs.
void hold_to_confirm_waits(const console::UnitKeys& table) {
    Battle plain(table, {{"order.self-destruct", "J"}});
    OA_CHECK(plain.down(letter('j')).text == "SelfDestruct");
    Battle battle(table, {{"order.self-destruct", "J"}});
    app::KeyAccess access;
    access.hold_to_confirm = true;
    access.long_press_ms = 400;
    battle.battle->apply_access(access);
    OA_CHECK(battle.down(letter('j')).text.empty());
    OA_CHECK(battle.wait(399).text.empty());
    OA_CHECK(battle.wait(1).text == "SelfDestruct");
}

/// A chosen repeat delay and rate replace the platform's own repeats.
void custom_repeat_replaces_the_platform(const console::UnitKeys& table) {
    Battle battle(table);
    app::KeyAccess access;
    access.repeat_delay_ms = 200;
    access.repeat_rate = 10;
    battle.battle->apply_access(access);
    OA_CHECK(battle.down(equals).text == "IncreaseSpeed");
    OA_CHECK(battle.down(equals, 0, true).text.empty());
    OA_CHECK(battle.wait(200).text == "IncreaseSpeed");
    OA_CHECK(battle.wait(100).text == "IncreaseSpeed");
}

/// Pointer keys move the pointer only while the setting is on.
void pointer_keys_move(const console::UnitKeys& table) {
    Battle off(table, {{"pointer.move-up", "J"}});
    OA_CHECK(off.down(letter('j')).text.empty());
    OA_CHECK(off.wait(100).text.empty());
    OA_CHECK(off.battle->drain_pointer().empty());
    Battle battle(table, {{"pointer.move-up", "J"}});
    app::KeyAccess access;
    access.pointer_keys = true;
    battle.battle->apply_access(access);
    const auto down = battle.down(letter('j'));
    OA_CHECK(down.taken);
    OA_CHECK(down.text.empty());
    OA_CHECK(battle.wait(100).text.empty());
    const auto steps = battle.battle->drain_pointer();
    OA_CHECK(std::any_of(steps.begin(), steps.end(), [](const auto& step) {
        return step.dy < 0.F;
    }));
}

/// The order wheel turns a short press into a click, a longer move into a drag,
/// and a still hold into the ring.
void order_wheel_decides(const console::UnitKeys& table) {
    app::KeyAccess access;
    access.order_wheel = 1;
    access.drag_threshold = 32;
    access.long_press_ms = 500;
    Battle click(table);
    click.battle->apply_access(access);
    OA_CHECK(click.battle->note_wheel(3, 1, 10, 20).swallow);
    OA_CHECK(!click.battle->note_wheel(3, 0, 42, 20).pass_drag);
    OA_CHECK(click.battle->note_wheel(3, 2, 42, 20).pass_click);
    Battle drag(table);
    drag.battle->apply_access(access);
    OA_CHECK(drag.battle->note_wheel(3, 1, 0, 0).swallow);
    OA_CHECK(drag.battle->note_wheel(3, 0, 33, 0).pass_drag);
    Battle ring(table);
    ring.battle->apply_access(access);
    OA_CHECK(ring.battle->note_wheel(3, 1, 5, 5).swallow);
    OA_CHECK(ring.wait(500).text.empty());
    OA_CHECK(ring.battle->tick_wheel().open);
    access.drag_threshold = 40;
    ring.battle->apply_access(access);
    OA_CHECK(ring.battle->drag_ticks() == 31);
}

/// Focus the panel's buttons walks the stops it was given.
void hud_focus_walks_the_stops(const console::UnitKeys& table) {
    Battle battle(table, {{"ui.hud-focus", "J"}});
    battle.battle->set_hud_stops(
        {app::HudStop{0, 0, 10, 10, "One"}, app::HudStop{40, 0, 10, 10, "Two"}}
    );
    OA_CHECK(battle.down(letter('j')).taken);
    OA_CHECK(battle.battle->hud_focus() == 0);
    const Key tab = named_key("Tab");
    OA_CHECK(battle.down(tab).taken);
    OA_CHECK(battle.battle->hud_focus() == 1);
    const Key enter = named_key("Enter");
    OA_CHECK(battle.down(enter).taken);
    OA_CHECK(battle.battle->hud_focus() == -1);
    const auto pressed = battle.battle->take_hud_press();
    OA_CHECK(pressed.has_value() && pressed->name == "Two");
}

/// The rows the checks above press, numbered as the table numbers them.
std::unique_ptr<console::UnitKeys> small_table() {
    auto table = std::make_unique<console::UnitKeys>();
    add(*table, '+', "IncreaseSpeed");
    add(*table, '-', "DecreaseSpeed");
    add(*table, '1', "RetrieveSquad 1");
    add(*table, '=', "IncreaseSpeed");
    add(*table, 'N', "MoveToNextUnit");
    add(*table, 'S', "UnitCommand Stop");
    add(*table, '_', "DecreaseSpeed");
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

/// A hack's keys are the battle's only while the hack is on.
void whiteboard_keys_follow_the_hack(const console::UnitKeys& table) {
    Battle battle(table);
    const auto drawn = [&] {
        return std::ranges::any_of(battle.battle->bindings().actions, [](const auto& bound) {
            return bound.id == "whiteboard.draw" && !bound.chords.empty();
        });
    };
    OA_CHECK(!drawn());
    battle.battle->set_hacks({"ui.whiteboard"});
    OA_CHECK(drawn());
    battle.battle->set_hacks({});
    OA_CHECK(!drawn());
}

int main(int argc, char** argv) {
    auto table = small_table();
    const bool installed = argc > 1 && std::string_view(argv[1]) == "--installed";
    if (installed) {
        const auto folder = oa::test::require_kingdoms_game_directory("the installed key table");
        const oa::AssetStore store(folder);
        *table = {};
        console::tdf_load_keys(*table, store);
        OA_CHECK(table->count == 152);
        named_actions(*table);
    } else {
        digits_as_the_original();
        symbols_of_another_keyboard();
        more_keys_than_an_action_keeps();
        actions_the_table_leaves_out(*table);
        a_group_key_centres_only_when_asked();
        the_rows_move_the_view_and_the_pointer();
    }
    editor_keys(*table);
    every_press(*table, installed);
    moved_actions(*table);
    every_listed_action_is_answered(*table);
    nothing_is_locked(*table);
    what_the_battle_reads_moves(*table);
    a_letter_and_its_capital_are_one_key(*table);
    the_interface_moves_the_order_button(*table);
    sticky_shift_lasts_one_click(*table);
    an_order_on_a_button_runs(*table);
    held_keys(*table);
    slow_keys_wait(*table);
    bounce_keys_drop_the_second_press(*table);
    sticky_shift_applies_to_the_next_key(*table);
    hold_to_confirm_waits(*table);
    custom_repeat_replaces_the_platform(*table);
    pointer_keys_move(*table);
    order_wheel_decides(*table);
    hud_focus_walks_the_stops(*table);
    whiteboard_keys_follow_the_hack(*table);
    return oa::test::check_exit_status();
}
