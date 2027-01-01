// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The resolver: every way to write a limit or hack (true, false, a preset
// with overrides, a shorthand scalar), settings bindings with registry seeds
// and clamping, the host's match options, script-extension mounts, data keys,
// every refusal, the records it fills, the canonical form and the hashes.
// The hashes pinned here are the ones the reference resolver gives for the
// same profiles and registry.
//
// With --references, resolves every profile in the folders under the folder
// OA_MOD_PROFILES_DIR names and checks each against the pinned hashes of the
// reference profiles; without that folder it skips (exit 77).

#include "oa/data/mod_profile.hpp"
#include "oa/data/mod_profile/registry.hpp"
#include "oa/platform/system.hpp"
#include "oa/test/check.hpp"

#ifndef OA_ENGINE_VERSION
#error "OA_ENGINE_VERSION names this build's version, which an unmet requirement is checked against"
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace oa::data::mod_profile;
namespace fs = std::filesystem;

/// Returns a hack this engine does not carry out yet, which a profile turns
/// on with true.
///
/// @return its ID, or empty once every hack is implemented
std::string_view unimplemented_hack() {
    for (const registry::Entry& entry : registry::table().entries)
        if (entry.kind == registry::EntryKind::hack && !entry.implemented && !entry.visual)
            return entry.id;
    return {};
}

/// Finds a hack's state by its ID.
///
/// @param states the states of every standard hack of a game, in order
/// @param id the hack
/// @param game the game's base ID
/// @return its state; one that is off, without values, when the game does not have the hack
HackState
state_of(const std::vector<HackState>& states, std::string_view id, std::string_view game) {
    const auto index = standard_hack_index(id, game);
    return index && *index < states.size() ? states[*index] : HackState{};
}

/// Counts the hacks among some IDs that this engine does not carry out yet.
///
/// @param ids hack IDs
/// @return how many the registry marks not implemented
size_t unimplemented_among(std::initializer_list<std::string_view> ids) {
    size_t count = 0;
    for (const auto id : ids)
        if (const registry::Entry* entry = registry::find_entry(id);
            entry != nullptr && !entry->implemented)
            ++count;
    return count;
}

/// The test profile's head, then its blocks.
constexpr std::string_view head = "oamod: 1\n"
                                  "id: {id}\n"
                                  "name: t\n"
                                  "version: \"1\"\n"
                                  "requires: {base: ta-3.1c, catalogue: 1}\n"
                                  "author: {name: unknown}\n"
                                  "packaging: {revision: 1, date: 2026-10-04, packager: t}\n";

/// A profile with every way of writing limits and hacks, and settings bindings.
constexpr std::string_view single_body =
    "limits:\n"
    "  units-per-player: {default: 1000, max: 1200, min: 30}\n"
    "  path-search-budget: 5000\n"
    "  effects: true\n"
    "  unit-types: true\n"
    "hacks:\n"
    "  units.id-reuse-delay: 90\n"
    "  orders.weapons-free-while-busy: {preset: baseline, states: "
    "[repair, nanolathe]}\n"
    "  teams.team-number-alliances: true\n"
    "  repair.rate: false\n"
    "  console.game-speed-range: true\n"
    "  recorder.ta-demo-recorder: true\n"
    "settings:\n"
    "  limits.units-per-player.default: {registry: UnitLimit}\n"
    "  limits.unit-types.bitset-bits: {ini: Preferences/UnitType}\n"
    "  limits.effects.queue: {ini: Preferences/SfxLimit}\n"
    "  registry-seeds: {UnitLimit: 1100}\n";

/// Makes a profile's text from the head and a body.
///
/// @param id the profile's id
/// @param body the blocks after the head
/// @return the text
std::string profile_text(std::string_view id, std::string_view body = {}) {
    std::string text{head};
    text.replace(text.find("{id}"), 4, id);
    return text + std::string{body};
}

/// Resolves a profile's text, accepting hacks that are not implemented yet.
///
/// @param text the profile
/// @param options further options
/// @return the result
ResolveResult resolve(std::string_view text, ResolveOptions options = {}) {
    options.accept_unimplemented_hacks = true;
    return resolve_profile(
        std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(text.data()), text.size()},
        "test.oamod",
        options
    );
}

/// Tells whether resolving a profile fails with an error containing a needle.
///
/// @param text the profile
/// @param needle text the error must contain
/// @param options further options
/// @return true when it does
bool refused_with(std::string_view text, std::string_view needle, ResolveOptions options = {}) {
    const ResolveResult result = resolve(text, std::move(options));
    for (const Diagnostic& diagnostic : result.errors) {
        if (format_diagnostic(diagnostic).find(needle) != std::string::npos)
            return !result.resolution.has_value();
    }
    std::fprintf(
        stderr, "no error containing '%.*s'; got:\n", static_cast<int>(needle.size()), needle.data()
    );
    for (const Diagnostic& diagnostic : result.errors)
        std::fprintf(stderr, "  %s\n", format_diagnostic(diagnostic).c_str());
    return false;
}

/// Follows a path of keys through the effective profile.
///
/// @param resolution the resolved profile
/// @param keys the keys
/// @return the value, or null
const Value* at(const Resolution& resolution, std::initializer_list<std::string_view> keys) {
    const Value* value = &resolution.effective;
    for (const std::string_view key : keys) {
        if (value == nullptr)
            return nullptr;
        value = find_member(*value, key);
    }
    return value;
}

/// Writes a value's canonical text, or "absent".
///
/// @param value the value, or null
/// @return its text
std::string text_of(const Value* value) {
    return value != nullptr ? canonical_json(*value) : "absent";
}

/// Returns the provenance of a path.
///
/// @param resolution the resolved profile
/// @param path the path
/// @return which step set it, or empty
std::string source_of(const Resolution& resolution, std::string_view path) {
    for (const Provenance& provenance : resolution.provenance) {
        if (provenance.path == path)
            return provenance.source;
    }
    return {};
}

void test_canonical_form() {
    Value value = make_map();
    Value list = make_list();
    list.items.push_back(make_integer(1));
    list.items.push_back(make_string("\xE2\x82\xAC\n"));
    set_member(value, "b", std::move(list));
    set_member(value, "a", Value{});
    set_member(value, "\xC3\xA9", make_boolean(true));
    OA_CHECK(
        canonical_json(value) == "{\"a\":null,\"b\":[1,\"\xE2\x82\xAC\\n\"],\"\xC3\xA9\":true}"
    );
    // Keys sort by UTF-16 code units: a supplementary character sorts before U+FF61.
    Value keys = make_map();
    set_member(keys, "\xEF\xBD\xA1", make_integer(1));
    set_member(keys, "\xF0\x9F\x98\x80", make_integer(2));
    set_member(keys, "\x7F", make_integer(3));
    OA_CHECK(canonical_json(keys) == "{\"\x7F\":3,\"\xF0\x9F\x98\x80\":2,\"\xEF\xBD\xA1\":1}");
    Value control = make_string(std::string{"\x01\"\\", 3});
    OA_CHECK(canonical_json(control) == "\"\\u0001\\\"\\\\\"");
}

void test_single_profile() {
    const std::string single = profile_text("single", single_body);
    const ResolveResult result = resolve(single);
    OA_CHECK(result.errors.empty());
    if (!result.resolution)
        return;
    const Resolution& r = *result.resolution;
    OA_CHECK(
        text_of(at(r, {"limits", "units-per-player"})) ==
        "{\"default\":1100,\"limits-screen-fallback\":1500,\"max\":1200,\"min\":30}"
    );
    OA_CHECK(text_of(at(r, {"limits", "path-search-budget"})) == "{\"nodes\":5000}");
    OA_CHECK(
        text_of(at(r, {"limits", "build-list-entries"})) ==
        "{\"copy\":30,\"overflow\":\"truncate\"}"
    );
    OA_CHECK(
        text_of(at(r, {"hacks", "units.id-reuse-delay"})) == "{\"round-robin\":false,\"ticks\":90}"
    );
    OA_CHECK(
        text_of(at(r, {"hacks", "teams.team-number-alliances", "bit7-keeps-alliances"})) == "true"
    );
    OA_CHECK(at(r, {"hacks", "repair.rate"}) == nullptr);
    // An explicit parameter beats the preset; a set lists its values in the registry's order.
    OA_CHECK(
        text_of(at(r, {"hacks", "orders.weapons-free-while-busy", "states"})) ==
        "[\"nanolathe\",\"repair\"]"
    );
    OA_CHECK(source_of(r, "hacks.units.id-reuse-delay.ticks") == "single");
    OA_CHECK(source_of(r, "limits.units-per-player.default") == "settings registry:UnitLimit");
    OA_CHECK(source_of(r, "limits.build-list-entries.copy") == "baseline");
    OA_CHECK(source_of(r, "identity.network-version") == "baseline");
    OA_CHECK(
        digest_text(r.profile.sim_hash) ==
        "cdee39782c4639170ac6b57ab6f3813bd1bfee630c2c62c197763952d1c37274"
    );
    OA_CHECK(
        digest_text(r.profile.full_hash) ==
        "6cf56cae2f2be7c4039bad5f5eb8d40d9781eec07bc317ec3c6c59207d27763b"
    );
    // Every hack turned on here that waits for its implementation says so.
    OA_CHECK(
        result.warnings.size() >= unimplemented_among(
                                      {"units.id-reuse-delay",
                                       "orders.weapons-free-while-busy",
                                       "teams.team-number-alliances",
                                       "console.game-speed-range",
                                       "recorder.ta-demo-recorder"}
                                  )
    );

    // The records.
    const ModProfile& profile = r.profile;
    OA_CHECK(profile.id == "single" && profile.name == "t" && profile.version == "1");
    OA_CHECK(profile.limits.units_per_player.default_limit == 1100);
    OA_CHECK(profile.limits.units_per_player.minimum == 30);
    OA_CHECK(profile.limits.path_search.nodes == 5000);
    OA_CHECK(profile.limits.effects.reserve == 204800);
    OA_CHECK(profile.rules.units.id_reuse_delay.enabled);
    OA_CHECK(profile.rules.units.id_reuse_delay.ticks == 90);
    OA_CHECK(!profile.rules.repair.rate.enabled);
    OA_CHECK(profile.rules.orders.weapons_free_while_busy.states.contains(
        oa::data::match_rules::OrdersWeaponsFreeWhileBusyStates::repair
    ));
    OA_CHECK(profile.rules.console.game_speed_range.minimum == 0);
    OA_CHECK(profile.recorder.ta_demo_recorder.enabled);
    OA_CHECK(profile.recorder.ta_demo_recorder.auto_extension == ".tad");
    OA_CHECK(profile.registry_seeds.size() == 1 && profile.registry_seeds[0].value == "1100");
    OA_CHECK(profile.registry_seeds[0].integer);

    // The player's settings: the unit-type bits step, a limit above the
    // maximum clamped, and the reserve following the queue.
    ResolveOptions settings{};
    settings.settings.ini = {{"preferences/unittype", "2000"}, {"Preferences/SfxLimit", "16000"}};
    settings.settings.registry = {{"UnitLimit", "3000"}};
    const ResolveResult r2 = resolve(single, settings);
    OA_CHECK(r2.resolution.has_value());
    if (r2.resolution) {
        OA_CHECK(text_of(at(*r2.resolution, {"limits", "unit-types", "bitset-bits"})) == "2048");
        OA_CHECK(text_of(at(*r2.resolution, {"limits", "units-per-player", "default"})) == "1200");
        OA_CHECK(
            text_of(at(*r2.resolution, {"limits", "effects"})) ==
            "{\"queue\":16000,\"reserve\":160000}"
        );
        OA_CHECK(r2.resolution->profile.sim_hash != r.profile.sim_hash);
        OA_CHECK(
            digest_text(r2.resolution->profile.sim_hash) ==
            "a9857b147eb8e5a18205568cda9ea0053e0bb65b41b2f433d66fcf59001868aa"
        );
        OA_CHECK(
            digest_text(r2.resolution->profile.full_hash) ==
            "3ede0bbfdd007205a6ce4ff463547877de2e586199f4aaac8ac25ce33e6ad30b"
        );
        bool clamped = false;
        for (const Diagnostic& warning : r2.warnings)
            clamped = clamped || format_diagnostic(warning).find("clamped to [min, max] = 1200") !=
                                     std::string::npos;
        OA_CHECK(clamped);
    }
    // A view-scope setting changes only the full hash.
    ResolveOptions view{};
    view.settings.ini = {{"Preferences/SfxLimit", "300"}};
    const ResolveResult r3 = resolve(single, view);
    OA_CHECK(r3.resolution && r3.resolution->profile.sim_hash == r.profile.sim_hash);
    OA_CHECK(r3.resolution && r3.resolution->profile.full_hash != r.profile.full_hash);
    OA_CHECK(
        r3.resolution && digest_text(r3.resolution->profile.full_hash) ==
                             "fc9f3d3e760e885d2e86947dbe3932523f4d1673509965203ca1fb2fed82cce8"
    );
    // A setting that does not read as its type is ignored with a warning.
    ResolveOptions junk{};
    junk.settings.ini = {{"Preferences/SfxLimit", "lots"}};
    const ResolveResult r_junk = resolve(single, junk);
    OA_CHECK(r_junk.resolution && r_junk.resolution->profile.full_hash == r.profile.full_hash);
    OA_CHECK(!r_junk.warnings.empty());

    // The host's options for one game.
    ResolveOptions match{};
    match.match = {
        *parse_match_option("limits.units-per-player.default=400"),
        *parse_match_option("console.game-speed-range.min=5")
    };
    const ResolveResult r4 = resolve(single, match);
    OA_CHECK(r4.resolution.has_value());
    if (r4.resolution) {
        OA_CHECK(text_of(at(*r4.resolution, {"limits", "units-per-player", "default"})) == "400");
        OA_CHECK(text_of(at(*r4.resolution, {"hacks", "console.game-speed-range", "min"})) == "5");
        OA_CHECK(
            digest_text(r4.resolution->profile.sim_hash) ==
            "fc779dd9c7b923719351fdf77c7e0fbffe5e32dfad2f9e93458dd279279571df"
        );
        OA_CHECK(r4.resolution->profile.limits.units_per_player.default_limit == 400);
        OA_CHECK(source_of(*r4.resolution, "limits.units-per-player.default") == "match");
    }
    ResolveOptions fixed{};
    fixed.match = {*parse_match_option("limits.path-search-budget.nodes=10")};
    OA_CHECK(refused_with(single, "not match", fixed));
    ResolveOptions bounds{};
    bounds.match = {*parse_match_option("console.game-speed-range.min=30")};
    OA_CHECK(refused_with(single, "outside", bounds));
    ResolveOptions absent{};
    absent.match = {*parse_match_option("repair.rate.mode=exact-remainder")};
    OA_CHECK(refused_with(single, "the parameter is fixed, not match", absent));
    OA_CHECK(!parse_match_option("no-equals").has_value());
}

/// The ten INI keys a profile binds ui.megamap's dot-colours to, one per
/// player colour, as a YAML flow list.
std::string dot_colour_keys(size_t count) {
    std::string keys = "[";
    for (size_t key = 1; key <= count; ++key)
        keys += (key == 1 ? "" : ", ") + std::string{"Preferences/Player"} + std::to_string(key) +
                "DotColors";
    return keys + "]";
}

/// The text of a profile whose ui.megamap writes its own dot-colours and
/// binds them to the player's INI keys.
///
/// @param keys the binding's keys, a YAML flow list
/// @return the text
std::string dot_colour_profile(std::string_view keys) {
    return profile_text(
        "dots",
        "hacks:\n"
        "  ui.megamap:\n"
        "    dot-colours: [1, 2, 3, 4, 5, 6, 7, 8, 9, 10]\n"
        "settings:\n"
        "  ui.megamap.dot-colours: {ini: " +
            std::string{keys} + "}\n"
    );
}

/// Tells whether a result carries a warning containing a needle.
bool warned_with(const ResolveResult& result, std::string_view needle) {
    return std::any_of(result.warnings.begin(), result.warnings.end(), [&](const auto& warning) {
        return format_diagnostic(warning).find(needle) != std::string::npos;
    });
}

