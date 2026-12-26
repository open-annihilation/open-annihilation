// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The packages the Library shows, for every game. Waiting package files are
// installed into the player's folder, then every installed package is copied
// onto the Library's inputs. The readers of an installed mutator, brain and
// key layout are here too, with the namers of what those facts show. The
// Library worker of the runtime and fill_library_packages both call them,
// and the game in play is the base id on the inputs. Play now remembers a
// mod's folder for this run of the process and, when preferences are passed,
// under the Kingdoms key. That folder is not written as the Total
// Annihilation mod folder, so the next Total Annihilation launch still plays
// its own mod.
#include "oa/app/content/library.hpp"

#include "oa/app/content/expansion.hpp"
#include "oa/app/game_directory.hpp"
#include "oa/app/package_install/oaexp.hpp"
#include "oa/app/package_install/oamod.hpp"
#include "oa/app/shell/user_folder.hpp"

#include "oa/app/package_install/inbox.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/map_pack/manifest.hpp"
#include "oa/formats/content_needs.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/key_bindings/layout_file.hpp"
#include "oa/ui/library/games.hpp"
#include "oa/ui/library/text.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app::content {

namespace fs = std::filesystem;
namespace install = package_install;
namespace library = oa::ui::library;
namespace settings = oa::ui::engine_settings;

