// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/key_editor/model.hpp"

#include "oa/data/input_actions/actions.hpp"
#include "oa/data/languages/turkish_case.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/layout_file.hpp"
#include "oa/ui/key_bindings/tags.hpp"

#include <algorithm>
#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace oa::ui::key_editor {
namespace {

namespace keys = oa::ui::key_bindings;
namespace acts = oa::data::input_actions;

/// How many times a draft was resolved, by any editor or copy of one.
std::atomic<uint64_t> resolutions{0};

/// One area the nav can show, in list order.
struct AreaRow {
    std::string_view id{};
    std::string_view title{};
    kit::KeyTint tint{kit::KeyTint::none};
    std::string_view letter{};
    bool main{false};
};

/// The areas, in the order the nav lists them. U is Menus and A Watching.
constexpr AreaRow kAreas[] = {
    {"orders", words::area_orders, kit::KeyTint::orders, words::letter_orders, true},
    {"mouse", words::area_pointer, kit::KeyTint::pointer, words::letter_pointer, true},
    {"selection", words::area_selection, kit::KeyTint::selection, words::letter_selection, true},
    {"groups", words::area_groups, kit::KeyTint::groups, words::letter_groups, true},
    {"camera", words::area_camera, kit::KeyTint::camera, words::letter_camera, true},
    {"building", words::area_building, kit::KeyTint::building, words::letter_building, true},
    {"game", words::area_game, kit::KeyTint::game, words::letter_game, true},
    {"chat", words::area_chat, kit::KeyTint::chat, words::letter_chat, true},
    {"watching", words::area_watching, kit::KeyTint::none, words::letter_watching, true},
    {"window", words::area_window, kit::KeyTint::window, words::letter_window, true},
    {"menus", words::area_menus, kit::KeyTint::none, words::letter_menus, true},
    {"photo", words::area_photo, kit::KeyTint::none, words::letter_photo, true},
    {"developer", words::area_developer, kit::KeyTint::developer, words::letter_developer, false},
    {"megamap", words::area_megamap, kit::KeyTint::hacks, words::letter_hacks, false},
    {"whiteboard", words::area_whiteboard, kit::KeyTint::hacks, words::letter_hacks, false},
};

/// The commands most players change first, in the order Common commands
/// lists them: the orders, then selecting, the camera, the game and chat.
constexpr std::string_view kCommon[] = {
    "order.attack",     "order.move",       "order.stop",       "order.patrol",
    "order.guard",      "order.repair",     "order.reclaim",    "order.capture",
    "order.dgun",       "order.cloak",      "order.load",       "order.unload",
    "order.on-off",     "order.fire-state", "order.move-state", "order.self-destruct",
    "select.all",       "select.builders",  "select.same-type", "select.idle-builders",
    "select.commander", "camera.follow",    "game.pause",       "chat.open",
};

/// True when Common commands lists the action.
///
/// @param id the action id
/// @return true for one of kCommon
bool common_command(std::string_view id) {
    for (const std::string_view common : kCommon) {
        if (common == id)
            return true;
    }
    return false;
}

/// One action as the list and the details read it.
struct Listed {
    std::string id{};
    std::string name{};
    std::string description{};
    std::string aside{};
    std::string category{};
    std::string category_title{};
    kit::KeyMark mark{kit::KeyMark::none};
    std::vector<keys::Chord> chords{};
    std::vector<keys::Step> steps{};
    bool read_only{false};
    bool of_game{false}; ///< the game reads its keys itself
    bool changed{false};
    bool latchable{false};
    bool confirmable{false};
    bool latch_on{false};
    bool confirm_on{false};
    const acts::Action* entry = nullptr;
    std::string gadget{};
    std::string menu{}; ///< a menu button's screen title, in title case
    std::string base{};
    std::string where{};
    std::string kind{};
    std::string works_with{};
    kit::KeyTint tint{kit::KeyTint::none};
    std::string letter{};
};

/// Title case over letters, while the interface is Turkish or Azerbaijani.
///
/// The same words as title_case_words. i becomes İ, ı becomes I, and a
/// capital I that is made small becomes ı. ç ğ ö ş ü are one letter each.
///
/// @param text the words
/// @return the title
std::string title_case_turkish(std::string_view text) {
    namespace letters = oa::data::languages;
    std::string out;
    out.reserve(text.size());
    bool word = true;
    bool small_before = false;
    while (!text.empty()) {
        const letters::Utf8Character decoded = letters::leading_character(text);
        if (decoded.bytes == 0)
            break;
        text.remove_prefix(decoded.bytes);
        if (decoded.character == U' ' || decoded.character == U'\t') {
            if (!out.empty() && out.back() != ' ')
                out.push_back(' ');
            word = true;
            small_before = false;
            continue;
        }
        char32_t written = decoded.character;
        if (letters::capital_turkish_letter(decoded.character)) {
            if (!word && !small_before)
                written = letters::turkish_small(decoded.character);
            word = false;
            small_before = false;
        } else if (letters::small_turkish_letter(decoded.character)) {
            if (word)
                written = letters::turkish_capital(decoded.character);
            word = false;
            small_before = true;
        } else {
            word = false;
            small_before = false;
        }
        letters::append_character(out, written);
    }
    while (!out.empty() && out.back() == ' ')
        out.pop_back();
    return out;
}

/// Title case, as the editor's other names.
///
/// The first letter of the text, and of each word, is a capital. A capital
/// that follows a small letter stays a capital, so a name written in parts
/// keeps them. Every other ASCII letter is small. A space starts a word.
/// While the interface is Turkish or Azerbaijani, the Turkish letters are
/// used; every other language keeps the ASCII letters, byte for byte.
///
/// @param text the words
/// @return the title
std::string title_case_words(std::string_view text) {
    if (oa::data::languages::interface_uses_turkish_case())
        return title_case_turkish(text);
    std::string out;
    out.reserve(text.size());
    bool word = true;
    bool small_before = false;
    for (const unsigned char byte : text) {
        if (byte == ' ' || byte == '\t') {
            if (!out.empty() && out.back() != ' ')
                out.push_back(' ');
            word = true;
            small_before = false;
            continue;
        }
        unsigned char written = byte;
        if (byte >= 'A' && byte <= 'Z') {
            if (!word && !small_before)
                written = static_cast<unsigned char>(byte - 'A' + 'a');
            word = false;
            small_before = false;
        } else if (byte >= 'a' && byte <= 'z') {
            if (word)
                written = static_cast<unsigned char>(byte - 'a' + 'A');
            word = false;
            small_before = true;
        } else {
            word = false;
            small_before = false;
        }
        out.push_back(static_cast<char>(written));
    }
    while (!out.empty() && out.back() == ' ')
        out.pop_back();
    return out;
}

/// The name a menu button shows.
///
/// Each stage the button can draw, separated by `|`, is title-cased, and the
/// stages are joined. An empty caption stays empty.
///
/// @param text the text the button draws
/// @return the name
std::string button_name(std::string_view text) {
    std::string out;
    std::string piece;
    auto flush = [&]() {
        const std::string titled = title_case_words(piece);
        piece.clear();
        if (titled.empty())
            return;
        if (!out.empty())
            out += " · ";
        out += titled;
    };
    for (const char byte : text) {
        if (byte == '|')
            flush();
        else
            piece.push_back(byte);
    }
    flush();
    return out;
}

/// Folds ASCII letters to lower case. Any other byte is kept.
///
/// @param text the text
/// @return the folded text
std::string folded(std::string_view text) {
    std::string lower(text);
    for (char& byte : lower) {
        if (byte >= 'A' && byte <= 'Z')
            byte = static_cast<char>(byte - 'A' + 'a');
    }
    return lower;
}

/// Joins pieces with a separator, skipping empty ones.
///
/// @param parts the pieces
/// @param separator the separator
/// @return the line
std::string joined(const std::vector<std::string>& parts, std::string_view separator) {
    std::string line;
    for (const std::string& part : parts) {
        if (part.empty())
            continue;
        if (!line.empty())
            line += separator;
        line += part;
    }
    return line;
}

/// Writes one character as UTF-8.
///
/// @param character the character
/// @return the bytes
std::string utf8_of(char32_t character) {
    std::string text;
    if (character < 0x80) {
        text.push_back(static_cast<char>(character));
    } else if (character < 0x800) {
        text.push_back(static_cast<char>(0xC0 | (character >> 6)));
        text.push_back(static_cast<char>(0x80 | (character & 0x3F)));
    } else if (character < 0x10000) {
        text.push_back(static_cast<char>(0xE0 | (character >> 12)));
        text.push_back(static_cast<char>(0x80 | ((character >> 6) & 0x3F)));
        text.push_back(static_cast<char>(0x80 | (character & 0x3F)));
    } else {
        text.push_back(static_cast<char>(0xF0 | (character >> 18)));
        text.push_back(static_cast<char>(0x80 | ((character >> 12) & 0x3F)));
        text.push_back(static_cast<char>(0x80 | ((character >> 6) & 0x3F)));
        text.push_back(static_cast<char>(0x80 | (character & 0x3F)));
    }
    return text;
}

/// The area row of an id, or null.
///
/// @param id the area id
/// @return the row
const AreaRow* area_named(std::string_view id) {
    for (const AreaRow& area : kAreas) {
        if (area.id == id)
            return &area;
    }
    return nullptr;
}

/// True when the area is one of the nav's main areas.
///
/// @param id the area id
/// @return true for those areas
bool main_area(std::string_view id) {
    const AreaRow* area = area_named(id);
    return area != nullptr && area->main;
}

/// The English word of one context bit, or empty.
///
/// @param index the bit's index
/// @return the word
std::string_view context_word(std::size_t index) {
    switch (index) {
    case 0:
        return words::context_everywhere;
    case 1:
        return words::context_oa;
    case 2:
        return words::context_menus;
    case 3:
        return words::context_match;
    case 4:
        return words::context_playing;
    case 5:
        return words::context_watching;
    case 6:
        return words::context_chat;
    case 7:
        return words::context_panels;
    case 8:
        return words::context_unit_info;
    case 9:
        return words::context_megamap;
    case 10:
        return words::context_whiteboard;
    case 11:
        return words::context_placing;
    case 12:
        return words::context_box;
    case 13:
        return words::context_photo;
    default:
        return {};
    }
}

/// The English word of one condition bit, or empty.
///
/// @param index the bit's index
/// @return the word
std::string_view condition_word(std::size_t index) {
    switch (index) {
    case 0:
        return words::when_single;
    case 1:
        return words::when_multi;
    case 2:
        return words::when_seat;
    case 3:
        return words::when_selection;
    case 4:
        return words::when_developer;
    case 5:
        return words::when_debug;
    case 6:
        return words::when_wheel;
    case 7:
        return words::when_no_wheel;
    case 8:
        return words::when_pointer;
    default:
        return {};
    }
}

/// How an action fires, looked up.
///
/// @param hooks the lookup
/// @param kind how it fires
/// @return the word
std::string kind_text(const TextHooks& hooks, acts::Kind kind) {
    switch (kind) {
    case acts::Kind::repeat:
        return show(hooks, words::kind_repeat);
    case acts::Kind::hold:
        return show(hooks, words::kind_hold);
    case acts::Kind::modifier:
        return show(hooks, words::kind_modifier);
    case acts::Kind::pointer:
        return show(hooks, words::kind_pointer);
    case acts::Kind::wheel:
        return show(hooks, words::kind_wheel);
    case acts::Kind::press:
        break;
    }
    return show(hooks, words::kind_press);
}

/// The kind of a bound action, from its row or its family.
///
/// @param bound the action
/// @return the kind
acts::Kind kind_of(const keys::Bound& bound) {
    if (bound.entry != nullptr)
        return bound.entry->kind;
    for (const acts::Family& family : acts::families()) {
        const std::string dotted = std::string(family.id) + ".";
        const std::string dashed = std::string(family.id) + "-";
        if (bound.id.starts_with(dotted) || bound.id.starts_with(dashed))
            return family.kind;
    }
    return acts::Kind::press;
}

/// The select.tag family, or null.
///
/// @return the family
const acts::Family* tag_family() {
    for (const acts::Family& family : acts::families()) {
        if (family.id == "select.tag")
            return &family;
    }
    return nullptr;
}

/// The word a `select.tag-` id shows. A gathered word keeps the data's
/// spelling. A tag the loaded units lack shows only the id's suffix.
///
/// @param inputs the inputs
/// @param id the action id
/// @return the word, or empty when the id is not a tag
std::string tag_display_word(const EditorInputs& inputs, std::string_view id) {
    constexpr std::string_view prefix = "select.tag-";
    if (!id.starts_with(prefix) || id.size() <= prefix.size())
        return {};
    for (const std::string& word : inputs.mod.tags) {
        if (keys::tag_action_id(word) == id)
            return word;
    }
    return std::string(id.substr(prefix.size()));
}

/// Fills a family template. The template is looked up; the word is not.
///
/// @param hooks the lookup
/// @param pattern the English template
/// @param word the data's spelling, or an unknown id's suffix
/// @return the sentence
std::string tag_sentence(const TextHooks& hooks, std::string_view pattern, std::string_view word) {
    return fill(show(hooks, pattern), {{"word", word}});
}

/// Names a `select.tag-` action. The game's own name for it wins over the
/// family's; the description keeps the data's word, so a search finds it.
///
/// @param hooks the lookup
/// @param word the data's spelling, or an unknown id's suffix
/// @param[in,out] listed the row, its id set
void name_tag(const TextHooks& hooks, std::string_view word, Listed& listed) {
    const acts::Family* family = tag_family();
    if (family == nullptr || word.empty()) {
        listed.name = listed.id;
        return;
    }
    const ActionWords* own = game_words(hooks, listed.id);
    listed.name =
        own != nullptr ? show(hooks, own->name) : tag_sentence(hooks, family->words.name, word);
    listed.description = tag_sentence(hooks, family->words.description, word);
}

/// A source token as the details say it.
///
/// @param hooks the lookup
/// @param source the registry's token
/// @return the words
std::string source_text(const TextHooks& hooks, std::string_view source) {
    if (source == "3.1c")
        return show(hooks, words::source_31c);
    if (source == "OA")
        return show(hooks, words::source_oa);
    if (source == "data")
        return show(hooks, words::source_data);
    return std::string(source);
}

/// True when a gadget names an order the registry already has.
///
/// @param gadget the gadget
/// @return true when some action names it
bool order_panel(std::string_view gadget) {
    if (gadget.empty())
        return false;
    for (const acts::Action& action : acts::actions()) {
        if (action.gadget == gadget)
            return true;
    }
    return false;
}

/// The mod key of a made action, or null.
///
/// @param mod the mod data
/// @param id the action id
/// @return the key
const keys::GuiKey* gui_key(const keys::ModData& mod, std::string_view id) {
    for (const keys::GuiKey& key : mod.keys) {
        if (key.action == id)
            return &key;
    }
    return nullptr;
}

/// Parses a chord text. An empty chord when it does not parse.
///
/// @param text the text
/// @return the chord
keys::Chord parsed_chord(std::string_view text) {
    keys::ChordError error;
    const std::optional<keys::Chord> chord = keys::parse_chord(text, error);
    if (chord)
        return *chord;
    return {};
}

/// Escape, the one fixed chord.
///
/// @return the chord
keys::Chord escape_chord() {
    return parsed_chord("Escape");
}

/// The chords of a binding as one comparable line.
///
/// @param binding the binding
/// @return the line
std::string binding_line(const keys::LayoutBinding& binding) {
    std::string line = binding.action;
    for (const keys::Chord& chord : binding.chords) {
        line.push_back('\n');
        line += keys::chord_text(chord);
    }
    return line;
}

/// How two helper lists differ. An unset list and a set list differ.
///
/// @param left one list
/// @param right the other
/// @return how many ids differ, or 1 when only the set-ness differs
std::size_t list_diff(
    const std::optional<std::vector<std::string>>& left,
    const std::optional<std::vector<std::string>>& right
) {
    if (!left && !right)
        return 0;
    if (!left || !right)
        return 1;
    std::size_t count = 0;
    for (const std::string& id : *left) {
        if (std::find(right->begin(), right->end(), id) == right->end())
            ++count;
    }
    for (const std::string& id : *right) {
        if (std::find(left->begin(), left->end(), id) == left->end())
            ++count;
    }
    return count;
}

/// A slug a layout id can use.
///
/// @param name the name the player typed
/// @return the slug; "layout" when the name has no letters or digits
std::string slug_of(std::string_view name) {
    std::string id;
    bool dash = false;
    for (const unsigned char byte : name) {
        unsigned char lower = byte;
        if (lower >= 'A' && lower <= 'Z')
            lower = static_cast<unsigned char>(lower - 'A' + 'a');
        const bool word = (lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9');
        if (word) {
            id.push_back(static_cast<char>(lower));
            dash = false;
        } else if (!id.empty() && !dash) {
            id.push_back('-');
            dash = true;
        }
    }
    while (!id.empty() && id.back() == '-')
        id.pop_back();
    if (id.empty())
        id = "layout";
    return id;
}

/// True when an id is in a list.
///
/// @param ids the list
/// @param id the id
/// @return true when it is there
bool listed_id(const std::vector<std::string>& ids, std::string_view id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

/// Drops an id from a list.
///
/// @param ids the list
/// @param id the id
/// @return true when it was there
bool erase_id(std::vector<std::string>& ids, std::string_view id) {
    const auto found = std::find(ids.begin(), ids.end(), id);
    if (found == ids.end())
        return false;
    ids.erase(found);
    return true;
}

/// The place of the key whose events carry a character.
///
/// @param keyboard the keyboard
/// @param character the character; a chord's capital letter is no key's
/// @return the position number, or nothing when no key has it
std::optional<uint16_t> place_of(const keys::KeyboardMap& keyboard, char32_t character) {
    for (const keys::KeyPosition& key : keys::key_positions()) {
        if (key.prints && keyboard.event_key_code(key.scancode) == character)
            return key.scancode;
    }
    return std::nullopt;
}

/// The key of a table that this chord names, or null.
///
/// @param table the table's keys
/// @param chord the chord, as the table numbers it
/// @return the key
const TableKey* key_in(const std::vector<TableKey>& table, const keys::Chord& chord) {
    const auto found = std::ranges::find(table, chord, &TableKey::chord);
    return found == table.end() ? nullptr : &*found;
}

/// The command only the game's own table has, or null.
///
/// @param table the table
/// @param id the action id
/// @return the command
const keys::GameCommand* command_of(const GameTable& table, std::string_view id) {
    const auto found = std::ranges::find(table.commands, id, &keys::GameCommand::id);
    return found == table.commands.end() ? nullptr : &*found;
}

/// The keys of one table that differ from another, each with what it does in
/// the first. A key the first does not have is listed without a command.
///
/// @param now the table
/// @param before the other
/// @return the keys
std::vector<TableKey>
table_diff(const std::vector<TableKey>& now, const std::vector<TableKey>& before) {
    std::vector<TableKey> differ;
    for (const TableKey& key : now) {
        const TableKey* was = key_in(before, key.chord);
        if (was == nullptr || *was != key)
            differ.push_back(key);
    }
    for (const TableKey& was : before) {
        if (key_in(now, was.chord) == nullptr)
            differ.push_back({was.chord, {}, {}});
    }
    return differ;
}

/// True when the table no longer gives an action the keys the game came with.
///
/// @param table the table
/// @param id the action id
/// @return true when Reset has a key to put back
bool table_changed(const GameTable& table, std::string_view id) {
    const auto moved = [&](const std::vector<TableKey>& from, const std::vector<TableKey>& to) {
        return std::ranges::any_of(from, [&](const TableKey& key) {
            if (key.action != id)
                return false;
            const TableKey* other = key_in(to, key.chord);
            return other == nullptr || *other != key;
        });
    };
    return moved(table.now, table.installed) || moved(table.installed, table.now);
}

/// The table with one action's keys as the game came with them. A key another
/// command took from the action returns to it, and a key the action took
/// returns to the command that had it.
///
/// @param table the table
/// @param id the action id
/// @return the keys
std::vector<TableKey> table_reset(const GameTable& table, std::string_view id) {
    std::vector<TableKey> next;
    for (const TableKey& key : table.now) {
        const TableKey* installed = key_in(table.installed, key.chord);
        if (key.action != id && (installed == nullptr || installed->action != id))
            next.push_back(key);
        else if (installed != nullptr)
            next.push_back(*installed);
    }
    for (const TableKey& key : table.installed) {
        if (key.action == id && key_in(table.now, key.chord) == nullptr)
            next.push_back(key);
    }
    return next;
}

/// The category id of one bound action. Empty when the editor does not list it.
///
/// @param bound the action
/// @param inputs the inputs
/// @return the category id
std::string category_id(const keys::Bound& bound, const EditorInputs& inputs) {
    const std::string& id = bound.id;
    if (command_of(inputs.table, id) != nullptr)
        return std::string(table_category);
    if (id.starts_with("ui.screen-"))
        return "oa-screens";
    if (id.starts_with("select.category-") || id.starts_with("select.tag-"))
        return "mod.categories";
    if (id.starts_with("gui."))
        return "mod.menus";
    const std::string area =
        bound.entry != nullptr ? std::string(bound.entry->area) : std::string{};
    if (area == "developer")
        return inputs.developer_mode ? "developer" : std::string{};
    if (area == "megamap")
        return listed_id(inputs.hacks_on, "ui.megamap") ? "ui.megamap" : std::string{};
    if (area == "whiteboard")
        return listed_id(inputs.hacks_on, "ui.whiteboard") ? "ui.whiteboard" : std::string{};
    if (bound.entry != nullptr) {
        for (const std::string_view source : bound.entry->source) {
            if (listed_id(inputs.hacks_on, source) && !main_area(area))
                return std::string(source);
        }
    }
    if (main_area(area))
        return area;
    return {};
}

/// Where an action works.
///
/// @param hooks the lookup
/// @param bits the context bits
/// @param held true when the action is held
/// @param area_title the area's title, already looked up
/// @return the line
std::string
where_text(const TextHooks& hooks, uint32_t bits, bool held, const std::string& area_title) {
    std::string context;
    if ((bits & (1U << 4)) != 0)
        context = show(hooks, words::while_playing);
    else if ((bits & (1U << 5)) != 0)
        context = show(hooks, words::while_watching);
    else if ((bits & (1U << 13)) != 0)
        context = show(hooks, words::in_photo_mode);
    else {
        std::vector<std::string> titles;
        const std::size_t count = acts::contexts().size();
        for (std::size_t index = 0; index < count; ++index) {
            if ((bits & (1U << index)) == 0)
                continue;
            const std::string_view word = context_word(index);
            if (!word.empty())
                titles.push_back(show(hooks, word));
        }
        context = joined(titles, ", ");
    }
    const std::string playing = show(hooks, words::while_playing);
    const std::string watching = show(hooks, words::while_watching);
    if (held && (context == playing || context == watching))
        return area_title + " · " + show(hooks, words::aside_held) + " " + context;
    if (context.empty())
        return area_title;
    if (area_title.empty())
        return context;
    return area_title + " · " + context;
}

/// The conditions an action names.
///
/// @param hooks the lookup
/// @param bits the condition bits
/// @return the line; empty when none are set
std::string works_text(const TextHooks& hooks, uint32_t bits) {
    std::vector<std::string> titles;
    const std::size_t count = acts::conditions().size();
    for (std::size_t index = 0; index < count; ++index) {
        if ((bits & (1U << index)) == 0)
            continue;
        const std::string_view word = condition_word(index);
        if (!word.empty())
            titles.push_back(show(hooks, word));
    }
    return joined(titles, ", ");
}

/// The base chords as the details show them.
///
/// @param hooks the lookup
/// @param keyboard the keyboard
/// @param platform the platform
/// @param texts the chord texts
/// @param source where they come from
/// @param gadget an order-panel gadget, or empty
/// @return the line
std::string base_text(
    const TextHooks& hooks,
    const keys::KeyboardMap& keyboard,
    keys::Platform platform,
    const std::vector<std::string>& texts,
    const std::string& source,
    std::string_view gadget
) {
    std::vector<std::string> shown;
    for (const std::string& text : texts) {
        keys::ChordError error;
        const std::optional<keys::Chord> chord = keys::parse_chord(text, error);
        if (chord)
            shown.push_back(keys::display_text(*chord, keyboard, platform));
        else
            shown.push_back(text);
    }
    const std::string chords = joined(shown, ", ");
    if (!gadget.empty())
        return fill(show(hooks, words::from_order_panel), {{"chords", chords}, {"gadget", gadget}});
    if (chords.empty())
        return source;
    return fill(show(hooks, words::from_source), {{"chords", chords}, {"source", source}});
}

/// What one chord is.
///
/// @param hooks the lookup
/// @param chord the chord
/// @param keyboard the keyboard
/// @param platform the platform
/// @param step the step that bound it
/// @return the sentence
std::string explain_chord(
    const TextHooks& hooks,
    const keys::Chord& chord,
    const keys::KeyboardMap& keyboard,
    keys::Platform platform,
    keys::Step step
) {
    std::string text;
    if (chord.kind == keys::TriggerKind::character) {
        text = fill(show(hooks, words::letter_key), {{"key", utf8_of(chord.character)}});
    } else if (chord.kind == keys::TriggerKind::place) {
        text = fill(
            show(hooks, words::place_key), {{"key", keys::display_text(chord, keyboard, platform)}}
        );
    } else if (chord.kind == keys::TriggerKind::mouse) {
        text = fill(show(hooks, words::mouse_button), {{"button", std::to_string(chord.button)}});
    } else {
        text = fill(
            show(hooks, words::named_key), {{"key", keys::display_text(chord, keyboard, platform)}}
        );
    }
    if (step == keys::Step::own) {
        text.push_back(' ');
        text += show(hooks, words::your_change);
    }
    return text;
}

/// True when the draft names an action.
///
/// @param own the draft
/// @param id the action id
/// @return true when a binding names it
bool draft_names(const keys::Layout& own, std::string_view id) {
    for (const keys::LayoutBinding& binding : own.bindings) {
        if (binding.action == id)
            return true;
    }
    return false;
}

/// True when a pair names an action.
///
/// @param clashes the pairs
/// @param id the action id
/// @return true when it is in a pair
bool in_clash(const std::vector<keys::Clash>& clashes, std::string_view id) {
    for (const keys::Clash& clash : clashes) {
        if (clash.a == id || clash.b == id)
            return true;
    }
    return false;
}

/// The mark a row shows. A clash wins, then no chord, then a draft, then fixed.
///
/// @param clashing the action is in a clash
/// @param empty the action has no chord
/// @param changed the draft names it
/// @param fixed the action's chord is fixed
/// @return the mark
kit::KeyMark row_mark(bool clashing, bool empty, bool changed, bool fixed) {
    if (clashing)
        return kit::KeyMark::clash;
    if (empty)
        return kit::KeyMark::unbound;
    if (changed)
        return kit::KeyMark::changed;
    if (fixed)
        return kit::KeyMark::fixed;
    return kit::KeyMark::none;
}

/// True when Latch is on for an action.
///
/// @param helpers the helpers in use
/// @param id the action id
/// @return true when the list names it
bool latch_is_on(const oa::formats::oakeys::Helpers& helpers, std::string_view id) {
    return helpers.toggle && listed_id(*helpers.toggle, id);
}

/// True when Hold to confirm is on for an action. Unset means every confirmable action.
///
/// @param helpers the helpers in use
/// @param id the action id
/// @return true when it requires a hold
bool confirm_is_on(const oa::formats::oakeys::Helpers& helpers, std::string_view id) {
    if (!helpers.hold_to_confirm)
        return true;
    return listed_id(*helpers.hold_to_confirm, id);
}

/// The words of one category id.
///
/// @param hooks the lookup
/// @param id the category id
/// @param inputs the inputs, for a hack's id and the mod's name
/// @param title the title
/// @param tint the tint
/// @param letter the letter
void category_look(
    const TextHooks& hooks,
    std::string_view id,
    const EditorInputs& inputs,
    std::string& title,
    kit::KeyTint& tint,
    std::string& letter
) {
    if (id == "all") {
        title = show(hooks, words::all_actions);
        tint = kit::KeyTint::none;
        letter = words::sign_all;
        return;
    }
    if (id == "common") {
        title = show(hooks, words::common_commands);
        tint = kit::KeyTint::none;
        letter = words::sign_common;
        return;
    }
    if (id == "oa-screens") {
        title = show(hooks, words::context_oa);
        tint = kit::KeyTint::none;
        letter = words::sign_oa;
        return;
    }
    if (id == table_category) {
        title = inputs.table.title;
        tint = kit::KeyTint::game;
        letter = words::sign_table;
        return;
    }
    if (id == "unknown") {
        title = show(hooks, words::not_in_version);
        tint = kit::KeyTint::none;
        letter = words::sign_unknown;
        return;
    }
    if (id == "mod.categories") {
        title = show(hooks, words::tags);
        tint = kit::KeyTint::mod;
        letter = words::sign_tags;
        return;
    }
    if (id == "mod.menus") {
        title = show(hooks, words::menus);
        tint = kit::KeyTint::mod;
        letter = show(hooks, words::letter_mod);
        return;
    }
    if (id == "developer") {
        title = show(hooks, words::developer);
        tint = kit::KeyTint::developer;
        letter = show(hooks, words::letter_developer);
        return;
    }
    if (id == "ui.megamap" || id == "ui.whiteboard") {
        const AreaRow* area = area_named(id == "ui.megamap" ? "megamap" : "whiteboard");
        if (area != nullptr) {
            title = show(hooks, area->title);
            tint = area->tint;
            letter = area->letter.empty() ? std::string{} : show(hooks, area->letter);
            return;
        }
    }
    if (const AreaRow* area = area_named(id)) {
        title = show(hooks, area->title);
        tint = area->tint;
        letter = area->letter.empty() ? std::string{} : show(hooks, area->letter);
        return;
    }
    if (listed_id(inputs.hacks_on, id)) {
        title = std::string(id);
        tint = kit::KeyTint::hacks;
        letter = show(hooks, words::letter_hacks);
        return;
    }
    title = std::string(id);
    tint = kit::KeyTint::none;
    letter.clear();
    static_cast<void>(inputs.mod_name);
}

/// Builds one listed action from a bound row.
///
/// @param bound the action
/// @param inputs the inputs
/// @param own the draft
/// @param effective the helpers in use
/// @param clashes the clashes
/// @param keyboard the keyboard
/// @return the row; category empty when it is not listed
Listed list_bound(
    const keys::Bound& bound,
    const EditorInputs& inputs,
    const keys::Layout& own,
    const oa::formats::oakeys::Helpers& effective,
    const std::vector<keys::Clash>& clashes,
    const keys::KeyboardMap& keyboard
) {
    Listed listed;
    listed.id = bound.id;
    listed.category = category_id(bound, inputs);
    if (listed.category.empty())
        return listed;
    const TextHooks& hooks = inputs.text;
    category_look(
        hooks, listed.category, inputs, listed.category_title, listed.tint, listed.letter
    );
    listed.entry = bound.entry;
    const keys::GuiKey* made = gui_key(inputs.mod, bound.id);
    const keys::GameCommand* command = command_of(inputs.table, bound.id);
    if (bound.entry != nullptr) {
        const ActionWords* game_text = game_words(hooks, bound.id);
        listed.name = action_name(hooks, bound.id, bound.entry->words.name);
        listed.description = show(
            hooks,
            game_text != nullptr && !game_text->description.empty() ? game_text->description
                                                                    : bound.entry->words.description
        );
        listed.latchable = !bound.fixed && bound.entry->latchable;
        listed.confirmable = !bound.fixed && bound.entry->confirmable;
        // An order the game names itself is not on Total Annihilation's button.
        if (game_text == nullptr)
            listed.gadget = std::string(bound.entry->gadget);
    } else if (made != nullptr) {
        if (!made->caption.empty())
            listed.name = button_name(made->caption);
        else
            listed.name = made->gadget.empty() ? bound.id : made->gadget;
        listed.description = made->help;
        listed.gadget = made->gadget;
        listed.menu = button_name(made->menu);
    } else if (
        bound.id.starts_with("select.category-") &&
        bound.id.size() > std::string("select.category-").size()
    ) {
        listed.name = utf8_of(static_cast<char32_t>(bound.id.back() - 'a' + 'A'));
    } else if (bound.id.starts_with("select.tag-")) {
        name_tag(hooks, tag_display_word(inputs, bound.id), listed);
    } else if (command != nullptr) {
        listed.name = command->name;
    } else {
        listed.name = bound.id;
    }
    listed.of_game = bound.fixed;
    listed.read_only = bound.fixed;
    listed.changed =
        !bound.fixed && (draft_names(own, bound.id) || table_changed(inputs.table, bound.id));
    listed.latch_on = listed.latchable && latch_is_on(effective, bound.id);
    listed.confirm_on = listed.confirmable && confirm_is_on(effective, bound.id);
    const acts::Kind kind = kind_of(bound);
    listed.kind = kind_text(hooks, kind);
    for (const keys::BoundChord& held : bound.chords) {
        listed.chords.push_back(held.chord);
        listed.steps.push_back(held.step);
    }
    listed.mark = row_mark(
        in_clash(clashes, bound.id),
        listed.chords.empty(),
        listed.changed,
        bound.fixed || (bound.entry != nullptr && bound.entry->fixed)
    );
    std::vector<std::string> aside;
    if (kind == acts::Kind::hold)
        aside.push_back(show(hooks, words::aside_held));
    if (listed.latch_on)
        aside.push_back(show(hooks, words::aside_latches));
    if (listed.confirm_on)
        aside.push_back(show(hooks, words::aside_confirm));
    for (const std::string& word : inputs.mod.tags) {
        const std::string action = keys::tag_action_id(word);
        if (action.empty() || action.starts_with("select.tag-"))
            continue;
        const bool held_here = action == bound.id;
        const bool replaced = bound.entry != nullptr && bound.entry->replaces == action;
        if (held_here || replaced)
            aside.push_back(word);
    }
    listed.aside = joined(aside, " · ");
    const bool held = kind == acts::Kind::hold;
    const std::string& place = listed.menu.empty() ? listed.category_title : listed.menu;
    // The table's keys are the battle's.
    listed.where = command != nullptr ? place + " · " + show(hooks, words::while_playing)
                                      : where_text(hooks, bound.contexts, held, place);
    listed.works_with = works_text(hooks, bound.when);
    std::vector<std::string> defaults;
    std::string source;
    std::string panel;
    if (bound.entry != nullptr) {
        for (const std::string_view text : bound.entry->defaults)
            defaults.emplace_back(text);
        std::vector<std::string> sources;
        for (const std::string_view token : bound.entry->source)
            sources.push_back(source_text(hooks, token));
        source = joined(sources, ", ");
    } else if (bound.id.starts_with("select.category-")) {
        defaults.push_back(std::string("Ctrl+") + listed.name);
        source = source_text(hooks, "3.1c");
    } else if (bound.id.starts_with("select.tag-")) {
        source = source_text(hooks, "data");
    } else if (made != nullptr) {
        source = source_text(hooks, "data");
        if (order_panel(made->gadget))
            panel = made->gadget;
    } else if (command != nullptr) {
        for (const TableKey& key : inputs.table.installed) {
            if (key.action == bound.id)
                defaults.push_back(keys::chord_text(key.chord));
        }
        source = inputs.table.title;
    }
    listed.base = base_text(hooks, keyboard, inputs.platform, defaults, source, panel);
    return listed;
}

/// Builds one read-only row from a name this version does not know.
///
/// @param binding the binding
/// @param inputs the inputs
/// @param own the draft
/// @param clashes the clashes
/// @return the row
Listed list_unknown(
    const keys::LayoutBinding& binding,
    const EditorInputs& inputs,
    const keys::Layout& own,
    const std::vector<keys::Clash>& clashes
) {
    Listed listed;
    listed.id = binding.action;
    listed.read_only = true;
    listed.changed = draft_names(own, binding.action);
    constexpr std::string_view prefix = "select.tag-";
    const bool missing_tag =
        binding.action.starts_with(prefix) && binding.action.size() > prefix.size();
    listed.category = missing_tag ? "mod.categories" : "unknown";
    category_look(
        inputs.text, listed.category, inputs, listed.category_title, listed.tint, listed.letter
    );
    if (missing_tag) {
        name_tag(inputs.text, std::string_view(binding.action).substr(prefix.size()), listed);
        listed.aside = show(inputs.text, words::not_in_loaded_units);
    } else {
        listed.name = binding.action;
    }
    for (const keys::Chord& chord : binding.chords) {
        listed.chords.push_back(chord);
        listed.steps.push_back(keys::Step::own);
    }
    listed.mark =
        row_mark(in_clash(clashes, binding.action), listed.chords.empty(), listed.changed, false);
    listed.where = listed.category_title;
    return listed;
}

/// The layers an action's keys are read in.
///
/// @param resolved the bindings in use
/// @param action the action id
/// @return its context bits; none for a name that is no action
uint32_t contexts_in(const keys::Resolved& resolved, std::string_view action) {
    for (const keys::Bound& row : resolved.actions) {
        if (row.id == action)
            return row.contexts;
    }
    if (const acts::Action* entry = acts::find(action))
        return entry->context;
    return 0;
}

/// Chords the draft took, so the other action lost them at resolution.
///
/// Only a later step and an earlier line in the same file are a take. A fixed
/// key, a fifth chord and the number-key swap are not: those are not a pair
/// the card gives back.
///
/// @param resolved the bindings in use, and the chords that lost
/// @param own the draft
/// @return one entry per chord the draft took
std::vector<DraftTake> takes_of(const keys::Resolved& resolved, const keys::Layout& own) {
    std::vector<DraftTake> takes;
    for (const keys::Lost& lost : resolved.lost) {
        if (lost.reason != keys::LostReason::later_step &&
            lost.reason != keys::LostReason::earlier_in_file)
            continue;
        if (lost.winner.empty() || lost.action.empty())
            continue;
        if (!draft_names(own, lost.winner) && !draft_names(own, lost.action))
            continue;
        DraftTake take;
        take.winner = lost.winner;
        take.loser = lost.action;
        take.chord = lost.chord;
        takes.push_back(std::move(take));
    }
    return takes;
}

/// Every row the editor lists, in category order, from bindings already resolved.
///
/// @param inputs the inputs
/// @param own the draft
/// @param has_chosen a layout other than OA default is in use
/// @param chosen that layout
/// @param helpers the draft's helpers
/// @param resolved the bindings in use
/// @param found their clashing pairs
/// @return the rows
std::vector<Listed> list_resolved(
    const EditorInputs& inputs,
    const keys::Layout& own,
    bool has_chosen,
    const LayoutSummary& chosen,
    const oa::formats::oakeys::Helpers& helpers,
    const keys::Resolved& resolved,
    const std::vector<keys::Clash>& found
) {
    std::vector<keys::Clash> clashes = found;
    // A chord the draft took is still listed, on both actions, even though
    // resolution already dropped the loser's copy.
    for (const DraftTake& take : takes_of(resolved, own)) {
        keys::Clash mark;
        mark.a = take.winner;
        mark.b = take.loser;
        mark.chord = take.chord;
        clashes.push_back(std::move(mark));
    }
    oa::formats::oakeys::Helpers effective =
        has_chosen ? chosen.helpers : oa::formats::oakeys::Helpers{};
    if (helpers.toggle)
        effective.toggle = helpers.toggle;
    if (helpers.hold_to_confirm)
        effective.hold_to_confirm = helpers.hold_to_confirm;

    std::vector<Listed> rows;
    rows.reserve(resolved.actions.size() + resolved.unknown.size());
    for (const keys::Bound& bound : resolved.actions) {
        Listed listed = list_bound(bound, inputs, own, effective, clashes, inputs.keyboard);
        if (!listed.category.empty())
            rows.push_back(std::move(listed));
    }
    for (const keys::LayoutBinding& binding : resolved.unknown)
        rows.push_back(list_unknown(binding, inputs, own, clashes));
    return rows;
}

/// Reports which commands the editor can show.
///
/// @param inputs the editor inputs
/// @param id the action id
/// @return how the game reads this command
keys::ActionUse editor_use(const EditorInputs& inputs, std::string_view id) {
    return inputs.action_use ? inputs.action_use(inputs.action_context, id, inputs.scheme)
                             : keys::ActionUse::bound;
}

/// Uses the same commands for the draft, its previews and both key pictures.
///
/// @param inputs the editor inputs
/// @param own the draft
/// @param chosen the selected layout, or null for the default
/// @param number_keys whether numbers select groups
/// @return the bindings to resolve
keys::ResolveInput editor_bindings(
    const EditorInputs& inputs,
    const keys::Layout& own,
    const LayoutSummary* chosen,
    bool number_keys
) {
    keys::ResolveInput input;
    input.base = inputs.base;
    input.game = &inputs.game;
    input.game_commands = &inputs.table.commands;
    input.chosen = chosen ? &chosen->layout : nullptr;
    input.mod = &inputs.mod;
    input.action_use = inputs.action_use;
    input.action_context = inputs.action_context;
    input.own = &own;
    input.hacks_on = inputs.hacks_on;
    input.scheme = inputs.scheme;
    input.number_keys_select_groups = number_keys;
    input.platform = inputs.platform;
    input.keyboard = &inputs.keyboard;
    return input;
}

/// Every row the editor lists, in category order.
///
/// @param inputs the inputs
/// @param own the draft
/// @param has_chosen a layout other than OA default is in use
/// @param chosen that layout
/// @param helpers the draft's helpers
/// @param number_keys SwitchAlt
/// @return the rows
std::vector<Listed> build_list(
    const EditorInputs& inputs,
    const keys::Layout& own,
    bool has_chosen,
    const LayoutSummary& chosen,
    const oa::formats::oakeys::Helpers& helpers,
    bool number_keys
) {
    const auto input = editor_bindings(inputs, own, has_chosen ? &chosen : nullptr, number_keys);
    resolutions.fetch_add(1, std::memory_order_relaxed);
    const keys::Resolved resolved = keys::resolve(input);
    const std::vector<keys::Clash> clashes = keys::find_clashes(resolved, input);
    return list_resolved(inputs, own, has_chosen, chosen, helpers, resolved, clashes);
}

/// The row one action lists as, made alone from bindings already resolved:
/// the other rows are not made. Its mark is not set.
///
/// @param inputs the inputs
/// @param own the draft
/// @param effective the helpers in use
/// @param resolved the bindings in use
/// @param id the action id
/// @return the row; nothing when the list does not show the action
std::optional<Listed> listed_alone(
    const EditorInputs& inputs,
    const keys::Layout& own,
    const oa::formats::oakeys::Helpers& effective,
    const keys::Resolved& resolved,
    std::string_view id
) {
    const std::vector<keys::Clash> no_clashes;
    for (const keys::Bound& bound : resolved.actions) {
        if (bound.id != id)
            continue;
        Listed listed = list_bound(bound, inputs, own, effective, no_clashes, inputs.keyboard);
        if (!listed.category.empty())
            return listed;
    }
    for (const keys::LayoutBinding& binding : resolved.unknown) {
        if (binding.action == id)
            return list_unknown(binding, inputs, own, no_clashes);
    }
    return std::nullopt;
}

/// The words a search matches, folded.
///
/// @param listed the row
/// @return the haystack
std::string haystack_of(const Listed& listed) {
    return folded(
        listed.name + " " + listed.description + " " + listed.aside + " " + listed.id + " " +
        listed.gadget + " " + listed.menu + " " + listed.category_title
    );
}

/// True when every word of the query occurs in the haystack.
///
/// @param listed the row
/// @param query the search
/// @return true when it matches
bool matches(const Listed& listed, std::string_view query) {
    if (query.empty())
        return true;
    const std::string haystack = haystack_of(listed);
    std::string word;
    const std::string folded_query = folded(query);
    const auto take = [&]() { return word.empty() || haystack.find(word) != std::string::npos; };
    for (const char byte : folded_query) {
        if (byte == ' ') {
            if (!take())
                return false;
            word.clear();
        } else {
            word.push_back(byte);
        }
    }
    return take();
}

/// True when a filter keeps a row.
///
/// @param listed the row
/// @param filter the filter
/// @return true when it stays
bool kept(const Listed& listed, Filter filter) {
    switch (filter) {
    case Filter::changed:
        return listed.changed;
    case Filter::clashes:
        return listed.mark == kit::KeyMark::clash;
    case Filter::unbound:
        return listed.chords.empty();
    case Filter::latchable:
        return listed.latchable;
    case Filter::all:
        break;
    }
    return true;
}

/// Copies a listed row into the screen's row.
///
/// @param listed the row
/// @return the row
Row row_of(const Listed& listed) {
    Row row;
    row.id = listed.id;
    row.name = listed.name;
    row.aside = listed.aside;
    row.where = listed.where;
    row.mark = listed.mark;
    row.chords = listed.chords;
    row.read_only = listed.read_only;
    row.category = listed.category;
    row.menu = listed.menu;
    row.changed = listed.changed;
    return row;
}

/// Finds a listed row.
///
/// @param rows the rows
/// @param id the action id
/// @return the row, or null
const Listed* find_listed(const std::vector<Listed>& rows, std::string_view id) {
    for (const Listed& listed : rows) {
        if (listed.id == id)
            return &listed;
    }
    return nullptr;
}

/// True when an id is an action this version does not know.
///
/// @param rows the rows
/// @param id the action id
/// @return true when the row is read only
bool unknown_row(const std::vector<Listed>& rows, std::string_view id) {
    const Listed* listed = find_listed(rows, id);
    return listed != nullptr && listed->read_only && !listed->of_game;
}

/// Replaces or appends one draft binding.
///
/// @param own the draft
/// @param id the action id
/// @param chords the chords that remain
void put_binding(keys::Layout& own, std::string id, std::vector<keys::Chord> chords) {
    for (keys::LayoutBinding& binding : own.bindings) {
        if (binding.action == id) {
            binding.chords = std::move(chords);
            return;
        }
    }
    keys::LayoutBinding binding;
    binding.action = std::move(id);
    binding.chords = std::move(chords);
    own.bindings.push_back(std::move(binding));
}

/// Drops one draft binding.
///
/// @param own the draft
/// @param id the action id
/// @return true when it was there
bool erase_binding(keys::Layout& own, std::string_view id) {
    for (auto binding = own.bindings.begin(); binding != own.bindings.end(); ++binding) {
        if (binding->action == id) {
            own.bindings.erase(binding);
            return true;
        }
    }
    return false;
}

/// The own manifest's other keys.
///
/// @param layout_id the layout the changes sit on
/// @param helpers the draft's helpers
/// @return the manifest, with no bindings yet
oa::formats::oakeys::Manifest
own_rest(std::string_view layout_id, const oa::formats::oakeys::Helpers& helpers) {
    oa::formats::oakeys::Manifest manifest;
    manifest.format = oa::formats::oakeys::format_version;
    manifest.id = std::string("own-") + std::string(layout_id);
    manifest.name = "Your changes";
    manifest.version.major = 1;
    manifest.version.minor = 0;
    manifest.version.parts = 2;
    manifest.author.name = std::string(own_author);
    manifest.tags = {"own"};
    manifest.base = oa::formats::oakeys::Base::oa_default;
    manifest.helpers = helpers;
    return manifest;
}

/// An installed layout as a manifest.
///
/// @param summary the layout
/// @return the manifest
oa::formats::oakeys::Manifest manifest_of(const LayoutSummary& summary) {
    oa::formats::oakeys::Manifest rest;
    rest.format = oa::formats::oakeys::format_version;
    rest.id = summary.id;
    rest.name = summary.name;
    rest.version.major = 1;
    rest.version.minor = 0;
    rest.version.parts = 2;
    rest.author.name = summary.author.empty() ? std::string(own_author) : summary.author;
    rest.description = summary.description;
    rest.tags = {"own"};
    rest.base = oa::formats::oakeys::Base::oa_default;
    rest.helpers = summary.helpers;
    keys::Layout layout = summary.layout;
    layout.id = summary.id;
    layout.base = keys::Base::oa_default;
    return keys::manifest_from_layout(layout, rest);
}

/// How two drafts' bindings differ.
///
/// @param left one draft
/// @param right the other
/// @return how many bindings differ
std::size_t binding_diff(const keys::Layout& left, const keys::Layout& right) {
    std::size_t count = 0;
    for (const keys::LayoutBinding& binding : left.bindings) {
        bool same = false;
        for (const keys::LayoutBinding& other : right.bindings) {
            if (binding_line(binding) == binding_line(other))
                same = true;
        }
        if (!same)
            ++count;
    }
    for (const keys::LayoutBinding& binding : right.bindings) {
        bool found = false;
        for (const keys::LayoutBinding& other : left.bindings) {
            if (other.action == binding.action)
                found = true;
        }
        if (!found)
            ++count;
    }
    return count;
}

} // namespace

namespace keys = oa::ui::key_bindings;
namespace acts = oa::data::input_actions;

Editor::Editor(EditorInputs inputs) : inputs_(std::move(inputs)) {
    own_ = inputs_.own;
    helpers_ = inputs_.helpers;
    number_keys_ = inputs_.number_keys_select_groups;
    has_chosen_ = inputs_.has_chosen;
    chosen_ = inputs_.chosen;
    installed_ = inputs_.installed;
    if (!inputs_.table.commands.empty())
        use_table(std::move(inputs_.table.now));
    opened_.table = inputs_.table.now;
    opened_.layout_id = layout_id();
    opened_.number_keys = number_keys_;
    opened_.scheme = inputs_.scheme;
    opened_.own = own_;
    opened_.helpers = helpers_;
    for (const LayoutSummary& layout : installed_)
        opened_.names.push_back(layout.id + "\t" + layout.name + "\t" + layout.description);
}

keys::ResolveInput Editor::resolve_input() const {
    return editor_bindings(inputs_, own_, has_chosen_ ? &chosen_ : nullptr, number_keys_);
}

keys::Resolved Editor::resolved() const {
    return in_use()->resolved;
}

oa::formats::oakeys::Helpers Editor::effective_helpers() const {
    oa::formats::oakeys::Helpers helpers =
        has_chosen_ ? chosen_.helpers : oa::formats::oakeys::Helpers{};
    if (helpers_.toggle)
        helpers.toggle = helpers_.toggle;
    if (helpers_.hold_to_confirm)
        helpers.hold_to_confirm = helpers_.hold_to_confirm;
    if (helpers_.sticky_modifiers)
        helpers.sticky_modifiers = helpers_.sticky_modifiers;
    if (helpers_.pointer_keys)
        helpers.pointer_keys = helpers_.pointer_keys;
    if (helpers_.radial_orders)
        helpers.radial_orders = helpers_.radial_orders;
    if (helpers_.edge_scroll)
        helpers.edge_scroll = helpers_.edge_scroll;
    return helpers;
}

namespace {

/// The rows the editor lists from its draft.
///
/// @param inputs the inputs
/// @param own the draft
/// @param has_chosen a layout other than OA default is in use
/// @param chosen that layout
/// @param helpers the draft's helpers
/// @param number_keys SwitchAlt
/// @return the rows
std::vector<Listed> listed_of(
    const EditorInputs& inputs,
    const keys::Layout& own,
    bool has_chosen,
    const LayoutSummary& chosen,
    const oa::formats::oakeys::Helpers& helpers,
    bool number_keys
) {
    return build_list(inputs, own, has_chosen, chosen, helpers, number_keys);
}

/// Keeps the bindings this version does not know, and clears the helpers.
///
/// @param rows the rows as they are listed
/// @param own the draft
/// @param helpers the draft's helpers
void keep_unknowns(
    const std::vector<Listed>& rows, keys::Layout& own, oa::formats::oakeys::Helpers& helpers
) {
    std::vector<keys::LayoutBinding> kept;
    for (const keys::LayoutBinding& binding : own.bindings) {
        if (unknown_row(rows, binding.action))
            kept.push_back(binding);
    }
    own.bindings = std::move(kept);
    helpers = {};
}

/// True when a chord is Escape's fixed chord on a fixed action.
///
/// @param listed the row
/// @param chord the chord
/// @param keyboard the keyboard
/// @return true when it cannot be removed
bool fixed_escape(
    const Listed& listed, const keys::Chord& chord, const keys::KeyboardMap& keyboard
) {
    return listed.entry != nullptr && listed.entry->fixed &&
           keys::same_key(chord, escape_chord(), &keyboard);
}

/// True when a folder name and an id name one folder, ASCII letters compared
/// without case, as a folder name is on some systems.
///
/// @param folder the folder's name
/// @param id the id
/// @return true when they match
bool same_folder(std::string_view folder, std::string_view id) {
    if (folder.size() != id.size())
        return false;
    for (std::size_t index = 0; index < folder.size(); ++index) {
        char one = folder[index];
        char two = id[index];
        if (one >= 'A' && one <= 'Z')
            one = static_cast<char>(one - 'A' + 'a');
        if (two >= 'A' && two <= 'Z')
            two = static_cast<char>(two - 'A' + 'a');
        if (one != two)
            return false;
    }
    return true;
}

/// A slug that is not already a layout id, a built-in id or a folder in Keys.
///
/// @param name the name the player typed
/// @param installed the layouts already installed
/// @param folders every folder name in the Keys folder
/// @return the slug
std::string unique_slug(
    std::string_view name,
    const std::vector<LayoutSummary>& installed,
    const std::vector<std::string>& folders
) {
    const std::string base = slug_of(name);
    auto taken = [&](const std::string& id) {
        if (id == "oa-default" || id == "classic" || id.starts_with("own-"))
            return true;
        for (const LayoutSummary& layout : installed) {
            if (layout.id == id)
                return true;
        }
        for (const std::string& folder : folders) {
            if (same_folder(folder, id))
                return true;
        }
        return false;
    };
    if (!taken(base))
        return base;
    for (int suffix = 2; suffix < 10000; ++suffix) {
        const std::string id = base + "-" + std::to_string(suffix);
        if (!taken(id))
            return id;
    }
    return base + "-x";
}

/// The id at the start of an "id\\tname" line.
///
/// @param line the line
/// @return the id
std::string line_id(const std::string& line) {
    const std::size_t tab = line.find('\t');
    if (tab == std::string::npos)
        return line;
    return line.substr(0, tab);
}

/// The name after the tab of an "id\\tname" line.
///
/// @param line the line
/// @return the name
std::string line_name(const std::string& line) {
    const std::size_t tab = line.find('\t');
    if (tab == std::string::npos)
        return {};
    return line.substr(tab + 1);
}

/// Folds one ASCII letter. Any other byte is kept.
///
/// @param byte the byte
/// @return the folded byte
unsigned char folded_byte(unsigned char byte) {
    if (byte >= 'A' && byte <= 'Z')
        return static_cast<unsigned char>(byte - 'A' + 'a');
    return byte;
}

/// True when the left word sorts first, ASCII case ignored.
///
/// @param left one Category word
/// @param right the other
/// @return true when the registry would list `left` first
bool word_before(std::string_view left, std::string_view right) {
    const std::size_t count = left.size() < right.size() ? left.size() : right.size();
    for (std::size_t index = 0; index < count; ++index) {
        const unsigned char a = folded_byte(static_cast<unsigned char>(left[index]));
        const unsigned char b = folded_byte(static_cast<unsigned char>(right[index]));
        if (a != b)
            return a < b;
    }
    return left.size() < right.size();
}

/// The listed action a tag word shows, or the action that replaces it.
///
/// @param rows the listed actions
/// @param action the action the word maps to
/// @return the row, or null
const Listed* action_row(const std::vector<Listed>& rows, std::string_view action) {
    if (const Listed* direct = find_listed(rows, action))
        return direct;
    for (const Listed& row : rows) {
        if (row.entry != nullptr && row.entry->replaces == action)
            return &row;
    }
    return nullptr;
}

/// The Tags group: one row per gathered word, then the group's other rows.
///
/// A word another action holds lists that action. All still lists it once,
/// in the action's own category. A tag the loaded units lack stays here.
///
/// @param listed the listed actions
/// @param inputs the inputs
/// @param filter the filter
/// @param query the search
/// @return the rows
std::vector<Row> tag_group_rows(
    const std::vector<Listed>& listed,
    const EditorInputs& inputs,
    Filter filter,
    std::string_view query
) {
    std::vector<std::size_t> order(inputs.mod.tags.size());
    for (std::size_t index = 0; index < order.size(); ++index)
        order[index] = index;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t left, std::size_t right) {
        return word_before(inputs.mod.tags[left], inputs.mod.tags[right]);
    });

    std::vector<std::string> shown;
    std::vector<Row> out;
    auto take = [&](const Listed& row) {
        if (listed_id(shown, row.id))
            return;
        shown.push_back(row.id);
        if (!kept(row, filter) || !matches(row, query))
            return;
        Row copy = row_of(row);
        copy.category = "mod.categories";
        out.push_back(std::move(copy));
    };
    for (const std::size_t index : order) {
        const std::string action = keys::tag_action_id(inputs.mod.tags[index]);
        if (action.empty())
            continue;
        const Listed* row = action_row(listed, action);
        if (row != nullptr)
            take(*row);
    }
    for (const Listed& row : listed) {
        if (row.category == "mod.categories")
            take(row);
    }
    return out;
}

/// The categories, in the order the nav shows them, with how many rows each holds.
///
/// @param listed the rows
/// @param inputs the inputs
/// @return the categories
std::vector<CategoryEntry>
categories_of(const std::vector<Listed>& listed, const EditorInputs& inputs) {
    auto count_of = [&](std::string_view id) {
        std::size_t count = 0;
        for (const Listed& row : listed) {
            if (row.category == id)
                ++count;
        }
        return count;
    };
    std::vector<CategoryEntry> out;
    auto add = [&](std::string id, std::size_t count, bool read_only) {
        CategoryEntry entry;
        entry.id = std::move(id);
        entry.count = count;
        entry.read_only = read_only;
        category_look(inputs.text, entry.id, inputs, entry.title, entry.tint, entry.letter);
        out.push_back(std::move(entry));
    };
    std::size_t common = 0;
    for (const Listed& row : listed) {
        if (common_command(row.id))
            ++common;
    }
    add("common", common, false);
    for (const AreaRow& area : kAreas) {
        const std::size_t count = count_of(area.id);
        // A game that has none of an area's actions has no such area.
        if (area.main && count > 0)
            add(std::string(area.id), count, false);
    }
    std::vector<std::string> hacks;
    for (const std::string_view hack : acts::hack_ids()) {
        if (listed_id(inputs.hacks_on, hack))
            hacks.emplace_back(hack);
    }
    for (const std::string& hack : inputs.hacks_on) {
        if (!listed_id(hacks, hack))
            hacks.push_back(hack);
    }
    if (!hacks.empty()) {
        CategoryEntry heading;
        heading.id = "heading.hacks";
        heading.title = show(inputs.text, words::hacks_on);
        heading.read_only = true;
        out.push_back(std::move(heading));
        for (const std::string& hack : hacks)
            add(hack, count_of(hack), false);
    }
    const std::size_t tag_count = tag_group_rows(listed, inputs, Filter::all, "").size();
    const bool mod_rows = tag_count > 0 || count_of("mod.menus") > 0;
    const bool mod_data =
        !inputs.mod.categories.empty() || !inputs.mod.keys.empty() || !inputs.mod.tags.empty();
    // The mod's name heads its tags and its menu buttons. With no name there
    // is no heading: Tags would stand over Tags.
    if (!inputs.mod_name.empty() && (mod_rows || mod_data)) {
        CategoryEntry heading;
        heading.id = "heading.mod";
        heading.title = inputs.mod_name;
        heading.read_only = true;
        out.push_back(std::move(heading));
    }
    if (tag_count > 0 || !inputs.mod.categories.empty() || !inputs.mod.tags.empty())
        add("mod.categories", tag_count, false);
    if (count_of("mod.menus") > 0 || !inputs.mod.keys.empty())
        add("mod.menus", count_of("mod.menus"), false);
    if (inputs.developer_mode)
        add("developer", count_of("developer"), false);
    add("oa-screens", count_of("oa-screens"), false);
    if (!inputs.table.commands.empty())
        add(std::string(table_category), count_of(table_category), false);
    if (count_of("unknown") > 0)
        add("unknown", count_of("unknown"), true);
    // The mod's menu buttons, a thousand in some mods, are counted in their
    // own category, where they stand under their screens.
    add("all", listed.size() - count_of("mod.menus"), false);
    return out;
}

} // namespace

