// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whether the data a game is playing is one the Boneyards launches and
// reports (boneyards_data.hpp).
#include "boneyards_data.hpp"

#include "oa/data/languages/interface_text.hpp"

#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace oa::app {
namespace {

namespace profiles = oa::data::mod_profile;

DataFactsSource g_source = nullptr;
void* g_source_context = nullptr;

/// The simulation hash a profile resolves to, or nothing when it does not.
///
/// @param text the profile's bytes
/// @param name the name its diagnostics use
/// @param options the settings and overrides it resolves with
/// @return the hash; nothing when the profile is refused
std::optional<oa::base::sha256::Digest> simulation_hash(
    std::string_view text, std::string_view name, const profiles::ResolveOptions& options
) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(text.data());
    const profiles::ResolveResult result =
        profiles::resolve_profile(std::span<const uint8_t>(bytes, text.size()), name, options);
    if (!result.resolution)
        return std::nullopt;
    return result.resolution->profile.sim_hash;
}

DataVerdict allowed_verdict() noexcept {
    return DataVerdict{true, nullptr};
}

/// A refusal with one of the Boneyards' sentences, in the player's language.
///
/// @param english the sentence's English
/// @return the verdict; its message stays until the next such refusal
DataVerdict refused_with(const char* english) {
    static std::string said;
    said = std::string(oa::data::languages::interface_text(english));
    return DataVerdict{false, said.c_str()};
}

/// The profile id the facts name, from the field or from an `id:` line.
///
/// @param facts what is known about the data
/// @return the id; empty when none is named
std::string named_profile_id(const DataFacts& facts) {
    if (!facts.profile_id.empty())
        return facts.profile_id;
    std::string_view text = facts.profile_text;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t end = text.find('\n', at);
        const std::size_t stop = end == std::string_view::npos ? text.size() : end;
        std::string_view line = text.substr(at, stop - at);
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        constexpr std::string_view key = "id:";
        if (line.size() >= key.size() && line.substr(0, key.size()) == key) {
            std::string_view value = line.substr(key.size());
            while (!value.empty() && (value.front() == ' ' || value.front() == '\t'))
                value.remove_prefix(1);
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                value = value.substr(1, value.size() - 2);
            return std::string(value);
        }
        if (end == std::string_view::npos)
            break;
        at = end + 1;
    }
    return {};
}

/// A profile other than the Boneyards' own, or a mod folder with no profile.
///
/// @param facts what is known about the data
/// @return true when the match is not plain 3.1c or the Boneyards' own files
bool foreign_mod(const DataFacts& facts) {
    const std::string id = named_profile_id(facts);
    if (facts.options.game == profiles::base_game_id && id == "boneyards")
        return false;
    if (!id.empty())
        return true;
    return facts.mod_folder;
}

} // namespace