namespace {

/// Appends one helper token a USE switch can turn on.
///
/// @param[in,out] helpers the tokens so far
/// @param token the token
void add_key_helper(std::vector<std::string>& helpers, std::string token) {
    if (token.empty() || helpers.size() >= 16)
        return;
    for (const std::string& have : helpers)
        if (have == token)
            return;
    helpers.push_back(std::move(token));
}

/// Copies an installed layout's helpers into switch tokens.
///
/// @param helpers the manifest's helpers
/// @param[out] tokens the tokens, in the order a question shows them
void key_helper_tokens(
    const oa::formats::oakeys::Helpers& helpers, std::vector<std::string>& tokens
) {
    if (helpers.sticky_modifiers && *helpers.sticky_modifiers)
        add_key_helper(tokens, "sticky-modifiers");
    if (helpers.pointer_keys && *helpers.pointer_keys)
        add_key_helper(tokens, "pointer-keys");
    if (helpers.hold_to_confirm) {
        if (helpers.hold_to_confirm->empty())
            add_key_helper(tokens, "hold-to-confirm");
        else
            for (const std::string& action : *helpers.hold_to_confirm)
                add_key_helper(tokens, "hold-to-confirm:" + action);
    }
    if (helpers.toggle) {
        for (const std::string& action : *helpers.toggle)
            add_key_helper(tokens, "toggle:" + action);
    }
    if (helpers.radial_orders) {
        if (*helpers.radial_orders == oa::formats::oakeys::RadialOrders::hold_middle)
            add_key_helper(tokens, "radial-orders:hold-middle");
        else if (*helpers.radial_orders == oa::formats::oakeys::RadialOrders::hold_right)
            add_key_helper(tokens, "radial-orders:hold-right");
    }
    if (helpers.edge_scroll && *helpers.edge_scroll == oa::formats::oakeys::EdgeScroll::off)
        add_key_helper(tokens, "edge-scroll:off");
}

/// The word a layout's keyboard stores.
///
/// @param keyboard the manifest's keyboard
/// @return "any", "ansi", "iso" or "jis"
std::string_view keyboard_word(oa::formats::oakeys::Keyboard keyboard) noexcept {
    switch (keyboard) {
    case oa::formats::oakeys::Keyboard::any:
        return "any";
    case oa::formats::oakeys::Keyboard::ansi:
        return "ansi";
    case oa::formats::oakeys::Keyboard::iso:
        return "iso";
    case oa::formats::oakeys::Keyboard::jis:
        return "jis";
    }
    return "any";
}

/// The areas of commands in the order the key editor lists them. A command
/// of another area comes after these.
constexpr std::array<std::string_view, 11> listed_key_areas{
    "orders",
    "mouse",
    "selection",
    "groups",
    "camera",
    "building",
    "game",
    "chat",
    "watching",
    "window",
    "menus",
};

/// Returns where a command's area comes in the key editor's list.
///
/// @param area the command's area
/// @return its place; every other area after them
std::size_t key_area_place(std::string_view area) noexcept {
    for (std::size_t place = 0; place < listed_key_areas.size(); ++place)
        if (listed_key_areas[place] == area)
            return place;
    return listed_key_areas.size();
}

/// Copies a manifest's works-with entries. Names stay empty.
///
/// @param conditions the manifest's entries
/// @return the Library's entries, in the same order
std::vector<library::WorksWith>
works_with_of(const std::vector<oa::formats::oamut::Condition>& conditions) {
    std::vector<library::WorksWith> works;
    works.reserve(conditions.size());
    for (const oa::formats::oamut::Condition& condition : conditions) {
        library::WorksWith item;
        item.id = condition.id;
        item.range = condition.range_text;
        works.push_back(std::move(item));
    }
    return works;
}

/// The name a package of one kind and key shows: the installed copy's,
/// else a listing's.
///
/// @param inputs the Library's inputs
/// @param kind the package's kind
/// @param id its key
/// @return the name; empty when neither has that key
std::string package_name(const library::Inputs& inputs, library::Kind kind, std::string_view id) {
    for (const library::Installed& item : inputs.installed)
        if (item.kind == kind && item.key == id)
            return item.name;
    for (const library::Listing& listing : inputs.listings)
        if (listing.kind == kind && listing.key == id)
            return listing.name;
    return {};
}

/// Fills the names of the mods a works-with list names. `*` and the base
/// game in play stay unnamed, and so does an entry already named.
///
/// @param inputs the Library's inputs, which hold the mods and the base game
/// @param[in,out] works the list
void name_works_with(const library::Inputs& inputs, std::vector<library::WorksWith>& works) {
    for (library::WorksWith& item : works) {
        if (!item.name.empty() || item.id == "*" || item.id == inputs.base_game)
            continue;
        item.name = package_name(inputs, library::Kind::mod, item.id);
    }
}

/// Lists the player's own changes on a layout: each command, by the key
/// editor's English name, and its first key, in the key editor's order, at
/// most most_key_moves. A command this build does not know is left out.
///
/// @param own the own-changes manifest
/// @return the changes
std::vector<library::KeyMove> own_changes_of(const oa::formats::oakeys::Manifest& own) {
    std::vector<PlacedKeyMove> listed;
    for (const oa::formats::oakeys::BindingEntry& binding : own.bindings) {
        const oa::data::input_actions::Action* action =
            oa::data::input_actions::find(binding.action);
        if (action == nullptr)
            continue;
        PlacedKeyMove one = placed_key_move(*action);
        one.move.own = true;
        if (!binding.chords.empty()) {
            oa::ui::key_bindings::ChordError error;
            if (const std::optional<oa::ui::key_bindings::Chord> chord =
                    oa::ui::key_bindings::parse_chord(binding.chords.front().text, error))
                one.move.after = shown_chord(*chord);
        }
        listed.push_back(std::move(one));
    }
    return first_key_moves(std::move(listed));
}

/// Returns a path's UTF-8 spelling, or empty when it cannot be converted.
///
/// @param path the path
/// @return its spelling
std::string utf8_of(const fs::path& path) {
    try {
        const auto text = path.u8string();
        return {text.begin(), text.end()};
    } catch (const std::exception&) {
        return {};
    }
}

/// The profile game a mod is resolved for. Empty keeps the installer's default.
///
/// @param inputs the Library's inputs
/// @return tak-30bb while Kingdoms is showing, otherwise empty
std::string_view profile_game(const ui::library::Inputs& inputs) {
    const oa::platform::GameIdentity* game =
        oa::platform::find_game(ui::library::library_game_id(inputs));
    if (game == &oa::platform::kingdoms())
        return game->profile_id;
    return {};
}

/// Joins a problem's detail and its lines.
///
/// @param file the package
/// @param detail the log line; empty when there is none
/// @param lines the manifest's lines
/// @return the text
std::string
problem_text(const fs::path& file, std::string_view detail, const std::vector<std::string>& lines) {
    std::string text = utf8_of(file.filename());
    if (!detail.empty())
        text += ": " + std::string(detail);
    for (const std::string& line : lines) {
        text.push_back('\n');
        text += line;
    }
    if (detail.empty() && lines.empty())
        text += ": the package was not installed";
    return text;
}

/// Deletes the folders a change left to be removed.
///
/// @param folders those folders
void discard(const std::vector<fs::path>& folders) {
    if (folders.empty())
        return;
    install::Discarder discarder;
    discarder.add(folders);
    while (discarder.step()) {
    }
}

/// Installs one package file into the player's folder. A download that would
/// replace a copy from somewhere else, or one no older, is refused:
/// nothing here can ask.
///
/// @param file the package
/// @param origin where it came from
/// @param user_folder the player's folder
/// @param game the profile game, empty for the installer's default
/// @param game_folder where to look for the game's expansions
/// @return empty when it was installed, otherwise why not
std::string install_one_package(
    const fs::path& file,
    install::Origin origin,
    const fs::path& user_folder,
    std::string_view game,
    const fs::path& game_folder
) {
    if (const auto* kind = install::kind_for_file(file);
        kind && kind->name == "expansion" && origin.kind == install::OriginKind::catalogue) {
        install::Problem problem;
        const auto* identity =
            game.empty() ? &oa::platform::total_annihilation() : oa::platform::find_game(game);
        const auto base = identity ? identity->id : std::string_view{};
        if (install_game_expansion(file, user_folder, base, origin, {}, nullptr, problem))
            return {};
        return problem_text(file, install::oaexp::refusal_text(problem), problem.lines);
    }
    install::PackageOptions options{};
    options.game = game;
    options.refuse_to_ask = origin.kind == install::OriginKind::catalogue;
    if (const auto* kind = install::kind_for_file(file); kind && kind->name == "oashader")
        options.game_folder = game_folder;
    install::ChangeOptions timing{};
    timing.first_retry_ms = 0;
    timing.most_wait_ms = 0;
    const install::PlacedPackage placed =
        install::install_package_file(file, std::move(origin), user_folder, options, timing);
    if (placed.placed)
        return {};
    if (placed.would_ask)
        return std::string(
            oa::data::languages::interface_text(
                placed.same_source ? held_release_words : held_copy_words
            )
        );
    return problem_text(file, placed.detail, placed.lines);
}

/// Tells whether two folders are the same place. An empty path is never a folder.
///
/// @param left one folder
/// @param right the other
/// @return true when both name one folder
bool one_folder(const fs::path& left, const fs::path& right) {
    if (left.empty() || right.empty())
        return false;
    return same_folder(kept_path(left), kept_path(right));
}

/// Checks the kept mod against the game that would load it.
///
/// @param folder the installed mod
/// @param game_folder where the game's files are
/// @param game the game's profile id
/// @return true if the kept copy has a profile the game can play
bool playable_backup(const fs::path& folder, const fs::path& game_folder, std::string_view game) {
    const auto kept = entry_without_case(folder, install::backup_folder_name);
    if (!kept)
        return false;
    ModChoice choice;
    choice.game = game;
    const auto check = check_picked_mod_folder(*kept, game_folder, choice);
    return check.refusal.empty() && !check.without_profile;
}

/// Copies one installed map pack's maps onto the Library's inputs.
///
/// @param[in,out] inputs the inputs
/// @param package the pack, as list_installed read it
void append_map_pack(ui::library::Inputs& inputs, const InstalledPackage& package) {
    const fs::path file = package.folder / std::string(oa::data::map_pack::manifest_file);
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return;
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    oa::data::map_pack::Manifest manifest;
    std::vector<oa::data::map_pack::Problem> problems;
    if (!oa::data::map_pack::read_manifest(
            bytes, oa::data::map_pack::ManifestUse::package, manifest, problems
        ))
        return;
    ui::library::InstalledMaps pack;
    const std::string name = manifest.name.empty() ? package.name : manifest.name;
    if (manifest.maps.empty()) {
        append_library_map_pack(
            pack,
            name,
            package.key,
            package.supported_games,
            package.required_expansions,
            {},
            {},
            0,
            {},
            {},
            false
        );
    } else {
        for (const oa::data::map_pack::MapEntry& map : manifest.maps) {
            append_library_map_pack(
                pack,
                name,
                package.key,
                package.supported_games,
                package.required_expansions,
                map.title,
                map.stem,
                map.players,
                map.size,
                map.description
            );
        }
    }
    inputs.map_packs.push_back(std::move(pack));
}

/// Says why an uninstall removed nothing, as its notice says it.
///
/// @param refusal the installer's reason
/// @return the notice's reason
ui::library::UninstallProblem uninstall_problem_of(install::Refusal refusal) {
    switch (refusal) {
    case install::Refusal::busy:
        return ui::library::UninstallProblem::busy;
    case install::Refusal::changed:
        return ui::library::UninstallProblem::changed;
    case install::Refusal::link:
        return ui::library::UninstallProblem::link;
    case install::Refusal::unsafe_name:
        return ui::library::UninstallProblem::outside;
    default:
        return ui::library::UninstallProblem::not_moved;
    }
}

} // namespace

