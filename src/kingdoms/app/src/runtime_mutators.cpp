// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutators a match plays: mounting them, checking a save's mod, and noting
// them in the report and the save.

#include "match_setup.hpp"
#include "package_checks.hpp"

#include "menu_controls.hpp"

#include "oa/app/mutators_memory/questions.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/mod_profile/games.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/data/mutators/match_apply.hpp"
#include "oa/data/mutators/pipeline.hpp"
#include "oa/data/save_bank/bank.hpp"
#include "oa/data/saves/save_mod.hpp"
#include "oa/data/saves/save_mutators.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/data/defs_canbuild.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <system_error>
#include <vector>

#ifndef OA_ENGINE_VERSION
#error "OA_ENGINE_VERSION names the engine for a mutator's requirement"
#endif

namespace oa::kingdoms::app {

oa::data::mutators::PipelineInput mutator_input(
    std::span<const oa::data::mutators::ResolvedMutator> list,
    std::string_view id,
    std::string_view version,
    uint32_t seed
) {
    namespace mut = oa::data::mutators;
    mut::PipelineInput input;
    input.check_integrity = false;
    input.mod.game = oa::data::mod_profile::kingdoms_base_game_id;
    input.mod.id = id.empty() ? std::string_view(input.mod.game) : id;
    input.mod.version = version;
    input.engine_version = OA_ENGINE_VERSION;
    input.seed = seed;
    input.mutators.reserve(list.size());
    for (const auto& one : list)
        input.mutators.push_back(mut::pipeline_mutator(one));
    return input;
}

namespace match_calls {

std::string mount_match_mutators(
    AssetStore& store,
    Setup& setup,
    const std::vector<oa::data::mutators::ResolvedMutator>& chosen,
    const std::filesystem::path& mutators_folder,
    std::optional<uint32_t> seed,
    LiveBattle* live,
    bool& mounted,
    bool no_mutators
) {
    namespace mut = oa::data::mutators;
    mounted = false;
    std::vector<mut::ResolvedMutator> playing = chosen;
    std::filesystem::path folder = mutators_folder;
    if (folder.empty()) {
        folder = oa::platform::preferences::default_user_folder() /
                 std::string(oa::data::mutator_library::mutators_folder_name);
    }
    if (no_mutators)
        playing.clear();
    else if (setup.recorded || (live != nullptr && live->resume)) {
        std::optional<std::string> saved;
        if (setup.recorded) {
            const auto& recorded = setup.recorded->watch().mutators;
            saved = recorded.loadout;
            seed = recorded.seed;
        } else {
            oa::data::save_bank::Bank* bank = live->resume->get();
            saved = oa::data::saves::save_read_mutators(bank);
            oa::data::save_bank::bank_open_account(bank, "Summary");
        }
        playing.clear();
        if (saved && !saved->empty()) {
            std::string error;
            const std::optional<mut::Loadout> loadout = mut::parse_loadout(*saved, &error);
            if (!loadout)
                return error.empty() ? std::string{"the saved mutators cannot be read"} : error;
            const std::optional<std::vector<mut::ResolvedMutator>> resolved =
                mut::resolve_loadout(*loadout, folder, &error);
            if (!resolved)
                return error.empty() ? std::string{"the saved mutators cannot be read"} : error;
            playing = *resolved;
        }
    }
    if (playing.empty()) {
        if (store.mutator_layer_mounted() && !store.unmount_mutator_layer())
            return "the mutator layer could not be released";
        return {};
    }
    const auto prepare = [&](std::span<const mut::ResolvedMutator> list) {
        const auto& mod = setup.saved_mod;
        return mutator_input(
            list,
            mod ? std::string_view(mod->id) : std::string_view{},
            mod ? std::string_view(mod->version) : std::string_view{},
            seed.value_or(1)
        );
    };
    const mut::MatchMutatorRun run = mut::run_match_mutators(store, playing, prepare);
    if (!run.ok) {
        if (store.mutator_layer_mounted())
            static_cast<void>(store.unmount_mutator_layer());
        if (live && !live->resume && run.stop != mut::MatchMutatorStop::release_failed)
            live->mutator_stops = oa::app::mutators_memory::stops_of(run);
        return mut::mutator_run_refusal(run);
    }
    setup.mutator_loadout = run.canonical;
    setup.mutators = std::move(playing);
    mounted = store.mutator_layer_mounted();
    return {};
}

std::string check_saved_mod(
    oa::data::save_bank::Bank& bank, const std::optional<oa::data::saves::SavedMod>& playing
) {
    const std::optional<oa::data::saves::SavedMod> saved = oa::data::saves::save_read_mod(&bank);
    oa::data::save_bank::bank_open_account(&bank, "Summary");
    if (!saved || saved == playing)
        return {};
    const std::string named = saved->name.empty() ? saved->id : saved->name;
    return "This save was played with the mod " + named +
           ", which is not installed for this game. Start with that mod to load it.";
}

void play_by_profile(Setup& setup, const oa::data::mod_profile::ModProfile* profile) {
    setup.mod_rules = profile ? profile->rules : oa::data::match_rules::MatchRules{};
    setup.host_stays_watching = profile && profile->network.host_stays_as_watcher.enabled;
    setup.saved_mod = played_mod_of(profile);
    setup.commands.state.rules = &setup.mod_rules;
    const bool gifts_count = !setup.mod_rules.economy.stats_exclude_shared_income.enabled;
    setup.commands.state.sharing.gifts_count = gifts_count;
    setup.session.gifts_count = gifts_count;
    setup.structure_gifts.reset();
    if (setup.mod_rules.sharing.structure_gift_rate_limit.enabled)
        setup.structure_gifts = std::make_unique<oa::sim::structure_gifts::StructureGiftState>();
    setup.feature_objects.airborne_wrecks_fall = setup.mod_rules.units.airborne_wrecks_fall.enabled;
    if (const auto& pool = setup.mod_rules.weapons.projectile_pool; pool.enabled) {
        const auto shots = static_cast<std::size_t>(pool.shots);
        setup.larger_shots.assign(shots, {});
        setup.shots.shots.larger = setup.larger_shots;
        setup.hail_sprays.resize(shots);
        setup.flames.resize(shots);
        setup.waves.resize(shots);
    }
    if (profile && profile->kingdoms) {
        setup.search_budget = profile->kingdoms->limits.path_search_budget;
        setup.menu_entries = profile->kingdoms->limits.build_list_entries;
    }
}

std::optional<oa::data::saves::SavedMod>
played_mod_of(const oa::data::mod_profile::ModProfile* profile) {
    if (!profile)
        return std::nullopt;
    const auto hash = oa::base::sha256::to_hex(profile->sim_hash);
    return oa::data::saves::SavedMod{
        profile->id, profile->name, profile->version, std::string(hash.data(), hash.size())
    };
}

void note_played_mutators(
    Setup& setup,
    std::ostream& out,
    const std::filesystem::path& user_folder,
    const LiveBattle* live,
    bool named
) {
    const data::defs_units::LoadedUnit* unit =
        data::defs_units::find_by_unitname(&setup.types, "ARAKING");
    if (unit == nullptr)
        return;
    // A unit without a first weapon, or a slot past the weapon table, has no
    // range to report.
    const oa_ref32 slot = unit->def.weapon_1;
    if (slot == 0 || slot > setup.types.weapons.size())
        return;
    const int32_t range = setup.types.weapons[static_cast<std::size_t>(slot) - 1].weapon.range;
    const data::defs_canbuild::BuilderMenu* menu =
        data::defs_canbuild::find_menu(&setup.active_types.menus, "ARAKING");
    if (menu == nullptr)
        return;
    std::optional<double> priority;
    std::string first;
    const std::size_t count = menu->count;
    for (std::size_t index = 0; index != count; ++index) {
        const data::defs_canbuild::MenuEntry& entry =
            setup.active_types.menus.entries[static_cast<std::size_t>(menu->begin) + index];
        if (first.empty())
            first = entry.unitname;
        if (same_name(entry.unitname, "ARAWALL"))
            priority = entry.priority;
    }
    if (!priority)
        return;
    if (first.empty())
        return;
    out << "Mutators: ARAKING weapon 1 range " << range << ", first " << first
        << ", ARAKING/ARAWALL priority " << *priority << ", loadout " << setup.mutator_loadout;
    const bool write_save = live == nullptr && named;
    if (write_save) {
        if (!user_folder.empty()) {
            const std::filesystem::path save = user_folder / "SavedGames" / "mutators.tak";
            std::error_code error;
            std::filesystem::create_directories(save.parent_path(), error);
            if (!error) {
                const std::string text = oa::platform::path_to_utf8(save);
                if (write_battle_save(setup, text.c_str()))
                    out << ", save " << text;
            }
        }
    }
    out << '\n';
}

} // namespace match_calls

} // namespace oa::kingdoms::app
