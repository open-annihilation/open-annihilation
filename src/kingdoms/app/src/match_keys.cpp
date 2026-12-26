// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_keys.hpp"
#include "menu_controls.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/sim/core.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/ui/key_bindings/tags.hpp"
#include "oa/ui/key_editor/text.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace oa::kingdoms::app {
namespace {
namespace input = oa::ui::key_bindings;
using input::ControlKey;
using input::VirtualKey;

struct DeviceKey {
    int32_t code{};
    VirtualKey key{};
};

constexpr DeviceKey keys[] = {
    {menu_keys::left, VirtualKey::left},
    {menu_keys::up, VirtualKey::up},
    {menu_keys::right, VirtualKey::right},
    {menu_keys::down, VirtualKey::down},
    {' ', VirtualKey::space},
    {menu_keys::left_ctrl, VirtualKey::control},
    {menu_keys::right_ctrl, VirtualKey::control},
    {menu_keys::left_shift, VirtualKey::shift},
    {menu_keys::right_shift, VirtualKey::shift},
    {menu_keys::left_alt, VirtualKey::alt},
    {menu_keys::right_alt, VirtualKey::alt}
};

/// A command that does what one action does, and that action.
struct CommandAction {
    std::string_view command{};
    std::string_view action{};
};

constexpr CommandAction command_actions[] = {
    {"UnitCommand Move", "order.move"},
    {"UnitCommand Stop", "order.stop"},
    {"UnitCommand Patrol", "order.patrol"},
    {"UnitCommand Attack", "order.attack"},
    {"UnitCommand Guard", "order.guard"},
    {"UnitCommand Load", "order.load"},
    {"UnitCommand Unload", "order.unload"},
    {"UnitCommand ToggleCloak", "order.cloak"},
    // It readies a unit's third weapon, as the D-gun's key arms the commander's.
    {"UnitCommand SpecialWeapon", "order.dgun"},
    {"SelfDestruct", "order.self-destruct"},
    {"TogglePause", "game.pause"},
    {"F2Menu", "game.menu"},
    {"IncreaseSpeed", "game.speed-up"},
    {"DecreaseSpeed", "game.speed-down"},
    {"ToggleDamageBars", "game.health-bars"},
    {"ClearChat", "game.clear-messages"},
    {"MoveToNextUnit", "camera.next-unit"},
    {"MoveToLastReport", "camera.next-report"},
    {"TrackUnit", "camera.follow"},
    {"TrackUnitReverse", "camera.follow-previous"},
    {"SelectAllUnits", "select.all"},
    {"SelectUnitsOnScreen", "select.on-screen"},
    {"SelectAllUnitsSelectedType", "select.same-type"},
};

/// A command that takes a number, the action's id up to the number, and the
/// highest number an action has.
struct NumberedAction {
    std::string_view command{};
    std::string_view action{};
    int32_t most{};
};

constexpr NumberedAction numbered_actions[] = {
    {"CreateSquad", "group.assign-", 9},
    {"RetrieveSquad", "group.select-", 9},
    {"RetrieveSquadAdd", "group.add-", 9},
    {"MapBookmarkStore", "camera.bookmark-set-", 4},
    {"MapBookmarkRetrieve", "camera.bookmark-go-", 4},
};

/// The camera actions whose chords the battle reads.
constexpr std::array<std::string_view, 17> camera_actions{
    "pointer.camera-orbit",
    "camera.zoom-in",
    "camera.zoom-out",
    "camera.classic-view",
    "camera.unlocked",
    "camera.zoom-in-key",
    "camera.zoom-out-key",
    "camera.zoom-reset",
    "camera.next-report",
    "camera.bookmark-set-1",
    "camera.bookmark-set-2",
    "camera.bookmark-set-3",
    "camera.bookmark-set-4",
    "camera.bookmark-go-1",
    "camera.bookmark-go-2",
    "camera.bookmark-go-3",
    "camera.bookmark-go-4",
};

constexpr std::string_view select_command = "SelectUnits";
constexpr std::string_view select_add_command = "SelectUnitsAdd";
constexpr std::string_view select_add_screen_command = "SelectUnitsOnScreenAdd";
constexpr std::string_view blanks = " \t";

/// Splits the first word from a text.
///
/// @param[in,out] text the text, left without the word and the blanks round it
/// @return the word, or empty
std::string_view take_word(std::string_view& text) {
    text.remove_prefix(std::min(text.find_first_not_of(blanks), text.size()));
    const auto word = text.substr(0, text.find_first_of(blanks));
    text.remove_prefix(word.size());
    text.remove_prefix(std::min(text.find_first_not_of(blanks), text.size()));
    text = text.substr(0, text.find_last_not_of(blanks) + 1);
    return word;
}

/// Returns the first of a row's commands.
std::string_view first_command(std::string_view text) {
    return text.substr(0, text.find(','));
}

/// Returns the words a row selects units by, or empty when it names none.
std::string_view selected_words(std::string_view text) {
    auto words = first_command(text);
    const auto command = take_word(words);
    return same_name(command, select_command) || same_name(command, select_add_command)
               ? words
               : std::string_view{};
}

/// Returns the action a row's first command is, or empty when none is.
std::string action_of(std::string_view text) {
    auto rest = first_command(text);
    const auto command = take_word(rest);
    if (const auto words = selected_words(text); !words.empty())
        return input::tag_action_id(words);
    if (rest.empty() && same_name(command, select_add_screen_command))
        return "select.on-screen";
    for (const auto& known : command_actions) {
        auto argument = known.command;
        if (same_name(take_word(argument), command) && same_name(argument, rest))
            return std::string(known.action);
    }
    const auto number = take_word(rest);
    for (const auto& known : numbered_actions)
        if (same_name(known.command, command) && number.size() == 1 && number[0] >= '1' &&
            number[0] <= '0' + known.most)
            return std::string(known.action) + std::string(number);
    return {};
}

/// Returns the plain command of an action.
///
/// @param rows the table's rows, which spell the words units are selected by
/// @param action the action
/// @return the command, or empty for an action Kingdoms does not have
std::string plain_command(std::span<const TableRow> rows, std::string_view action) {
    for (const auto& known : command_actions)
        if (known.action == action)
            return std::string(known.command);
    for (const auto& known : numbered_actions)
        if (action.starts_with(known.action))
            return std::string(known.command) + ' ' +
                   std::string(action.substr(known.action.size()));
    for (const auto& row : rows)
        if (const auto words = selected_words(row.text); row.action == action && !words.empty())
            return std::string(select_command) + ' ' + std::string(words);
    return {};
}

/// Finds the key the installed table numbers with a code: the one with the
/// fewest modifiers, since the numbering passes over some of them.
///
/// @param code the number
/// @return the key, or nothing for a number no key of a keyboard gives
std::optional<input::Chord> chord_of(int32_t code) {
    constexpr uint8_t held[] = {
        0,
        input::Modifier::shift,
        input::Modifier::ctrl,
        input::Modifier::ctrl | input::Modifier::shift,
        input::Modifier::alt,
        input::Modifier::alt | input::Modifier::shift
    };
    const auto numbered = [&](int32_t key, uint8_t modifiers) {
        return ui::screens_options::battle_binding_code(
                   key,
                   (modifiers & input::Modifier::shift) != 0,
                   (modifiers & input::Modifier::ctrl) != 0,
                   (modifiers & input::Modifier::alt) != 0
               ) == code;
    };
    static_assert(menu_keys::f1 == ui::screens_options::function_key_1);
    constexpr int32_t first_character = '!', last_character = 0xff;
    for (const uint8_t modifiers : held) {
        input::Chord chord;
        chord.modifiers = modifiers;
        for (const auto& named : input::named_keys())
            if (numbered(static_cast<int32_t>(named.key_code), modifiers)) {
                chord.kind = input::TriggerKind::named;
                chord.named = static_cast<uint8_t>(named.id);
                chord.scancode = named.scancode;
                return chord;
            }
        for (int32_t key = first_character; key <= last_character; ++key) {
            // A key's events carry the small letter.
            if ((key >= 'A' && key <= 'Z') || !numbered(key, modifiers))
                continue;
            const bool letter = key >= 'a' && key <= 'z';
            chord.kind = input::TriggerKind::character;
            chord.character = static_cast<char32_t>(letter ? key - 'a' + 'A' : key);
            return chord;
        }
    }
    return std::nullopt;
}

/// Tells whether an action event starts its action.
bool starts_action(input::Phase phase) {
    return phase == input::Phase::pressed || phase == input::Phase::repeated ||
           phase == input::Phase::double_press || phase == input::Phase::held;
}
} // namespace