/// The list's rows and the nav's categories, as the draft lists them.
struct Editor::Listing {
    std::vector<Listed> listed{};            ///< every row, in category order
    std::vector<CategoryEntry> categories{}; ///< the nav's categories
};

std::shared_ptr<const Editor::InUse> Editor::in_use() const {
    if (in_use_)
        return in_use_;
    auto made = std::make_shared<InUse>();
    const keys::ResolveInput input = resolve_input();
    resolutions.fetch_add(1, std::memory_order_relaxed);
    made->resolved = keys::resolve(input);
    std::shared_ptr<const InUse> found = std::move(made);
    // During a change the draft may move between two questions.
    if (step_depth_ == 0)
        in_use_ = found;
    return found;
}

std::shared_ptr<const Editor::Listing> Editor::listing() const {
    if (listing_)
        return listing_;
    const std::shared_ptr<const InUse> bound = in_use();
    auto made = std::make_shared<Listing>();
    made->listed = list_resolved(
        inputs_, own_, has_chosen_, chosen_, helpers_, bound->resolved, clashes_of(*bound)
    );
    made->categories = categories_of(made->listed, inputs_);
    std::shared_ptr<const Listing> found = std::move(made);
    if (step_depth_ == 0)
        listing_ = found;
    return found;
}

const std::vector<keys::Clash>& Editor::clashes_of(const InUse& bound) const {
    if (!bound.clashes)
        bound.clashes = keys::find_clashes(bound.resolved, resolve_input());
    return *bound.clashes;
}