void test_list_bindings() {
    const std::string bound = dot_colour_profile(dot_colour_keys(10));
    const ResolveResult plain = resolve(bound);
    OA_CHECK(plain.errors.empty() && plain.resolution.has_value());
    if (!plain.resolution)
        return;
    // Without the player's settings the profile's own colours stand, and the
    // binding is kept as written, one key per item.
    OA_CHECK(
        text_of(at(*plain.resolution, {"hacks", "ui.megamap", "dot-colours"})) ==
        "[1,2,3,4,5,6,7,8,9,10]"
    );
    OA_CHECK(
        text_of(at(*plain.resolution, {"settings", "bindings", "ui.megamap.dot-colours", "ini"})) ==
        "[\"Preferences/Player1DotColors\",\"Preferences/Player2DotColors\","
        "\"Preferences/Player3DotColors\",\"Preferences/Player4DotColors\","
        "\"Preferences/Player5DotColors\",\"Preferences/Player6DotColors\","
        "\"Preferences/Player7DotColors\",\"Preferences/Player8DotColors\","
        "\"Preferences/Player9DotColors\",\"Preferences/Player10DotColors\"]"
    );
    OA_CHECK(source_of(*plain.resolution, "hacks.ui.megamap.dot-colours") == "dots");

    // Every key set: the player's colours replace the profile's, keys matched
    // without case, and only the full hash moves (the parameter is view).
    ResolveOptions all{};
    const std::array<std::string_view, 10> colours{
        "252", "249", "17", "250", "36", "218", "208", "67", "100", "210"
    };
    for (size_t key = 0; key < colours.size(); ++key)
        all.settings.ini.push_back(
            {"PREFERENCES/player" + std::to_string(key + 1) + "dotcolors",
             std::string{colours[key]}}
        );
    const ResolveResult every = resolve(bound, all);
    OA_CHECK(every.resolution.has_value() && every.warnings.empty());
    if (every.resolution) {
        OA_CHECK(
            text_of(at(*every.resolution, {"hacks", "ui.megamap", "dot-colours"})) ==
            "[252,249,17,250,36,218,208,67,100,210]"
        );
        OA_CHECK(
            every.resolution->profile.ui.megamap.dot_colours ==
            (std::array<int32_t, 10>{252, 249, 17, 250, 36, 218, 208, 67, 100, 210})
        );
        OA_CHECK(source_of(*every.resolution, "hacks.ui.megamap.dot-colours")
                     .starts_with(
                         "settings ini:Preferences/Player1DotColors,Preferences/Player2DotColors,"
                     ));
        OA_CHECK(every.resolution->profile.sim_hash == plain.resolution->profile.sim_hash);
        OA_CHECK(every.resolution->profile.full_hash != plain.resolution->profile.full_hash);
    }

    // Some keys missing: each missing item keeps the profile's value.
    ResolveOptions some{};
    some.settings.ini = {
        {"Preferences/Player1DotColors", "252"}, {"Preferences/Player10DotColors", " 210 "}
    };
    const ResolveResult partial = resolve(bound, some);
    OA_CHECK(partial.resolution.has_value() && partial.warnings.empty());
    if (partial.resolution) {
        OA_CHECK(
            text_of(at(*partial.resolution, {"hacks", "ui.megamap", "dot-colours"})) ==
            "[252,2,3,4,5,6,7,8,9,210]"
        );
        OA_CHECK(
            source_of(*partial.resolution, "hacks.ui.megamap.dot-colours") ==
            "settings ini:Preferences/Player1DotColors,Preferences/Player10DotColors"
        );
    }

    // A value that is not a number keeps its item, with a warning; one past
    // the bounds is clamped into them, with a warning.
    ResolveOptions bad{};
    bad.settings.ini = {
        {"Preferences/Player2DotColors", "red"}, {"Preferences/Player3DotColors", "300"}
    };
    const ResolveResult junk = resolve(bound, bad);
    OA_CHECK(junk.resolution.has_value());
    if (junk.resolution)
        OA_CHECK(
            text_of(at(*junk.resolution, {"hacks", "ui.megamap", "dot-colours"})) ==
            "[1,2,255,4,5,6,7,8,9,10]"
        );
    OA_CHECK(warned_with(junk, "Preferences/Player2DotColors): 'red' is not a decimal number"));
    OA_CHECK(warned_with(junk, "300 clamped to 255"));

    // A binding names as many keys as the list holds items.
    OA_CHECK(refused_with(dot_colour_profile(dot_colour_keys(9)), "names 9 keys"));
    OA_CHECK(refused_with(dot_colour_profile("[]"), "names 0 keys"));
    OA_CHECK(refused_with(dot_colour_profile("[Preferences/A, 7]"), "one key per item"));
    OA_CHECK(refused_with(dot_colour_profile("[Preferences/A, B]"), "Section/Key"));
    // Only a list parameter takes a list of keys.
    OA_CHECK(refused_with(
        profile_text(
            "flash",
            "hacks:\n"
            "  ui.megamap: true\n"
            "settings:\n"
            "  ui.megamap.under-attack-flash: {ini: [Preferences/A]}\n"
        ),
        "only a list parameter"
    ));
    // One key for a whole list binds nothing, with a warning, whether the
    // player has that setting or not.
    OA_CHECK(warned_with(resolve(dot_colour_profile("Preferences/DotColors")), "one key per item"));
    ResolveOptions one{};
    one.settings.ini = {{"Preferences/DotColors", "5"}};
    const ResolveResult single = resolve(dot_colour_profile("Preferences/DotColors"), one);
    OA_CHECK(single.resolution.has_value() && warned_with(single, "one key per item"));
    if (single.resolution)
        OA_CHECK(
            text_of(at(*single.resolution, {"hacks", "ui.megamap", "dot-colours"})) ==
            "[1,2,3,4,5,6,7,8,9,10]"
        );
}

void test_mutator_match() {
    const std::string single = profile_text("single", single_body);
    // A match option wins over an override of the same parameter.
    ResolveOptions both{};
    both.overrides = {HackOverride{"console.game-speed-range", true, {{"min", make_integer(3)}}}};
    both.match = {*parse_match_option("console.game-speed-range.min=7")};
    const ResolveResult won = resolve(single, both);
    OA_CHECK(won.resolution.has_value());
    if (won.resolution) {
        OA_CHECK(text_of(at(*won.resolution, {"hacks", "console.game-speed-range", "min"})) == "7");
        OA_CHECK(source_of(*won.resolution, "hacks.console.game-speed-range.min") == "match");
    }
    // An override that turns the hack on makes a match option valid.
    const std::string off = profile_text("off");
    ResolveOptions opened{};
    opened.overrides = {HackOverride{"console.game-speed-range", true, {}}};
    opened.match = {*parse_match_option("console.game-speed-range.min=4")};
    const ResolveResult opened_result = resolve(off, opened);
    OA_CHECK(opened_result.resolution.has_value());
    if (opened_result.resolution) {
        OA_CHECK(
            text_of(at(*opened_result.resolution, {"hacks", "console.game-speed-range", "min"})) ==
            "4"
        );
        OA_CHECK(
            source_of(*opened_result.resolution, "hacks.console.game-speed-range.min") == "match"
        );
    }
    // turn_on turns the hack on when the profile leaves it off. The other
    // parameters take the registry's defaults.
    MatchOption turned;
    turned.path = "console.game-speed-range.min";
    turned.value = "5";
    turned.source = "host";
    turned.turn_on = true;
    ResolveOptions host{};
    host.match = {turned};
    const ResolveResult turned_on = resolve(off, host);
    OA_CHECK(turned_on.resolution.has_value());
    if (turned_on.resolution) {
        OA_CHECK(
            text_of(at(*turned_on.resolution, {"hacks", "console.game-speed-range", "min"})) == "5"
        );
        OA_CHECK(
            text_of(at(*turned_on.resolution, {"hacks", "console.game-speed-range", "max"})) == "20"
        );
        OA_CHECK(
            text_of(at(*turned_on.resolution, {"hacks", "console.game-speed-range", "syncon"})) ==
            "true"
        );
        OA_CHECK(
            source_of(*turned_on.resolution, "hacks.console.game-speed-range.min") ==
            "match host (turned on)"
        );
        OA_CHECK(
            source_of(*turned_on.resolution, "hacks.console.game-speed-range.max") == "default"
        );
        OA_CHECK(
            source_of(*turned_on.resolution, "hacks.console.game-speed-range.syncon") == "default"
        );
    }
    // And when an override turns it off, after the profile had set it.
    const std::string narrowed = profile_text(
        "narrowed", "hacks:\n  console.game-speed-range: {min: 1, max: 12, syncon: false}\n"
    );
    ResolveOptions closed{};
    closed.overrides = {HackOverride{"console.game-speed-range", false, {}}};
    closed.match = {turned};
    const ResolveResult reopened = resolve(narrowed, closed);
    OA_CHECK(reopened.resolution.has_value());
    if (reopened.resolution) {
        OA_CHECK(
            text_of(at(*reopened.resolution, {"hacks", "console.game-speed-range", "min"})) == "5"
        );
        OA_CHECK(
            text_of(at(*reopened.resolution, {"hacks", "console.game-speed-range", "max"})) == "20"
        );
        OA_CHECK(
            text_of(at(*reopened.resolution, {"hacks", "console.game-speed-range", "syncon"})) ==
            "true"
        );
        OA_CHECK(
            source_of(*reopened.resolution, "hacks.console.game-speed-range.min") ==
            "match host (turned on)"
        );
    }
    // A limit the profile leaves off is updated in place to the defaults.
    MatchOption cap;
    cap.path = "limits.units-per-player.default";
    cap.value = "400";
    cap.source = "ridge";
    cap.turn_on = true;
    ResolveOptions limited{};
    limited.match = {cap};
    const ResolveResult capped = resolve(off, limited);
    OA_CHECK(capped.resolution.has_value());
    if (capped.resolution) {
        OA_CHECK(
            text_of(at(*capped.resolution, {"limits", "units-per-player", "default"})) == "400"
        );
        OA_CHECK(text_of(at(*capped.resolution, {"limits", "units-per-player", "max"})) == "1500");
        OA_CHECK(
            source_of(*capped.resolution, "limits.units-per-player.default") ==
            "match ridge (turned on)"
        );
        OA_CHECK(source_of(*capped.resolution, "limits.units-per-player.max") == "default");
    }
    // source shows in provenance when the entry is already on.
    MatchOption sourced;
    sourced.path = "console.game-speed-range.min";
    sourced.value = "6";
    sourced.source = "host";
    ResolveOptions named{};
    named.match = {sourced};
    const ResolveResult sourced_result = resolve(single, named);
    OA_CHECK(sourced_result.resolution.has_value());
    if (sourced_result.resolution) {
        OA_CHECK(
            source_of(*sourced_result.resolution, "hacks.console.game-speed-range.min") ==
            "match host"
        );
    }
    // turn_on on an entry the registry does not mark is an error naming it.
    MatchOption warp;
    warp.path = "setup.commander-warp.available";
    warp.value = "true";
    warp.turn_on = true;
    ResolveOptions unmarked{};
    unmarked.match = {warp};
    OA_CHECK(refused_with(off, "setup.commander-warp is not marked mutator: true", unmarked));

    MatchOption fixed_option;
    fixed_option.path = "console.game-speed-range.syncon";
    fixed_option.value = "true";
    const std::optional<std::string> fixed_problem = match_option_problem(fixed_option);
    OA_CHECK(fixed_problem.has_value() && fixed_problem->find("fixed") != std::string::npos);
    MatchOption unknown;
    unknown.path = "nope.nope";
    unknown.value = "1";
    const std::optional<std::string> unknown_problem = match_option_problem(unknown);
    OA_CHECK(
        unknown_problem.has_value() &&
        unknown_problem->find("unknown parameter") != std::string::npos
    );
    MatchOption range;
    range.path = "console.game-speed-range.min";
    range.value = "30";
    const std::optional<std::string> range_problem = match_option_problem(range);
    OA_CHECK(range_problem.has_value() && range_problem->find("outside") != std::string::npos);
    MatchOption good;
    good.path = "console.game-speed-range.min";
    good.value = "5";
    OA_CHECK(!match_option_problem(good).has_value());
    MatchOption revision;
    revision.path = "setup.enhanced-mode.revision";
    revision.turn_on = true;
    for (const auto played : {"1", "2"}) {
        revision.value = played;
        OA_CHECK(!match_option_problem(revision).has_value());
    }
    for (const auto refused : {"0", "3"}) {
        revision.value = refused;
        OA_CHECK(match_option_problem(revision).has_value());
    }
    MatchOption features;
    features.path = "setup.enhanced-mode.features";
    features.turn_on = true;
    features.value = "[capacity, local-flow]";
    OA_CHECK(!match_option_problem(features).has_value());
    features.value = "[no-such-feature]";
    OA_CHECK(match_option_problem(features).has_value());
    // Only the capacity feature raises the classic ceiling.
    const std::string wide_limit = "limits: {units-per-player: {max: 6554}}\n";
    constexpr std::string_view too_many = "outside the range this engine holds (units_per_player)";
    OA_CHECK(refused_with(profile_text("classic", wide_limit), too_many));
    OA_CHECK(refused_with(
        profile_text(
            "flow", wide_limit + "hacks: {setup.enhanced-mode: {features: [local-flow]}}\n"
        ),
        too_many
    ));
    OA_CHECK(resolve(profile_text(
                         "capacity",
                         wide_limit + "hacks: {setup.enhanced-mode: {features: [capacity]}}\n"
                     ))
                 .resolution);
    const registry::Entry* enhanced_entry = registry::find_entry("setup.enhanced-mode");
    OA_CHECK(enhanced_entry != nullptr);
    if (enhanced_entry != nullptr) {
        const int feature_parameter = registry::find_parameter(*enhanced_entry, "features");
        OA_CHECK(feature_parameter >= 0);
        if (feature_parameter >= 0) {
            const auto listed = registry::enum_values_of(
                registry::parameters_of(
                    *enhanced_entry
                )[static_cast<std::size_t>(feature_parameter)]
                    .value
            );
            // Value index + 1 is the feature id. A cut feature stays listed.
            constexpr std::string_view feature_names[] = {
                "capacity",
                "local-flow",
                "routes-original",
                "routes-large-regions",
                "routes-fine-regions",
                "indexed-searches",
                "route-corner-advance",
                "swept-ground-steps",
                "corridor-lanes",
                "patrol-goal-retention",
                "ai-strike-retarget",
                "squad-position-index",
                "route-queue",
                "group-destination-repair",
                "distributed-arrivals",
                "moving-corner-advance",
                "local-throat-guide",
                "credited-fallback-search",
                "bounded-strike-recruits",
                "ai-attack-retention",
                "ai-rally-retention",
                "local-following",
                "occupancy-free-planning",
                "cohort-targets",
                "steering-projection-reuse",
                "cohort-retention",
                "cardinal-queue-escape",
                "exact-indexed-searches",
                "wide-strike-recruits",
                "paced-cohort-targets",
                "dispatch-cohort-retention",
                "counterflow-queue-escape",
                "idle-goal-skip",
                "static-interior-refresh-skip",
                "settled-units-block",
                "nearest-ground-stops",
                "straight-shared-routes",
                "fitted-route-graph",
                "metal-maker-auto-stop",
            };
            OA_CHECK(listed.size() == std::size(feature_names));
            for (std::size_t name_index = 0;
                 name_index < listed.size() && name_index < std::size(feature_names);
                 ++name_index)
                OA_CHECK(listed[name_index] == feature_names[name_index]);
        }
    }

    std::set<std::string> marked;
    for (const registry::Entry& entry : registry::table().entries) {
        if (!entry.mutator)
            continue;
        marked.insert(std::string{entry.id});
        OA_CHECK(!entry.visual);
        OA_CHECK(entry.scope != registry::Scope::view);
        OA_CHECK(!std::string{entry.id}.starts_with("ui."));
        bool match = false;
        for (const registry::Parameter& parameter : registry::parameters_of(entry)) {
            if (parameter.adjustable != registry::Adjustable::match)
                continue;
            match = true;
            OA_CHECK(parameter.value.scope != registry::Scope::view);
        }
        OA_CHECK(match);
    }
    OA_CHECK(marked.size() == 3);
    OA_CHECK(marked.count("limits.units-per-player") == 1);
    OA_CHECK(marked.count("console.game-speed-range") == 1);
    OA_CHECK(marked.count("setup.enhanced-mode") == 1);
}

void test_base_profile() {
    // A profile that changes nothing resolves to 3.1c's records.
    const ResolveResult result = resolve(profile_text("minimal"));
    OA_CHECK(result.resolution.has_value() && result.warnings.empty());
    if (!result.resolution)
        return;
    const ModProfile& profile = result.resolution->profile;
    OA_CHECK(profile.rules == oa::data::match_rules::MatchRules{});
    OA_CHECK(profile.limits == oa::data::limits::Limits{});
    OA_CHECK(profile.identity == Identity{} && profile.layout == Layout{});
    OA_CHECK(profile.strings == Strings{} && profile.media == Media{});
    OA_CHECK(profile.network == NetworkRules{} && profile.recorder == RecorderRules{});
    OA_CHECK(profile.ui == UiRules{} && profile.data_keys == DataKeyBindings{});
    OA_CHECK(
        digest_text(profile.sim_hash) ==
        "1502111e3b1f69bd93be99405e3c61e0c6337698a7c8502f9f6320e80600094d"
    );
    OA_CHECK(
        digest_text(profile.full_hash) ==
        "93e104addbcc13711a9c169f9296e63b4bb4b52fe0562e7e23bde7c916d37f02"
    );
    OA_CHECK(
        describe_resolution(*result.resolution).find("sha256-sim  1502111e") != std::string::npos
    );
}