bool held_key(int32_t code, input::AsyncKeyState state, void* context) {
    ControlKey control;
    switch (code) {
    case 0x193:
        control = ControlKey::left;
        break;
    case 0x194:
        control = ControlKey::up;
        break;
    case 0x195:
        control = ControlKey::right;
        break;
    case 0x196:
        control = ControlKey::down;
        break;
    case 0x20:
        control = ControlKey::space;
        break;
    case 0x198:
        control = ControlKey::shift;
        break;
    case 0x199:
        control = ControlKey::control;
        break;
    default:
        return false;
    }
    if (!state)
        sim::core::not_implemented("key state");
    return input::control_key_down(static_cast<int32_t>(control), state, context);
}

void BattleKeyboard::update(int32_t keycode, bool down) noexcept {
    static_assert(std::size(keys) == std::tuple_size_v<decltype(pressed)>);
    for (std::size_t i = 0; i < pressed.size(); ++i)
        if (keys[i].code == keycode)
            pressed[i] = down;
}

bool BattleKeyboard::pressed_key(VirtualKey key) const noexcept {
    for (std::size_t i = 0; i < pressed.size(); ++i)
        if (keys[i].key == key && pressed[i])
            return true;
    return false;
}

bool BattleKeyboard::alt_down() const noexcept {
    return pressed_key(VirtualKey::alt);
}