void Editor::forget_kept() noexcept {
    in_use_.reset();
    listing_.reset();
}

std::vector<CategoryEntry> Editor::categories() const {
    return listing()->categories;
}

std::vector<Row>
Editor::rows(std::string_view category, Filter filter, std::string_view query) const {
    if (category.starts_with("heading."))
        return {};
    const std::shared_ptr<const Listing> listing_now = listing();
    const std::vector<Listed>& listed = listing_now->listed;
    if (category == "mod.categories")
        return tag_group_rows(listed, inputs_, filter, query);
    if (category == "common") {
        // The common commands in their own order. A search reaches every
        // action: the common commands that match come first, then the rest
        // in the nav's order.
        std::vector<Row> out;
        for (const std::string_view id : kCommon) {
            const Listed* row = find_listed(listed, id);
            if (row == nullptr || !kept(*row, filter) || !matches(*row, query))
                continue;
            Row copy = row_of(*row);
            copy.area = row->menu.empty() ? row->category_title : row->menu;
            out.push_back(std::move(copy));
        }
        if (query.empty())
            return out;
        for (Row& row : rows("all", filter, query)) {
            if (common_command(row.id))
                continue;
            if (const Listed* one = find_listed(listed, row.id))
                row.area = one->menu.empty() ? one->category_title : one->menu;
            out.push_back(std::move(row));
        }
        return out;
    }
    const bool every = category.empty() || category == "all";
    if (!every) {
        std::vector<Row> out;
        for (const Listed& row : listed) {
            if (row.category != category || !kept(row, filter) || !matches(row, query))
                continue;
            out.push_back(row_of(row));
        }
        return out;
    }
    // Every category's rows in the nav's order: each row's place in the nav
    // is found once, then the rows are put in that order.
    // The mod's menu buttons, a thousand in some mods, would bury every other
    // action in All actions. They stay in their own category until something
    // asks for them there: a search, the changes or the clashes.
    const bool buttons = category.empty() || !query.empty() || filter == Filter::changed ||
                         filter == Filter::clashes;
    const std::vector<CategoryEntry>& order = listing_now->categories;
    auto index_of = [&](const std::string& id) {
        std::size_t index = 0;
        for (const CategoryEntry& entry : order) {
            if (entry.id.starts_with("heading."))
                continue;
            if (entry.id == id)
                return index;
            ++index;
        }
        return order.size();
    };
    std::vector<std::pair<std::size_t, const Listed*>> placed;
    placed.reserve(listed.size());
    for (const Listed& row : listed) {
        if ((!buttons && row.category == "mod.menus") || !kept(row, filter) || !matches(row, query))
            continue;
        placed.emplace_back(index_of(row.category), &row);
    }
    std::stable_sort(placed.begin(), placed.end(), [](const auto& left, const auto& right) {
        return left.first < right.first;
    });
    std::vector<Row> out;
    out.reserve(placed.size());
    for (const auto& [index, row] : placed)
        out.push_back(row_of(*row));
    return out;
}