void test_blocks() {
    const std::string text = profile_text(
        "blocks",
        "identity:\n"
        "  network-version: [10, 2]\n"
        "  side-names: [North, South]\n"
        "layout:\n"
        "  revision-archive: MOD.gp3\n"
        "  directories: {units: unitsX, weapons: weaponX}\n"
        "  archive-patterns: {ufo: \"*.XYZ\"}\n"
        "  cd-check: false\n"
        "strings:\n"
        "  status: {nanolathing: Building}\n"
        "media:\n"
        "  movies: {intro: \"\", credits: intro.smk}\n"
        "limits:\n"
        "  units-per-player: {limits-screen-fallback: 1000}\n"
        "script-extensions:\n"
        "  get: [unit.kills-x100, unit.my-id]\n"
        "  set: {}\n"
        "data-keys:\n"
        "  unit:\n"
        "    Thresholds: veterancy.thresholds\n"
        "  weapon:\n"
        "    nottoair: weapons.not-to-air\n"
        "    unused: false\n"
        "hacks:\n"
        "  veterancy.model: {preset: baseline, damage-dealt-per-level: 10}\n"
        "  ai.difficulty-names: true\n"
        "  network.vercheck: periodic-challenge\n"
    );
    const ResolveResult result = resolve(text);
    OA_CHECK(result.errors.empty());
    if (!result.resolution)
        return;
    const Resolution& r = *result.resolution;
    const ModProfile& profile = r.profile;
    OA_CHECK(text_of(at(r, {"identity", "network-version"})) == "[10,2]");
    OA_CHECK(text_of(at(r, {"layout", "directories", "units"})) == "\"unitsX\"");
    OA_CHECK(text_of(at(r, {"layout", "directories", "guis"})) == "\"guis\"");
    OA_CHECK(
        text_of(at(r, {"script-extensions", "get"})) ==
        "{\"32\":\"unit.kills-x100\",\"71\":\"unit.my-id\"}"
    );
    OA_CHECK(text_of(at(r, {"script-extensions", "fidelity"})) == "\"exact\"");
    OA_CHECK(text_of(at(r, {"data-keys", "weapon"})) == "{\"nottoair\":\"weapons.not-to-air\"}");
    OA_CHECK(
        source_of(r, "hacks.veterancy.model.default-thresholds").find("per-unit key Thresholds") !=
        std::string::npos
    );
    OA_CHECK(source_of(r, "hacks.veterancy.model.damage-dealt-cap") == "preset baseline (blocks)");
    OA_CHECK(source_of(r, "layout.directories.units") == "profile");

    OA_CHECK(profile.identity.network_version[0] == 10 && profile.identity.network_version[1] == 2);
    OA_CHECK(profile.identity.side_names[1] == "South");
    OA_CHECK(profile.identity.settings_file == "totala.ini");
    OA_CHECK(profile.layout.revision_archive == "MOD.gp3");
    OA_CHECK(profile.layout.installation_archives.empty());
    OA_CHECK(profile.layout.directories.units == "unitsX");
    OA_CHECK(profile.layout.directories.weapons == "weaponX");
    OA_CHECK(profile.layout.directories.gamedata == "gamedata");
    OA_CHECK(profile.layout.archive_patterns.ufo == "*.XYZ");
    OA_CHECK(!profile.layout.cd_check);
    OA_CHECK(profile.strings.status.nanolathing == "Building");
    OA_CHECK(profile.strings.status.paralyzed == "Paralyzed");
    OA_CHECK(profile.media.movies.intro.empty() && profile.media.movies.logo == "1.zrb");
    OA_CHECK(profile.media.movies.credits == "intro.smk");
    OA_CHECK(profile.limits.units_per_player.limits_screen_fallback == 1000);
    OA_CHECK(profile.limits.units_per_player.default_limit == 1500);
    OA_CHECK(profile.data_keys.veterancy_thresholds == "Thresholds");
    OA_CHECK(profile.data_keys.weapons_not_to_air == "nottoair");
    OA_CHECK(profile.data_keys.weapons_surface_fire.empty());
    OA_CHECK(profile.rules.veterancy.model.enabled);
    OA_CHECK(profile.rules.veterancy.model.damage_dealt_per_level == 10);
    OA_CHECK(profile.rules.veterancy.model.damage_dealt_cap == 5);
    OA_CHECK(
        profile.rules.ai.difficulty_names.names[0] ==
        oa::data::match_rules::AiDifficultyNamesNames::hard
    );
    OA_CHECK(profile.network.vercheck.enabled);
    OA_CHECK(profile.network.vercheck.revision == NetworkVercheckRevision::periodic_challenge);
    using oa::data::match_rules::ScriptExtension;
    OA_CHECK(profile.rules.script_get.count == 2);
    OA_CHECK(profile.rules.script_get.find(32) == ScriptExtension::unit_kills_x100);
    OA_CHECK(profile.rules.script_get.find(71) == ScriptExtension::unit_my_id);
    OA_CHECK(profile.rules.script_get.find(69) == ScriptExtension::none);
    OA_CHECK(profile.rules.script_set.count == 0);

    // Installation archives: the list is kept in the order written, an empty
    // list is the baseline, and a path, a repeat or two casings are refused.
    const ResolveResult archives = resolve(
        profile_text("archives", "layout:\n  installation-archives: [zeta.ccx, addon.ccx]\n")
    );
    OA_CHECK(archives.errors.empty() && archives.resolution.has_value());
    const ResolveResult left_out = resolve(profile_text("minimal"));
    const ResolveResult none =
        resolve(profile_text("minimal", "layout:\n  installation-archives: []\n"));
    OA_CHECK(left_out.resolution && none.resolution);
    if (left_out.resolution && none.resolution) {
        // An empty list hashes as a profile that leaves the key out, which is
        // the hash that profile had before the key existed.
        OA_CHECK(none.resolution->profile.sim_hash == left_out.resolution->profile.sim_hash);
        OA_CHECK(none.resolution->profile.full_hash == left_out.resolution->profile.full_hash);
        OA_CHECK(
            digest_text(none.resolution->profile.sim_hash) ==
            "1502111e3b1f69bd93be99405e3c61e0c6337698a7c8502f9f6320e80600094d"
        );
        OA_CHECK(
            digest_text(none.resolution->profile.full_hash) ==
            "93e104addbcc13711a9c169f9296e63b4bb4b52fe0562e7e23bde7c916d37f02"
        );
        OA_CHECK(none.resolution->canonical.find("installation-archives") == std::string::npos);
        OA_CHECK(text_of(at(*none.resolution, {"layout", "installation-archives"})) == "[]");
        OA_CHECK(
            describe_resolution(*none.resolution).find("\"installation-archives\": []") !=
            std::string::npos
        );
    }
    OA_CHECK(
        none.resolution && none.resolution->profile.layout.installation_archives.empty() &&
        none.resolution->profile.layout == Layout{}
    );
    if (archives.resolution && left_out.resolution) {
        OA_CHECK(
            archives.resolution->profile.layout.installation_archives ==
            (std::vector<std::string>{"zeta.ccx", "addon.ccx"})
        );
        OA_CHECK(
            text_of(at(*archives.resolution, {"layout", "installation-archives"})) ==
            "[\"zeta.ccx\",\"addon.ccx\"]"
        );
        OA_CHECK(
            archives.resolution->canonical.find(
                "\"installation-archives\":[\"zeta.ccx\",\"addon.ccx\"]"
            ) != std::string::npos
        );
        // Naming an archive changes the sim hash. The pins are this profile's.
        OA_CHECK(archives.resolution->profile.sim_hash != left_out.resolution->profile.sim_hash);
        OA_CHECK(
            digest_text(archives.resolution->profile.sim_hash) ==
            "8b68a6d256edf64bd485c0d6c9487888f46b1b41ed8b7efdb6273a9d46a4fdae"
        );
        OA_CHECK(
            digest_text(archives.resolution->profile.full_hash) ==
            "9feedf99c534fd7b70012f8b8d559f852ef11ddb90335e822eba2f3b4d43362f"
        );
    }
    // The watcher's side frame: 2, 3.1c's, hashes as a profile without the
    // key, which is the hash that profile had before the key existed; another
    // frame is view scope, so it changes the full hash and not the sim hash.
    const ResolveResult watcher_baseline =
        resolve(profile_text("minimal", "identity:\n  watcher-side-frame: 2\n"));
    const ResolveResult watcher_moved =
        resolve(profile_text("minimal", "identity:\n  watcher-side-frame: 4\n"));
    OA_CHECK(watcher_baseline.resolution && watcher_moved.resolution);
    if (watcher_baseline.resolution && watcher_moved.resolution && left_out.resolution) {
        const auto& base = left_out.resolution->profile;
        OA_CHECK(watcher_baseline.resolution->profile.full_hash == base.full_hash);
        OA_CHECK(watcher_baseline.resolution->profile.sim_hash == base.sim_hash);
        OA_CHECK(
            watcher_baseline.resolution->canonical.find("watcher-side-frame") == std::string::npos
        );
        OA_CHECK(watcher_moved.resolution->profile.identity.watcher_side_frame == 4);
        OA_CHECK(watcher_moved.resolution->profile.sim_hash == base.sim_hash);
        OA_CHECK(watcher_moved.resolution->profile.full_hash != base.full_hash);
        OA_CHECK(
            watcher_moved.resolution->canonical.find("\"watcher-side-frame\":4") !=
            std::string::npos
        );
    }
    // The skirmish's hidden sides: an empty list hashes as a profile without
    // the key; a side named changes the full hash and not the sim hash.
    const ResolveResult hidden_none =
        resolve(profile_text("minimal", "identity:\n  skirmish-hidden-sides: []\n"));
    const ResolveResult hidden_watch =
        resolve(profile_text("minimal", "identity:\n  skirmish-hidden-sides: [3]\n"));
    OA_CHECK(hidden_none.resolution && hidden_watch.resolution);
    if (hidden_none.resolution && hidden_watch.resolution && left_out.resolution) {
        const auto& base = left_out.resolution->profile;
        OA_CHECK(hidden_none.resolution->profile.full_hash == base.full_hash);
        OA_CHECK(hidden_watch.resolution->profile.sim_hash == base.sim_hash);
        OA_CHECK(hidden_watch.resolution->profile.full_hash != base.full_hash);
        const auto& hidden = hidden_watch.resolution->profile.identity.skirmish_hidden_sides;
        OA_CHECK(hidden.count == 1 && hidden.items[0] == 3);
    }
    // The battle room's hidden sides follow the same rule.
    const ResolveResult room_none =
        resolve(profile_text("minimal", "identity:\n  battle-room-hidden-sides: []\n"));
    const ResolveResult room_other =
        resolve(profile_text("minimal", "identity:\n  battle-room-hidden-sides: [3]\n"));
    OA_CHECK(room_none.resolution && room_other.resolution);
    if (room_none.resolution && room_other.resolution && left_out.resolution) {
        const auto& base = left_out.resolution->profile;
        OA_CHECK(room_none.resolution->profile.full_hash == base.full_hash);
        OA_CHECK(room_other.resolution->profile.sim_hash == base.sim_hash);
        OA_CHECK(room_other.resolution->profile.full_hash != base.full_hash);
        const auto& hidden = room_other.resolution->profile.identity.battle_room_hidden_sides;
        OA_CHECK(hidden.count == 1 && hidden.items[0] == 3);
    }
    // The sides a computer player may take: an empty list hashes as a profile
    // without the key; naming a side changes the full hash and not the sim hash.
    const ResolveResult computers_none =
        resolve(profile_text("minimal", "identity:\n  computer-player-sides: []\n"));
    const ResolveResult computers_arm =
        resolve(profile_text("minimal", "identity:\n  computer-player-sides: [0]\n"));
    OA_CHECK(computers_none.resolution && computers_arm.resolution);
    if (computers_none.resolution && computers_arm.resolution && left_out.resolution) {
        const auto& base = left_out.resolution->profile;
        OA_CHECK(computers_none.resolution->profile.full_hash == base.full_hash);
        OA_CHECK(computers_none.resolution->profile.sim_hash == base.sim_hash);
        OA_CHECK(computers_arm.resolution->profile.sim_hash == base.sim_hash);
        OA_CHECK(computers_arm.resolution->profile.full_hash != base.full_hash);
        const auto& taken = computers_arm.resolution->profile.identity.computer_player_sides;
        OA_CHECK(taken.count == 1 && taken.items[0] == 0);
    }
    OA_CHECK(refused_with(
        profile_text("computer-side-past", "identity:\n  computer-player-sides: [5]\n"),
        "side 5 is past the 5 sides of limits.sides"
    ));
    const ResolveResult computers_wide = resolve(profile_text(
        "computer-sides", "limits: {sides: 7}\nidentity:\n  computer-player-sides: [5]\n"
    ));
    OA_CHECK(computers_wide.resolution.has_value());
    if (computers_wide.resolution) {
        const auto& taken = computers_wide.resolution->profile.identity.computer_player_sides;
        OA_CHECK(taken.count == 1 && taken.items[0] == 5);
    }
    OA_CHECK(refused_with(
        profile_text(
            "computer-skirmish-hidden",
            "identity:\n  computer-player-sides: [1]\n  skirmish-hidden-sides: [1]\n"
        ),
        "hidden from the skirmish"
    ));
    OA_CHECK(refused_with(
        profile_text(
            "computer-room-hidden",
            "identity:\n  computer-player-sides: [1]\n  battle-room-hidden-sides: [1]\n"
        ),
        "hidden from the battle room"
    ));
    OA_CHECK(refused_with(
        profile_text("computer-side-ceiling", "identity:\n  computer-player-sides: [32]\n"),
        "is outside [0, 31]"
    ));
    // At five sides, side 5 is past the limit. With seven sides, 5 and 6 are
    // hidden: view scope, so the full hash moves and the sim hash does not.
    OA_CHECK(refused_with(
        profile_text("hidden-side-past", "identity:\n  skirmish-hidden-sides: [5]\n"),
        "past the 5 sides of limits.sides"
    ));
    OA_CHECK(refused_with(
        profile_text("room-side-past", "identity:\n  battle-room-hidden-sides: [5]\n"),
        "past the 5 sides of limits.sides"
    ));
    const ResolveResult wide_hidden = resolve(profile_text(
        "wide-hidden", "limits: {sides: 7}\nidentity:\n  skirmish-hidden-sides: [5, 6]\n"
    ));
    const ResolveResult wide_plain = resolve(profile_text("wide-hidden", "limits: {sides: 7}\n"));
    OA_CHECK(wide_hidden.resolution && wide_plain.resolution);
    if (wide_hidden.resolution && wide_plain.resolution) {
        const auto& hidden = wide_hidden.resolution->profile.identity.skirmish_hidden_sides;
        OA_CHECK(hidden.count == 2 && hidden.items[0] == 5 && hidden.items[1] == 6);
        OA_CHECK(
            wide_hidden.resolution->profile.sim_hash == wide_plain.resolution->profile.sim_hash
        );
        OA_CHECK(
            wide_hidden.resolution->profile.full_hash != wide_plain.resolution->profile.full_hash
        );
    }
    OA_CHECK(refused_with(
        profile_text("hidden-side-ceiling", "identity:\n  skirmish-hidden-sides: [32]\n"),
        "is outside [0, 31]"
    ));
    OA_CHECK(refused_with(
        profile_text("hidden-every-side", "identity:\n  skirmish-hidden-sides: [0, 1, 2, 3, 4]\n"),
        "hides every one of the 5 sides"
    ));
    OA_CHECK(refused_with(
        profile_text("hidden-side-twice", "identity:\n  skirmish-hidden-sides: [2, 2]\n"),
        "repeated items"
    ));
    // Frames 16 and 63 are view scope: the sim hash stays, the full hash moves.
    const ResolveResult frame_16 =
        resolve(profile_text("minimal", "identity:\n  watcher-side-frame: 16\n"));
    const ResolveResult frame_63 =
        resolve(profile_text("minimal", "identity:\n  watcher-side-frame: 63\n"));
    OA_CHECK(frame_16.resolution && frame_63.resolution);
    if (frame_16.resolution && frame_63.resolution && left_out.resolution) {
        const auto& base = left_out.resolution->profile;
        OA_CHECK(frame_16.resolution->profile.identity.watcher_side_frame == 16);
        OA_CHECK(frame_63.resolution->profile.identity.watcher_side_frame == 63);
        OA_CHECK(frame_16.resolution->profile.sim_hash == base.sim_hash);
        OA_CHECK(frame_63.resolution->profile.sim_hash == base.sim_hash);
        OA_CHECK(frame_16.resolution->profile.full_hash != base.full_hash);
        OA_CHECK(frame_63.resolution->profile.full_hash != base.full_hash);
    }
    OA_CHECK(refused_with(
        profile_text("watcher-frame-past", "identity:\n  watcher-side-frame: 64\n"),
        "is outside [0, 63]"
    ));
    // icon-categories is view scope: 128 is the bound, 129 is refused, and a
    // count of 69 moves the full hash only.
    const ResolveResult icon_128 =
        resolve(profile_text("icon-cats", "hacks:\n  ui.megamap: {icon-categories: 128}\n"));
    OA_CHECK(icon_128.resolution.has_value());
    if (icon_128.resolution)
        OA_CHECK(icon_128.resolution->profile.ui.megamap.icon_categories == 128);
    OA_CHECK(refused_with(
        profile_text("icon-cats-past", "hacks:\n  ui.megamap: {icon-categories: 129}\n"),
        "is outside [0, 128]"
    ));
    const ResolveResult icon_69 =
        resolve(profile_text("icon-cats", "hacks:\n  ui.megamap: {icon-categories: 69}\n"));
    const ResolveResult icon_9 =
        resolve(profile_text("icon-cats", "hacks:\n  ui.megamap: {icon-categories: 9}\n"));
    OA_CHECK(icon_69.resolution && icon_9.resolution);
    if (icon_69.resolution && icon_9.resolution) {
        OA_CHECK(icon_69.resolution->profile.sim_hash == icon_9.resolution->profile.sim_hash);
        OA_CHECK(icon_69.resolution->profile.full_hash != icon_9.resolution->profile.full_hash);
    }
    OA_CHECK(refused_with(
        profile_text("archives-slash", "layout:\n  installation-archives: [\"dir/addon.ccx\"]\n"),
        "does not match"
    ));
    OA_CHECK(refused_with(
        profile_text("archives-dot", "layout:\n  installation-archives: [\".\"]\n"),
        "does not match"
    ));
    OA_CHECK(refused_with(
        profile_text("archives-empty", "layout:\n  installation-archives: [\"\"]\n"),
        "does not match"
    ));
    OA_CHECK(refused_with(
        profile_text(
            "archives-repeat", "layout:\n  installation-archives: [addon.ccx, addon.ccx]\n"
        ),
        "repeated items"
    ));
    OA_CHECK(refused_with(
        profile_text("archives-case", "layout:\n  installation-archives: [addon.ccx, Addon.ccx]\n"),
        "names that differ only in case name one archive"
    ));

    // The index-map form mounts at the indices given; false leaves one empty.
    const ResolveResult indexed = resolve(profile_text(
        "indexed", "script-extensions:\n  fidelity: safe\n  get: {33: unit.my-id, 40: false}\n"
    ));
    OA_CHECK(indexed.resolution.has_value());
    if (indexed.resolution) {
        OA_CHECK(
            text_of(at(*indexed.resolution, {"script-extensions", "get"})) ==
            "{\"33\":\"unit.my-id\"}"
        );
        OA_CHECK(
            indexed.resolution->profile.rules.script_get.find(33) == ScriptExtension::unit_my_id
        );
        OA_CHECK(
            indexed.resolution->profile.rules.script_fidelity ==
            oa::data::match_rules::ScriptFidelity::safe
        );
    }
    // A string the simulation reads, kept in place.
    const ResolveResult named =
        resolve(profile_text("named", "hacks:\n  setup.ai-player-name-format: \"AI:%s %d\"\n"));
    OA_CHECK(
        named.resolution &&
        named.resolution->profile.rules.setup.ai_player_name_format.format.view() == "AI:%s %d"
    );
}

