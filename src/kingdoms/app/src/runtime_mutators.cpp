// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutators a match plays: mounting them, checking a save's mod, and noting
// them in the report and the save.

#include "match_setup.hpp"

#ifndef OA_ENGINE_VERSION
#error "OA_ENGINE_VERSION names the engine for a mutator's requirement"
#endif

namespace oa::kingdoms::app {

namespace {

/// Why a run cannot be played, as one line the match start can return.
std::string mutator_reason(const oa::data::mutators::MatchMutatorRun& run) {
    namespace mut = oa::data::mutators;
    if (run.stop == mut::MatchMutatorStop::release_failed)
        return "the mutator layer could not be released";
    if (!run.result.refusal.empty())
        return run.result.refusal;
    // The run lists one outcome per judged mutator. Another length has no
    // slot this reason can name.
    if (run.result.mutators.size() != run.judged.size())
        return "the mutators did not apply";
    const std::size_t count = run.judged.size();
    for (std::size_t index = 0; index != count; ++index) {
        if (run.result.mutators[index].outcome == mut::Outcome::applied)
            continue;
        const std::string& id = run.judged[index].manifest.id.empty()
                                    ? run.result.mutators[index].id
                                    : run.judged[index].manifest.id;
        if (run.result.mutators[index].message.empty())
            return id + " did not apply";
        return id + ": " + run.result.mutators[index].message;
    }
    return "the mutators did not apply";
}

} // namespace

namespace match_calls {

std::string mount_match_mutators(
    AssetStore& store,
    Setup& setup,
    const std::vector<oa::data::mutators::ResolvedMutator>& chosen,
    const std::filesystem::path& mutators_folder,
    std::optional<uint32_t> seed,
    const LiveBattle* live,
    bool& mounted,
    bool no_mutators
) {
    namespace mut = oa::data::mutators;
    mounted = false;
    std::vector<mut::ResolvedMutator> playing = chosen;
    std::filesystem::path folder = mutators_folder;
    if (folder.empty()) {
        folder = oa::platform::preferences::default_user_folder() / "Kingdoms" /
                 std::string(oa::data::mutator_library::mutators_folder_name);
    }
    if (no_mutators)
        playing.clear();
    else if (live != nullptr && live->resume) {
        oa::data::save_bank::Bank* bank = live->resume->get();
        const std::optional<std::string> saved = oa::data::saves::save_read_mutators(bank);
        oa::data::save_bank::bank_open_account(bank, "Summary");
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
        mut::PipelineInput input;
        input.check_integrity = false;
        input.mod.id = std::string(oa::data::mod_profile::kingdoms_base_game_id);
        input.mod.game = input.mod.id;
        input.engine_version = OA_ENGINE_VERSION;
        // Left unset, the pipeline uses the layout in force. The layout
        // module is the other game's, so this start does not name it.
        input.seed = seed ? static_cast<uint64_t>(*seed) : 1;
        input.mutators.reserve(list.size());
        for (const mut::ResolvedMutator& one : list) {
            mut::PipelineMutator item;
            item.package = one.package_folder;
            item.manifest = one.manifest;
            item.options = one.options;
            item.clashes = one.clashes;
            input.mutators.push_back(std::move(item));
        }
        return input;
    };
    const mut::MatchMutatorRun run = mut::run_match_mutators(store, playing, prepare);
    if (!run.ok) {
        if (store.mutator_layer_mounted())
            static_cast<void>(store.unmount_mutator_layer());
        return mutator_reason(run);
    }
    setup.mutator_loadout = run.canonical;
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

void note_played_mutators(
    Setup& setup,
    std::ostream& out,
    const std::filesystem::path& mutators_folder,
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
        if (!mutators_folder.empty()) {
            const std::filesystem::path save =
                mutators_folder.parent_path() / "SavedGames" / "mutators.tak";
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