Details Editor::details(std::string_view id) const {
    Details shown;
    // While the rows are kept the row is found among them. Otherwise it is
    // made alone, so one action's details do not list every row.
    const std::shared_ptr<const Listing> listing_now = listing_;
    std::optional<Listed> alone;
    const Listed* row = nullptr;
    if (listing_now) {
        row = find_listed(listing_now->listed, id);
    } else {
        alone = listed_alone(inputs_, own_, effective_helpers(), in_use()->resolved, id);
        if (alone)
            row = &*alone;
    }
    // A hack's actions stay out of the list until the hack is on. An import
    // can still have written their chords, and those chords are what SAVE writes.
    if (row == nullptr) {
        for (const keys::LayoutBinding& binding : own_.bindings) {
            if (binding.action != id)
                continue;
            shown.id = std::string(id);
            if (const acts::Action* action = acts::find(id))
                shown.name = action_name(inputs_.text, id, action->words.name);
            for (const keys::Chord& chord : binding.chords) {
                ChordDetail detail;
                detail.chord = chord;
                detail.step = keys::Step::own;
                shown.chords.push_back(std::move(detail));
            }
            return shown;
        }
        return shown;
    }
    shown.id = row->id;
    shown.name = row->name;
    shown.where = row->where;
    shown.kind = row->kind;
    shown.base = row->base;
    shown.description = row->description;
    shown.works_with = row->works_with;
    shown.latch_offered = row->latchable;
    shown.latch_on = row->latch_on;
    shown.confirm_offered = row->confirmable;
    shown.confirm_on = row->confirm_on;
    shown.confirm_setting_off = row->confirmable && !inputs_.hold_to_confirm_setting;
    shown.from = of_table(id) ? inputs_.table.title : layout_name();
    shown.reset = fill(show(inputs_.text, words::reset_to), {{"layout", shown.from}});
    shown.read_only = row->read_only;
    shown.tint = row->tint;
    shown.letter = row->letter;
    shown.technical = row->id;
    if (!row->gadget.empty() && row->gadget != row->name) {
        shown.technical += " · ";
        shown.technical += row->gadget;
    }
    shown.chords.reserve(row->chords.size());
    for (std::size_t index = 0; index < row->chords.size(); ++index) {
        ChordDetail chord;
        chord.chord = row->chords[index];
        chord.step = index < row->steps.size() ? row->steps[index] : keys::Step::base;
        chord.fixed = row->of_game || fixed_escape(*row, chord.chord, inputs_.keyboard);
        chord.removable = !row->read_only && !chord.fixed;
        chord.explanation = explain_chord(
            inputs_.text, chord.chord, inputs_.keyboard, inputs_.platform, chord.step
        );
        shown.chords.push_back(std::move(chord));
    }
    return shown;
}