bool BattleKeyboard::held(int32_t code) {
    return held_key(
        code,
        [](void* context, VirtualKey key) -> uint16_t {
            const auto& keyboard = *static_cast<BattleKeyboard*>(context);
            return keyboard.pressed_key(key) ? input::kAsyncKeyHeld : 0;
        },
        this
    );
}

int32_t table_key(const input::InputEvent& event, const input::KeyboardMap& keyboard) {
    if (event.modifiers == input::Modifier::shift &&
        keyboard.event_key_code(event.scancode) == event.key_code)
        if (const char32_t symbol = keyboard.shifted(event.scancode))
            return static_cast<int32_t>(symbol);
    return static_cast<int32_t>(event.key_code);
}

std::vector<TableRow> table_rows(const ui::console::UnitKeys& table) {
    std::vector<TableRow> rows;
    rows.reserve(table.count);
    for (std::size_t i = 0; i < table.count; ++i) {
        const auto& key = table.rows[i];
        const auto chord = chord_of(key.code);
        if (!chord)
            continue;
        const std::string_view text = key.command;
        auto action = action_of(text);
        if (action.empty())
            action = text;
        rows.push_back({key.code, *chord, std::move(action), std::string(text), true});
    }
    return rows;
}

std::span<const oa::ui::key_editor::ActionWords> action_words() {
    namespace words = oa::ui::key_editor::words;
    static constexpr oa::ui::key_editor::ActionWords own[] = {
        {"order.dgun", words::special_weapon, words::special_weapon_does},
        {"select.tag-attack", words::select_attackers},
        {"select.tag-ballistic", words::select_ballistic},
        {"select.tag-boat", words::select_boats},
        {"select.tag-builder", words::select_builder_units},
        {"select.tag-factory", words::select_factory_units},
        {"select.tag-fly", words::select_flying},
        {"select.tag-magic", words::select_magic},
        {"select.tag-melee", words::select_melee},
        {"select.tag-monarch", words::select_monarch},
        {"select.tag-naval", words::select_naval},
        {"select.tag-troops", words::select_troops},
    };
    return own;
}

