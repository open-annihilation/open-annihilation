// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_keys.hpp"
#include "menu_controls.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/sim/core.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/ui/key_bindings/tags.hpp"
#include "oa/ui/key_editor/text.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <utility>

namespace oa::kingdoms::app {

namespace {

/// The backslash key as the installed table numbers it.
constexpr int32_t whiteboard_key = 0x5c;
namespace input = oa::ui::key_bindings;
using input::ControlKey;
using input::VirtualKey;

struct DeviceKey {
    int32_t code{};
    VirtualKey key{};
};

constexpr DeviceKey device_keys[] = {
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
    {"UnitCommand Heal", "order.heal"},
    {"UnitCommand Clear", "order.clear"},
    {"UnitCommand ToggleGateOpen", "order.gate"},
    {"UnitCommand PrimaryWeapon", "order.first-weapon"},
    {"UnitCommand SecondaryWeapon", "order.second-weapon"},
    // It readies a unit's third weapon, as the D-gun's key arms the commander's.
    {"UnitCommand SpecialWeapon", "order.dgun"},
    {"UnitCommand FactoryRepeat", "order.factory-repeat"},
    {"UnitCommand FactoryPause", "order.factory-pause"},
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
    {"SelectUnitsOnScreenSelectedType", "pointer.select-type-on-screen"},
    {"SaveGame", "game.save"},
    {"LoadGame", "game.load"},
    {"DiplomacyMenu", "game.diplomacy"},
    {"NetScorecard", "game.scorecard"},
    {"Briefing", "game.briefing"},
    {"UnitInfo", "game.unit-card"},
    {"FullScreenRadar", "game.full-map"},
    {"fsr", "game.full-map"},
};

/// A command that takes a number, the action's id up to the number, the highest
/// number an action has, and the word the command has after the number.
struct NumberedAction {
    std::string_view command{};
    std::string_view action{};
    int32_t most{};
    std::string_view after{};
};

constexpr NumberedAction numbered_actions[] = {
    {"CreateSquad", "group.formation-", 10, "formation"},
    {"CreateSquad", "group.assign-", 10},
    {"RetrieveSquad", "group.select-", 10},
    {"RetrieveSquadAdd", "group.add-", 10},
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
        for (int32_t one = 1; one <= known.most; ++one)
            if (same_name(known.command, command) && number == std::to_string(one) &&
                (known.after.empty() || same_name(known.after, rest)))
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
                   std::string(action.substr(known.action.size())) +
                   (known.after.empty() ? "" : ' ' + std::string(known.after));
    for (const auto& row : rows)
        if (const auto words = selected_words(row.text); row.action == action && !words.empty())
            return std::string(select_command) + ' ' + std::string(words);
    return {};
}

/// Tells whether an action event starts its action.
bool starts_action(input::Phase phase) {
    return phase == input::Phase::pressed || phase == input::Phase::repeated ||
           phase == input::Phase::double_press || phase == input::Phase::held;
}

/// @param fed what the dispatcher made
/// @return the first action that started, or empty
std::string_view first_action(const input::Fed& fed) {
    for (const auto& event : fed.events)
        if (starts_action(event.phase))
            return event.action;
    return {};
}

} // namespace

std::optional<input::Chord> table_chord(int32_t code) {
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

namespace {

/// Returns the position a key code has on a US keyboard, or 0 for a code with none.
uint16_t us_position(int32_t keycode) {
    constexpr uint16_t last_position = 0xe7;
    const auto& us = input::KeyboardMap::us();
    for (uint16_t position = 1; position <= last_position; ++position)
        if (us.event_key_code(position) == static_cast<uint32_t>(keycode))
            return position;
    // A key that prints nothing carries its position in its code.
    constexpr uint32_t position_code = 0x40000000, position_bits = 0x1ff;
    const auto code = static_cast<uint32_t>(keycode);
    return (code & position_code) != 0 ? static_cast<uint16_t>(code & position_bits) : uint16_t{0};
}

} // namespace

void BattleKeyboard::update(int32_t keycode, bool down, uint16_t scancode) noexcept {
    static_assert(std::size(device_keys) == std::tuple_size_v<decltype(pressed)>);
    for (std::size_t i = 0; i < pressed.size(); ++i)
        if (device_keys[i].code == keycode)
            pressed[i] = down;
    const uint16_t place = scancode != 0 ? scancode : us_position(keycode);
    if (place != 0 && place < places_.size())
        places_[place] = down;
}

void BattleKeyboard::hold_touch(bool shift, bool control) noexcept {
    touch_shift_ = shift;
    touch_control_ = control;
}

uint8_t BattleKeyboard::modifiers() const noexcept {
    uint8_t held = 0;
    const auto add = [&](bool down, input::Modifier modifier) {
        if (down)
            held = static_cast<uint8_t>(held | modifier);
    };
    constexpr std::size_t left_command = 0xe3, right_command = 0xe7;
    add(pressed_key(VirtualKey::shift), input::Modifier::shift);
    add(pressed_key(VirtualKey::control), input::Modifier::ctrl);
    add(pressed_key(VirtualKey::alt), input::Modifier::alt);
    add(places_[left_command] || places_[right_command], input::Modifier::meta);
    return held;
}

input::HeldKeys BattleKeyboard::positions() const noexcept {
    return {.context = this, .down = [](const void* context, uint16_t scancode) {
                const auto& places = static_cast<const BattleKeyboard*>(context)->places_;
                return scancode < places.size() && places[scancode];
            }};
}

bool BattleKeyboard::pressed_key(VirtualKey key) const noexcept {
    for (std::size_t i = 0; i < pressed.size(); ++i)
        if (device_keys[i].key == key && pressed[i])
            return true;
    return false;
}

bool BattleKeyboard::alt_down() const noexcept {
    return pressed_key(VirtualKey::alt);
}

bool BattleKeyboard::held(int32_t code) {
    constexpr int32_t shift = 0x198, control = 0x199;
    if ((touch_shift_ && code == shift) || (touch_control_ && code == control))
        return true;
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

std::string command_action(std::string_view command) {
    auto action = action_of(command);
    return action.empty() ? std::string(command) : action;
}

std::optional<input::Chord> small_letter(const input::Chord& chord) {
    if (chord.kind != input::TriggerKind::character || chord.character < U'A' ||
        chord.character > U'Z' || (chord.modifiers & input::Modifier::shift) == 0)
        return std::nullopt;
    auto small = chord;
    small.modifiers = static_cast<uint8_t>(small.modifiers & ~input::Modifier::shift);
    return small;
}

std::vector<TableRow> table_rows(const ui::console::UnitKeys& table) {
    std::vector<TableRow> rows;
    rows.reserve(table.count);
    for (std::size_t i = 0; i < table.count; ++i) {
        const auto& key = table.rows[i];
        const auto chord = table_chord(key.code);
        if (!chord)
            continue;
        rows.push_back({key.code, *chord, command_action(key.command), key.command, true});
    }
    for (auto& row : rows)
        if (const auto small = small_letter(row.chord))
            row.capital = std::ranges::any_of(rows, [&](const TableRow& other) {
                return other.chord == *small && same_name(other.text, row.text);
            });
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
        if (!row.capital)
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

bool photo_command(std::string_view action) {
    // The shutter, a step back and the jumps of a recording are answered here.
    // A press that cannot act says why.
    static constexpr std::string_view photo[] = {
        "game.photo-mode",
        "photo.capture",
        "photo.copy",
        "photo.freeze",
        "photo.guides",
        "photo.leave",
        "photo.mark",
        "photo.mark-down",
        "photo.mark-left",
        "photo.mark-right",
        "photo.mark-up",
        "photo.pan",
        "photo.panel",
        "photo.scrub-back",
        "photo.scrub-back-long",
        "photo.scrub-forward",
        "photo.scrub-forward-long",
        "photo.shutter-back",
        "photo.shutter-on",
        "photo.step",
        "photo.step-back",
        "photo.tilt-down",
        "photo.tilt-up",
        "photo.turn-left",
        "photo.turn-right",
        "photo.zoom-in",
        "photo.zoom-out",
    };
    return std::ranges::find(photo, action) != std::end(photo);
}

input::ActionUse action_use(std::span<const TableRow> rows, std::string_view action) {
    using input::ActionUse;
    // The battle asks for these where it takes the keys, the pointer and the typed line,
    // and no command of the installed table stands for one. The engine's layer, the window
    // and the shared camera read the rest.
    static constexpr std::string_view shared[] = {
        "build.add",
        "build.line",
        "build.queue-modifier",
        "build.remove",
        "build.snap-override",
        "build.spacing-down",
        "build.spacing-up",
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
        "pointer.camera-pan",
        "pointer.command",
        "pointer.minimap-jump",
        "pointer.minimap-scroll",
        "pointer.pan",
        "pointer.select",
        "pointer.select-type",
        "select.add-modifier",
        "ui.full-screen",
        "ui.hud-focus",
        "ui.keys-overlay",
        "ui.settings",
    };
    // The numpad pointer. The setting turns the keys on; the actions stay bindable.
    const bool pointer_helper = action.starts_with("pointer.move-") ||
                                action.starts_with("pointer.click-") ||
                                action == "pointer.hold-left" || action == "pointer.let-go";
    if (pointer_helper)
        return ActionUse::bound;
    // They exist only while ui.whiteboard is on, and it reads them itself.
    if (action.starts_with("whiteboard."))
        return ActionUse::bound;
    // No window of this game answers Yes, No or Information.
    const bool screen = action.starts_with("ui.screen-") && action != "ui.screen-yes" &&
                        action != "ui.screen-no" && action != "ui.screen-info";
    const bool answered = std::ranges::find(shared, action) != std::end(shared) ||
                          photo_command(action) || screen || camera_reads(action) ||
                          !plain_command(rows, action).empty();
    return answered ? ActionUse::bound : ActionUse::none;
}

void BattleKeys::use(
    input::LoadedKeys loaded,
    input::Platform platform,
    const ui::console::UnitKeys& table,
    input::PointerScheme scheme,
    const input::KeyboardMap& keyboard
) {
    installed_rows_ = table_rows(table);
    take_rows();
    resolver_.set_layouts(std::move(loaded));
    input::ResolverFacts facts;
    facts.keyboard = &keyboard;
    facts.platform = platform;
    facts.scheme = scheme;
    facts.game_generation = ++generation_;
    watch_rows(facts);
    platform_ = platform;
    scheme_ = scheme;
    keyboard_ = keyboard;
    (void)resolver_.update(facts);
    layout_held_.clear();
    mark_kept();
    finish_access();
}

void BattleKeys::take_rows() {
    rows_ = installed_rows_;
    if (std::ranges::find(hacks_, "ui.whiteboard") != hacks_.end())
        std::erase_if(rows_, [](const TableRow& row) { return row.code == whiteboard_key; });
}

bool BattleKeys::ready() const noexcept {
    return resolver_.ready();
}

bool BattleKeys::set_scheme(input::PointerScheme scheme) {
    if (scheme == scheme_)
        return false;
    scheme_ = scheme;
    if (!ready())
        return false;
    layout_held_.clear();
    resolve_current();
    return true;
}

bool BattleKeys::presses(
    std::string_view action, const input::InputEvent& event, const input::Contexts& contexts
) const {
    return ready() && resolver_.dispatcher().presses(action, event, open_for(contexts));
}

uint8_t BattleKeys::primary_modifier() const noexcept {
    return platform_.primary_is_meta ? input::Modifier::meta : input::Modifier::ctrl;
}

bool BattleKeys::role_held(std::string_view action, const BattleKeyboard& keyboard) const {
    const bool force = action == "order.force-modifier";
    const bool snap = action == "build.snap-override"; // no button of the touch screen holds it
    if (!snap && (force ? keyboard.touch_control() : keyboard.touch_shift()))
        return true;
    const uint8_t held = keyboard.modifiers();
    if (!ready()) {
        const auto installed = snap    ? input::Modifier::alt
                               : force ? input::Modifier::ctrl
                                       : input::Modifier::shift;
        return (held & installed) != 0;
    }
    const auto& dispatcher = resolver_.dispatcher();
    return dispatcher.role_active(
        action,
        static_cast<uint8_t>(held | dispatcher.sticky().mods() | click_sticky_),
        keyboard.positions()
    );
}

bool BattleKeys::key_held(std::string_view action, const BattleKeyboard& keyboard) const {
    return resolver_.dispatcher().chord_key_held(action, keyboard.positions(), focus_ >= 0);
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

void BattleKeys::finish_access() {
    auto& dispatcher = resolver_.dispatcher();
    dispatcher.set_sticky_modifiers(access_.sticky_modifiers);
    dispatcher.set_timings(
        input::timings_from_player(
            access_.slow_keys_ms,
            access_.bounce_keys_ms,
            access_.double_press_ms,
            access_.long_press_ms,
            access_.repeat_delay_ms,
            access_.repeat_rate
        )
    );
    pointer_keys_.set_double_press_ms(input::system_double_press_ms(access_.double_press_ms));
    if (!access_.hold_to_confirm)
        hold_.cancel();
    if (wheel_button() == 0) {
        wheel_.cancel();
        wheel_down_ = false;
        wheel_open_ = false;
    }
    if (!access_.pointer_keys)
        pointer_keys_.clear();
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
    fed_scancode_ = event.scancode;
    text_entry_ = contexts.text_entry;
    const auto fed = resolver_.feed(event, open_for(contexts));
    if (!event.down && hold_.active() && event.scancode == hold_scancode_)
        hold_.release();
    const auto holder = std::find(layout_held_.begin(), layout_held_.end(), event.scancode);
    const bool layout_has = holder != layout_held_.end();
    if (layout_has && !event.repeat)
        layout_held_.erase(holder);
    if (fed.legacy == input::LegacyGate::hold || fed.legacy == input::LegacyGate::drop) {
        published_.clear();
        return {.taken = true, .swallowed = true};
    }
    if (auto focus = note_helpers(fed, event, true); focus.taken) {
        published_.clear();
        return focus;
    }
    // A platform repeat is not a second press once the player set a delay or a rate.
    // advance emits the repeats.
    if (event.repeat && repeats_itself()) {
        publish(fed);
        return {.taken = fed.bound};
    }
    if (auto answer = fired(fed, false); answer.taken) {
        if (answer.layout && event.down && !event.repeat)
            layout_held_.push_back(event.scancode);
        answer = confirm(std::move(answer), first_action(fed));
        publish(fed);
        return answer;
    }
    if (!event.down) {
        publish(fed);
        return {};
    }
    if (event.repeat && layout_has) {
        publish(fed);
        return {.taken = true};
    }
    if (const auto* row = row_for(with_sticky(event))) {
        if (access_.sticky_modifiers && resolver_.dispatcher().sticky().mods() != 0)
            resolver_.dispatcher().consume_sticky();
        auto answer = confirm(KeyAnswer{.taken = true, .text = row->text}, row->action);
        publish(fed);
        return answer;
    }
    auto answer = fired(fed, true);
    // A default with no command here leaves the key to the rest of the battle.
    answer.taken = !answer.text.empty();
    if (answer.taken) {
        answer = confirm(std::move(answer), first_action(fed));
    }
    publish(fed);
    return answer;
}

KeyAnswer BattleKeys::take_pointer(input::InputEvent event, const input::Contexts& contexts) {
    // A button's long press is told from a key's by a number no key has.
    constexpr uint16_t first_button = 0x200;
    const auto button = static_cast<uint16_t>(first_button + event.button);
    const uint8_t sticky = resolver_.dispatcher().sticky().mods();
    event.time_ms = now_ms_;
    const auto fed = resolver_.feed(event, open_for(contexts));
    const bool pressed = event.kind == input::InputKind::button && event.down;
    if (pressed)
        click_sticky_ = sticky;
    if (!event.down && hold_.active() && button == hold_scancode_)
        hold_.release();
    auto answer = fired(fed, false);
    if (!answer.layout || answer.text.empty()) {
        publish(fed);
        return {};
    }
    fed_scancode_ = button;
    answer = confirm(std::move(answer), first_action(fed));
    // The wheel comes up as it turns, so nothing that waits for a long press runs by it.
    if (event.kind == input::InputKind::wheel && hold_.active() && button == hold_scancode_)
        hold_.release();
    publish(fed);
    return answer;
}

KeyAnswer BattleKeys::advance(uint64_t now_ms, const input::Contexts& contexts) {
    now_ms_ = now_ms;
    text_entry_ = contexts.text_entry;
    return from_clock(resolver_.advance(now_ms, open_for(contexts)));
}

void BattleKeys::release() {
    (void)resolver_.dispatcher().release_all(now_ms_);
    layout_held_.clear();
}

void BattleKeys::mark_kept() {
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
    for (auto& row : rows_)
        if (row.capital) {
            const auto small = small_letter(row.chord);
            row.kept = small && std::ranges::any_of(rows_, [&](const TableRow& one) {
                           return one.chord == *small && one.kept;
                       });
        }
}

void BattleKeys::watch_rows(input::ResolverFacts& facts) {
    facts.game_context = this;
    facts.pointer_keys = access_.pointer_keys;
    facts.hacks_on = hacks_;
    facts.game_keys = [](void* context, input::Layout& layout, input::ModData& menus) {
        auto keys = game_keys(static_cast<BattleKeys*>(context)->rows_);
        layout = std::move(keys.table);
        menus = std::move(keys.menus);
    };
    facts.action_use = [](void* context, std::string_view action, input::PointerScheme) {
        return app::action_use(static_cast<BattleKeys*>(context)->rows_, action);
    };
    facts.now_ms = now_ms_;
}

void BattleKeys::resolve_current() {
    input::ResolverFacts facts;
    facts.platform = platform_;
    facts.scheme = scheme_;
    facts.game_generation = generation_;
    watch_rows(facts);
    // The keyboard is already on the dispatcher. Passing it again would
    // resolve as if the map had changed.
    (void)resolver_.update(facts);
    mark_kept();
}

void BattleKeys::set_hacks(std::vector<std::string> hacks) {
    if (hacks == hacks_)
        return;
    hacks_ = std::move(hacks);
    if (!ready())
        return;
    take_rows();
    ++generation_;
    resolve_current();
}

void BattleKeys::apply_access(const KeyAccess& access) {
    const bool pointer_changed = access.pointer_keys != access_.pointer_keys;
    access_ = access;
    if (pointer_changed && ready())
        resolve_current();
    finish_access();
}

int BattleKeys::wheel_button() const noexcept {
    if (access_.order_wheel == 1)
        return 3;
    if (access_.order_wheel == 2)
        return 2;
    return 0;
}

uint32_t BattleKeys::drag_ticks() const noexcept {
    return input::drag_click_ticks(access_.drag_threshold);
}

void BattleKeys::cancel_wheel() {
    wheel_.cancel();
    wheel_down_ = false;
    wheel_open_ = false;
}

input::Contexts BattleKeys::open_for(input::Contexts contexts) const {
    if (access_.pointer_keys)
        contexts.conditions |= oa::data::input_actions::condition_bit("pointer-keys");
    return contexts;
}

input::InputEvent BattleKeys::with_sticky(input::InputEvent event) const {
    if (access_.sticky_modifiers)
        event.modifiers =
            static_cast<uint8_t>(event.modifiers | resolver_.dispatcher().sticky().mods());
    return event;
}

bool BattleKeys::repeats_itself() const {
    const input::Timings timings = resolver_.dispatcher().timings();
    return timings.repeat_delay_ms != 0 || timings.repeat_rate != 0;
}

KeyAnswer BattleKeys::confirm(KeyAnswer answer, std::string_view action) {
    if (answer.text.empty() || !input::needs_hold(bindings(), action, access_.hold_to_confirm))
        return answer;
    // A repeat of the key that is already waiting must not start the wait again.
    if (!(hold_.active() && held_action_ == action)) {
        hold_.start(action, now_ms_, {});
        held_action_ = std::string(action);
        hold_scancode_ = fed_scancode_;
        hold_sent_ = false;
    }
    answer.text.clear();
    answer.taken = true;
    return answer;
}

namespace {

/// @param id an action id
/// @return true for a numpad pointer action
bool pointer_helper_id(std::string_view id) {
    return id.starts_with("pointer.move-") || id.starts_with("pointer.click-") ||
           id == "pointer.hold-left" || id == "pointer.let-go";
}

/// @param phase what the dispatcher reported
/// @return true when the pointer key is down
bool pointer_down(input::Phase phase) {
    return phase == input::Phase::pressed || phase == input::Phase::repeated ||
           phase == input::Phase::double_press || phase == input::Phase::held ||
           phase == input::Phase::active;
}

/// @param phase what the dispatcher reported
/// @return true when the pointer key came up
bool pointer_up(input::Phase phase) {
    return phase == input::Phase::released || phase == input::Phase::inactive;
}

} // namespace

KeyAnswer
BattleKeys::note_helpers(const input::Fed& fed, const input::InputEvent& event, bool have_event) {
    bool toggled = false;
    bool pointed = false;
    for (const auto& fired_event : fed.events) {
        if (fired_event.action == "ui.hud-focus" && starts_action(fired_event.phase)) {
            toggle_hud_focus();
            toggled = true;
        }
        if (!pointer_helper_id(fired_event.action))
            continue;
        pointed = true;
        if (pointer_down(fired_event.phase))
            pointer_keys_.press(fired_event.action, now_ms_);
        else if (pointer_up(fired_event.phase))
            pointer_keys_.release(fired_event.action, now_ms_);
    }
    if (toggled || pointed)
        return {.taken = true};
    if (!have_event || focus_ < 0 || !event.down || event.repeat)
        return {};
    const bool shift = (event.modifiers & input::Modifier::shift) != 0;
    if (event.key_code == static_cast<uint32_t>(menu_keys::tab)) {
        move_hud_tab(shift ? -1 : 1);
        return {.taken = true};
    }
    if (event.key_code == static_cast<uint32_t>(menu_keys::enter)) {
        press_focused();
        return {.taken = true};
    }
    if (event.key_code == static_cast<uint32_t>(menu_keys::escape)) {
        focus_ = -1;
        return {.taken = true};
    }
    if (event.key_code == static_cast<uint32_t>(menu_keys::left))
        move_hud_toward(-1, 0);
    else if (event.key_code == static_cast<uint32_t>(menu_keys::right))
        move_hud_toward(1, 0);
    else if (event.key_code == static_cast<uint32_t>(menu_keys::up))
        move_hud_toward(0, -1);
    else if (event.key_code == static_cast<uint32_t>(menu_keys::down))
        move_hud_toward(0, 1);
    else
        return {};
    return {.taken = true};
}

void BattleKeys::publish(const input::Fed& fed) {
    published_.clear();
    for (const auto& event : fed.events) {
        const bool waiting = hold_.active() && !hold_sent_ && event.action == held_action_ &&
                             starts_action(event.phase);
        if (!waiting)
            published_.push_back(event);
    }
}

KeyAnswer BattleKeys::from_clock(const input::Fed& fed) {
    input::InputEvent none;
    (void)note_helpers(fed, none, false);
    KeyAnswer answer = fired(fed, false);
    if (answer.text.empty())
        answer = fired(fed, true);
    if (answer.text.empty()) {
        for (const auto& admitted : fed.admitted) {
            const auto keyed = with_sticky(admitted);
            const auto* row = row_for(keyed);
            if (row == nullptr)
                continue;
            if (access_.sticky_modifiers && resolver_.dispatcher().sticky().mods() != 0)
                resolver_.dispatcher().consume_sticky();
            answer = KeyAnswer{.taken = true, .text = row->text};
            answer = confirm(std::move(answer), row->action);
            break;
        }
    } else if (const auto action = first_action(fed); !action.empty()) {
        answer = confirm(std::move(answer), action);
    }
    publish(fed);
    const auto state = hold_.tick(now_ms_, access_.long_press_ms);
    if (state == input::HoldState::done && !hold_sent_) {
        hold_sent_ = true;
        input::BoundChord chord;
        chord.step = input::Step::base;
        answer.text = battle_command(rows_, held_action_, chord);
        answer.taken = !answer.text.empty();
        published_.push_back(
            input::ActionEvent{.action = held_action_, .phase = input::Phase::pressed}
        );
    }
    if (text_entry_)
        pointer_keys_.clear();
    if (access_.pointer_keys || text_entry_) {
        auto step = pointer_keys_.step(now_ms_);
        if (text_entry_) {
            step.dx = 0;
            step.dy = 0;
        }
        if (step.dx != 0.F || step.dy != 0.F || step.down.has_value() || step.up.has_value())
            nudges_.push_back(step);
    }
    return answer;
}

WheelNotice BattleKeys::decide_wheel(WheelNotice notice) {
    const auto decision =
        wheel_.tick(now_ms_, access_.long_press_ms, static_cast<float>(access_.drag_threshold));
    const auto origin = wheel_.press_point();
    notice.x = static_cast<int>(origin.x);
    notice.y = static_cast<int>(origin.y);
    if (decision == input::WheelDecision::waiting) {
        notice.swallow = true;
        return notice;
    }
    wheel_down_ = false;
    if (decision == input::WheelDecision::open_wheel) {
        notice.open = true;
        notice.swallow = true;
        wheel_open_ = true;
        return notice;
    }
    notice.pass_click = decision == input::WheelDecision::pass_click;
    notice.pass_drag = decision == input::WheelDecision::pass_drag;
    wheel_passthrough_ = true;
    return notice;
}

WheelNotice BattleKeys::note_wheel(int button, int phase, int x, int y) {
    WheelNotice notice;
    notice.x = x;
    notice.y = y;
    const int watched = wheel_button();
    if (watched == 0 || wheel_passthrough_)
        return notice;
    if (wheel_open_) {
        if (phase == 0) {
            notice.aim = true;
            notice.swallow = true;
            return notice;
        }
        if (phase == 2 && button == watched) {
            notice.give = true;
            notice.swallow = true;
            wheel_open_ = false;
            wheel_.cancel();
            return notice;
        }
        return notice;
    }
    if (button != watched)
        return notice;
    const input::WheelButton::Point point{static_cast<float>(x), static_cast<float>(y)};
    if (phase == 1) {
        wheel_.press(point, now_ms_);
        wheel_down_ = true;
        notice.swallow = true;
        return notice;
    }
    if (!wheel_down_)
        return notice;
    if (phase == 0)
        wheel_.motion(point);
    else if (phase == 2)
        wheel_.release(point);
    else
        return notice;
    return decide_wheel(notice);
}

WheelNotice BattleKeys::tick_wheel() {
    if (!wheel_down_ || wheel_button() == 0)
        return {};
    return decide_wheel({});
}

void BattleKeys::set_hud_stops(std::vector<HudStop> stops) {
    stops_ = std::move(stops);
    if (focus_ < 0 || focus_ >= static_cast<int>(stops_.size()))
        focus_ = -1;
}

std::optional<HudStop> BattleKeys::focused_stop() const {
    if (focus_ < 0 || static_cast<std::size_t>(focus_) >= stops_.size())
        return std::nullopt;
    return stops_[static_cast<std::size_t>(focus_)];
}

HoldMark BattleKeys::hold_mark() const {
    HoldMark mark;
    mark.reduced_motion = access_.reduced_motion;
    if (!hold_.active() || hold_sent_)
        return mark;
    mark.show = true;
    mark.done = hold_.progress(now_ms_, access_.long_press_ms);
    return mark;
}

std::optional<HudStop> BattleKeys::take_hud_press() {
    auto pressed = std::move(hud_press_);
    hud_press_.reset();
    return pressed;
}

std::vector<input::PointerStep> BattleKeys::drain_pointer() {
    auto steps = std::move(nudges_);
    nudges_.clear();
    return steps;
}

void BattleKeys::move_hud_tab(int direction) {
    if (focus_ < 0 || stops_.empty())
        return;
    const int count = static_cast<int>(stops_.size());
    focus_ = (focus_ + direction) % count;
    if (focus_ < 0)
        focus_ += count;
}

void BattleKeys::move_hud_toward(int dx, int dy) {
    if (focus_ < 0 || stops_.empty())
        return;
    const auto& from = stops_[static_cast<std::size_t>(focus_)];
    const int fx = from.x + from.width / 2;
    const int fy = from.y + from.height / 2;
    int best = -1;
    int best_score = 0;
    for (int index = 0; index < static_cast<int>(stops_.size()); ++index) {
        if (index == focus_)
            continue;
        const auto& stop = stops_[static_cast<std::size_t>(index)];
        const int vx = stop.x + stop.width / 2 - fx;
        const int vy = stop.y + stop.height / 2 - fy;
        if (dx != 0 && vx * dx <= 0)
            continue;
        if (dy != 0 && vy * dy <= 0)
            continue;
        const int cross = dx != 0 ? std::abs(vy) : std::abs(vx);
        const int along = dx != 0 ? std::abs(vx) : std::abs(vy);
        const int score = cross * 1000 + along;
        if (best < 0 || score < best_score) {
            best = index;
            best_score = score;
        }
    }
    if (best >= 0)
        focus_ = best;
}

void BattleKeys::press_focused() {
    if (focus_ < 0 || focus_ >= static_cast<int>(stops_.size()))
        return;
    hud_press_ = stops_[static_cast<std::size_t>(focus_)];
    focus_ = -1;
}

void BattleKeys::toggle_hud_focus() {
    if (focus_ >= 0)
        focus_ = -1;
    else if (!stops_.empty())
        focus_ = 0;
}

} // namespace oa::kingdoms::app