FilterCounts Editor::counts() const {
    FilterCounts counts;
    const std::shared_ptr<const Listing> listing_now = listing();
    const std::vector<Listed>& listed = listing_now->listed;
    for (const Listed& row : listed) {
        if (row.changed)
            ++counts.changed;
        if (row.mark == kit::KeyMark::clash)
            ++counts.clashes;
        // As All actions lists them: without the mod's menu buttons.
        if (row.category == "mod.menus")
            continue;
        ++counts.all;
        if (row.chords.empty())
            ++counts.unbound;
        if (row.latchable)
            ++counts.latchable;
    }
    return counts;
}

bool Editor::remove_chord(std::string_view id, std::size_t index) {
    const EditStep step(*this);
    const std::optional<Listed> row =
        listed_alone(inputs_, own_, effective_helpers(), in_use()->resolved, id);
    if (!row || row->read_only || index >= row->chords.size())
        return false;
    if (fixed_escape(*row, row->chords[index], inputs_.keyboard))
        return false;
    std::vector<keys::Chord> remain;
    for (std::size_t chord = 0; chord < row->chords.size(); ++chord) {
        if (chord != index)
            remain.push_back(row->chords[chord]);
    }
    if (of_table(id))
        set_table_keys(id, remain, std::nullopt);
    else
        put_binding(own_, std::string(id), std::move(remain));
    return true;
}