oa::app::GameKeys game_keys(std::span<const TableRow> rows) {
    oa::app::GameKeys keys;
    keys.table.bindings.reserve(rows.size());
    for (const auto& row : rows) {
        keys.table.bindings.push_back({.action = row.action, .chords = {row.chord}});
        const std::string words(selected_words(row.text));
        auto& tags = keys.menus.tags;
        if (!words.empty() && std::find(tags.begin(), tags.end(), words) == tags.end())
            tags.push_back(words);
    }
    return keys;
}

std::string battle_command(
    std::span<const TableRow> rows, std::string_view action, const input::BoundChord& chord
) {
    if (chord.step == input::Step::game)
        for (const auto& row : rows)
            if (row.action == action && row.chord == chord.chord)
                return row.text;
    const auto plain = plain_command(rows, action);
    if (plain.empty())
        return {};
    for (const auto& row : rows) {
        auto first = first_command(row.text);
        first = first.substr(0, first.find_last_not_of(blanks) + 1);
        if (row.action == action && same_name(first, plain))
            return row.text;
    }
    return plain;
}

bool camera_reads(std::string_view action) {
    return std::ranges::find(camera_actions, action) != camera_actions.end();
}

input::ActionUse action_use(std::span<const TableRow> rows, std::string_view action) {
    using input::ActionUse;
    // The battle reads the keys of these itself, so a layout does not move them.
    static constexpr std::string_view fixed[] = {
        "camera.pan-up",
        "camera.pan-down",
        "camera.pan-left",
        "camera.pan-right",
        "game.back",
        "chat.open",
        "chat.send",
        "chat.cancel",
        "order.queue-modifier",
        "order.force-modifier",
        "select.add-modifier",
        "build.queue-modifier",
        "build.add",
        "build.remove",
        "pointer.select",
        "pointer.command",
        "pointer.minimap-jump",
        "pointer.minimap-scroll",
        "ui.full-screen",
    };
    if (std::ranges::find(fixed, action) != std::end(fixed))
        return ActionUse::fixed;
    // The shared camera reads the two pans, and the engine's layer the others.
    static constexpr std::string_view shared[] = {
        "pointer.pan", "pointer.camera-pan", "ui.keys-overlay", "ui.settings"
    };
    // No window of this game answers Yes, No or Information.
    const bool screen = action.starts_with("ui.screen-") && action != "ui.screen-yes" &&
                        action != "ui.screen-no" && action != "ui.screen-info";
    const bool answered = std::ranges::find(shared, action) != std::end(shared) || screen ||
                          camera_reads(action) || !plain_command(rows, action).empty();
    return answered ? ActionUse::bound : ActionUse::none;
}

void BattleKeys::use(
    input::LoadedKeys loaded,
    input::Platform platform,
    const ui::console::UnitKeys& table,
    input::PointerScheme scheme,
    const input::KeyboardMap& keyboard
) {
    rows_ = table_rows(table);
    resolver_.set_layouts(std::move(loaded));
    input::ResolverFacts facts;
    facts.keyboard = &keyboard;
    facts.platform = platform;
    facts.scheme = scheme;
    facts.game_generation = ++generation_;
    facts.game_context = this;
    facts.game_keys = [](void* context, input::Layout& layout, input::ModData& menus) {
        auto keys = game_keys(static_cast<BattleKeys*>(context)->rows_);
        layout = std::move(keys.table);
        menus = std::move(keys.menus);
    };
    facts.action_use = [](void* context, std::string_view action, input::PointerScheme) {
        return app::action_use(static_cast<BattleKeys*>(context)->rows_, action);
    };
    facts.now_ms = now_ms_;
    (void)resolver_.update(facts);
    layout_held_.clear();

    const auto& resolved = bindings();
    for (auto& row : rows_) {
        row.kept = std::any_of(
            resolved.reserved.begin(),
            resolved.reserved.end(),
            [&](const input::ReservedChord& reserved) { return reserved.chord == row.chord; }
        );
        for (const auto& bound : resolved.actions)
            for (const auto& held : bound.chords)
                row.kept = row.kept || (held.step == input::Step::game && held.chord == row.chord);
    }
}