library::MutatorFacts facts_of(const oa::formats::oamut::Manifest& manifest) {
    library::MutatorFacts facts;
    facts.tags = manifest.tags;
    facts.works_with = works_with_of(manifest.works_with);
    for (const oa::formats::oamut::Condition& condition : manifest.requires_mutators) {
        library::Prerequisite need;
        need.id = condition.id;
        need.range = condition.range_text;
        facts.needs.push_back(std::move(need));
    }
    for (const oa::formats::oamut::Condition& condition : manifest.conflicts_with)
        facts.conflicts.push_back(condition.id);
    for (const oa::formats::oamut::Layer layer : manifest.layers)
        facts.layers.emplace_back(oa::formats::oamut::layer_name(layer));
    for (const oa::formats::oamut::Option& option : manifest.options) {
        library::OptionLine line;
        line.label = option.label;
        if (!option.value_labels.empty())
            line.values = option.value_labels;
        else
            for (const oa::formats::oamut::ChoiceValue& value : option.values)
                line.values.push_back(value.text);
        facts.options.push_back(std::move(line));
    }
    return facts;
}

library::BrainDifficulty brain_difficulty_of(oa::formats::oabrain::Difficulty difficulty) noexcept {
    switch (difficulty) {
    case oa::formats::oabrain::Difficulty::easy:
        return library::BrainDifficulty::easy;
    case oa::formats::oabrain::Difficulty::medium:
        return library::BrainDifficulty::medium;
    case oa::formats::oabrain::Difficulty::hard:
        return library::BrainDifficulty::hard;
    }
    return library::BrainDifficulty::easy;
}

library::BrainFacts
brain_facts_of(const oa::formats::oabrain::Manifest& manifest, uint64_t network_bytes) {
    library::BrainFacts facts;
    facts.tags = manifest.tags;
    for (const oa::formats::oabrain::Level& level : manifest.levels) {
        library::BrainLevel line;
        line.id = level.id;
        line.name = level.name;
        line.difficulty = brain_difficulty_of(level.difficulty);
        facts.levels.push_back(std::move(line));
    }
    facts.works_with = works_with_of(manifest.works_with);
    facts.requires_engine = manifest.requires_engine;
    facts.requires_expansions = manifest.requires_expansions;
    facts.full_awareness = manifest.full_awareness;
    facts.network_bytes = network_bytes;
    return facts;
}

PlacedKeyMove placed_key_move(const oa::data::input_actions::Action& action) {
    PlacedKeyMove placed;
    placed.area = key_area_place(action.area);
    placed.order = action.order;
    placed.move.command = std::string(action.words.name);
    return placed;
}

std::vector<library::KeyMove> first_key_moves(std::vector<PlacedKeyMove> placed) {
    std::stable_sort(
        placed.begin(), placed.end(), [](const PlacedKeyMove& a, const PlacedKeyMove& b) {
            return a.area != b.area ? a.area < b.area : a.order < b.order;
        }
    );
    std::vector<library::KeyMove> moves;
    for (PlacedKeyMove& one : placed) {
        if (moves.size() >= library::most_key_moves)
            break;
        moves.push_back(std::move(one.move));
    }
    return moves;
}