/// A profile names one side a name, two or more and no more than limits.sides;
/// three names give three.
void test_side_names() {
    const ResolveResult result =
        resolve(profile_text("sides", "identity:\n  side-names: [North, South, East]\n"));
    OA_CHECK(result.errors.empty());
    if (!result.resolution)
        return;
    const auto& names = result.resolution->profile.identity.side_names;
    OA_CHECK(names.size() == 3 && names[0] == "North" && names[2] == "East");
    OA_CHECK(
        text_of(at(*result.resolution, {"identity", "side-names"})) ==
        "[\"North\",\"South\",\"East\"]"
    );
    OA_CHECK(refused_with(
        profile_text("six-names", "identity:\n  side-names: [A, B, C, D, E, F]\n"),
        "6 names, more than the 5 sides"
    ));
    const ResolveResult six = resolve(profile_text(
        "six-sides", "limits: {sides: 7}\nidentity:\n  side-names: [A, B, C, D, E, F]\n"
    ));
    OA_CHECK(six.resolution && six.resolution->profile.identity.side_names.size() == 6);
    std::string many = "identity:\n  side-names: [";
    for (int name = 0; name < 33; ++name) {
        if (name != 0)
            many += ", ";
        many += "S" + std::to_string(name);
    }
    many += "]\n";
    OA_CHECK(refused_with(profile_text("too-many-names", many), "2-32 items"));
}

void test_comments_and_true() {
    const std::string text = "# a comment line\n" + profile_text("c") +
                             "hacks:\n  units.id-reuse-delay: true   # trailing comment\n";
    const ResolveResult result = resolve(text);
    OA_CHECK(
        result.resolution && text_of(at(*result.resolution, {"hacks", "units.id-reuse-delay"})) ==
                                 "{\"round-robin\":false,\"ticks\":150}"
    );
}

void test_unimplemented() {
    const std::string hack{unimplemented_hack()};
    if (hack.empty())
        return;
    const std::string text = profile_text("dev", "hacks:\n  " + hack + ": true\n");
    const auto bytes =
        std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(text.data()), text.size()};
    const ResolveResult refused = resolve_profile(bytes, "dev.oamod");
    OA_CHECK(!refused.resolution.has_value() && refused.errors.size() == 1);
    OA_CHECK(
        !refused.errors.empty() &&
        format_diagnostic(refused.errors[0]) ==
            "dev.oamod:9:3: hacks." + hack + ": this engine does not implement the hack yet"
    );
    ResolveOptions options{};
    options.accept_unimplemented_hacks = true;
    const ResolveResult accepted = resolve_profile(bytes, "dev.oamod", options);
    OA_CHECK(accepted.resolution.has_value() && accepted.warnings.size() == 1);
    // A hack written false is off, implemented or not.
    const std::string off = profile_text("off", "hacks:\n  " + hack + ": false\n");
    OA_CHECK(resolve_profile(
                 std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(off.data()), off.size()},
                 "off.oamod"
    )
                 .resolution.has_value());
}

void test_baseline_profile() {
    // Every limit and hack that can play as 3.1c while on, at its baseline
    // preset: each value resolves from the preset, the limits are 3.1c's and
    // the hacks are on.
    const std::string text = baseline_profile_text();
    const auto bytes =
        std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(text.data()), text.size()};
    ResolveOptions options{};
    options.accept_unimplemented_hacks = true;
    const ResolveResult result = resolve_profile(bytes, "baseline.oamod", options);
    for (const Diagnostic& error : result.errors)
        std::cerr << format_diagnostic(error) << '\n';
    OA_CHECK(result.resolution.has_value());
    if (!result.resolution)
        return;
    const ModProfile& profile = result.resolution->profile;
    OA_CHECK(profile.id == "baseline-rules");
    OA_CHECK(profile.limits == oa::data::limits::Limits{});
    OA_CHECK(profile.rules.repair.rate.enabled);
    OA_CHECK(profile.rules.repair.rate.mode == oa::data::match_rules::RepairRateMode::clamp_max_1);
    OA_CHECK(profile.rules.units.id_reuse_delay.enabled);
    OA_CHECK(profile.rules.units.id_reuse_delay.ticks == 0);
    size_t from_preset = 0;
    for (const Provenance& value : result.resolution->provenance) {
        if (!value.path.starts_with("hacks.") && !value.path.starts_with("limits."))
            continue;
        const bool baseline =
            value.source == "baseline" || value.source.starts_with("preset baseline ");
        if (!baseline)
            std::cerr << value.path << " resolves from " << value.source << '\n';
        OA_CHECK(baseline);
        from_preset += value.source.starts_with("preset baseline ") ? 1 : 0;
    }
    OA_CHECK(from_preset > 0);
}

void test_refusals() {
    struct Case {
        std::string_view body;
        std::string_view needle;
    };

    const Case cases[] = {
        {"hacks: {nope.nope: true}", "unknown hack"},
        {"hacks: {units.id-reuse-delay: {tick: 5}}", "unknown parameter"},
        {"hacks: {units.id-reuse-delay: {ticks: -1}}", "outside"},
        {"hacks: {units.id-reuse-delay: {ticks: 1.5}}", "integer"},
        {"hacks: {repair.rate: {mode: fast}}", "not one of"},
        {"hacks: {repair.rate: {preset: unknown-preset}}", "unknown preset"},
        {"hacks: {ai.squad5-factory-tick: 3}", "expected true, false"},
        {"hacks: {orders.weapons-free-while-busy: {states: [repair, repair]}}", "repeated"},
        {"hacks: {veterancy.model: {default-thresholds: [5, 5]}}", "ascend"},
        {"hacks: {ai.income-multipliers: {production: [1, 2]}}", "3 items"},
        {"limits: {units-per-player: {default: 100, min: 200}}", "break"},
        {"limits: {unit-types: {bitset-bits: 1000}}", "multiple of"},
        {"script-extensions: {get: {32: unit.min-id, '32': unit.max-id}}", "twice"},
        {"script-extensions: {get: {5: unit.min-id}}", "3.1c range"},
        {"script-extensions: {get: {40: unit.min-id, 41: unit.min-id}}", "mounted at"},
        {"script-extensions: {set: {40: unit.min-id}}", "get extension"},
        {"script-extensions: {get: [unit.nothing]}", "unknown script extension"},
        {"script-extensions: {fidelity: loose}", "exact or safe"},
        {"script-extensions: {get: {'x': unit.min-id}}", "not a decimal integer"},
        {"data-keys: {unit: {Foo: weapons.not-to-air}}", "not a unit"},
        {"data-keys: {unit: {VeterancyThresholds: veterancy.thresholds}}", "which is off"},
        {"data-keys: {feature: {}}", "unit or weapon"},
        {"settings: {limits.build-list-entries.copy: {ini: A/B}}", "fixed"},
        {"settings: {limits.effects.queue: {ini: NoSection}}", "Section/Key"},
        {"settings: {limits.effects.queue: {file: x}}", "expected {ini"},
        {"settings: {limits.effects.nothing: {ini: A/B}}", "unknown parameter"},
        {"settings: {registry-seeds: {UnitLimit: true}}", "integers or strings"},
        {"identity: {network-version: [3, 1, 0]}", "2 items"},
        {"identity: {side-names: [Arm]}", "items"},
        {"identity: {side-names: [A, B, C, D, E, F]}", "6 names, more than the 5 sides"},
        {"identity: {display-version: 3.1}", "expected a string"},
        {"layout: {directories: {maps: maps}}", "unknown key"},
        {"layout: {archive-patterns: {ufo: SWX}}", "does not match"},
        {"layout: {directories: {units: \"..\"}}", "does not match"},
        {"layout: {directories: {units: \"units/x\"}}", "does not match"},
        {"media: {movies: {intro: \"../x.zrb\"}}", "does not match"},
        {"media: {movies: {logo: \"C:x.zrb\"}}", "does not match"},
        {"media: {movies: {credits: \"a\\\\b.zrb\"}}", "does not match"},
        {"layout: [a]", "layout must be an object"},
        {"colour: red", "unknown top-level"},
        {"extends: [base]", "unknown top-level"},
        {"detect: {all: [{file: a.gp3}]}", "unknown top-level"},
        {"notes: text", "unknown top-level"},
        {"5: five", "unknown top-level"},
        {"limits: {weapon-types: 255}", "outside"},
        {"limits: {weapon-types: 65537}", "outside"},
        {"limits: {sides: 4}", "outside"},
        {"limits: {sides: 33}", "outside"},
        {"limits: {map-side: 1279}", "outside"},
        {"limits: {map-side: 2041}", "outside"},
        {"limits: {weapon-types: 1.5}", "integer"},
    };
    for (const Case& refusal : cases) {
        const bool refused =
            refused_with(profile_text("bad", std::string{refusal.body} + "\n"), refusal.needle);
        if (!refused)
            std::fprintf(
                stderr, "  case: %.*s\n", static_cast<int>(refusal.body.size()), refusal.body.data()
            );
        OA_CHECK(refused);
    }
    // The head.
    std::string unquoted = profile_text("vers");
    unquoted.replace(unquoted.find("\"1\""), 3, "1");
    OA_CHECK(refused_with(unquoted, "version must be a string"));
    std::string grammar = profile_text("grammar");
    grammar.replace(0, 8, "oamod: 2");
    OA_CHECK(refused_with(grammar, "oamod must be 1"));
    OA_CHECK(refused_with(profile_text("Not_Kebab"), "id must be kebab-case"));
    std::string base = profile_text("base");
    base.replace(base.find("ta-3.1c"), 7, "ta-3.0");
    OA_CHECK(refused_with(base, "does not match base"));
    // The reader's refusals name the rule and position.
    const ResolveResult anchored = resolve("oamod: 1\nid: &a x\n");
    OA_CHECK(
        !anchored.errors.empty() &&
        format_diagnostic(anchored.errors[0]) == "test.oamod:2:5: anchors (&) are not allowed"
    );
    // A validation error names the offending path and where it is written.
    const ResolveResult bounded =
        resolve(profile_text("pos", "hacks:\n  units.id-reuse-delay:\n    ticks: 40000\n"));
    OA_CHECK(
        !bounded.errors.empty() &&
        format_diagnostic(bounded.errors[0]) ==
            "test.oamod:10:12: hacks.units.id-reuse-delay.ticks: 40000 is outside [0, 30000]"
    );
    const ResolveResult listed =
        resolve(profile_text("pos", "hacks:\n  veterancy.model: {default-thresholds: [5, x]}\n"));
    OA_CHECK(
        !listed.errors.empty() &&
        format_diagnostic(listed.errors[0])
                .find("hacks.veterancy.model.default-thresholds[1]: expected an integer") !=
            std::string::npos
    );
}

/// Replaces a profile's author and packaging lines.
///
/// @param id the profile's id
/// @param author the author line, empty to leave it out
/// @param packaging the packaging line, empty to leave it out
/// @return the profile's text
std::string with_meta(std::string_view id, std::string_view author, std::string_view packaging) {
    std::string text = profile_text(id);
    const size_t author_line = text.find("author:");
    text.erase(author_line);
    text += author.empty() ? "" : std::string{author} + "\n";
    text += packaging.empty() ? "" : std::string{packaging} + "\n";
    return text;
}

void test_author_and_packaging() {
    // Both blocks are carried as written and fill the profile's records.
    const ResolveResult full = resolve(with_meta(
        "meta",
        "author: {name: A. Modder, email: a.modder@example.com}",
        "packaging: {revision: 3, date: \"2024-02-29\", packager: P. Packer}"
    ));
    OA_CHECK(full.resolution.has_value());
    if (full.resolution) {
        const ModProfile& profile = full.resolution->profile;
        OA_CHECK(profile.author.name == "A. Modder");
        OA_CHECK(profile.author.email == "a.modder@example.com");
        OA_CHECK(profile.packaging.revision == 3);
        OA_CHECK(profile.packaging.date == "2024-02-29");
        OA_CHECK(profile.packaging.packager == "P. Packer");
        OA_CHECK(text_of(at(*full.resolution, {"author", "email"})) == "\"a.modder@example.com\"");
        OA_CHECK(text_of(at(*full.resolution, {"packaging", "revision"})) == "3");
    }
    // The e-mail address may be left out; a plain date reads as text.
    const ResolveResult plain = resolve(profile_text("plain"));
    OA_CHECK(plain.resolution.has_value());
    if (plain.resolution && full.resolution) {
        OA_CHECK(plain.resolution->profile.author.name == "unknown");
        OA_CHECK(plain.resolution->profile.author.email.empty());
        OA_CHECK(plain.resolution->profile.packaging.date == "2026-10-04");
        // They are not rules: the sim hash ignores them and the full hash does not.
        OA_CHECK(plain.resolution->profile.sim_hash == full.resolution->profile.sim_hash);
        OA_CHECK(plain.resolution->profile.full_hash != full.resolution->profile.full_hash);
    }

    struct Case {
        std::string_view author;
        std::string_view packaging;
        std::string_view needle;
    };

    constexpr std::string_view author_ok = "author: {name: unknown}";
    constexpr std::string_view packaging_ok =
        "packaging: {revision: 1, date: 2026-10-04, packager: p}";
    const Case cases[] = {
        {"", packaging_ok, "author must be an object"},
        {"author: Somebody", packaging_ok, "author must be an object"},
        {"author: {email: a@example.com}", packaging_ok, "author.name must be a string"},
        {"author: {name: \"\"}", packaging_ok, "author.name must be a string of 1 to 128"},
        {"author: {name: 5}", packaging_ok, "author.name must be a string"},
        {"author: {name: a, mail: a@example.com}", packaging_ok, "unknown author key 'mail'"},
        {"author: {name: a, email: nobody}", packaging_ok, "author.email must be an e-mail"},
        {"author: {name: a, email: a@b}", packaging_ok, "author.email must be an e-mail"},
        {"author: {name: a, email: \"a b@example.com\"}", packaging_ok, "author.email must be"},
        {"author: {name: a, email: a@@example.com}", packaging_ok, "author.email must be"},
        {author_ok, "", "packaging must be an object"},
        {author_ok, "packaging: {date: 2026-10-04, packager: p}", "packaging.revision must be"},
        {author_ok, "packaging: {revision: 0, date: 2026-10-04, packager: p}", "from 1 to 65535"},
        {author_ok, "packaging: {revision: 1.5, date: 2026-10-04, packager: p}", "revision must"},
        {author_ok, "packaging: {revision: \"1\", date: 2026-10-04, packager: p}", "revision must"},
        {author_ok, "packaging: {revision: 1, packager: p}", "packaging.date must be an ISO 8601"},
        {author_ok, "packaging: {revision: 1, date: 2026-02-29, packager: p}", "packaging.date"},
        {author_ok, "packaging: {revision: 1, date: 2026-13-01, packager: p}", "packaging.date"},
        {author_ok, "packaging: {revision: 1, date: 2026-1-04, packager: p}", "packaging.date"},
        {author_ok, "packaging: {revision: 1, date: 20261004, packager: p}", "packaging.date"},
        {author_ok, "packaging: {revision: 1, date: 2026-10-04}", "packaging.packager must be"},
        {author_ok,
         "packaging: {revision: 1, date: 2026-10-04, packager: p, notes: x}",
         "unknown packaging key 'notes' (have [revision, date, packager])"},
    };
    for (const Case& refusal : cases) {
        const bool refused =
            refused_with(with_meta("bad", refusal.author, refusal.packaging), refusal.needle);
        if (!refused)
            std::fprintf(
                stderr,
                "  case: %.*s / %.*s\n",
                static_cast<int>(refusal.author.size()),
                refusal.author.data(),
                static_cast<int>(refusal.packaging.size()),
                refusal.packaging.data()
            );
        OA_CHECK(refused);
    }
    // A leap day of a leap year is a date; 1900 was not a leap year, 2000 was.
    OA_CHECK(
        resolve(
            with_meta("leap", author_ok, "packaging: {revision: 1, date: 2000-02-29, packager: p}")
        )
            .resolution.has_value()
    );
    OA_CHECK(refused_with(
        with_meta("century", author_ok, "packaging: {revision: 1, date: 1900-02-29, packager: p}"),
        "packaging.date"
    ));
}

void test_description() {
    // A description is kept as written, in the records and the effective
    // profile; it changes the full hash and never the sim hash.
    const ResolveResult with =
        resolve(profile_text("described", "description: A made-up mod for the tests.\n"));
    const ResolveResult without = resolve(profile_text("described"));
    OA_CHECK(with.resolution.has_value() && without.resolution.has_value());
    if (!with.resolution || !without.resolution)
        return;
    OA_CHECK(with.resolution->profile.description == "A made-up mod for the tests.");
    OA_CHECK(text_of(at(*with.resolution, {"description"})) == "\"A made-up mod for the tests.\"");
    OA_CHECK(without.resolution->profile.description.empty());
    OA_CHECK(text_of(at(*without.resolution, {"description"})) == "absent");
    OA_CHECK(with.resolution->profile.sim_hash == without.resolution->profile.sim_hash);
    OA_CHECK(with.resolution->profile.full_hash != without.resolution->profile.full_hash);

    // The limit counts characters, not bytes: 120 two-byte characters fit, 121 do not.
    std::string longest;
    for (size_t index = 0; index < max_description_characters; ++index)
        longest += "\xC3\xA9";
    const ResolveResult fits = resolve(profile_text("described", "description: " + longest + "\n"));
    OA_CHECK(fits.resolution.has_value() && fits.resolution->profile.description == longest);
    OA_CHECK(refused_with(
        profile_text("described", "description: " + longest + "x\n"),
        "description: description must be at most 120 characters (it has 121)"
    ));
    OA_CHECK(resolve(profile_text("described", "description: \"\"\n")).resolution.has_value());

    // One line of plain text: no line break, tab, other control character
    // or line separator, however it is escaped.
    for (const std::string_view escaped :
         {"one\\ntwo",
          "one\\rtwo",
          "one\\ttwo",
          "bell\\a",
          "next\\x85line",
          "line\\u2028separator",
          "para\\u2029graph",
          "delete\\x7f"})
        OA_CHECK(refused_with(
            profile_text("described", "description: \"" + std::string{escaped} + "\"\n"),
            "description: description must be one line, without line breaks or control "
            "characters"
        ));

    // Not a string.
    for (const std::string_view value : {"12", "true", "~", "[a, b]", "{a: b}"})
        OA_CHECK(refused_with(
            profile_text("described", "description: " + std::string{value} + "\n"),
            "description: description must be a string"
        ));
}