bool Editor::reset_action(std::string_view id) {
    const EditStep step(*this);
    const std::optional<Listed> row =
        listed_alone(inputs_, own_, effective_helpers(), in_use()->resolved, id);
    if (!row || row->read_only)
        return false;
    bool changed = erase_binding(own_, id);
    if (table_changed(inputs_.table, id)) {
        use_table(table_reset(inputs_.table, id));
        changed = true;
    }
    if (helpers_.toggle && erase_id(*helpers_.toggle, id))
        changed = true;
    if (helpers_.hold_to_confirm && erase_id(*helpers_.hold_to_confirm, id))
        changed = true;
    return changed;
}

void Editor::restore_defaults() {
    const EditStep step(*this);
    const std::vector<Listed> listed =
        listed_of(inputs_, own_, has_chosen_, chosen_, helpers_, number_keys_);
    keep_unknowns(listed, own_, helpers_);
    if (!inputs_.table.commands.empty())
        use_table(inputs_.table.installed);
    number_keys_ = inputs_.number_keys_select_groups;
    held_clashes_.clear();
    imported_from_.reset();
}

bool Editor::set_latch(std::string_view id, bool on) {
    const EditStep step(*this);
    const std::optional<Listed> row =
        listed_alone(inputs_, own_, effective_helpers(), in_use()->resolved, id);
    if (!row || row->read_only || !row->latchable)
        return false;
    if (latch_is_on(effective_helpers(), id) == on)
        return false;
    std::vector<std::string> list;
    if (helpers_.toggle)
        list = *helpers_.toggle;
    else if (has_chosen_ && chosen_.helpers.toggle)
        list = *chosen_.helpers.toggle;
    if (on) {
        if (!listed_id(list, id))
            list.emplace_back(id);
    } else {
        erase_id(list, id);
    }
    helpers_.toggle = std::move(list);
    return true;
}

bool Editor::set_confirm(std::string_view id, bool on) {
    const EditStep step(*this);
    const std::optional<Listed> row =
        listed_alone(inputs_, own_, effective_helpers(), in_use()->resolved, id);
    if (!row || row->read_only || !row->confirmable)
        return false;
    if (confirm_is_on(effective_helpers(), id) == on)
        return false;
    std::vector<std::string> list;
    const oa::formats::oakeys::Helpers effective = effective_helpers();
    if (!effective.hold_to_confirm) {
        for (const acts::Action& action : acts::actions()) {
            if (action.confirmable && action.id != id)
                list.emplace_back(action.id);
        }
        helpers_.hold_to_confirm = std::move(list);
        return true;
    }
    list = *effective.hold_to_confirm;
    if (on) {
        if (!listed_id(list, id))
            list.emplace_back(id);
    } else {
        erase_id(list, id);
    }
    helpers_.hold_to_confirm = std::move(list);
    return true;
}

void Editor::set_number_keys(bool on) {
    const EditStep step(*this);
    number_keys_ = on;
}