oa::ui::key_bindings::Platform shown_key_platform() noexcept {
    oa::ui::key_bindings::Platform where;
#ifdef __APPLE__
    where.primary_is_meta = true;
#else
    where.primary_is_meta = false;
#endif
    return where;
}

library::KeyChord shown_chord(
    const oa::ui::key_bindings::Chord& chord, const oa::ui::key_bindings::KeyboardMap* map
) {
    static const oa::ui::key_bindings::KeyboardMap us = oa::ui::key_bindings::KeyboardMap::us();
    if (map == nullptr)
        map = &us;
    library::KeyChord shown;
    std::vector<oa::ui::key_bindings::KeyCap> caps =
        oa::ui::key_bindings::keycaps(chord, *map, shown_key_platform());
    if (chord.gesture != oa::ui::key_bindings::Gesture::press && !caps.empty()) {
        shown.gesture = std::move(caps.back().text);
        caps.pop_back();
    }
    for (oa::ui::key_bindings::KeyCap& cap : caps)
        shown.keys.push_back(std::move(cap.text));
    return shown;
}

library::KeyLayoutFacts key_facts_of(
    const oa::formats::oakeys::Manifest& manifest,
    const data::key_library::Listing& listing,
    const oa::ui::key_bindings::Layout& game
) {
    library::KeyLayoutFacts facts;
    facts.tags = manifest.tags;
    facts.works_with = works_with_of(manifest.works_with);
    facts.requires_engine = manifest.requires_engine;
    facts.base = manifest.base == oa::formats::oakeys::Base::none ? "none" : "oa-default";
    facts.keyboard = std::string(keyboard_word(manifest.keyboard));
    if (manifest.pointer) {
        facts.pointer = *manifest.pointer == oa::formats::oakeys::Pointer::left_click
                            ? "left-click"
                            : "right-click";
    }
    key_helper_tokens(manifest.helpers, facts.helpers);
    facts.changes = static_cast<uint32_t>(std::min(manifest.bindings.size(), std::size_t{2048}));
    for (const oa::formats::oakeys::BindingEntry& binding : manifest.bindings) {
        for (const oa::formats::oakeys::ChordText& chord : binding.chords) {
            if (facts.triggers.size() >= 128)
                break;
            facts.triggers.push_back(chord.text);
        }
        if (facts.triggers.size() >= 128)
            break;
    }
    oa::ui::key_bindings::Layout layout;
    std::vector<oa::ui::key_bindings::LayoutProblem> problems;
    if (oa::ui::key_bindings::layout_from_manifest(manifest, nullptr, layout, problems)) {
        oa::ui::key_bindings::ResolveInput input;
        input.base = layout.base;
        input.game = &game;
        input.chosen = &layout;
        const oa::ui::key_bindings::Resolved resolved = oa::ui::key_bindings::resolve(input);
        facts.unknown_actions = static_cast<uint32_t>(resolved.unknown.size());
    }
    const std::string own_id = data::key_library::own_folder_name(manifest.id);
    if (const data::key_library::Installed* own = data::key_library::find(listing, own_id)) {
        facts.own_changes = own_change_count(listing, manifest.id);
        facts.own_list = own_changes_of(own->manifest);
    }
    return facts;
}

namespace {

/// A layout and the player's own changes on it, as the Keys folder holds them.
struct LayoutWithOwn {
    oa::ui::key_bindings::Base base{oa::ui::key_bindings::Base::oa_default}; ///< its base
    std::optional<oa::ui::key_bindings::Layout> layout{}; ///< none for OA default
    std::optional<oa::ui::key_bindings::Layout> own{};    ///< the player's changes, or none
};

/// Reads one layout of the Keys folder into resolution's form.
///
/// @param listing the Keys folder
/// @param id the layout's id
/// @return the layout; none when the folder has no readable layout of that id
std::optional<oa::ui::key_bindings::Layout>
read_key_layout(const data::key_library::Listing& listing, std::string_view id) {
    const data::key_library::Installed* found = data::key_library::find(listing, id);
    if (found == nullptr)
        return std::nullopt;
    oa::ui::key_bindings::Layout layout;
    std::vector<oa::ui::key_bindings::LayoutProblem> problems;
    if (!oa::ui::key_bindings::layout_from_manifest(found->manifest, nullptr, layout, problems))
        return std::nullopt;
    return layout;
}

/// Each command's first chord and the step that bound it, by command id.
using FirstChords =
    std::map<std::string, std::optional<oa::ui::key_bindings::BoundChord>, std::less<>>;

/// Resolves a layout with its own changes and keeps each command's first chord.
///
/// @param layout the layout and the own changes on it
/// @param reading the player's keyboard, the mod's letters and the interface
/// @return each command's first chord, none for a command with no chord
FirstChords first_chords(const LayoutWithOwn& layout, const KeyReading& reading) {
    const bool left_click = reading.left_click;
    const oa::ui::key_bindings::KeyboardMap& map = reading.map;
    oa::ui::key_bindings::ResolveInput input;
    input.base = layout.base;
    input.game = &reading.game;
    input.chosen = layout.layout ? &*layout.layout : nullptr;
    input.own = layout.own ? &*layout.own : nullptr;
    input.scheme = left_click ? oa::ui::key_bindings::PointerScheme::left_click
                              : oa::ui::key_bindings::PointerScheme::right_click;
    input.platform = shown_key_platform();
    input.keyboard = &map;
    input.mod = &reading.mod;
    input.action_use = reading.action_use;
    input.action_context = reading.action_context;
    const oa::ui::key_bindings::Resolved resolved = oa::ui::key_bindings::resolve(input);
    FirstChords firsts;
    for (const oa::ui::key_bindings::Bound& bound : resolved.actions) {
        if (bound.entry == nullptr)
            continue;
        if (bound.chords.empty())
            firsts.emplace(bound.id, std::nullopt);
        else
            firsts.emplace(bound.id, bound.chords.front());
    }
    return firsts;
}

/// Lists the commands whose first chord differs between two resolutions, and
/// those whose chord afterwards is one of the player's own, in the key
/// editor's order, at most most_key_moves, and counts them all.
///
/// @param before the chords now
/// @param after the chords afterwards
/// @param map the keyboard the keycaps are read on
/// @param[out] total how many commands differ
/// @return the moves
std::vector<library::KeyMove> moves_between(
    const FirstChords& before,
    const FirstChords& after,
    const oa::ui::key_bindings::KeyboardMap& map,
    uint32_t& total
) {
    std::vector<PlacedKeyMove> listed;
    for (const auto& [id, chord] : after) {
        const auto was = before.find(id);
        const std::optional<oa::ui::key_bindings::BoundChord> old =
            was != before.end() ? was->second : std::nullopt;
        // A command on one of the player's own keys is listed whether or not
        // its key changes, so the list shows that the change is kept.
        const bool same = old.has_value() == chord.has_value() &&
                          (!old.has_value() || old->chord == chord->chord);
        const bool own = chord.has_value() && chord->step == oa::ui::key_bindings::Step::own;
        if (same && !own)
            continue;
        const oa::data::input_actions::Action* action = oa::data::input_actions::find(id);
        if (action == nullptr)
            continue;
        PlacedKeyMove one = placed_key_move(*action);
        if (old)
            one.move.before = shown_chord(old->chord, &map);
        if (chord) {
            one.move.after = shown_chord(chord->chord, &map);
            one.move.own = chord->step == oa::ui::key_bindings::Step::own;
        }
        listed.push_back(std::move(one));
    }
    total = static_cast<uint32_t>(std::min(listed.size(), std::size_t{UINT32_MAX}));
    return first_key_moves(std::move(listed));
}

} // namespace