/// The hashes the reference resolver gives each reference profile: sim, then full.
constexpr std::pair<std::string_view, std::string_view> reference_hashes[] = {
    {"f7a558e891e845b270f26fc5faf59cf39b5911733d5f3e51778ffc435749449f",
     "d941f67a3b4ac21752fbba47dce35d4f6cd989f36a6dd6311ebf723a5c7e533e"},
    {"237a8fa4ba09d0951d7bfcd1b2a5aafb84bba9861758024eeab443b5ba6296d7",
     "7fbd7aba1e6ce27a9818f42762b5f917e24029bdef263c1aebebdd5f241a88a4"},
    {"7bd577f653cf4ca28223b9e9631346374446278b9bca92d4d06c87d494c2ec02",
     "f9a43dfae42cfab8ecbf405145b895d02f86c44ee80766dae90db10c897e9d33"},
    {"43f81e8688ecf1cf02a4fb33b149626ca332e50f3fe2501ba2e1cc6afad883c8",
     "b99f8aa74b18026f24d644abd959a0f3a9b00a0035d097644723b581a0134e02"},
};

/// Resolves every reference profile and checks it against its pinned hashes.
///
/// @return the program's exit status: 77 when no reference folder is named
int test_references() {
    const auto named = oa::platform::environment_value("OA_MOD_PROFILES_DIR");
    const std::string folder = named.value_or("");
    if (folder.empty() || !fs::is_directory(folder)) {
        std::printf("data-mod-profile-references: skipped; OA_MOD_PROFILES_DIR names no folder\n");
        return 77;
    }
    std::set<std::pair<std::string, std::string>> found;
    size_t profiles = 0;
    for (const auto& directory : fs::directory_iterator{folder}) {
        if (!directory.is_directory())
            continue;
        for (const auto& file : fs::directory_iterator{directory.path()}) {
            std::string name = file.path().filename().string();
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            if (name != "oamod.yaml")
                continue;
            std::ifstream in{file.path(), std::ios::binary};
            const std::string text{std::istreambuf_iterator<char>{in}, {}};
            const ResolveResult result = resolve(text);
            ++profiles;
            for (const Diagnostic& diagnostic : result.errors)
                std::fprintf(
                    stderr,
                    "%s: %s\n",
                    file.path().string().c_str(),
                    format_diagnostic(diagnostic).c_str()
                );
            OA_CHECK(result.resolution.has_value());
            if (!result.resolution)
                continue;
            const auto pair = std::pair{
                digest_text(result.resolution->profile.sim_hash),
                digest_text(result.resolution->profile.full_hash)
            };
            std::printf(
                "%s\n  sha256-sim  %s\n  sha256-full %s\n",
                file.path().string().c_str(),
                pair.first.c_str(),
                pair.second.c_str()
            );
            found.insert(pair);
            // The profile with the most rules: values a reader of the profile can check by eye.
            if (pair.first == reference_hashes[0].first) {
                const Resolution& r = *result.resolution;
                OA_CHECK(
                    text_of(at(r, {"hacks", "veterancy.model", "damage-dealt-cap"})) == "\"none\""
                );
                OA_CHECK(!r.profile.rules.veterancy.model.damage_dealt_cap.has_value());
                OA_CHECK(
                    text_of(at(r, {"hacks", "orders.weapons-free-while-busy", "states"})) ==
                    "[\"nanolathe\"]"
                );
                OA_CHECK(r.profile.limits.units_per_player.limits_screen_fallback == 1000);
                OA_CHECK(
                    text_of(at(r, {"script-extensions", "get", "32"})) == "\"unit.kills-x100\""
                );
                OA_CHECK(
                    source_of(r, "hacks.veterancy.model.default-thresholds")
                        .find("per-unit key VeterancyThresholds") != std::string::npos
                );
            }
        }
    }
    OA_CHECK(profiles == std::size(reference_hashes));
    for (const auto& [sim, full] : reference_hashes)
        OA_CHECK(found.contains({std::string{sim}, std::string{full}}));
    return oa::test::check_exit_status();
}

} // namespace

/// Makes a list of numbers.
///
/// @param numbers the numbers' texts, as a profile writes them
/// @return the list
Value number_list(std::initializer_list<std::string_view> numbers) {
    Value list = make_list();
    for (const std::string_view text : numbers) {
        oa::formats::oamod::Number number{};
        OA_CHECK(
            oa::formats::oamod::parse_number(text, number) == oa::formats::oamod::NumberStatus::ok
        );
        list.items.push_back(make_number(number));
    }
    return list;
}

/// Counts the warnings that say an override was left out, with a text.
///
/// @param result the result
/// @param needle text the warning must contain
/// @return how many do
size_t left_out_with(const ResolveResult& result, std::string_view needle) {
    size_t count = 0;
    for (const Diagnostic& warning : result.warnings) {
        const std::string line = format_diagnostic(warning);
        if (line.find("the override is left out") != std::string::npos &&
            line.find(needle) != std::string::npos)
            ++count;
    }
    return count;
}

void test_overrides() {
    // A profile with two hacks on, and every way an override changes one.
    const std::string text =
        profile_text("overridden", "hacks:\n  units.id-reuse-delay: 90\n  repair.rate: true\n");
    const ResolveResult plain = resolve(text);
    OA_CHECK(plain.resolution.has_value());
    if (!plain.resolution)
        return;
    ResolveOptions options{};
    // On over the profile's own values: the parameter it names, the rest kept.
    options.overrides.push_back(
        HackOverride{"units.id-reuse-delay", true, {{"ticks", make_integer(120)}}}
    );
    // Off, as false in the profile.
    options.overrides.push_back(HackOverride{"repair.rate", false, {}});
    // On where the profile has it off: its defaults, the parameter it names.
    options.overrides.push_back(
        HackOverride{"ai.attack-wave-size", true, {{"units", make_integer(40)}}}
    );
    const ResolveResult laid = resolve(text, options);
    OA_CHECK(laid.errors.empty() && laid.warnings.empty());
    if (!laid.resolution)
        return;
    const Resolution& r = *laid.resolution;
    OA_CHECK(text_of(at(r, {"hacks", "units.id-reuse-delay", "ticks"})) == "120");
    OA_CHECK(at(r, {"hacks", "repair.rate"}) == nullptr);
    OA_CHECK(text_of(at(r, {"hacks", "ai.attack-wave-size", "units"})) == "40");
    OA_CHECK(source_of(r, "hacks.units.id-reuse-delay.ticks") == "override");
    OA_CHECK(source_of(r, "hacks.ai.attack-wave-size.units") == "override");
    OA_CHECK(r.profile.rules.units.id_reuse_delay.enabled);
    OA_CHECK(r.profile.rules.units.id_reuse_delay.ticks == 120);
    OA_CHECK(!r.profile.rules.repair.rate.enabled);
    OA_CHECK(r.profile.rules.ai.attack_wave_size.enabled);
    OA_CHECK(r.profile.rules.ai.attack_wave_size.units == 40);
    OA_CHECK(r.profile.sim_hash != plain.resolution->profile.sim_hash);
    OA_CHECK(r.profile.full_hash != plain.resolution->profile.full_hash);
    // The same values written in the profile give the same hashes.
    const ResolveResult written = resolve(profile_text(
        "overridden", "hacks:\n  units.id-reuse-delay: 120\n  ai.attack-wave-size: 40\n"
    ));
    OA_CHECK(written.resolution.has_value());
    if (written.resolution) {
        OA_CHECK(written.resolution->profile.sim_hash == r.profile.sim_hash);
        OA_CHECK(written.resolution->profile.full_hash == r.profile.full_hash);
        OA_CHECK(written.resolution->canonical == r.canonical);
    }

    // A display (view-scope) hack changes the full hash and keeps the sim hash.
    ResolveOptions view{};
    view.overrides.push_back(HackOverride{"ui.whiteboard", true, {}});
    const ResolveResult shown = resolve(text, view);
    OA_CHECK(shown.resolution.has_value());
    if (shown.resolution) {
        OA_CHECK(shown.resolution->profile.ui.whiteboard.enabled);
        OA_CHECK(shown.resolution->profile.sim_hash == plain.resolution->profile.sim_hash);
        OA_CHECK(shown.resolution->profile.full_hash != plain.resolution->profile.full_hash);
    }

    // Each override that does not fit is left out whole, with a warning,
    // and the others apply.
    ResolveOptions bad{};
    bad.overrides = {
        HackOverride{"units.no-such-hack", true, {}},
        HackOverride{"units.id-reuse-delay", true, {{"ticks", make_integer(-1)}}},
        HackOverride{"units.id-reuse-delay", true, {{"nothing", make_integer(1)}}},
        HackOverride{
            "console.game-speed-range", true, {{"min", make_integer(15)}, {"max", make_integer(5)}}
        },
        HackOverride{"ai.attack-wave-size", true, {{"units", make_string("many")}}},
        HackOverride{"ai.patrol-group-size", true, {{"units", make_integer(9)}}},
    };
    const ResolveResult refused = resolve(text, bad);
    OA_CHECK(refused.errors.empty() && refused.resolution.has_value());
    OA_CHECK(left_out_with(refused, "hacks.units.no-such-hack: unknown hack") == 1);
    OA_CHECK(left_out_with(refused, "is outside [0, 30000]") == 1);
    OA_CHECK(left_out_with(refused, "hacks.units.id-reuse-delay.nothing: unknown parameter") == 1);
    OA_CHECK(left_out_with(refused, "break min <= max") == 1);
    OA_CHECK(left_out_with(refused, "expected an integer") == 1);
    OA_CHECK(refused.warnings.size() == 5);
    if (refused.resolution) {
        const ModProfile& profile = refused.resolution->profile;
        OA_CHECK(profile.rules.units.id_reuse_delay.ticks == 90);
        OA_CHECK(!profile.rules.ai.attack_wave_size.enabled);
        OA_CHECK(!profile.rules.console.game_speed_range.enabled);
        OA_CHECK(profile.rules.ai.patrol_group_size.enabled);
        OA_CHECK(profile.rules.ai.patrol_group_size.units == 9);
    }

    // A hack a data key the profile maps needs stays on.
    const std::string keyed = profile_text(
        "keyed",
        "data-keys:\n  unit:\n    Thresholds: veterancy.thresholds\n"
        "hacks:\n  veterancy.model: true\n"
    );
    ResolveOptions off{};
    off.overrides.push_back(HackOverride{"veterancy.model", false, {}});
    const ResolveResult kept = resolve(keyed, off);
    OA_CHECK(kept.errors.empty() && kept.resolution.has_value());
    OA_CHECK(left_out_with(kept, "data-keys.unit.Thresholds needs the hack on") == 1);
    if (kept.resolution)
        OA_CHECK(at(*kept.resolution, {"hacks", "veterancy.model"}) != nullptr);

    // A hack this engine does not implement is turned on only while such
    // hacks are accepted.
    if (const std::string_view hack = unimplemented_hack(); !hack.empty()) {
        ResolveOptions strict{};
        strict.overrides.push_back(HackOverride{std::string{hack}, true, {}});
        const ResolveResult result = resolve_profile(
            std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(text.data()), text.size()},
            "test.oamod",
            strict
        );
        OA_CHECK(left_out_with(result, "does not implement") == 1);
    }

    // The plain 3.1c baseline: 3.1c's records and the sim hash of a profile
    // that changes nothing; an override turns a hack on over it.
    const std::string base = base_game_profile_text();
    const ResolveResult baseline = resolve(base);
    OA_CHECK(baseline.resolution.has_value() && baseline.warnings.empty());
    if (baseline.resolution) {
        OA_CHECK(baseline.resolution->profile.id == "base-game");
        OA_CHECK(baseline.resolution->profile.rules == oa::data::match_rules::MatchRules{});
        OA_CHECK(
            digest_text(baseline.resolution->profile.sim_hash) ==
            "1502111e3b1f69bd93be99405e3c61e0c6337698a7c8502f9f6320e80600094d"
        );
    }
    ResolveOptions over_base{};
    over_base.overrides.push_back(
        HackOverride{
            "ai.income-multipliers", true, {{"production", number_list({"1", "2", "3.5"})}}
        }
    );
    const ResolveResult on_base = resolve(base, over_base);
    OA_CHECK(on_base.resolution.has_value() && on_base.warnings.empty());
    if (on_base.resolution) {
        OA_CHECK(
            text_of(at(*on_base.resolution, {"hacks", "ai.income-multipliers", "production"})) ==
            "[1,2,3.5]"
        );
        OA_CHECK(
            text_of(at(*on_base.resolution, {"hacks", "ai.income-multipliers", "reclaim"})) ==
            "[0.5,1,4]"
        );
    }
}

void test_override_text_and_states() {
    // The text the settings keep: one object, its members sorted, read back.
    const std::vector<HackOverride> overrides{
        HackOverride{"ui.whiteboard", true, {}},
        HackOverride{"repair.rate", false, {}},
        HackOverride{
            "ai.income-multipliers", true, {{"production", number_list({"0.5", "1", "2"})}}
        },
    };
    const std::string text = overrides_text(overrides);
    OA_CHECK(
        text == "{\"ai.income-multipliers\":{\"production\":[0.5,1,2]},\"repair.rate\":false,"
                "\"ui.whiteboard\":true}"
    );
    const std::vector<HackOverride> read = read_overrides(text);
    OA_CHECK(read.size() == overrides.size());
    for (const HackOverride& override : overrides) {
        const HackOverride* found = find_override(read, override.hack);
        OA_CHECK(found != nullptr && *found == override);
    }
    OA_CHECK(overrides_text({}) == "{}");
    OA_CHECK(read_overrides("{}").empty());
    OA_CHECK(read_overrides("not a mapping").empty());
    OA_CHECK(read_overrides("[1, 2]").empty());
    OA_CHECK(read_overrides("{\"a\": true, \"a\": false}").empty());
    const std::vector<HackOverride> partly = read_overrides("{\"a\": 3, \"b\": true}");
    OA_CHECK(partly.size() == 1 && partly[0].hack == "b" && partly[0].on);

    // Every hack of the registry but the retired ones, in its order; 3.1c's
    // states are all off at their baselines.
    const auto hacks = standard_hacks();
    size_t registry_hacks = 0;
    for (const registry::Entry& entry : registry::table().entries)
        if (entry.kind == registry::EntryKind::hack && !entry.retired)
            ++registry_hacks;
    OA_CHECK(hacks.size() == registry_hacks);
    for (size_t index = 0; index < hacks.size(); ++index) {
        OA_CHECK(hacks[index]->kind == registry::EntryKind::hack);
        OA_CHECK(standard_hack_index(hacks[index]->id) == index);
        OA_CHECK(hacks[index]->id.starts_with(std::string{hacks[index]->area} + "."));
    }
    OA_CHECK(!standard_hack_index("units.no-such-hack").has_value());
    const std::vector<HackState> base = base_hack_states();
    OA_CHECK(base.size() == hacks.size());
    for (size_t index = 0; index < base.size(); ++index) {
        OA_CHECK(!base[index].on);
        const auto parameters = registry::parameters_of(*hacks[index]);
        OA_CHECK(base[index].values.size() == parameters.size());
        for (size_t at = 0; at < parameters.size() && at < base[index].values.size(); ++at)
            OA_CHECK(values_equal(
                base[index].values[at], registry::literal_value(parameters[at].value.baseline)
            ));
    }

    // A profile's states, and an override laid over one as the resolver lays it.
    const ResolveResult result =
        resolve(profile_text("states", "hacks:\n  units.id-reuse-delay: 90\n"));
    OA_CHECK(result.resolution.has_value());
    if (!result.resolution)
        return;
    const std::vector<HackState> states = hack_states(result.resolution->effective);
    const auto delay = standard_hack_index("units.id-reuse-delay");
    const auto wave = standard_hack_index("ai.attack-wave-size");
    OA_CHECK(delay.has_value() && wave.has_value());
    if (!delay || !wave)
        return;
    OA_CHECK(states[*delay].on && text_of(&states[*delay].values[0]) == "90");
    OA_CHECK(!states[*wave].on && text_of(&states[*wave].values[0]) == "6");
    const registry::Entry& wave_hack = *hacks[*wave];
    OA_CHECK(text_of(&on_values(wave_hack, states[*wave])[0]) == "10");
    const HackOverride turned_on{"ai.attack-wave-size", true, {}};
    const HackState on = overridden_state(wave_hack, states[*wave], &turned_on);
    OA_CHECK(on.on && text_of(&on.values[0]) == "10");
    const HackOverride set{"ai.attack-wave-size", true, {{"units", make_integer(33)}}};
    OA_CHECK(text_of(&overridden_state(wave_hack, states[*wave], &set).values[0]) == "33");
    const HackOverride turned_off{"units.id-reuse-delay", false, {}};
    const HackState off = overridden_state(*hacks[*delay], states[*delay], &turned_off);
    OA_CHECK(!off.on && text_of(&off.values[0]) == "0");
    OA_CHECK(overridden_state(*hacks[*delay], states[*delay], nullptr).on);
}

