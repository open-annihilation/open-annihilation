// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The interface language: the speech line settings show, the language packs
// this game offers, changing the language, and the window's display.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

namespace {

// Shared settings cannot include this game. The speech line names the
// language the sound device loads its voices in. It changes when the player
// accepts a language, not while the list is open.
const char* speech_for(const char* /*choice*/) {
    const char* word = ui::language::active_word();
    // A pack's own speech line is what the row shows, including a language
    // the installation did not ship, which has no speech-folder row.
    if (ui::language::pack_active())
        return ui::language::speech_line(word);
    if (!ui::language::speech_present(word))
        return ui::language::speech_line("english");
    return ui::language::speech_line(word);
}

void register_language_hooks() {
    settings::set_kingdoms_language_hooks({speech_for});
}

} // namespace

namespace runtime_calls {

void change_interface_language(Runtime& runtime, const std::string& choice) {
    runtime.options.set_text("", oa::ui::engine_settings::key::language, choice);
    follow_interface_language(runtime);
}

void follow_interface_language(Runtime& runtime) {
    show_interface_language(runtime);
    runtime.sound->set_language(runtime.options.language());
    runtime.pending.push_back("Interface language " + std::string(ui::language::active_word()));
    runtime.note_help = true;
    if (runtime.battle)
        set_battle_language(*runtime.battle, *runtime.store, runtime.options.language().c_str());
    if (!runtime.menu || runtime.showing_battle || runtime.in_setup || runtime.in_multiplayer)
        return;
    const auto rebuild = [&](std::shared_ptr<MenuInput>& menu, bool main) {
        const MenuEvent pointer{MenuEvent::Kind::move, menu->pointer_x(), menu->pointer_y()};
        menu = std::make_shared<MenuInput>(
            main ? runtime.root : runtime.panel_root,
            nullptr,
            main ? runtime.panels.get() : nullptr,
            runtime.sound.get()
        );
        if (runtime.options_installed && !runtime.binding)
            menu->enable_options();
        (void)menu->handle(pointer);
    };
    rebuild(runtime.menu, !runtime.covered_menu);
    if (runtime.covered_menu)
        rebuild(runtime.covered_menu, true);
}

void set_language_choice(void* context, std::string_view choice) {
    Runtime& runtime = *static_cast<Runtime*>(context);
    // With no language stored the settings show the default, which is not a
    // choice: the installation's own word stays until the player makes one.
    const settings::ProfileSettings* const profile = game_switch::switch_hooks().settings;
    const bool system_default =
        profile != nullptr && oa::data::languages::names_system(profile->defaults.language);
    if (oa::ui::engine_settings::stored_language(
            runtime.options.preference_entries(), system_default
        ) == choice)
        return;
    // The screens over the game read the shared words, which the shell keeps.
    if (const auto& hooks = game_switch::switch_hooks(); hooks.show_language != nullptr)
        hooks.show_language(hooks.context, choice);
    change_interface_language(runtime, std::string(choice));
}

void show_command_language(const Runtime& runtime) {
    const auto& hooks = game_switch::switch_hooks();
    const char* const word = ui::language::command_word(runtime.interface_language);
    if (hooks.show_language == nullptr || word == nullptr)
        return;
    if (const auto* language = oa::data::languages::find_by_game_name(word))
        hooks.show_language(hooks.context, language->tag);
}

} // namespace runtime_calls

/// Offers the language packs this game can use. A pack that names only
/// Total Annihilation is left out. A pack whose letters are not in the
/// code page is reported and left out. A mod's pack is offered before the
/// player's, so its wording wins. Each accepted manifest becomes a language
/// this run can choose.
void offer_language_packs(const Runtime& runtime) {
    std::vector<std::filesystem::path> folders;
    if (!runtime.mod_folder.empty())
        folders.push_back(
            runtime.mod_folder / std::string(oa::data::languages::mod_languages_folder)
        );
    folders.push_back(
        unnamed_user_folder(runtime.launch ? runtime.launch->preferences_file : std::nullopt) /
        std::string(oa::data::languages::player_languages_folder)
    );
    std::vector<oa::data::languages::OfferedLanguagePack> kept;
    oa::data::languages::offer_language_packs(
        folders,
        oa::platform::kingdoms().id,
        [&](oa::data::languages::OfferedLanguagePack offered, std::string& failure) {
            failure = ui::language::pack_refusal(offered.pack);
            if (!failure.empty())
                return false;
            kept.push_back(std::move(offered));
            return true;
        }
    );
    std::vector<oa::data::languages::LanguageEntry> entries;
    std::vector<const oa::data::languages::LanguagePack*> bound;
    std::vector<std::string> names;
    for (const auto& loaded : kept) {
        entries.push_back(oa::data::languages::entry_of(loaded.pack.manifest()));
        bound.push_back(&loaded.pack);
        names.push_back(oa::platform::path_to_utf8(loaded.folder));
    }
    oa::data::languages::set_pack_languages(entries, {});
    ui::language::bind_packs(bound, names);
}

/// The command line wins, then a shared choice this game shows, then the
/// stored interface word. Packs are read first, so a pack can add a language
/// the installation did not ship. The shared choice is not rewritten.
settings::MenuDisplay window_display(const Runtime& runtime) {
    auto display = runtime.oa_screens->display();
    const bool playing = runtime.showing_battle && !runtime.paused &&
                         !runtime.oa_screens->modal() &&
                         !(runtime.battle && battle_menu_open(*runtime.battle));
    display.framed = display.framed || !playing;
    return display;
}

void show_interface_language(Runtime& runtime) {
    register_language_hooks();
    offer_language_packs(runtime);
    std::string shared_store;
    const char* shared = nullptr;
    const auto loaded = runtime.options.preference_entries();
    const auto found = loaded.find("open-annihilation.language");
    if (found != loaded.end()) {
        shared_store = found->second;
        shared = shared_store.c_str();
    }
    const auto stored = runtime.options.text("InterfaceOptions", "Language");
    const char* word = ui::language::resolve_run(
        runtime.interface_language.c_str(), shared, stored ? stored->c_str() : nullptr
    );
    if (runtime.options.language() != word)
        runtime.options.set_text("InterfaceOptions", "Language", word);
    ui::language::bind_word(word);
    runtime_calls::show_command_language(runtime);
    if (runtime.store) {
        ui::language::scan_speech(*runtime.store);
        ui::language::bind_files(runtime.store.get());
    }
}

} // namespace oa::kingdoms::app