library::KeyMoves key_moves_between(
    const std::filesystem::path& keys_folder,
    std::string_view from,
    std::string_view to,
    const KeyReading& reading
) {
    library::KeyMoves moves;
    if (keys_folder.empty())
        return moves;
    data::key_library::Listing listing;
    try {
        listing = data::key_library::list_installed(keys_folder);
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: library: the Keys folder was not read: " << error.what()
                  << '\n';
        return moves;
    }
    const auto own_of = [&](std::string_view id) {
        return read_key_layout(listing, data::key_library::own_folder_name(id));
    };
    const auto layout_of = [&](std::string_view id, LayoutWithOwn& made) {
        if (id == "oa-default")
            return true;
        made.layout = read_key_layout(listing, id);
        if (!made.layout)
            return false;
        made.base = made.layout->base;
        return true;
    };
    LayoutWithOwn now;
    LayoutWithOwn clean;
    if (!layout_of(from, now) || !layout_of(to, clean))
        return moves;
    now.own = own_of(from);
    clean.own = own_of(to);
    LayoutWithOwn kept = clean;
    if (!kept.own)
        kept.own = now.own;
    const FirstChords before = first_chords(now, reading);
    moves.kept = moves_between(before, first_chords(kept, reading), reading.map, moves.kept_total);
    moves.clean =
        moves_between(before, first_chords(clean, reading), reading.map, moves.clean_total);
    moves.known = true;
    return moves;
}

uint32_t own_change_count(const data::key_library::Listing& listing, std::string_view base_id) {
    const data::key_library::Installed* own =
        data::key_library::find(listing, data::key_library::own_folder_name(base_id));
    if (own == nullptr)
        return 0;
    return static_cast<uint32_t>(std::min(own->manifest.bindings.size(), std::size_t{2048}));
}

bool forget_key_layout(oa::platform::preferences::Values& preferences, std::string_view id) {
    const std::string_view name = settings::key::keys_layout;
    return std::erase_if(preferences, [&](const auto& stored) {
               const std::string_view key = stored.first;
               const bool names_layout =
                   key.starts_with(name) && (key.size() == name.size() || key[name.size()] == '.');
               return names_layout && stored.second == id;
           }) != 0;
}

const data::mutator_library::InstalledMutator*
mutator_at(const data::mutator_library::Listing& listing, const std::filesystem::path& folder) {
    for (const data::mutator_library::InstalledMutator& mutator : listing.mutators) {
        if (mutator.folder == folder)
            return &mutator;
        std::error_code error;
        if (std::filesystem::equivalent(mutator.folder, folder, error))
            return &mutator;
    }
    return nullptr;
}

const data::brain_library::InstalledBrain*
brain_at(const data::brain_library::Listing& listing, const std::filesystem::path& folder) {
    for (const data::brain_library::InstalledBrain& brain : listing.brains) {
        if (brain.folder == folder)
            return &brain;
        std::error_code error;
        if (std::filesystem::equivalent(brain.folder, folder, error))
            return &brain;
    }
    return nullptr;
}

const data::key_library::Installed*
layout_at(const data::key_library::Listing& listing, const std::filesystem::path& folder) {
    for (const data::key_library::Installed& layout : listing.layouts) {
        if (layout.folder == folder)
            return &layout;
        std::error_code error;
        if (std::filesystem::equivalent(layout.folder, folder, error))
            return &layout;
    }
    return nullptr;
}