/// A retired hack: a profile that names it loads with it, and keeps it in
/// its hashes; it is no standard hack and has no title; and its override is
/// left out without a warning, by the settings' text and by the resolver.
void test_retired_hack() {
    constexpr std::string_view retired = "setup.allow-start-with-ai";
    const registry::Entry* entry = registry::find_entry(retired);
    OA_CHECK(entry != nullptr && entry->retired && entry->implemented && entry->title.empty());
    OA_CHECK(!standard_hack_index(retired).has_value());
    for (const registry::Entry* hack : standard_hacks())
        OA_CHECK(!hack->retired);

    const std::string named =
        profile_text("retired", "hacks:\n  setup.allow-start-with-ai: true\n");
    const std::string bare = profile_text("retired");
    const ResolveResult on = resolve(named);
    const ResolveResult plain = resolve(bare);
    OA_CHECK(on.resolution.has_value() && on.errors.empty() && on.warnings.empty());
    OA_CHECK(plain.resolution.has_value());
    if (!on.resolution || !plain.resolution)
        return;
    OA_CHECK(text_of(at(*on.resolution, {"hacks", retired})) == "{}");
    OA_CHECK(on.resolution->profile.sim_hash != plain.resolution->profile.sim_hash);
    const ResolveResult off =
        resolve(profile_text("retired", "hacks:\n  setup.allow-start-with-ai: false\n"));
    OA_CHECK(
        off.resolution && off.warnings.empty() &&
        off.resolution->profile.sim_hash == plain.resolution->profile.sim_hash
    );

    // Settings kept while the hack was offered: its override is read as
    // none, and the others stay.
    const std::vector<HackOverride> read =
        read_overrides("{\"setup.allow-start-with-ai\": true, \"ai.attack-wave-size\": false}");
    OA_CHECK(read.size() == 1 && read[0].hack == "ai.attack-wave-size" && !read[0].on);
    OA_CHECK(read_overrides("{\"setup.allow-start-with-ai\": false}").empty());

    // Handed to the resolver, it changes neither the profile nor its hashes.
    const std::pair<const std::string*, const Resolution*> profiles[] = {
        {&named, &*on.resolution}, {&bare, &*plain.resolution}
    };
    for (const bool turned : {true, false}) {
        ResolveOptions options{};
        options.overrides.push_back(HackOverride{std::string{retired}, turned, {}});
        for (const auto& [text, base] : profiles) {
            const ResolveResult laid = resolve(*text, options);
            OA_CHECK(laid.resolution && laid.errors.empty() && laid.warnings.empty());
            if (laid.resolution) {
                OA_CHECK(laid.resolution->canonical == base->canonical);
                OA_CHECK(laid.resolution->profile.sim_hash == base->profile.sim_hash);
                OA_CHECK(laid.resolution->profile.full_hash == base->profile.full_hash);
            }
        }
    }
}

/// Replaces the head's requires line, so a profile does not name requires twice.
///
/// @param id the profile's id
/// @param requires_line the whole requires line, including its newline
/// @return the profile
std::string with_requires(std::string_view id, std::string_view requires_line) {
    std::string text = profile_text(id);
    constexpr std::string_view line = "requires: {base: ta-3.1c, catalogue: 1}\n";
    const size_t at = text.find(line);
    OA_CHECK(at != std::string::npos);
    if (at != std::string::npos)
        text.replace(at, line.size(), requires_line);
    return text;
}

/// homepage, tags and requires.engine are kept, change the full hash only,
/// and an unmet or ill-formed one is refused.
void test_package_keys() {
    const std::string body = "homepage: \"https://example.org/mod\"\n"
                             "tags: [balance, ai]\n";
    std::string held_text = profile_text("keys", body);
    constexpr std::string_view line = "requires: {base: ta-3.1c, catalogue: 1}\n";
    const size_t at = held_text.find(line);
    OA_CHECK(at != std::string::npos);
    if (at != std::string::npos)
        held_text.replace(
            at, line.size(), "requires: {base: ta-3.1c, catalogue: 1, engine: \">= 0.0.1\"}\n"
        );
    const ResolveResult held = resolve(held_text);
    const ResolveResult plain = resolve(profile_text("keys"));
    OA_CHECK(held.resolution.has_value() && plain.resolution.has_value());
    if (held.resolution && plain.resolution) {
        const ModProfile& profile = held.resolution->profile;
        OA_CHECK(profile.homepage == "https://example.org/mod");
        OA_CHECK(profile.tags == std::vector<std::string>({"balance", "ai"}));
        OA_CHECK(profile.requires_engine == ">= 0.0.1");
        OA_CHECK(profile.sim_hash == plain.resolution->profile.sim_hash);
        OA_CHECK(profile.full_hash != plain.resolution->profile.full_hash);
    }

    OA_CHECK(refused_with(profile_text("home", "homepage: \"javascript:no\"\n"), "homepage:"));
    OA_CHECK(refused_with(profile_text("tag", "tags: [Not-Kebab]\n"), "tags[0]:"));
    OA_CHECK(
        refused_with(profile_text("many", "tags: [a, b, c, d, e, f, g, h, i]\n"), "tags lists 9")
    );
    OA_CHECK(refused_with(profile_text("dup", "tags: [balance, balance]\n"), "repeats"));
    OA_CHECK(refused_with(profile_text("empty-tags", "tags: []\n"), "leave the key out"));
    OA_CHECK(refused_with(
        with_requires("syntax", "requires: {base: ta-3.1c, catalogue: 1, engine: \">= 1.2\"}\n"),
        "requires.engine:"
    ));
    OA_CHECK(refused_with(
        with_requires("foo", "requires: {foo: 1}\n"), "requires takes base, catalogue and engine"
    ));
    const std::string unmet = with_requires("unmet", "requires: {engine: \">= 9999.0.0\"}\n");
    OA_CHECK(refused_with(unmet, "9999.0.0 or later"));
    OA_CHECK(refused_with(unmet, std::string{"this is Open Annihilation "} + OA_ENGINE_VERSION));
    const ResolveResult met = resolve(with_requires("met", "requires: {engine: \">= 0.0.1\"}\n"));
    OA_CHECK(met.resolution.has_value());
    OA_CHECK(met.resolution && met.resolution->profile.requires_engine == ">= 0.0.1");
}

/// bundledPackages: kept in order, out of both hashes for either game, and
/// refused as the other kinds refuse a package path.
void test_bundled_packages() {
    const std::string line = "bundledPackages: [graphics/faces, Shaders/Tint]\n";
    const ResolveResult held = resolve(profile_text("carried", line));
    const ResolveResult plain = resolve(profile_text("carried"));
    OA_CHECK(held.resolution.has_value() && plain.resolution.has_value());
    if (held.resolution && plain.resolution) {
        const ModProfile& profile = held.resolution->profile;
        OA_CHECK(
            profile.bundled_packages == std::vector<std::string>({"graphics/faces", "Shaders/Tint"})
        );
        OA_CHECK(plain.resolution->profile.bundled_packages.empty());
        OA_CHECK(profile.sim_hash == plain.resolution->profile.sim_hash);
        OA_CHECK(profile.full_hash == plain.resolution->profile.full_hash);
        OA_CHECK(held.resolution->canonical.find("bundled") == std::string::npos);
    }
    // Kingdoms: the room compares the sim hash, which the key leaves alone.
    ResolveOptions kingdoms{};
    kingdoms.game = "tak-30bb";
    const std::string base = with_requires("carried", "requires: {base: tak-30bb, catalogue: 1}\n");
    const ResolveResult kingdoms_held = resolve(base + line, kingdoms);
    const ResolveResult kingdoms_plain = resolve(base, kingdoms);
    OA_CHECK(kingdoms_held.resolution && kingdoms_plain.resolution);
    if (kingdoms_held.resolution && kingdoms_plain.resolution) {
        OA_CHECK(kingdoms_held.resolution->profile.bundled_packages.size() == 2);
        OA_CHECK(
            kingdoms_held.resolution->profile.sim_hash ==
            kingdoms_plain.resolution->profile.sim_hash
        );
        OA_CHECK(
            kingdoms_held.resolution->profile.full_hash ==
            kingdoms_plain.resolution->profile.full_hash
        );
    }

    OA_CHECK(refused_with(
        profile_text("scalar", "bundledPackages: graphics\n"),
        "bundledPackages must be a list of 1 to 16 package paths"
    ));
    OA_CHECK(refused_with(profile_text("empty", "bundledPackages: []\n"), "leave the key out"));
    std::string seventeen = "bundledPackages: [";
    for (int index = 0; index < 17; ++index)
        seventeen += (index == 0 ? "p" : ", p") + std::to_string(index);
    OA_CHECK(refused_with(
        profile_text("many", seventeen + "]\n"), "bundledPackages lists 17 packages; at most 16"
    ));
    OA_CHECK(refused_with(
        profile_text("up", "bundledPackages: [../outside]\n"),
        "bundledPackages[0] must be a package path of 1 to 256 bytes"
    ));
    OA_CHECK(refused_with(
        profile_text("root", "bundledPackages: [/graphics]\n"), "must be a package path"
    ));
    OA_CHECK(refused_with(
        profile_text("drive", "bundledPackages: [\"C:/graphics\"]\n"),
        "bundledPackages[0] must not contain a colon"
    ));
    OA_CHECK(refused_with(
        profile_text("long", "bundledPackages: [" + std::string(257, 'a') + "]\n"),
        "must be a package path of 1 to 256 bytes"
    ));
    OA_CHECK(refused_with(
        profile_text("twice", "bundledPackages: [graphics/faces, Graphics/Faces]\n"),
        "bundledPackages[1] repeats Graphics/Faces"
    ));
}

/// The rules of 4.0BB: a patrolling builder there repairs and helps, and clears nothing, and one
/// whose site is blocked asks 30 times. The numbers of the hacks that are off are its own too.
oa::data::match_rules::MatchRules kingdoms_rules() {
    namespace rules = oa::data::match_rules;
    rules::MatchRules base{};
    auto& patrol = base.orders.con_patrol_guard_options;
    patrol.patrol_hold_position = rules::OrdersConPatrolGuardOptionsPatrolHoldPosition::assist_only;
    patrol.patrol_maneuver = rules::OrdersConPatrolGuardOptionsPatrolManeuver::assist_only;
    patrol.patrol_roam = rules::OrdersConPatrolGuardOptionsPatrolRoam::assist_only;
    base.orders.build_site_kickout.retry_limit = 30;
    base.ai.income_multipliers.production = {1.0, 1.0, 1.0};
    base.ai.builder_withhold_threshold.builders = 1500;
    base.ai.attack_wave_size.units = 1;
    base.ai.patrol_group_size.units = 1;
    base.repair.rate.mode = rules::RepairRateMode::exact_remainder;
    base.veterancy.model.damage_taken_per_level = 10;
    base.veterancy.model.damage_dealt_per_level = 10;
    base.veterancy.model.damage_taken_cap = 10;
    base.veterancy.model.damage_dealt_cap = 10;
    base.console.atm_amount.amount = 1e15;
    return base;
}

/// Base games: an existing profile is unchanged, a Kingdoms base parses, and
/// a profile that names the other game is refused by name.
void test_base_games() {
    const ResolveResult existing = resolve(profile_text("kept"));
    OA_CHECK(existing.resolution.has_value() && existing.errors.empty());
    if (existing.resolution) {
        OA_CHECK(existing.resolution->profile.base_game == base_game_id);
        OA_CHECK(existing.resolution->profile.identity.settings_file == "totala.ini");
    }

    std::string other = profile_text("other");
    other.replace(other.find("ta-3.1c"), 7, "tak-30bb");
    OA_CHECK(refused_with(
        other, "this profile is for Kingdoms (tak-30bb); this game is Total Annihilation (ta-3.1c)"
    ));
    OA_CHECK(refused_with(other, "tak-30bb"));

    ResolveOptions kingdoms{};
    kingdoms.game = kingdoms_base_game_id;
    OA_CHECK(refused_with(
        profile_text("ta"),
        "this profile is for Total Annihilation (ta-3.1c); this game is Kingdoms (tak-30bb)",
        kingdoms
    ));

    std::string omitted = profile_text("omit");
    const std::string requires_line = "requires: {base: ta-3.1c, catalogue: 1}\n";
    omitted.replace(
        omitted.find(requires_line), requires_line.size(), "requires: {catalogue: 1}\n"
    );
    OA_CHECK(resolve(omitted).resolution.has_value());
    OA_CHECK(refused_with(omitted, "requires.base is omitted", kingdoms));
    OA_CHECK(refused_with(omitted, "Total Annihilation (ta-3.1c)", kingdoms));
    OA_CHECK(refused_with(omitted, "Kingdoms (tak-30bb)", kingdoms));

    const ResolveResult parsed = resolve(base_game_profile_text(kingdoms_base_game_id), kingdoms);
    OA_CHECK(parsed.errors.empty() && parsed.resolution.has_value());
    if (parsed.resolution) {
        OA_CHECK(parsed.resolution->profile.base_game == kingdoms_base_game_id);
        OA_CHECK(parsed.resolution->profile.id == "base-game");
        OA_CHECK(parsed.resolution->profile.rules == kingdoms_rules());
    }
    OA_CHECK(base_game_profile_text(kingdoms_base_game_id).find("tak-30bb") != std::string::npos);
    OA_CHECK(base_game_profile_text("nope").empty());
    OA_CHECK(base_game_profile_text(base_game_id) == base_game_profile_text());

    OA_CHECK(refused_with(
        base_game_profile_text(kingdoms_base_game_id) +
            "hacks:\n  intel.nanoframes-give-no-sight: true\n",
        "unknown",
        kingdoms
    ));

    OA_CHECK(
        registry::registry_for(base_game_id).entries.data() == registry::table().entries.data()
    );
    OA_CHECK(!registry::table().entries.empty());
    OA_CHECK(!registry::registry_for(kingdoms_base_game_id).entries.empty());
    OA_CHECK(registry::registry_for(kingdoms_base_game_id).catalogue == 1);
    OA_CHECK(standard_hacks(base_game_id).data() == standard_hacks().data());
    OA_CHECK(standard_hacks("nope").empty());

    const BaseGame* annihilation = find_base_game(base_game_id);
    const BaseGame* kingdoms_game = find_base_game(kingdoms_base_game_id);
    OA_CHECK(annihilation != nullptr && kingdoms_game != nullptr);
    OA_CHECK(annihilation->hack_overrides_key == "open-annihilation.hack-overrides.ta-3.1c");
    OA_CHECK(kingdoms_game->hack_overrides_key == "open-annihilation.hack-overrides.tak-30bb");
    OA_CHECK(annihilation->hack_overrides_key != kingdoms_game->hack_overrides_key);
    OA_CHECK(find_base_game("ta-3.0") == nullptr);

    const MatchOption speed = *parse_match_option("setup.enhanced-mode.revision=1");
    OA_CHECK(!match_option_reading(speed).problem.has_value());
    const MatchOptionReading kingdoms_speed = match_option_reading(speed, kingdoms_base_game_id);
    OA_CHECK(kingdoms_speed.problem.has_value() && *kingdoms_speed.problem == "unknown parameter");
    OA_CHECK(match_option_reading(speed, "nope").problem.has_value());

    ResolveOptions unknown{};
    unknown.game = "nope";
    OA_CHECK(refused_with(profile_text("game"), "unknown game", unknown));
}

/// Each Kingdoms mana field has room for one active spelling, in either key order.
void test_kingdoms_mana_keys() {
    ResolveOptions options{};
    options.game = "tak-30bb";
    const auto text = base_game_profile_text("tak-30bb");
    for (const std::string meaning :
         {"units.max-mana", "units.mana-recharge-rate", "weapons.mana-per-shot"}) {
        const std::string file = meaning.starts_with("units.") ? "unit" : "weapon";
        const auto start = text + "data-keys: {" + file + ": {";
        const auto path = "data-keys." + file + ".";
        OA_CHECK(refused_with(
            start + "Alpha: " + meaning + ", Beta: " + meaning + "}}\n",
            path + "Beta: " + meaning + " is already bound to Alpha",
            options
        ));
        OA_CHECK(refused_with(
            start + "Beta: " + meaning + ", Alpha: " + meaning + "}}\n",
            path + "Alpha: " + meaning + " is already bound to Beta",
            options
        ));
    }
    const auto one = resolve(text + "data-keys: {unit: {Alpha: units.max-mana}}\n", options);
    OA_CHECK(one.resolution && one.resolution->profile.kingdoms);
    if (!one.resolution || !one.resolution->profile.kingdoms)
        return;
    const auto& profile = one.resolution->profile;
    OA_CHECK(profile.kingdoms->max_mana == "Alpha");
    for (const auto* keys :
         {"Beta: false, Alpha: units.max-mana", "Alpha: units.max-mana, Beta: false"}) {
        const auto result = resolve(text + "data-keys: {unit: {" + keys + "}}\n", options);
        OA_CHECK(
            result.resolution && result.resolution->profile.kingdoms &&
            result.resolution->profile.kingdoms->max_mana == "Alpha" &&
            result.resolution->profile.sim_hash == profile.sim_hash &&
            result.resolution->profile.full_hash == profile.full_hash
        );
    }
    // Total Annihilation still accepts more than one spelling of a meaning.
    OA_CHECK(
        resolve(profile_text(
                    "aliases",
                    "data-keys: {weapon: {Alpha: weapons.not-to-air, Beta: weapons.not-to-air}}\n"
                ))
            .resolution
    );
}

/// Only the development option can enable a unit set the game does not yet read.
void test_kingdoms_unit_set() {
    ResolveOptions options{};
    options.game = "tak-30bb";
    const auto text = base_game_profile_text("tak-30bb") +
                      "layout: {directories: {units: regular, unitscb: alternate}}\n";
    const auto read = [&](const std::string& input) {
        return resolve_profile(
            std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(input.data()), input.size()},
            "test.oamod",
            options
        );
    };
    const auto base = read(text);
    OA_CHECK(base.resolution && base.warnings.empty() && base.resolution->profile.kingdoms);
    if (!base.resolution || !base.resolution->profile.kingdoms)
        return;
    const auto& profile = base.resolution->profile;
    OA_CHECK(profile.kingdoms->unit_directory == "regular");
    const auto off = read(text + "hacks: {setup.unit-set: false}\n");
    OA_CHECK(
        off.resolution && off.warnings.empty() && off.resolution->profile.kingdoms &&
        off.resolution->profile.kingdoms->unit_directory == "regular" &&
        off.resolution->profile.sim_hash == profile.sim_hash &&
        off.resolution->profile.full_hash == profile.full_hash
    );
    const auto on = text + "hacks: {setup.unit-set: crusades}\n";
    const auto refused = read(on);
    OA_CHECK(
        !refused.resolution && refused.errors.size() == 1 &&
        refused.errors.front().path == "hacks.setup.unit-set" &&
        refused.errors.front().message == "this engine does not implement the hack yet"
    );
    options.overrides = read_overrides("{setup.unit-set: true}", options.game);
    const auto ignored = read(text);
    OA_CHECK(left_out_with(ignored, "hacks.setup.unit-set: this engine does not implement") == 1);
    OA_CHECK(
        ignored.resolution && ignored.resolution->profile.kingdoms &&
        ignored.resolution->profile.kingdoms->unit_directory == "regular" &&
        ignored.resolution->profile.sim_hash == profile.sim_hash &&
        ignored.resolution->profile.full_hash == profile.full_hash
    );
    options.overrides.clear();
    options.accept_unimplemented_hacks = true;
    const auto development = read(on);
    OA_CHECK(
        development.warnings.size() == 1 &&
        development.warnings.front().path == "hacks.setup.unit-set" &&
        development.warnings.front().message ==
            "this engine does not implement the hack yet; accepted for development"
    );
    OA_CHECK(
        development.resolution && development.resolution->profile.kingdoms &&
        development.resolution->profile.kingdoms->unit_directory == "alternate" &&
        development.resolution->profile.sim_hash != profile.sim_hash &&
        development.resolution->profile.full_hash != profile.full_hash
    );
    // An override can be the first thing to enable the hack.
    options.overrides = read_overrides("{setup.unit-set: true}", options.game);
    const auto enabled = read(text);
    OA_CHECK(
        enabled.warnings.size() == 1 && enabled.warnings.front().path == "hacks.setup.unit-set" &&
        enabled.warnings.front().message ==
            "this engine does not implement the hack yet; accepted for development"
    );
    OA_CHECK(
        enabled.resolution && enabled.resolution->profile.kingdoms && development.resolution &&
        enabled.resolution->profile.kingdoms->unit_directory == "alternate" &&
        enabled.resolution->profile.sim_hash == development.resolution->profile.sim_hash &&
        enabled.resolution->profile.full_hash == development.resolution->profile.full_hash
    );
    const auto already_on = read(on);
    OA_CHECK(already_on.resolution && already_on.warnings.size() == 1);
}