DataVerdict boneyards_data_verdict(const DataFacts& facts, DataUse use) {
    const auto game = facts.options.game;
    const bool kingdoms = game == profiles::kingdoms_base_game_id;
    const char* mod = kingdoms ? "Switch your mod off. The War Room launches and reports battles "
                                 "only on Kingdoms and The Iron Plague."
                               : kBoneyardsDataRefusal;
    const char* developer = kingdoms ? "Developer Mode changes the rules of this battle. Turn "
                                       "Developer Mode off in Settings › Developer."
                                     : kBoneyardsDeveloperRefusal;
    const char* enhanced =
        kingdoms ? "Turn Enhanced Mode off to play in the War Room." : kBoneyardsEnhancedRefusal;
    if (!facts.stock_file.empty()) {
        // Kept until the next verdict, which the console reads at once.
        static std::string named;
        named = std::string(
            oa::data::languages::interface_text(
                kingdoms ? "{file} in {folder} is not one of Kingdoms' own files. Leave the War "
                           "Room and repair it in Settings › Game Content."
                         : "{file} in {folder} is not Total Annihilation's own. The Boneyards "
                           "launches and reports games only on Total Annihilation's own files. "
                           "Leave the Boneyards and repair it in Settings › Game Content."
            )
        );
        for (const auto& [token, value] :
             {std::pair<std::string_view, std::string_view>{"{file}", facts.stock_file},
              std::pair<std::string_view, std::string_view>{"{folder}", facts.stock_folder}}) {
            const std::size_t mark = named.find(token);
            if (mark != std::string::npos)
                named.replace(mark, token.size(), value);
        }
        return DataVerdict{false, named.c_str()};
    }
    if (facts.unreadable)
        return refused_with(
            kingdoms ? "The War Room could not check the game files and rules." : mod
        );
    // A profile other than the Boneyards' own, a mod folder with no profile,
    // or a mutator is refused even when the simulation hash matches.
    if (foreign_mod(facts))
        return refused_with(mod);
    if (facts.mutator_count > 0)
        return refused_with(kBoneyardsMutatorRefusal);
    if (facts.enhanced_mode)
        return refused_with(enhanced);
    profiles::ResolveOptions base_options{};
    base_options.game = game;
    base_options.accept_unimplemented_hacks = facts.options.accept_unimplemented_hacks;
    // The engine's simulation_hash is the profile in play, with every
    // Developer Mode override that changes the simulation already applied.
    if (!facts.run_sim_hash.empty()) {
        const std::string base_text = profiles::base_game_profile_text(game);
        const std::optional<oa::base::sha256::Digest> base =
            simulation_hash(base_text, game, base_options);
        if (!base)
            return refused_with(mod);
        const std::string plain = profiles::digest_text(*base);
        const std::string& enhanced_off = facts.run_sim_hash_enhanced_off.empty()
                                              ? facts.run_sim_hash
                                              : facts.run_sim_hash_enhanced_off;
        // A Boneyards battle room opens with Enhanced Mode Off, whatever the
        // menu chose, so a launch plays the rules without it.
        const std::string& played = use == DataUse::launch ? enhanced_off : facts.run_sim_hash;
        if (played == plain)
            return allowed_verdict();
        // The Boneyards' own profile changed the simulation.
        if (!named_profile_id(facts).empty())
            return refused_with(mod);
        // With no mod, what Enhanced Mode leaves changed is Developer Mode's.
        if (enhanced_off != plain)
            return refused_with(developer);
        return refused_with(enhanced);
    }
    profiles::ResolveOptions options = facts.options;
    if (!facts.developer_mode)
        options.overrides.clear();
    // No profile and no override plays 3.1c. Core Contingency and Battle
    // Tactics are archives on that install; they add no profile.
    if (facts.profile_text.empty() && !facts.shipped_sim_hash && options.overrides.empty())
        return allowed_verdict();

    const std::string base_text = profiles::base_game_profile_text(game);
    const std::optional<oa::base::sha256::Digest> base =
        simulation_hash(base_text, game, base_options);
    if (!base)
        return refused_with(mod);

    std::optional<oa::base::sha256::Digest> played{};
    if (options.overrides.empty() && facts.shipped_sim_hash)
        played = facts.shipped_sim_hash;
    else if (options.overrides.empty())
        played = simulation_hash(
            facts.profile_text, facts.profile_name.empty() ? "profile" : facts.profile_name, options
        );
    else if (facts.profile_text.empty())
        played = simulation_hash(base_text, game, options);
    else
        played = simulation_hash(
            facts.profile_text, facts.profile_name.empty() ? "profile" : facts.profile_name, options
        );
    if (!played || *played != *base)
        return refused_with(kingdoms && !options.overrides.empty() ? developer : mod);
    return allowed_verdict();
}

void boneyards_set_data_facts_source(DataFactsSource source, void* context) noexcept {
    g_source = source;
    g_source_context = context;
}

DataVerdict boneyards_current_data_verdict(DataUse use) {
    if (g_source == nullptr)
        return allowed_verdict();
    return boneyards_data_verdict(g_source(g_source_context), use);
}

const char* boneyards_data_refusal_message() noexcept {
    return kBoneyardsDataRefusal;
}

} // namespace oa::app