bool own_key_layout(const InstalledPackage& package) {
    if (package.kind == nullptr || package.kind->name != "oakeys")
        return false;
    if (package.key.starts_with("own-"))
        return true;
    return path_to_utf8(package.folder.filename()).starts_with("own-");
}

void name_brain_facts(library::Inputs& inputs) {
    for (library::Listing& listing : inputs.listings)
        if (listing.brain)
            name_works_with(inputs, listing.brain->works_with);
    for (library::Installed& installed : inputs.installed)
        if (installed.brain)
            name_works_with(inputs, installed.brain->works_with);
}

void name_key_facts(library::Inputs& inputs) {
    for (library::Listing& listing : inputs.listings)
        if (listing.keys)
            name_works_with(inputs, listing.keys->works_with);
    for (library::Installed& installed : inputs.installed)
        if (installed.keys)
            name_works_with(inputs, installed.keys->works_with);
}

std::string preferred_brain(const oa::platform::preferences::Values& values) {
    const auto found = values.find(std::string(settings::key::brain_default));
    return found == values.end() ? std::string{} : found->second;
}

const data::brain_library::InstalledBrain* installed_default_brain(
    const oa::platform::preferences::Values& values, const data::brain_library::Listing& installed
) {
    const auto id = preferred_brain(values);
    return id.empty() ? nullptr : data::brain_library::find(installed, id);
}

bool choose_default_brain(oa::platform::preferences::Values& values, std::string_view id) {
    const std::string key(settings::key::brain_default);
    if (id.empty())
        return values.erase(key) != 0;
    values[key] = id;
    return true;
}

void fill_key_preferences(
    library::Inputs& inputs,
    const std::map<std::string, std::string>& preferences,
    bool left_click,
    uint32_t default_own
) {
    inputs.player_pointer = left_click ? "left-click" : "right-click";
    const auto pref = [&](const std::string& key) -> std::string {
        const auto found = preferences.find(key);
        return found == preferences.end() ? std::string{} : found->second;
    };
    inputs.keys_layout = pref(std::string(settings::key::keys_layout));
    if (!inputs.played.id.empty()) {
        const std::string per =
            pref(std::string(settings::key::keys_layout) + "." + inputs.played.id);
        if (!per.empty() && per != "same")
            inputs.keys_for_mod = std::move(per);
    }
    const auto own_for = [&](std::string_view id) -> uint32_t {
        if (library::layout_names_oa_default(id))
            return default_own;
        for (const library::Installed& item : inputs.installed)
            if (item.kind == library::Kind::key_layout && item.key == id && item.keys)
                return item.keys->own_changes;
        return 0;
    };
    const auto layout_name = [&](std::string_view id) -> std::string {
        if (library::layout_names_oa_default(id))
            return std::string(library::words::built_in_layout_name);
        for (const library::Installed& item : inputs.installed)
            if (item.kind == library::Kind::key_layout && item.key == id)
                return item.name.empty() ? std::string(id) : item.name;
        for (const library::Listing& listing : inputs.listings)
            if (listing.kind == library::Kind::key_layout && listing.key == id)
                return listing.name.empty() ? std::string(id) : listing.name;
        return std::string(id);
    };
    inputs.keys_own_changes = own_for(
        inputs.keys_layout.empty() ? std::string_view{"oa-default"}
                                   : std::string_view{inputs.keys_layout}
    );
    if (!inputs.keys_for_mod.empty()) {
        inputs.keys_for_mod_own = own_for(inputs.keys_for_mod);
        inputs.keys_for_mod_name = layout_name(inputs.keys_for_mod);
    }
}

void name_mutator_facts(library::Inputs& inputs) {
    const auto name_one = [&](library::MutatorFacts& facts) {
        for (library::Prerequisite& need : facts.needs)
            if (need.name.empty())
                need.name = package_name(inputs, library::Kind::mutator, need.id);
        name_works_with(inputs, facts.works_with);
    };
    for (library::Listing& listing : inputs.listings)
        if (listing.mutator)
            name_one(*listing.mutator);
    for (library::Installed& installed : inputs.installed)
        if (installed.mutator)
            name_one(*installed.mutator);
}

void copy_installed_row(
    ui::library::Installed& shown,
    ui::library::Kind kind,
    std::string key,
    const InstalledPackage& package,
    std::string author,
    bool playing
) {
    shown.kind = kind;
    shown.key = std::move(key);
    shown.folder = package.folder;
    shown.name = package.name;
    shown.version = package.version;
    shown.revision = package.revision;
    shown.author = std::move(author);
    shown.description = package.description;
    shown.supported_games = package.supported_games;
    shown.required_expansions = package.required_expansions;
    shown.bundled_packages = package.bundled_packages;
    shown.playing = playing;
}

void append_library_map_pack(
    ui::library::InstalledMaps& pack,
    std::string name,
    std::string key,
    std::vector<std::string> supported_games,
    std::vector<std::string> required_expansions,
    std::string title,
    std::string stem,
    int32_t players,
    std::string size,
    std::string description,
    bool with_map
) {
    if (pack.maps.empty() && pack.name.empty() && pack.key.empty()) {
        pack.name = std::move(name);
        pack.key = std::move(key);
        pack.supported_games = std::move(supported_games);
        pack.required_expansions = std::move(required_expansions);
    }
    if (!with_map)
        return;
    ui::library::MapLine line;
    if (title.empty())
        line.name = stem;
    else
        line.name = std::move(title);
    line.players = players;
    line.size = std::move(size);
    line.description = std::move(description);
    line.stem = std::move(stem);
    pack.maps.push_back(std::move(line));
}

