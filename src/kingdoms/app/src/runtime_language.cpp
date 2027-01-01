// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The interface language: the speech line settings show, the language packs
// this game offers, changing the language, and the window's display.

#include "language_fonts.hpp"
#include "runtime_calls.hpp"

#include "oa/app/shell/language_packs.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/languages/language_pack.hpp"
#include "oa/data/languages/translation.hpp"

#include <algorithm>
#include <memory>

namespace oa::kingdoms::app {

namespace {

/// Tells whether a pack holds texts of Kingdoms, not of Total Annihilation alone.
bool names_kingdoms(const oa::app::LoadedLanguagePack& loaded) {
    const auto& games = loaded.pack.manifest().supported_games;
    return games.empty() || std::ranges::find(games, oa::platform::kingdoms().id) != games.end();
}

/// The packs whose faces a language is drawn in.
using FontPacks = std::vector<const oa::app::LoadedLanguagePack*>;

/// Adds the packs of a language and of its fallbacks.
void add_font_packs(
    FontPacks& used, const LoadedPacks& packs, const oa::data::languages::Language& shown
) {
    const auto chain = oa::data::languages::fallback_chain(shown);
    for (const auto* language : chain.view())
        for (const auto& loaded : packs)
            if (oa::data::languages::find_by_tag(loaded->pack.manifest().tag) == language)
                used.push_back(loaded.get());
}

/// Puts the fonts and the picture captions of the packs of the language shown, and of its
/// fallbacks, in effect.
void show_pack_fonts(const LoadedPacks& packs) {
    const auto* const shown = oa::data::languages::find_by_game_name(ui::language::active_word());
    if (shown == nullptr)
        return;
    FontPacks used;
    add_font_packs(used, packs, *shown);
    oa::data::languages::PictureCaptions captions;
    for (const auto* loaded : used)
        if (names_kingdoms(*loaded))
            captions.add_missing(loaded->pack.pictures());
    show_language_pictures(std::move(captions));
    show_language_fonts(
        oa::app::gather_language_fonts(used),
        {.whole = ui::language::modern_fonts_shown(),
         .least_ideograph_size = oa::app::least_ideograph_size(*shown)}
    );
}

/// Reads the packs of the mod and of the player that have words this game can show.
LoadedPacks read_packs(const Runtime& runtime) {
    std::vector<std::filesystem::path> folders;
    if (!runtime.mod_folder.empty())
        folders.push_back(
            runtime.mod_folder / std::string(oa::data::languages::mod_languages_folder)
        );
    folders.push_back(
        unnamed_user_folder(runtime.launch ? runtime.launch->preferences_file : std::nullopt) /
        std::string(oa::data::languages::player_languages_folder)
    );
    LoadedPacks packs;
    // Every game's packs are read: one for Total Annihilation alone may hold
    // the words of the screens both games share.
    for (const auto& folder : folders)
        oa::app::read_language_packs_for(folder, packs, nullptr, {}, ui::language::pack_refusal);
    std::erase_if(packs, [](const auto& loaded) {
        return !names_kingdoms(*loaded) && !loaded->has_interface;
    });
    return packs;
}

/// Gives the Boneyards' screens, which ask for a text's translation in either game, a pack's
/// wording of it; null leaves the words the screen has.
const char* boneyards_wording(void* /*context*/, const char* text) {
    const char* const packed = data::languages::pack_wording(text);
    return packed == text ? nullptr : packed;
}

oa::data::languages::TranslationHooks boneyards_hooks() {
    oa::data::languages::TranslationHooks hooks;
    hooks.translate = boneyards_wording;
    return hooks;
}

} // namespace

namespace runtime_calls {

const char* installation_speech() {
    const char* word = ui::language::active_word();
    // A pack's own speech line is what the row shows, including a language
    // the installation did not ship, which has no speech-folder row.
    if (ui::language::pack_active())
        return ui::language::speech_line(word);
    if (!ui::language::speech_present(word))
        return ui::language::speech_line("english");
    return ui::language::speech_line(word);
}

void forget_language_hooks() {
    // Total Annihilation may have installed its own since.
    if (oa::data::languages::translation_hooks() == boneyards_hooks())
        oa::data::languages::set_translation_hooks({});
}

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
            main && runtime.demo,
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
    const settings::ProfileSettings* const profile = runtime.services.settings;
    const bool system_default =
        profile != nullptr && oa::data::languages::names_system(profile->defaults.language);
    if (oa::ui::engine_settings::stored_language(
            runtime.options.preference_entries(), system_default
        ) == choice)
        return;
    // The screens over the game read the shared words, which the shell keeps.
    runtime.services.show_language(choice);
    change_interface_language(runtime, std::string(choice));
}

void show_command_language(const Runtime& runtime) {
    const char* const word = ui::language::command_word(runtime.interface_language);
    if (word == nullptr)
        return;
    if (const auto* language = oa::data::languages::find_by_game_name(word))
        runtime.services.show_language(language->tag);
}

} // namespace runtime_calls

LoadedPacks offer_language_packs(const Runtime& runtime) {
    LoadedPacks packs = read_packs(runtime);
    // The first pack of a tag names the language, and Kingdoms' own come first.
    std::ranges::stable_partition(packs, [](const auto& loaded) {
        return names_kingdoms(*loaded);
    });
    std::vector<const oa::data::languages::LanguagePack*> bound;
    std::vector<std::string> names;
    // A later pack's words replace an earlier one's, and the first pack here wins.
    std::vector<std::filesystem::path> with_words;
    for (const auto& loaded : packs) {
        if (loaded->has_interface)
            with_words.insert(with_words.begin(), loaded->folder);
        if (!names_kingdoms(*loaded))
            continue;
        bound.push_back(&loaded->pack);
        names.push_back(oa::platform::path_to_utf8(loaded->folder));
    }
    oa::data::languages::set_pack_languages(oa::app::installed_entries({&packs}), {});
    ui::language::bind_packs(bound, names);
    runtime.services.show_pack_words(with_words);
    return packs;
}

void preview_language_fonts(const Runtime& runtime, std::string_view tag) {
    const LoadedPacks packs = read_packs(runtime);
    FontPacks used;
    for (const auto* const language :
         {oa::data::languages::find_by_tag(tag),
          oa::data::languages::find_by_game_name(ui::language::active_word())})
        if (language != nullptr)
            add_font_packs(used, packs, *language);
    show_language_fonts(oa::app::gather_language_fonts(used), shown_writing());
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
    if (runtime.live_bench) {
        // No frame waits for another or for the display.
        constexpr uint32_t uncapped = 1'000'000;
        display.frame_rate = uncapped;
        display.sync = false;
    }
    return display;
}

void show_interface_language(Runtime& runtime) {
    // The shared screens ask for a pack's words through these.
    oa::data::languages::set_translation_hooks(boneyards_hooks());
    runtime.oa_screens->details.speech = runtime_calls::installation_speech;
    const auto packs = offer_language_packs(runtime);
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
    show_pack_fonts(packs);
    // The shell chose the shared words before it knew this game's packs.
    if (shared != nullptr && !packs.empty())
        runtime.services.show_language(shared_store);
    runtime_calls::show_command_language(runtime);
    if (runtime.store) {
        ui::language::scan_speech(*runtime.store);
        ui::language::bind_files(runtime.store.get());
    }
}

} // namespace oa::kingdoms::app