bool BattleKeys::ready() const noexcept {
    return resolver_.ready();
}

const input::Resolved& BattleKeys::bindings() const {
    return resolver_.dispatcher().bindings();
}

const input::KeyboardMap& BattleKeys::keyboard() const {
    return resolver_.dispatcher().keyboard();
}

const TableRow* BattleKeys::row_for(const input::InputEvent& event) const {
    const auto held = [&](input::Modifier modifier) { return (event.modifiers & modifier) != 0; };
    const int32_t code = ui::screens_options::battle_binding_code(
        table_key(event, keyboard()),
        held(input::Modifier::shift),
        held(input::Modifier::ctrl),
        held(input::Modifier::alt)
    );
    const auto row = std::find_if(rows_.begin(), rows_.end(), [&](const TableRow& one) {
        return one.code == code;
    });
    if (row == rows_.end() || !row->kept)
        return nullptr;
    const auto& where = resolver_.platform();
    if (input::match(row->chord, event, keyboard(), where) == input::Match::exact)
        return &*row;
    for (const auto& bound : bindings().actions)
        for (const auto& chord : bound.chords)
            if (chord.step != input::Step::base && chord.step != input::Step::game &&
                input::match_bound(chord, event, keyboard(), where) != input::Match::none)
                return nullptr;
    return &*row;
}

KeyAnswer BattleKeys::fired(const input::Fed& fed, bool defaults) const {
    KeyAnswer answer;
    for (const auto& event : fed.events) {
        if (!starts_action(event.phase))
            continue;
        for (const auto& bound : bindings().actions) {
            if (bound.id != event.action)
                continue;
            for (const auto& chord : bound.chords) {
                if (chord.chord != event.chord || (chord.step == input::Step::base) != defaults)
                    continue;
                answer.taken = true;
                answer.layout = chord.step != input::Step::base && chord.step != input::Step::game;
                if (answer.text.empty())
                    answer.text = battle_command(rows_, event.action, chord);
            }
        }
    }
    return answer;
}

KeyAnswer BattleKeys::take(input::InputEvent event, const input::Contexts& contexts) {
    event.time_ms = now_ms_;
    const auto fed = resolver_.feed(event, contexts);
    const auto holder = std::find(layout_held_.begin(), layout_held_.end(), event.scancode);
    const bool layout_has = holder != layout_held_.end();
    if (layout_has && !event.repeat)
        layout_held_.erase(holder);
    if (auto answer = fired(fed, false); answer.taken) {
        if (answer.layout && event.down && !event.repeat)
            layout_held_.push_back(event.scancode);
        return answer;
    }
    if (!event.down)
        return {};
    if (event.repeat && layout_has)
        return {.taken = true};
    if (const auto* row = row_for(event))
        return {.taken = true, .text = row->text};
    auto answer = fired(fed, true);
    // A default with no command here leaves the key to the rest of the battle.
    answer.taken = !answer.text.empty();
    return answer;
}

KeyAnswer BattleKeys::advance(uint64_t now_ms, const input::Contexts& contexts) {
    now_ms_ = now_ms;
    return fired(resolver_.advance(now_ms, contexts), false);
}

void BattleKeys::release() {
    (void)resolver_.dispatcher().release_all(now_ms_);
    layout_held_.clear();
}
} // namespace oa::kingdoms::app