ui::kit::Question
library_roll_back_question(const library::Installed& row, const library::TextHooks& text) {
    const auto& kept = row.kept.value();
    const bool revision = row.kind == library::Kind::mod && row.version == kept.version;
    auto asked = library::roll_back_question(
        row.name.empty() ? row.key : row.name,
        install::oamod::version_label(row.version, row.revision, revision),
        install::oamod::version_label(kept.version, kept.revision, revision),
        row.playing,
        text
    );
    if (row.kind == library::Kind::graphics_pack)
        asked.title = library::shown(text, library::words::action_roll_back);
    return asked;
}

std::optional<ui::kit::Question> roll_back_library_package(
    const fs::path& user_folder,
    const fs::path& game_folder,
    const library::Inputs& inputs,
    const library::Installed& row,
    const library::TextHooks& text
) {
    const auto failure = [&] {
        auto note = install::oamod::roll_back_failed_prompt(row.name).prompt;
        if (row.kind == library::Kind::graphics_pack)
            note.title = library::shown(text, library::words::action_roll_back);
        return note;
    };
    const bool mod = row.kind == library::Kind::mod;
    if ((!mod && row.kind != library::Kind::graphics_pack) || row.playing || inputs.in_match ||
        !row.kept || user_folder.empty())
        return failure();
    const auto* kind = install::find_kind(package_kind_name(row.kind));
    if (!kind ||
        !one_folder(row.folder.parent_path(), user_folder / std::string(kind->root_folder)))
        return failure();
    const auto current = kind->read_installed(row.folder);
    const auto kept = kind->read_backup(row.folder);
    if (current.kind != install::FolderKind::package || current.version != row.version ||
        current.revision != row.revision || !kept || kept->kind != install::FolderKind::package ||
        kept->version != row.kept->version || kept->revision != row.kept->revision ||
        !formats::content_needs::package_game_refusal(
             kept->supported_games, library::library_game_id(inputs)
        )
             .empty() ||
        (mod && !playable_backup(row.folder, game_folder, profile_game(inputs))))
        return failure();
    install::ChangeOptions options{};
    options.expected = current;
    options.first_retry_ms = 0;
    options.most_wait_ms = 0;
    const auto result = install::commit_change(
        *kind,
        row.folder.parent_path(),
        path_to_utf8(row.folder.filename()),
        install::Change::roll_back,
        options
    );
    if (!result.changed)
        return failure();
    return std::nullopt;
}

LibraryRemoval remove_library_package(
    const fs::path& user_folder,
    const install::PackageKind& kind,
    const fs::path& folder,
    const install::InstalledPackage& expected,
    bool mod_in_use,
    bool language_in_use,
    const install::ChangeOptions& timing
) {
    LibraryRemoval removal;
    if (mod_in_use) {
        removal.blocked = ui::library::UninstallStep::switch_off_first;
        return removal;
    }
    if (language_in_use) {
        removal.blocked = ui::library::UninstallStep::language_first;
        return removal;
    }
    const fs::path root = user_folder / std::string(kind.root_folder);
    if (user_folder.empty() || folder.empty() ||
        !same_folder(kept_path(folder.parent_path()), kept_path(root))) {
        removal.problem = ui::library::UninstallProblem::outside;
        removal.detail = "the folder is not in the player's folder";
        return removal;
    }
    install::ChangeOptions options = timing;
    options.expected = expected;
    const install::UninstallResult result =
        install::uninstall_package(kind, root, path_to_utf8(folder.filename()), options);
    removal.discards = result.discards;
    removal.detail = result.detail;
    if (!result.removed) {
        removal.problem = uninstall_problem_of(result.refusal);
        return removal;
    }
    removal.removed = true;
    return removal;
}