/// Checks the exact network input independently of the registry's indices.
void test_kingdoms_profile() {
    ResolveOptions options{};
    options.game = "tak-30bb";
    const auto text = with_requires("darien", "requires: {base: tak-30bb, catalogue: 1}\n");
    const auto base = resolve(text, options);
    const auto ta = resolve(profile_text("darien"));
    OA_CHECK(base.resolution && ta.resolution && base.warnings.empty());
    if (!base.resolution || !ta.resolution)
        return;
    OA_CHECK(!ta.resolution->profile.kingdoms);
    const auto& profile = base.resolution->profile;
    OA_CHECK(profile.kingdoms.has_value());
    if (!profile.kingdoms)
        return;
    const auto& defaults = *profile.kingdoms;
    OA_CHECK(defaults.units == "units" && defaults.unitscb == "unitscb");
    using UnitSet = oa::data::match_rules::SetupUnitSetSet;
    OA_CHECK(profile.rules.setup.unit_set.set == UnitSet::standard);
    OA_CHECK(defaults.unit_directory == "units");
    OA_CHECK(defaults.canbuild == "canbuild");
    OA_CHECK(defaults.limits.default_limit == 150);
    OA_CHECK(defaults.limits.minimum == 20 && defaults.limits.maximum == 500);
    OA_CHECK(defaults.limits.build_list_entries == 32);
    OA_CHECK(defaults.limits.map_side.cells == 1280);
    OA_CHECK(base.resolution->canonical.find("\"map-side\"") == std::string::npos);
    OA_CHECK(base.resolution->canonical.find("path-search-budget") == std::string::npos);
    OA_CHECK(ta.resolution->canonical.find("path-search-budget") != std::string::npos);
    OA_CHECK(defaults.max_mana.empty() && defaults.mana_per_shot.empty());
    OA_CHECK(profile.sim_hash != ta.resolution->profile.sim_hash);
    OA_CHECK(profile.full_hash != ta.resolution->profile.full_hash);
    OA_CHECK(base.resolution->canonical.find(R"("base":"tak-30bb")") != std::string::npos);
    constexpr std::string_view network =
        R"({"base":"tak-30bb","catalogue":1,"data-keys":{"unit":{},"weapon":{}},"hacks":{},)"
        R"("identity":{},"layout":{"directories.canbuild":"canbuild","directories.units":"units",)"
        R"("directories.unitscb":"unitscb"},"limits":{"build-list-entries":{"count":32},)"
        R"("units-per-player":{"default":150,"max":500,"min":20}},"media":{},"oamod":1,)"
        R"("script-extensions":{"fidelity":"exact","get":{},"set":{}},"strings":{}})";
    OA_CHECK(canonical_json(base.resolution->sim) == network);
    OA_CHECK(
        profile.sim_hash == oa::base::sha256::digest_of(
                                {reinterpret_cast<const uint8_t*>(network.data()), network.size()}
                            )
    );

    const std::string custom =
        "layout:\n  directories: {units: regular, unitscb: alternate, canbuild: menus}\n"
        "limits:\n  units-per-player: {min: 40, default: 200, max: 300}\n"
        "  build-list-entries: 24\n"
        "data-keys:\n  unit: {Reserve: units.max-mana, Recover: units.mana-recharge-rate}\n"
        "  weapon: {Cost: weapons.mana-per-shot}\n"
        "hacks: {setup.unit-set: crusades}\n";
    const auto mod = resolve(text + custom, options);
    OA_CHECK(mod.resolution && mod.warnings.size() == 1 && mod.resolution->profile.kingdoms);
    if (!mod.resolution || !mod.resolution->profile.kingdoms)
        return;
    const auto& game = *mod.resolution->profile.kingdoms;
    OA_CHECK(game.units == "regular" && game.unitscb == "alternate" && game.canbuild == "menus");
    OA_CHECK(mod.resolution->profile.rules.setup.unit_set.set == UnitSet::crusades);
    OA_CHECK(game.unit_directory == "alternate");
    OA_CHECK(game.limits.default_limit == 200 && game.limits.minimum == 40);
    OA_CHECK(game.limits.maximum == 300 && game.limits.build_list_entries == 24);
    OA_CHECK(game.max_mana == "Reserve" && game.mana_recharge_rate == "Recover");
    OA_CHECK(game.mana_per_shot == "Cost");
    const auto states = hack_states(mod.resolution->effective);
    const auto played_set = state_of(states, "setup.unit-set", options.game);
    OA_CHECK(
        played_set.on && played_set.values.size() == 1 &&
        played_set.values.front().text == "crusades"
    );
    // The two hacks of the view start off, and a profile that turns them on plays the same
    // battle: the profile's hash is another one, the simulation's is not.
    constexpr std::string_view countdown = "ui.self-destruct-countdown";
    constexpr std::string_view commander = "ui.select-commander-at-start";
    OA_CHECK(!state_of(states, countdown, options.game).on);
    OA_CHECK(!state_of(states, commander, options.game).on);
    OA_CHECK(!profile.ui.self_destruct_countdown.enabled);
    OA_CHECK(!profile.ui.select_commander_at_start.enabled);
    const auto seen = resolve(
        text + "hacks: {ui.self-destruct-countdown: true, ui.select-commander-at-start: true}\n",
        options
    );
    OA_CHECK(seen.resolution.has_value());
    if (seen.resolution) {
        OA_CHECK(seen.resolution->profile.ui.self_destruct_countdown.enabled);
        OA_CHECK(seen.resolution->profile.ui.select_commander_at_start.enabled);
        const auto on = hack_states(seen.resolution->effective);
        OA_CHECK(state_of(on, countdown, options.game).on);
        OA_CHECK(state_of(on, commander, options.game).on);
        OA_CHECK(seen.resolution->profile.sim_hash == profile.sim_hash);
        OA_CHECK(seen.resolution->profile.full_hash != profile.full_hash);
    }

    for (const auto* change :
         {"layout: {directories: {unitscb: other}}\n",
          "limits: {units-per-player: 20}\n",
          "limits: {units-per-player: 500}\n",
          "limits: {build-list-entries: 1}\n",
          "limits: {path-search-budget: 120000}\n",
          "data-keys: {unit: {Pool: units.max-mana}}\n",
          "data-keys: {weapon: {Cost: weapons.mana-per-shot}}\n",
          "hacks: {setup.unit-set: true}\n"}) {
        const auto changed = resolve(text + change, options);
        OA_CHECK(changed.resolution && changed.resolution->profile.sim_hash != profile.sim_hash);
    }
    const auto preset = resolve(text + "limits: {units-per-player: {preset: baseline}}\n", options);
    OA_CHECK(preset.resolution && preset.resolution->profile.sim_hash == profile.sim_hash);
    const auto map_raised = resolve(text + "limits: {map-side: 2040}\n", options);
    OA_CHECK(map_raised.resolution && map_raised.resolution->profile.kingdoms);
    if (map_raised.resolution && map_raised.resolution->profile.kingdoms) {
        OA_CHECK(map_raised.resolution->profile.kingdoms->limits.map_side.cells == 2040);
        OA_CHECK(map_raised.resolution->profile.sim_hash != profile.sim_hash);
        OA_CHECK(map_raised.resolution->profile.full_hash != profile.full_hash);
        OA_CHECK(
            canonical_json(map_raised.resolution->sim).find("\"map-side\":{\"cells\":2040}") !=
            std::string::npos
        );
    }
    for (const char* kept_side :
         {"limits: {map-side: 1280}\n",
          "limits: {map-side: {preset: baseline}}\n",
          "limits: {map-side: false}\n"}) {
        const auto kept = resolve(text + kept_side, options);
        OA_CHECK(kept.resolution);
        if (!kept.resolution)
            continue;
        OA_CHECK(kept.resolution->profile.sim_hash == profile.sim_hash);
        OA_CHECK(kept.resolution->profile.full_hash == profile.full_hash);
        OA_CHECK(kept.resolution->canonical.find("\"map-side\"") == std::string::npos);
        OA_CHECK(
            kept.resolution->profile.kingdoms &&
            kept.resolution->profile.kingdoms->limits.map_side.cells == 1280
        );
    }
    const auto annotated = resolve(text + "description: Play on Darien\n", options);
    OA_CHECK(
        annotated.resolution && annotated.resolution->profile.sim_hash == profile.sim_hash &&
        annotated.resolution->profile.full_hash != profile.full_hash
    );

    // The Kingdoms installation-archive list: empty and 16 names of 64
    // characters resolve; 17 names, and a 65-character name, do not.
    const auto empty_archives = resolve(text + "layout:\n  installation-archives: []\n", options);
    OA_CHECK(empty_archives.resolution && empty_archives.errors.empty());
    if (empty_archives.resolution)
        OA_CHECK(empty_archives.resolution->profile.layout.installation_archives.empty());
    std::string sixteen = "layout:\n  installation-archives: [";
    for (int index = 0; index < 16; ++index) {
        if (index != 0)
            sixteen += ", ";
        sixteen += "n" + std::to_string(index) + ".hpi";
    }
    sixteen += "]\n";
    const auto full_list = resolve(text + sixteen, options);
    OA_CHECK(full_list.resolution && full_list.errors.empty());
    if (full_list.resolution)
        OA_CHECK(full_list.resolution->profile.layout.installation_archives.size() == 16);
    std::string seventeen = sixteen;
    const auto bracket = seventeen.rfind(']');
    if (bracket != std::string::npos)
        seventeen.insert(bracket, ", extra.hpi");
    OA_CHECK(!resolve(text + seventeen, options).resolution);
    const std::string wide(64, 'b');
    const auto wide_ok =
        resolve(text + "layout:\n  installation-archives: [" + wide + "]\n", options);
    OA_CHECK(wide_ok.resolution && wide_ok.errors.empty());
    const std::string wider(65, 'c');
    OA_CHECK(
        !resolve(text + "layout:\n  installation-archives: [" + wider + "]\n", options).resolution
    );
}

/// Checks both directions of registry isolation, including overrides and host choices.
void test_kingdoms_registry() {
    ResolveOptions options{};
    options.game = "tak-30bb";
    const auto text = base_game_profile_text(options.game);
    const auto& rules = registry::registry_for(options.game);
    OA_CHECK(registry::registry_for("missing").entries.empty());
    OA_CHECK(registry::area_title("setup", rules) == "Game Setup");
    OA_CHECK(registry::area_title("pathing", rules) == "pathing");
    OA_CHECK(registry::find_entry("intel.nanoframes-give-no-sight", rules) == nullptr);
    OA_CHECK(registry::find_entry("setup.unit-set") == nullptr);
    OA_CHECK(
        registry::literal_value(static_cast<uint16_t>(rules.literals.size()), rules).kind ==
        ValueKind::null_value
    );
    OA_CHECK(rules.script_index_minimum == 0 && rules.script_index_maximum == 65535);
    OA_CHECK(rules.base_index_first == 1 && rules.base_index_last == 20);
    const auto hacks = standard_hacks(options.game);
    // Kingdoms' own hack, and those both games have, under one title.
    const auto own_set = standard_hack_index("setup.unit-set", options.game);
    OA_CHECK(own_set.has_value());
    size_t shared = 0;
    for (const auto* own : hacks)
        if (const auto* other = registry::find_entry(own->id); other != nullptr) {
            OA_CHECK(own->title == other->title);
            ++shared;
        }
    OA_CHECK(shared > 0 && shared < hacks.size());
    OA_CHECK(state_of({}, "setup.unit-set", options.game).values.empty());
    OA_CHECK(!standard_hack_index("intel.nanoframes-give-no-sight", options.game));
    const auto off = base_hack_states(options.game);
    OA_CHECK(off.size() == hacks.size());
    OA_CHECK(std::ranges::none_of(off, [](const HackState& state) { return state.on; }));
    const auto unplayed_set = state_of(off, "setup.unit-set", options.game);
    OA_CHECK(unplayed_set.values.size() == 1 && unplayed_set.values.front().text == "standard");
    if (own_set && *own_set < off.size()) {
        const auto on = on_values(*hacks[*own_set], off[*own_set]);
        OA_CHECK(on.size() == 1 && on.front().text == "crusades");
    }

    const auto alias = "layout: {directories: {units: " + std::string(32, 'a');
    OA_CHECK(resolve(text + alias + "}}\n", options).resolution);
    OA_CHECK(refused_with(text + alias + "a}}\n", "longer than 32", options));
    for (const auto* bad :
         {"limits: {units-per-player: 19}\n",
          "limits: {units-per-player: 501}\n",
          "limits: {units-per-player: {min: 151}}\n",
          "limits: {units-per-player: {max: 149}}\n",
          "limits: {build-list-entries: 0}\n",
          "limits: {build-list-entries: 33}\n",
          "limits: {map-side: 1279}\n",
          "limits: {map-side: 2041}\n",
          "limits: {effects: true}\n",
          "layout: {directories: {weapons: other}}\n",
          "layout: {directories: {unitscb: ../bad}}\n",
          "data-keys: {unit: {UnitCost: weapons.mana-per-shot}}\n",
          "data-keys: {unit: {Veteran: veterancy.thresholds}}\n",
          "hacks: {setup.unit-set: bad}\n",
          "hacks: {setup.unit-set: {set: bad}}\n",
          "hacks: {intel.nanoframes-give-no-sight: false}\n",
          "hacks: {limits.units-per-player: true}\n",
          "settings: {limits.units-per-player.min: {registry: Limit}}\n"}) {
        const auto rejected = resolve(text + bad, options);
        OA_CHECK(!rejected.resolution && !rejected.errors.empty());
    }
    for (const auto* unknown :
         {"hacks: {bad.name: true}\n",
          "hacks: {limits.effects: true}\n",
          "limits: {intel.nanoframes-give-no-sight: true}\n"}) {
        const auto result = resolve(text + unknown, options);
        OA_CHECK(
            result.errors.size() == 1 &&
            result.errors.front().message ==
                (std::string_view{unknown}.starts_with("limits") ? "unknown limit" : "unknown hack")
        );
    }
    OA_CHECK(refused_with(
        text + "hacks: {intel.nanoframes-give-no-sight: true}\n",
        "hacks.intel.nanoframes-give-no-sight: unknown hack for Kingdoms (tak-30bb), available "
        "only in Total "
        "Annihilation (ta-3.1c)",
        options
    ));
    OA_CHECK(refused_with(profile_text("ta", "hacks: {setup.unit-set: true}\n"), "unknown hack"));
    OA_CHECK(
        refused_with(profile_text("ta", "layout: {directories: {unitscb: other}}\n"), "unknown key")
    );
    OA_CHECK(refused_with(
        profile_text("ta", "data-keys: {unit: {Pool: units.max-mana}}\n"), "data-key meaning"
    ));

    const std::string bound =
        text + "limits: {units-per-player: {preset: baseline, max: 250}}\n"
               "settings: {limits.units-per-player: {registry: FavoriteUnitsPerPlayer}}\n";
    OA_CHECK(read_overrides("{setup.allow-start-with-ai: true}", options.game).size() == 1);
    options.settings.registry.push_back({"FavoriteUnitsPerPlayer", "300"});
    options.overrides = read_overrides(
        "{setup.unit-set: true, intel.nanoframes-give-no-sight: true}", options.game
    );
    const auto overridden = resolve(bound, options);
    OA_CHECK(overridden.resolution && overridden.warnings.size() == 3);
    OA_CHECK(left_out_with(overridden, "hacks.intel.nanoframes-give-no-sight: unknown hack") == 1);
    if (overridden.resolution && overridden.resolution->profile.kingdoms) {
        const auto& game = *overridden.resolution->profile.kingdoms;
        OA_CHECK(game.unit_directory == "unitscb" && game.limits.default_limit == 250);
    }
    options.match = {{"setup.unit-set", "standard"}, {"limits.units-per-player.default", "75"}};
    const auto host = resolve(bound, options);
    OA_CHECK(
        host.resolution && host.resolution->profile.kingdoms &&
        host.resolution->profile.kingdoms->unit_directory == "units" &&
        host.resolution->profile.kingdoms->limits.default_limit == 75
    );
    OA_CHECK(match_option_reading({"limits.units-per-player", "501"}, options.game).problem);
    OA_CHECK(!match_option_reading({"limits.units-per-player.default", "501"}).problem);
}