bool Editor::choose_layout(std::string_view id, KeepChanges keep) {
    const EditStep step(*this);
    std::optional<LayoutSummary> next;
    if (id != "oa-default") {
        for (const LayoutSummary& layout : installed_) {
            if (layout.id == id) {
                next = layout;
                break;
            }
        }
        if (!next)
            return false;
    }
    if (layout_id() == id && keep == KeepChanges::keep)
        return false;
    if (id == "oa-default") {
        has_chosen_ = false;
        chosen_ = {};
    } else {
        has_chosen_ = true;
        chosen_ = *next;
    }
    if (keep == KeepChanges::aside) {
        const std::vector<Listed> listed =
            listed_of(inputs_, own_, has_chosen_, chosen_, helpers_, number_keys_);
        keep_unknowns(listed, own_, helpers_);
        if (!inputs_.table.commands.empty())
            use_table(opened_.table);
        held_clashes_.clear();
        imported_from_.reset();
    }
    return true;
}

namespace {

/// The longest name a layout takes, in bytes: the share id it folds to stays
/// under the 64 bytes a package allows.
constexpr std::size_t kLongestLayoutName = 60;

/// True when two names are the same, ASCII letters compared without case.
///
/// @param left one name
/// @param right the other
/// @return true when they match
bool same_name(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        char one = left[index];
        char two = right[index];
        if (one >= 'A' && one <= 'Z')
            one = static_cast<char>(one - 'A' + 'a');
        if (two >= 'A' && two <= 'Z')
            two = static_cast<char>(two - 'A' + 'a');
        if (one != two)
            return false;
    }
    return true;
}

/// The name with spaces trimmed from both ends.
///
/// @param name the name the player typed
/// @return the name without its outer spaces
std::string_view trimmed(std::string_view name) {
    while (!name.empty() && (name.front() == ' ' || name.front() == '\t'))
        name.remove_prefix(1);
    while (!name.empty() && (name.back() == ' ' || name.back() == '\t'))
        name.remove_suffix(1);
    return name;
}

} // namespace

bool Editor::name_taken(std::string_view name, std::string_view except_id) const {
    const std::string_view asked = trimmed(name);
    if (same_name(asked, show(inputs_.text, words::oa_default)) || same_name(asked, "OA default"))
        return true;
    for (const LayoutSummary& layout : installed_) {
        if (layout.id != except_id && same_name(asked, trimmed(layout.name)))
            return true;
    }
    return false;
}

std::string Editor::clone_name() const {
    const std::string first =
        fill(show(inputs_.text, words::clone_name), {{"layout", layout_name()}});
    if (!name_taken(first, {}))
        return first;
    for (int number = 2; number < 1000; ++number) {
        const std::string next = first + " " + std::to_string(number);
        if (!name_taken(next, {}))
            return next;
    }
    return first;
}

bool Editor::clone(std::string_view name, std::string_view description) {
    const EditStep step(*this);
    const std::string_view asked = trimmed(name);
    if (asked.empty() || asked.size() > kLongestLayoutName || name_taken(asked, {}))
        return false;
    const std::vector<Listed> before =
        listed_of(inputs_, own_, has_chosen_, chosen_, helpers_, number_keys_);
    std::vector<keys::LayoutBinding> unknowns;
    for (const keys::LayoutBinding& binding : own_.bindings) {
        if (unknown_row(before, binding.action))
            unknowns.push_back(binding);
    }
    LayoutSummary made;
    made.id = unique_slug(asked, installed_, inputs_.taken_ids);
    made.name = std::string(asked);
    made.description = std::string(trimmed(description));
    made.author = std::string(own_author);
    made.version = "1.0";
    made.layout.id = made.id;
    made.layout.base = keys::Base::oa_default;
    if (has_chosen_)
        made.layout.bindings = chosen_.layout.bindings;
    for (const keys::LayoutBinding& binding : own_.bindings) {
        bool replaced = false;
        for (keys::LayoutBinding& existing : made.layout.bindings) {
            if (existing.action == binding.action) {
                existing = binding;
                replaced = true;
                break;
            }
        }
        if (!replaced)
            made.layout.bindings.push_back(binding);
    }
    made.helpers = effective_helpers();
    installed_.push_back(made);
    has_chosen_ = true;
    chosen_ = std::move(made);
    own_.bindings = std::move(unknowns);
    helpers_ = {};
    held_clashes_.clear();
    imported_from_.reset();
    if (!listed_id(written_, chosen_.id))
        written_.push_back(chosen_.id);
    return true;
}

bool Editor::describe(std::string_view name, std::string_view description) {
    const EditStep step(*this);
    const std::string_view asked = trimmed(name);
    const std::string_view described = trimmed(description);
    if (!has_chosen_ || asked.empty() || asked.size() > kLongestLayoutName ||
        name_taken(asked, chosen_.id))
        return false;
    if (chosen_.name == asked && chosen_.description == described)
        return false;
    chosen_.name = std::string(asked);
    chosen_.description = std::string(described);
    bool found = false;
    for (LayoutSummary& layout : installed_) {
        if (layout.id == chosen_.id) {
            layout.name = chosen_.name;
            layout.description = chosen_.description;
            found = true;
            break;
        }
    }
    if (!found)
        installed_.push_back(chosen_);
    if (!listed_id(written_, chosen_.id))
        written_.push_back(chosen_.id);
    return true;
}

std::string Editor::layout_description() const {
    if (!has_chosen_)
        return {};
    return chosen_.description;
}

bool Editor::layout_is_own() const {
    return has_chosen_ && (chosen_.author == own_author || listed_id(written_, chosen_.id));
}

std::size_t Editor::changes() const {
    std::size_t count = own_.bindings.size();
    if (helpers_.toggle)
        count += helpers_.toggle->empty() ? 1 : helpers_.toggle->size();
    if (helpers_.hold_to_confirm)
        count += 1;
    return count;
}

std::size_t Editor::unsaved() const {
    std::size_t count = 0;
    if (layout_id() != opened_.layout_id)
        count += 1;
    if (number_keys_ != opened_.number_keys)
        count += 1;
    if (inputs_.scheme != opened_.scheme)
        count += 1;
    count += binding_diff(own_, opened_.own);
    count += table_diff(inputs_.table.now, opened_.table).size();
    count += list_diff(helpers_.toggle, opened_.helpers.toggle);
    count += list_diff(helpers_.hold_to_confirm, opened_.helpers.hold_to_confirm);
    std::vector<std::string> now;
    for (const LayoutSummary& layout : installed_)
        now.push_back(layout.id + "\t" + layout.name + "\t" + layout.description);
    for (const std::string& line : now) {
        bool same = false;
        for (const std::string& opened : opened_.names) {
            if (line_id(opened) == line_id(line) && line_name(opened) == line_name(line))
                same = true;
        }
        if (!same)
            ++count;
    }
    for (const std::string& opened : opened_.names) {
        bool present = false;
        for (const std::string& line : now) {
            if (line_id(line) == line_id(opened))
                present = true;
        }
        if (!present)
            ++count;
    }
    return count;
}

std::size_t Editor::clashes() const {
    const std::shared_ptr<const InUse> bound = in_use();
    return clashes_of(*bound).size();
}

std::size_t Editor::draft_clashes() const {
    const std::shared_ptr<const InUse> bound = in_use();
    std::size_t count = 0;
    for (const keys::Clash& clash : clashes_of(*bound)) {
        if (draft_names(own_, clash.a) || draft_names(own_, clash.b))
            ++count;
    }
    count += held_clashes_.size();
    return count;
}

bool Editor::can_save() const {
    return draft_clashes() == 0;
}

SaveResult Editor::result() const {
    SaveResult saved;
    keys::Layout layout = own_;
    layout.id = std::string("own-") + layout_id();
    layout.base = keys::Base::oa_default;
    oa::formats::oakeys::Manifest rest = own_rest(layout_id(), helpers_);
    if (imported_from_ && !imported_from_->tool.empty() && !imported_from_->file.empty() &&
        !imported_from_->date.empty())
        rest.imported_from = imported_from_;
    saved.manifest = keys::manifest_from_layout(layout, rest);
    saved.number_keys = number_keys_;
    saved.layout_id = layout_id();
    saved.table = table_diff(inputs_.table.now, opened_.table);
    for (const std::string& id : written_) {
        for (const LayoutSummary& summary : installed_) {
            if (summary.id == id) {
                saved.layouts.push_back(manifest_of(summary));
                break;
            }
        }
    }
    return saved;
}

bool Editor::number_keys() const noexcept {
    return number_keys_;
}

std::string Editor::layout_id() const {
    if (has_chosen_ && !chosen_.id.empty())
        return chosen_.id;
    return "oa-default";
}

std::string Editor::layout_name() const {
    if (has_chosen_ && !chosen_.name.empty())
        return chosen_.name;
    return show(inputs_.text, words::oa_default);
}

std::string Editor::layout_author() const {
    if (has_chosen_ && !chosen_.author.empty())
        return chosen_.author;
    return show(inputs_.text, words::source_oa);
}

std::string Editor::layout_version() const {
    if (has_chosen_ && !chosen_.version.empty())
        return chosen_.version;
    return "1.0";
}

const std::vector<LayoutSummary>& Editor::installed() const noexcept {
    return installed_;
}

const TextHooks& Editor::text() const noexcept {
    return inputs_.text;
}

const oa::ui::key_bindings::KeyboardMap& Editor::keyboard() const noexcept {
    return inputs_.keyboard;
}

oa::ui::key_bindings::Platform Editor::platform() const noexcept {
    return inputs_.platform;
}

keys::PointerScheme Editor::scheme() const noexcept {
    return inputs_.scheme;
}

void Editor::set_scheme(keys::PointerScheme scheme) {
    const EditStep step(*this);
    inputs_.scheme = scheme;
}

const std::string& Editor::mod_name() const noexcept {
    return inputs_.mod_name;
}

bool Editor::accepts_binding(std::string_view id) const {
    return editor_use(inputs_, id) == keys::ActionUse::bound;
}

bool Editor::of_table(std::string_view id) const {
    return command_of(inputs_.table, id) != nullptr;
}

std::optional<keys::Chord> Editor::table_key(const keys::Chord& chord) const {
    if (inputs_.table.keys.empty() || chord.gesture != keys::Gesture::press ||
        (chord.kind != keys::TriggerKind::character && chord.kind != keys::TriggerKind::named))
        return std::nullopt;
    keys::Chord asked = keys::pressed_chord(chord, inputs_.platform);
    if (asked.kind == keys::TriggerKind::character) {
        asked.scancode = 0;
        const std::optional<uint16_t> place = place_of(inputs_.keyboard, asked.character);
        const char32_t symbol = place ? inputs_.keyboard.shifted(*place) : 0;
        if (asked.modifiers == keys::Modifier::shift && symbol != 0) {
            asked.character = symbol;
            asked.modifiers = 0;
        }
    }
    for (const keys::Chord& key : inputs_.table.keys) {
        if (chords_match(key, asked, inputs_.keyboard, inputs_.platform))
            return key;
    }
    return std::nullopt;
}

bool Editor::table_key_changed(const keys::Chord& key) const {
    const TableKey* now = key_in(inputs_.table.now, key);
    const TableKey* installed = key_in(inputs_.table.installed, key);
    return now != nullptr && (installed == nullptr || *now != *installed);
}

void Editor::use_table(std::vector<TableKey> table) {
    inputs_.table.now = std::move(table);
    inputs_.game.bindings.clear();
    inputs_.game.bindings.reserve(inputs_.table.now.size());
    for (const TableKey& key : inputs_.table.now)
        inputs_.game.bindings.push_back({.action = key.action, .chords = {key.chord}});
}

void Editor::set_table_keys(
    std::string_view id,
    const std::vector<keys::Chord>& chords,
    const std::optional<keys::Chord>& given_up
) {
    std::vector<keys::Chord> wanted;
    wanted.reserve(chords.size());
    for (const keys::Chord& chord : chords) {
        if (const std::optional<keys::Chord> key = table_key(chord))
            wanted.push_back(*key);
    }
    const std::shared_ptr<const InUse> bound = in_use();
    const std::optional<keys::Chord> dropped = given_up ? table_key(*given_up) : std::nullopt;
    const auto unseen = [&](const keys::Chord& chord) {
        if (chord == dropped)
            return false;
        return std::ranges::any_of(
                   bound->resolved.reserved,
                   [&](const keys::ReservedChord& past) {
                       return past.action == id && past.chord == chord;
                   }
               ) ||
               std::ranges::any_of(bound->resolved.lost, [&](const keys::Lost& lost) {
                   return lost.step == keys::Step::game && lost.action == id && lost.chord == chord;
               });
    };
    std::vector<TableKey> next = inputs_.table.now;
    std::erase_if(next, [&](const TableKey& key) {
        return key.action == id && std::ranges::find(wanted, key.chord) == wanted.end() &&
               !unseen(key.chord);
    });
    for (const keys::Chord& chord : wanted) {
        const auto had = std::ranges::find(next, chord, &TableKey::chord);
        if (had == next.end())
            next.push_back({chord, std::string(id), std::string(id)});
        else if (had->action != id)
            *had = {chord, std::string(id), std::string(id)};
    }
    use_table(std::move(next));
}