std::string fill_library_packages(
    ui::library::Inputs& inputs,
    const fs::path& user_folder,
    const fs::path& played_mod,
    const fs::path& game_folder,
    const oa::app::LibraryFacts& facts,
    CheckPackages* checks,
    bool catalogue_only,
    std::vector<const install::PackageKind*>* arrived
) {
    if (!facts.base_game.empty())
        inputs.base_game = std::string(facts.base_game);
    inputs.played = facts.played;
    const std::string_view game = profile_game(inputs);
    std::string problems;
    const auto origin =
        catalogue_only ? std::optional{install::OriginKind::catalogue} : std::nullopt;
    while (auto opened = install::take_package_file(origin)) {
        std::string problem;
        // An empty date is written as a fixed one, and a file says its own.
        if (opened->origin.kind == install::OriginKind::catalogue)
            opened->origin.installed = install::utc_date_text(std::chrono::system_clock::now());
        try {
            problem =
                install_one_package(opened->file, opened->origin, user_folder, game, game_folder);
        } catch (const std::exception& error) {
            problem = utf8_of(opened->file.filename()) + ": " + error.what();
        }
        install::finish_package_file();
        // The download queue learns what became of a file it handed over, and
        // the inbox forgets where this file came from.
        install::report_package_outcome(
            {opened->file,
             problem.empty() ? install::OutcomeResult::installed : install::OutcomeResult::refused,
             problem}
        );
        if (problem.empty()) {
            if (const auto* kind = install::kind_for_file(opened->file); arrived && kind)
                arrived->push_back(kind);
            continue;
        }
        if (!problems.empty())
            problems.push_back('\n');
        problems += problem;
    }
    inputs.installed.clear();
    inputs.map_packs.clear();
    oa::data::mutator_library::Listing mutators;
    oa::data::brain_library::Listing brains;
    oa::data::key_library::Listing keys;
    if (!user_folder.empty()) {
        try {
            mutators = oa::data::mutator_library::list_installed(
                user_folder / std::string(oa::data::mutator_library::mutators_folder_name)
            );
            brains = oa::data::brain_library::list_installed(
                user_folder / std::string(oa::data::brain_library::brains_folder_name)
            );
            keys = oa::data::key_library::list_installed(
                user_folder / std::string(oa::data::key_library::keys_folder_name)
            );
        } catch (const std::exception& error) {
            std::cerr << "open-annihilation: library: an installed folder was not read: "
                      << error.what() << '\n';
        }
    }
    for (const InstalledPackage& package :
         list_installed(user_folder, library::library_game_id(inputs))) {
        if (package.kind == nullptr || own_key_layout(package))
            continue;
        const std::optional<ui::library::Kind> kind = library_kind(package.kind->name);
        if (!kind)
            continue;
        ui::library::Installed row;
        const bool playing =
            *kind == ui::library::Kind::mod && one_folder(package.folder, played_mod);
        copy_installed_row(row, *kind, package.key, package, package.author, playing);
        if (package.has_backup && !playing &&
            (*kind != library::Kind::mod || playable_backup(package.folder, game_folder, game)))
            row.kept = library::Kept{package.backup_version, package.backup_revision};
        if (*kind == ui::library::Kind::mutator) {
            if (const auto* mutator = mutator_at(mutators, package.folder)) {
                row.mutator = facts_of(mutator->manifest);
                if (!mutator->manifest.icon.empty())
                    row.icon_file = mutator->folder / mutator->manifest.icon;
            }
        } else if (*kind == ui::library::Kind::brain) {
            if (const auto* brain = brain_at(brains, package.folder)) {
                row.brain = brain_facts_of(brain->manifest, brain->network_bytes);
                if (!brain->manifest.icon.empty())
                    row.icon_file = brain->folder / brain->manifest.icon;
            }
        } else if (*kind == ui::library::Kind::key_layout) {
            // No game runs behind this fill, so no game's own key table
            // is known: the layout is read over the engine's defaults.
            if (const auto* layout = layout_at(keys, package.folder)) {
                row.keys = key_facts_of(layout->manifest, keys, oa::ui::key_bindings::Layout{});
                if (!layout->manifest.icon.empty())
                    row.icon_file = layout->folder / layout->manifest.icon;
            }
        }
        inputs.installed.push_back(std::move(row));
        if (*kind == ui::library::Kind::map_pack)
            append_map_pack(inputs, package);
    }
    name_mutator_facts(inputs);
    name_brain_facts(inputs);
    name_key_facts(inputs);
    if (checks)
        *checks = {std::move(mutators), std::move(brains)};
    return problems;
}

LibraryActionResult act_on_library_package(
    const fs::path& user_folder,
    fs::path& played_mod,
    ui::library::Action action,
    const ui::library::Library& library,
    const ui::library::EntryId& entry_id,
    oa::platform::preferences::Values* remembered
) {
    LibraryActionResult outcome;
    const ui::library::Entry* entry = ui::library::find_entry(library, entry_id);
    if (entry == nullptr || entry->installed == nullptr)
        return outcome;
    if (action == ui::library::Action::play_now) {
        if (entry->id.kind != ui::library::Kind::mod)
            return outcome;
        played_mod = entry->installed->folder;
        if (remembered != nullptr)
            remember_mod_directory(*remembered, played_mod, kingdoms_mod_directory_preference);
        outcome.reload = true;
        return outcome;
    }
    if (action == ui::library::Action::switch_off) {
        played_mod.clear();
        if (remembered != nullptr)
            remember_mod_directory(*remembered, {}, kingdoms_mod_directory_preference);
        outcome.reload = true;
        return outcome;
    }
    if (action != ui::library::Action::uninstall)
        return outcome;
    LibraryRemoval removal;
    const ui::library::UninstallStep step = ui::library::uninstall_step(library, *entry);
    if (step != ui::library::UninstallStep::ask) {
        if (step != ui::library::UninstallStep::off)
            removal.blocked = step;
        outcome.removal = std::move(removal);
        return outcome;
    }
    const install::PackageKind* kind = install::find_kind(package_kind_name(entry->id.kind));
    if (kind == nullptr || kind->read_installed == nullptr) {
        outcome.removal = std::move(removal);
        return outcome;
    }
    const fs::path folder = entry->installed->folder;
    const bool mod_in_use = entry->id.kind == ui::library::Kind::mod &&
                            (entry->installed->playing || one_folder(played_mod, folder));
    const bool language_in_use =
        entry->id.kind == ui::library::Kind::language && entry->installed->in_use;
    install::ChangeOptions timing{};
    timing.first_retry_ms = 0;
    timing.most_wait_ms = 0;
    removal = remove_library_package(
        user_folder,
        *kind,
        folder,
        kind->read_installed(folder),
        mod_in_use,
        language_in_use,
        timing
    );
    discard(removal.discards);
    if (removal.removed && one_folder(played_mod, folder)) {
        played_mod.clear();
        if (remembered != nullptr)
            remember_mod_directory(*remembered, {}, kingdoms_mod_directory_preference);
    }
    if (removal.removed && remembered != nullptr && entry->id.kind == ui::library::Kind::key_layout)
        std::ignore = forget_key_layout(*remembered, entry->id.key);
    outcome.reload = removal.removed;
    outcome.removal = std::move(removal);
    return outcome;
}

} // namespace oa::app::content