/// Checks the package facts that change the full hash only.
void test_content_needs() {
    const ResolveResult omitted = resolve(with_requires("omit", ""));
    OA_CHECK(omitted.resolution.has_value() && omitted.warnings.empty());
    if (omitted.resolution) {
        OA_CHECK(omitted.resolution->profile.supported_games == std::vector<std::string>{"totala"});
        OA_CHECK(omitted.resolution->profile.required_expansions.empty());
        OA_CHECK(omitted.resolution->canonical.find("supportedGames") == std::string::npos);
        OA_CHECK(omitted.resolution->canonical.find("requiredExpansions") == std::string::npos);
    }

    const ResolveResult legacy = resolve(profile_text("legacy"));
    OA_CHECK(legacy.resolution.has_value() && legacy.warnings.empty());
    if (legacy.resolution) {
        OA_CHECK(legacy.resolution->profile.supported_games == std::vector<std::string>{"totala"});
        OA_CHECK(legacy.resolution->profile.required_expansions.empty());
    }

    const ResolveResult named = resolve(profile_text(
        "named",
        "supportedGames: [\"totala-demo\", \"totala\"]\n"
        "requiredExpansions: [\"music\"]\n"
    ));
    const ResolveResult plain = resolve(profile_text("named"));
    OA_CHECK(named.resolution.has_value() && named.warnings.empty());
    if (named.resolution && plain.resolution) {
        OA_CHECK(
            named.resolution->profile.supported_games ==
            (std::vector<std::string>{"totala-demo", "totala"})
        );
        OA_CHECK(
            named.resolution->profile.required_expansions == std::vector<std::string>{"music"}
        );
        OA_CHECK(named.resolution->profile.sim_hash == plain.resolution->profile.sim_hash);
        OA_CHECK(named.resolution->profile.full_hash != plain.resolution->profile.full_hash);
        OA_CHECK(named.resolution->canonical.find("\"supportedGames\"") != std::string::npos);
        OA_CHECK(named.resolution->canonical.find("\"requiredExpansions\"") != std::string::npos);
    }

    const ResolveResult none = resolve(profile_text("none", "requiredExpansions: []\n"));
    OA_CHECK(none.resolution.has_value() && none.warnings.empty());
    if (none.resolution)
        OA_CHECK(none.resolution->profile.required_expansions.empty());

    OA_CHECK(refused_with(profile_text("unknown", "supportedGames: [\"no-such\"]\n"), "'no-such'"));
    OA_CHECK(refused_with(
        profile_text("unknown", "supportedGames: [\"no-such\"]\n"), "is not a base game"
    ));
    OA_CHECK(refused_with(
        profile_text("kind", "supportedGames: [\"core-contingency\"]\n"), "is not a base game"
    ));
    OA_CHECK(refused_with(
        profile_text("expansion", "requiredExpansions: [\"totala\"]\n"), "is not an expansion"
    ));
    OA_CHECK(refused_with(
        profile_text(
            "extends",
            "supportedGames: [\"totala-demo\"]\n"
            "requiredExpansions: [\"core-contingency\"]\n"
        ),
        "extends none of the supported games"
    ));
    OA_CHECK(refused_with(
        profile_text("empty", "supportedGames: []\n"),
        "supportedGames must list at least one base game"
    ));
    OA_CHECK(refused_with(
        profile_text("repeat", "supportedGames: [\"totala\", \"totala\"]\n"), "'totala' is repeated"
    ));
    OA_CHECK(
        refused_with(profile_text("scalar", "supportedGames: totala\n"), "must be a list of ids")
    );
    OA_CHECK(refused_with(profile_text("number", "supportedGames: [1]\n"), "must be an id"));
    OA_CHECK(refused_with(
        with_requires("other-title", "supportedGames: [\"kingdoms\"]\n"), "this package is for"
    ));
    OA_CHECK(refused_with(
        with_requires("other-title", "supportedGames: [\"kingdoms\"]\n"),
        "Total Annihilation: Kingdoms"
    ));
    OA_CHECK(refused_with(
        with_requires("other-title", "supportedGames: [\"kingdoms\"]\n"), "Total Annihilation 3.1c"
    ));
    OA_CHECK(refused_with(
        profile_text("mismatch", "supportedGames: [\"kingdoms\"]\n"), "Total Annihilation: Kingdoms"
    ));
    ResolveOptions kingdoms{};
    kingdoms.game = kingdoms_base_game_id;
    const ResolveResult kingdoms_pack = resolve(
        with_requires(
            "kingdoms-pack",
            "requires: {base: tak-30bb, catalogue: 1}\nsupportedGames: [\"kingdoms\"]\n"
        ),
        kingdoms
    );
    OA_CHECK(kingdoms_pack.resolution.has_value() && kingdoms_pack.errors.empty());
    if (kingdoms_pack.resolution) {
        OA_CHECK(
            kingdoms_pack.resolution->profile.supported_games ==
            std::vector<std::string>{"kingdoms"}
        );
    }
    OA_CHECK(refused_with(
        with_requires(
            "ta-pack", "requires: {base: tak-30bb, catalogue: 1}\nsupportedGames: [\"totala\"]\n"
        ),
        "Total Annihilation 3.1c",
        kingdoms
    ));
    std::string many = "supportedGames: [";
    for (int index = 0; index < 17; ++index) {
        if (index != 0)
            many += ", ";
        many += "\"g" + std::to_string(index) + "\"";
    }
    many += "]\n";
    OA_CHECK(refused_with(profile_text("many-games", many), "at most 16"));
}

// A parameter its registry marks late stays out of the hashes at its baseline.
void test_late_parameter() {
    const auto of = [](const char* body) {
        const ResolveResult result = resolve(profile_text("minimal", body));
        OA_CHECK(result.resolution.has_value());
        return result.resolution ? *result.resolution : Resolution{};
    };
    const Resolution without = of("hacks: {units.id-reuse-delay: 90}\n");
    const Resolution written =
        of("hacks: {units.id-reuse-delay: {ticks: 90, round-robin: false}}\n");
    const Resolution raised = of("hacks: {units.id-reuse-delay: {ticks: 90, round-robin: true}}\n");
    OA_CHECK(
        without.canonical.find("\"units.id-reuse-delay\":{\"ticks\":90}") != std::string::npos
    );
    OA_CHECK(
        text_of(at(without, {"hacks", "units.id-reuse-delay"})) ==
        "{\"round-robin\":false,\"ticks\":90}"
    );
    OA_CHECK(written.profile.sim_hash == without.profile.sim_hash);
    OA_CHECK(written.profile.full_hash == without.profile.full_hash);
    OA_CHECK(!written.profile.rules.units.id_reuse_delay.round_robin);
    OA_CHECK(
        raised.canonical.find("\"units.id-reuse-delay\":{\"round-robin\":true,\"ticks\":90}") !=
        std::string::npos
    );
    OA_CHECK(raised.profile.sim_hash != without.profile.sim_hash);
    OA_CHECK(raised.profile.full_hash != without.profile.full_hash);
    OA_CHECK(raised.profile.rules.units.id_reuse_delay.round_robin);
}

void test_weapon_and_side_limits() {
    const ResolveResult minimal = resolve(profile_text("minimal"));
    OA_CHECK(minimal.resolution.has_value());
    if (!minimal.resolution)
        return;
    const Resolution& base = *minimal.resolution;
    OA_CHECK(base.profile.limits.weapon_types.types == 256);
    OA_CHECK(base.profile.limits.sides.count == 5);
    OA_CHECK(base.profile.limits.map_side.cells == 1280);
    OA_CHECK(text_of(at(base, {"limits", "weapon-types"})) == "{\"types\":256}");
    OA_CHECK(text_of(at(base, {"limits", "sides"})) == "{\"count\":5}");
    OA_CHECK(text_of(at(base, {"limits", "map-side"})) == "{\"cells\":1280}");
    OA_CHECK(base.canonical.find("\"weapon-types\"") == std::string::npos);
    OA_CHECK(base.canonical.find("\"sides\"") == std::string::npos);
    OA_CHECK(base.canonical.find("\"map-side\"") == std::string::npos);

    const ResolveResult turned_on =
        resolve(profile_text("on", "limits: {weapon-types: true, sides: true}\n"));
    OA_CHECK(turned_on.resolution.has_value());
    if (turned_on.resolution) {
        OA_CHECK(turned_on.resolution->profile.limits.weapon_types.types == 4096);
        OA_CHECK(turned_on.resolution->profile.limits.sides.count == 10);
    }

    const ResolveResult shorthand =
        resolve(profile_text("shorthand", "limits: {weapon-types: 1024, sides: 7}\n"));
    OA_CHECK(shorthand.resolution.has_value());
    if (shorthand.resolution) {
        OA_CHECK(shorthand.resolution->profile.limits.weapon_types.types == 1024);
        OA_CHECK(shorthand.resolution->profile.limits.sides.count == 7);
        OA_CHECK(
            shorthand.resolution->canonical.find("\"weapon-types\":{\"types\":1024}") !=
            std::string::npos
        );
        OA_CHECK(
            shorthand.resolution->canonical.find("\"sides\":{\"count\":7}") != std::string::npos
        );
    }

    const ResolveResult map_on = resolve(profile_text("minimal", "limits: {map-side: true}\n"));
    OA_CHECK(map_on.resolution.has_value());
    if (map_on.resolution)
        OA_CHECK(map_on.resolution->profile.limits.map_side.cells == 2040);
    const ResolveResult map_raised = resolve(profile_text("minimal", "limits: {map-side: 2040}\n"));
    OA_CHECK(map_raised.resolution.has_value());
    if (map_raised.resolution) {
        OA_CHECK(map_raised.resolution->profile.limits.map_side.cells == 2040);
        OA_CHECK(
            map_raised.resolution->canonical.find("\"map-side\":{\"cells\":2040}") !=
            std::string::npos
        );
        OA_CHECK(map_raised.resolution->profile.sim_hash != base.profile.sim_hash);
        OA_CHECK(map_raised.resolution->profile.full_hash != base.profile.full_hash);
    }
    const ResolveResult map_baseline =
        resolve(profile_text("minimal", "limits: {map-side: 1280}\n"));
    OA_CHECK(map_baseline.resolution.has_value());
    if (map_baseline.resolution) {
        OA_CHECK(map_baseline.resolution->profile.sim_hash == base.profile.sim_hash);
        OA_CHECK(map_baseline.resolution->profile.full_hash == base.profile.full_hash);
        OA_CHECK(map_baseline.resolution->canonical.find("\"map-side\"") == std::string::npos);
    }

    const char* written_at_baseline[] = {
        "limits: {weapon-types: false, sides: false}\n",
        "limits: {weapon-types: 256, sides: 5}\n",
        "limits: {weapon-types: {preset: baseline}, sides: {preset: baseline}}\n",
        "limits: {map-side: false}\n",
        "limits: {map-side: {preset: baseline}}\n",
    };
    for (const char* body : written_at_baseline) {
        const ResolveResult written = resolve(profile_text("minimal", body));
        OA_CHECK(written.resolution.has_value());
        if (!written.resolution)
            continue;
        OA_CHECK(written.resolution->profile.sim_hash == base.profile.sim_hash);
        OA_CHECK(written.resolution->profile.full_hash == base.profile.full_hash);
    }

    OA_CHECK(turned_on.resolution && shorthand.resolution);
    if (turned_on.resolution && shorthand.resolution) {
        OA_CHECK(turned_on.resolution->profile.sim_hash != base.profile.sim_hash);
        OA_CHECK(turned_on.resolution->profile.full_hash != base.profile.full_hash);
        OA_CHECK(shorthand.resolution->profile.sim_hash != base.profile.sim_hash);
        OA_CHECK(shorthand.resolution->profile.full_hash != base.profile.full_hash);
        OA_CHECK(turned_on.resolution->profile.sim_hash != shorthand.resolution->profile.sim_hash);
        OA_CHECK(
            turned_on.resolution->profile.full_hash != shorthand.resolution->profile.full_hash
        );
    }
}

/// Checks media.boneyards-entry: every mode, the plate's place at its edges,
/// the values refused, x and y given together, and a key that stays out of
/// the sim hash and, at its baseline, out of the full hash.
void test_boneyards_entry() {
    const ResolveResult left_out = resolve(profile_text("minimal"));
    OA_CHECK(left_out.resolution.has_value());
    if (left_out.resolution) {
        const auto& entry = left_out.resolution->profile.media.boneyards_entry;
        OA_CHECK(entry.mode == "auto" && entry.x == 497 && entry.y == 8);
        OA_CHECK(left_out.resolution->canonical.find("boneyards-entry") == std::string::npos);
        OA_CHECK(
            text_of(at(*left_out.resolution, {"media", "boneyards-entry", "mode"})) == "\"auto\""
        );
        OA_CHECK(source_of(*left_out.resolution, "media.boneyards-entry.x") == "baseline");
    }
    // The baseline written out hashes as the profile that leaves it out.
    const ResolveResult written =
        resolve(profile_text("minimal", "media:\n  boneyards-entry: {mode: auto, x: 497, y: 8}\n"));
    OA_CHECK(written.errors.empty() && written.resolution.has_value());
    if (written.resolution && left_out.resolution) {
        OA_CHECK(written.resolution->profile.full_hash == left_out.resolution->profile.full_hash);
        OA_CHECK(written.resolution->profile.sim_hash == left_out.resolution->profile.sim_hash);
        OA_CHECK(written.resolution->canonical.find("boneyards-entry") == std::string::npos);
    }

    struct Place {
        int32_t x;
        int32_t y;
    };

    for (const std::string_view mode : {"auto", "strip", "button", "none"}) {
        for (const Place place : {Place{497, 8}, Place{0, 0}, Place{505, 414}, Place{172, 377}}) {
            const std::string body = "media:\n  boneyards-entry: {mode: " + std::string(mode) +
                                     ", x: " + std::to_string(place.x) +
                                     ", y: " + std::to_string(place.y) + "}\n";
            const ResolveResult chosen = resolve(profile_text("minimal", body));
            OA_CHECK(chosen.errors.empty() && chosen.resolution.has_value());
            if (!chosen.resolution || !left_out.resolution)
                continue;
            const auto& entry = chosen.resolution->profile.media.boneyards_entry;
            OA_CHECK(entry.mode == mode && entry.x == place.x && entry.y == place.y);
            OA_CHECK(source_of(*chosen.resolution, "media.boneyards-entry.mode") == "profile");
            OA_CHECK(source_of(*chosen.resolution, "media.boneyards-entry.y") == "profile");
            // A view key: the rules every machine shares do not move.
            OA_CHECK(chosen.resolution->profile.sim_hash == left_out.resolution->profile.sim_hash);
            const bool at_baseline = mode == "auto" && place.x == 497 && place.y == 8;
            OA_CHECK(
                (chosen.resolution->profile.full_hash == left_out.resolution->profile.full_hash) ==
                at_baseline
            );
        }
    }
    // The mode alone keeps the place at its baseline, the top right.
    const ResolveResult mode_only =
        resolve(profile_text("minimal", "media:\n  boneyards-entry: {mode: button}\n"));
    OA_CHECK(mode_only.resolution.has_value());
    if (mode_only.resolution) {
        const auto& entry = mode_only.resolution->profile.media.boneyards_entry;
        OA_CHECK(entry.mode == "button" && entry.x == 497 && entry.y == 8);
        OA_CHECK(
            mode_only.resolution->canonical.find(
                "\"boneyards-entry\":{\"mode\":\"button\",\"x\":497,\"y\":8}"
            ) != std::string::npos
        );
    }
    // A place alone keeps the mode at auto.
    const ResolveResult place_only =
        resolve(profile_text("minimal", "media:\n  boneyards-entry: {x: 8, y: 8}\n"));
    OA_CHECK(place_only.resolution.has_value());
    if (place_only.resolution) {
        const auto& entry = place_only.resolution->profile.media.boneyards_entry;
        OA_CHECK(entry.mode == "auto" && entry.x == 8 && entry.y == 8);
    }
    for (const std::string_view body :
         {"media:\n  boneyards-entry: {mode: Strip}\n",
          "media:\n  boneyards-entry: {mode: hidden}\n",
          "media:\n  boneyards-entry: {x: -1, y: 8}\n",
          "media:\n  boneyards-entry: {x: 506, y: 8}\n",
          "media:\n  boneyards-entry: {x: 497, y: 415}\n",
          "media:\n  boneyards-entry: {x: 10.5, y: 8}\n",
          "media:\n  boneyards-entry: {x: left, y: 8}\n"}) {
        const ResolveResult refused = resolve(profile_text("minimal", body));
        OA_CHECK(!refused.resolution && !refused.errors.empty());
    }
    // x and y are one place: either alone is refused.
    for (const std::string_view body :
         {"media:\n  boneyards-entry: {x: 8}\n",
          "media:\n  boneyards-entry: {mode: button, y: 8}\n"}) {
        const ResolveResult half = resolve(profile_text("minimal", body));
        OA_CHECK(!half.resolution && !half.errors.empty());
        if (!half.errors.empty()) {
            OA_CHECK(half.errors.front().message == "x and y must be given together");
            OA_CHECK(half.errors.front().path == "media.boneyards-entry");
        }
    }
    // The corner of earlier builds is no member.
    const ResolveResult unknown =
        resolve(profile_text("minimal", "media:\n  boneyards-entry: {corner: top-left}\n"));
    OA_CHECK(!unknown.resolution && !unknown.errors.empty());
    if (!unknown.errors.empty())
        OA_CHECK(unknown.errors.front().message == "unknown key");
    // A mode written alone says the group is a mapping, not that it is unknown.
    const ResolveResult plain =
        resolve(profile_text("minimal", "media:\n  boneyards-entry: button\n"));
    OA_CHECK(!plain.resolution && !plain.errors.empty());
    if (!plain.errors.empty()) {
        OA_CHECK(plain.errors.front().message == "must be a mapping of mode, x, y");
        OA_CHECK(plain.errors.front().path == "media.boneyards-entry");
    }
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string_view{argv[1]} == "--references")
        return test_references();
    test_canonical_form();
    test_baseline_profile();
    test_single_profile();
    test_list_bindings();
    test_mutator_match();
    test_base_profile();
    test_blocks();
    test_side_names();
    test_comments_and_true();
    test_unimplemented();
    test_refusals();
    test_late_parameter();
    test_weapon_and_side_limits();
    test_author_and_packaging();
    test_overrides();
    test_override_text_and_states();
    test_retired_hack();
    test_description();
    test_package_keys();
    test_bundled_packages();
    test_content_needs();
    test_base_games();
    test_kingdoms_mana_keys();
    test_kingdoms_unit_set();
    test_kingdoms_profile();
    test_kingdoms_registry();
    test_boneyards_entry();
    return oa::test::check_exit_status();
}