bool Editor::takes(std::string_view id, const keys::Chord& chord) const {
    if (of_table(id))
        return table_key(chord).has_value();
    const acts::Action* action = acts::find(id);
    if (action == nullptr || keys::takes_chord(*action, chord))
        return true;
    // A saved layout may hold one. It stays until the player takes it away.
    const auto same = [&](const keys::Chord& held) {
        return keys::same_key(held, chord, &inputs_.keyboard);
    };
    const std::vector<ChordDetail> shown = details(id).chords;
    return std::ranges::any_of(shown, [&](const ChordDetail& one) { return same(one.chord); });
}

bool Editor::set_chords(
    std::string_view id, std::vector<keys::Chord> chords, const std::optional<keys::Chord>& given_up
) {
    const EditStep step(*this);
    constexpr std::size_t chord_limit = 4;
    if (chords.size() > chord_limit)
        return false;
    const std::optional<Listed> row =
        listed_alone(inputs_, own_, effective_helpers(), in_use()->resolved, id);
    if (!std::ranges::all_of(chords, [&](const keys::Chord& chord) { return takes(id, chord); }))
        return false;
    // An action only the other game has, or one of a hack that is off: the
    // binding is kept for where it answers.
    if (!row) {
        if (acts::find(id) == nullptr)
            return false;
        put_binding(own_, std::string(id), std::move(chords));
        return true;
    }
    if (row->read_only)
        return false;
    for (const keys::Chord& had : row->chords) {
        if (!fixed_escape(*row, had, inputs_.keyboard))
            continue;
        bool kept = false;
        for (const keys::Chord& next : chords) {
            if (keys::same_key(next, had, &inputs_.keyboard))
                kept = true;
        }
        if (!kept)
            return false;
    }
    if (of_table(id))
        set_table_keys(id, chords, given_up);
    else
        put_binding(own_, std::string(id), std::move(chords));
    return true;
}

bool Editor::clear_chords(std::string_view id) {
    const EditStep step(*this);
    const std::optional<Listed> row =
        listed_alone(inputs_, own_, effective_helpers(), in_use()->resolved, id);
    if (!row || row->read_only)
        return false;
    return erase_binding(own_, id);
}

std::vector<keys::Clash> Editor::clashes_for(std::string_view id, const keys::Chord& chord) const {
    keys::Chord asked = chord;
    if (asked.kind == keys::TriggerKind::character)
        asked.scancode = 0;
    const keys::ResolveInput input = resolve_input();
    const std::shared_ptr<const InUse> kept_now = in_use();
    const keys::Resolved& bound = kept_now->resolved;
    std::vector<keys::Clash> found = keys::clashes_with(bound, input, id, asked);
    // The other names of the same key: Primary's, and the table's own.
    for (const std::optional<keys::Chord>& other :
         {paired_chord(asked, inputs_.platform), table_key(asked)}) {
        if (!other)
            continue;
        const std::vector<keys::Clash> more = keys::clashes_with(bound, input, id, *other);
        for (const keys::Clash& extra : more) {
            bool seen = false;
            for (const keys::Clash& have : found) {
                if (have.b == extra.b)
                    seen = true;
            }
            if (!seen)
                found.push_back(extra);
        }
    }
    const uint32_t mine = contexts_in(bound, id);
    auto named = [&](std::string_view other) {
        for (const keys::Clash& have : found) {
            if (have.b == other)
                return true;
        }
        return false;
    };
    for (const DraftTake& take : takes_of(bound, own_)) {
        if (!chords_match(take.chord, asked, inputs_.keyboard, inputs_.platform))
            continue;
        auto add_other = [&](const std::string& other) {
            if (other.empty() || other == id || named(other))
                return;
            if (!keys::layers_meet(mine, contexts_in(bound, other)))
                return;
            keys::Clash extra;
            extra.a = std::string(id);
            extra.b = other;
            extra.chord = asked;
            found.push_back(std::move(extra));
        };
        add_other(take.winner);
        add_other(take.loser);
    }
    return found;
}

std::string Editor::game_reads(std::string_view id, const keys::Chord& chord) const {
    const std::shared_ptr<const InUse> kept_now = in_use();
    const keys::Resolved& resolved = kept_now->resolved;
    const uint32_t mine = contexts_in(resolved, id);
    for (const keys::Bound& bound : resolved.actions) {
        if (!bound.fixed || bound.id == id || !keys::layers_meet(mine, bound.contexts))
            continue;
        for (const keys::BoundChord& held : bound.chords)
            if (chords_match(held.chord, chord, inputs_.keyboard, inputs_.platform))
                return bound.id;
    }
    return {};
}

std::vector<DraftTake> Editor::draft_takes() const {
    return takes_of(in_use()->resolved, own_);
}

std::optional<keys::Clash> Editor::draft_clash(std::string_view id) const {
    for (const HeldClash& held : held_clashes_) {
        if (held.pasted != id && held.holder != id)
            continue;
        keys::Clash oriented;
        oriented.chord = held.chord;
        oriented.a = std::string(id);
        oriented.b = held.pasted == id ? held.holder : held.pasted;
        return oriented;
    }
    const std::shared_ptr<const InUse> kept_now = in_use();
    const keys::Resolved& bound = kept_now->resolved;
    for (const keys::Clash& clash : clashes_of(*kept_now)) {
        if (!draft_names(own_, clash.a) && !draft_names(own_, clash.b))
            continue;
        if (clash.a != id && clash.b != id)
            continue;
        keys::Clash oriented = clash;
        if (oriented.a != id)
            std::swap(oriented.a, oriented.b);
        return oriented;
    }
    for (const DraftTake& take : takes_of(bound, own_)) {
        if (take.winner != id && take.loser != id)
            continue;
        keys::Clash oriented;
        oriented.chord = take.chord;
        if (take.winner == id) {
            oriented.a = take.winner;
            oriented.b = take.loser;
        } else {
            oriented.a = take.loser;
            oriented.b = take.winner;
        }
        return oriented;
    }
    return std::nullopt;
}

void Editor::set_share_name(std::string name) {
    share_name_ = std::move(name);
}

const std::string& Editor::share_name() const noexcept {
    return share_name_;
}

bool Editor::settle_paste_clash(const keys::Clash& clash, Settle which) {
    const EditStep step(*this);
    for (std::size_t index = 0; index < held_clashes_.size(); ++index) {
        const HeldClash& held = held_clashes_[index];
        if (!keys::same_key(held.chord, clash.chord, &inputs_.keyboard))
            continue;
        const bool here_is_pasted = clash.a == held.pasted;
        const bool here_is_holder = clash.a == held.holder;
        if (!here_is_pasted && !here_is_holder)
            continue;
        const std::string& other = here_is_pasted ? held.holder : held.pasted;
        if (!clash.b.empty() && clash.b != other)
            continue;
        const bool keep_pasted = (here_is_pasted && which == Settle::keep_here) ||
                                 (here_is_holder && which == Settle::keep_there);
        const HeldClash taken = held;
        held_clashes_.erase(held_clashes_.begin() + static_cast<std::ptrdiff_t>(index));
        if (!keep_pasted)
            return true;
        const Details holder = details(taken.holder);
        std::vector<keys::Chord> remain;
        remain.reserve(holder.chords.size());
        for (const ChordDetail& one : holder.chords) {
            if (!keys::same_key(one.chord, taken.chord, &inputs_.keyboard))
                remain.push_back(one.chord);
        }
        if (!holder.id.empty() && !holder.read_only)
            set_chords(taken.holder, std::move(remain), taken.chord);
        const Details pasted = details(taken.pasted);
        if (pasted.id.empty() || pasted.read_only)
            return true;
        std::vector<keys::Chord> next;
        next.reserve(pasted.chords.size() + 1);
        bool already = false;
        for (const ChordDetail& one : pasted.chords) {
            next.push_back(one.chord);
            if (keys::same_key(one.chord, taken.chord, &inputs_.keyboard))
                already = true;
        }
        if (!already && next.size() < 4)
            next.push_back(taken.chord);
        set_chords(taken.pasted, std::move(next));
        return true;
    }
    return false;
}

uint64_t draft_resolutions() noexcept {
    return resolutions.load(std::memory_order_relaxed);
}

EditStep::EditStep(Editor& editor) : editor_(editor) {
    editor_.forget_kept();
    if (editor_.step_depth_ == 0)
        editor_.undo_.push_back(editor_.draft_now());
    ++editor_.step_depth_;
}

EditStep::~EditStep() {
    editor_.forget_kept();
    --editor_.step_depth_;
    if (editor_.step_depth_ != 0 || editor_.undo_.empty())
        return;
    if (Editor::draft_print(editor_.undo_.back()) == Editor::draft_print(editor_.draft_now())) {
        editor_.undo_.pop_back();
        return;
    }
    if (editor_.undo_.size() > undo_limit)
        editor_.undo_.erase(editor_.undo_.begin());
}

Editor::Draft Editor::draft_now() const {
    Draft draft;
    draft.own = own_;
    draft.table = inputs_.table.now;
    draft.helpers = helpers_;
    draft.number_keys = number_keys_;
    draft.has_chosen = has_chosen_;
    draft.chosen = chosen_;
    draft.installed = installed_;
    draft.written = written_;
    draft.held_clashes = held_clashes_;
    draft.imported_from = imported_from_;
    draft.scheme = inputs_.scheme;
    return draft;
}

std::string Editor::draft_print(const Draft& draft) {
    std::string print;
    for (const keys::LayoutBinding& binding : draft.own.bindings) {
        print += binding_line(binding);
        print += '\n';
    }
    for (const TableKey& key : draft.table)
        print += keys::chord_text(key.chord) + "\t" + key.command + "\n";
    const auto list = [&](const std::optional<std::vector<std::string>>& ids) {
        if (!ids) {
            print += "-\n";
            return;
        }
        for (const std::string& id : *ids) {
            print += id;
            print += ',';
        }
        print += '\n';
    };
    list(draft.helpers.toggle);
    list(draft.helpers.hold_to_confirm);
    print += draft.number_keys ? "n1" : "n0";
    print += draft.has_chosen
                 ? draft.chosen.id + "\t" + draft.chosen.name + "\t" + draft.chosen.description
                 : std::string("-");
    print += '\n';
    for (const LayoutSummary& layout : draft.installed)
        print += layout.id + "\t" + layout.name + "\t" + layout.description + "\n";
    for (const std::string& id : draft.written)
        print += id + ",";
    print += '\n';
    for (const HeldClash& held : draft.held_clashes)
        print += held.pasted + "\t" + held.holder + "\n";
    print += draft.imported_from ? "i1" : "i0";
    print += draft.scheme == keys::PointerScheme::left_click ? "l" : "r";
    return print;
}

bool Editor::undo() {
    if (undo_.empty() || step_depth_ != 0)
        return false;
    forget_kept();
    Draft draft = std::move(undo_.back());
    undo_.pop_back();
    own_ = std::move(draft.own);
    if (!inputs_.table.commands.empty())
        use_table(std::move(draft.table));
    helpers_ = std::move(draft.helpers);
    number_keys_ = draft.number_keys;
    has_chosen_ = draft.has_chosen;
    chosen_ = std::move(draft.chosen);
    installed_ = std::move(draft.installed);
    written_ = std::move(draft.written);
    held_clashes_ = std::move(draft.held_clashes);
    imported_from_ = std::move(draft.imported_from);
    inputs_.scheme = draft.scheme;
    return true;
}

bool Editor::can_undo() const noexcept {
    return !undo_.empty();
}

} // namespace oa::ui::key_editor
