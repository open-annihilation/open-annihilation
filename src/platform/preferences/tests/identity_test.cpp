// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's record, stated as the values themselves. A wrong value
// in the record fails here. The application's record and Kingdoms' record are
// stated the same way.
#include "oa/platform/preferences/identity.hpp"

#include <cstddef>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

void require(bool value, const std::source_location where = std::source_location::current()) {
    if (!value)
        throw std::runtime_error(
            std::string(where.file_name()) + ":" + std::to_string(where.line()) +
            ": identity check failed"
        );
}

void require_text(std::string_view value, std::string_view literal) {
    require(value == literal);
}

void require_views(
    std::span<const std::string_view> values, std::span<const std::string_view> literals
) {
    require(values.size() == literals.size());
    for (std::size_t index = 0; index < literals.size(); ++index)
        require(values[index] == literals[index]);
}

bool names_role(
    const oa::platform::GameIdentity& game, oa::platform::ArchiveRole role, std::string_view literal
) {
    for (const oa::platform::ArchiveEntry& entry : game.archives) {
        if (entry.role == role && entry.name == literal)
            return true;
    }
    return false;
}

} // namespace

void test_total_annihilation_record() {
    const oa::platform::GameIdentity& game = oa::platform::total_annihilation();
    require_text(game.id, "totala");
    require_text(game.name, "Total Annihilation");
    require_text(game.profile_id, "ta-3.1c");
    require_text(game.profile_name, "Total Annihilation");
    require_text(game.letters, "TA");
    require(oa::platform::steam_app_number(game) == 298030);
    require_text(oa::platform::store_text(game, oa::platform::Store::steam), "298030");
    require(oa::platform::store_text(game, oa::platform::Store::gog).empty());
    require(game.store_ids.size() == 1);
    require_text(game.marker_file, "totala1.hpi");
    require(game.marker_files.size() == 1);
    require_text(game.marker_files[0], "totala1.hpi");
    require(std::string(oa::platform::marker_file_c_str()) == "totala1.hpi");

    require(game.required_files.size() == 4);
    require_text(game.required_files[0].directory, "guis");
    require_text(game.required_files[0].name, "mainmenu.gui");
    require(game.required_files[1].directory.empty());
    require_text(game.required_files[1].name, "palettes/palette.pal");
    require_text(game.required_files[2].directory, "gamedata");
    require_text(game.required_files[2].name, "sidedata.tdf");
    require_text(game.required_files[3].directory, "gamedata");
    require_text(game.required_files[3].name, "sound.tdf");

    const oa::platform::ContentPlan plan = oa::platform::plan_content(game);
    require_text(plan.revision_archive, "rev31.GP3");
    require_text(plan.ccx_pattern, "*.CCX");
    require_text(plan.ufo_pattern, "*.UFO");
    require_text(plan.hpi_pattern, "*.HPI");
    require(plan.hpi_limit == 10);
    require_text(plan.disc_pattern, "*.hpi");
    require(game.archives.size() == 11);
    require(names_role(game, oa::platform::ArchiveRole::marker, "totala1.hpi"));
    require(names_role(game, oa::platform::ArchiveRole::campaign, "totala2.hpi"));
    require(names_role(game, oa::platform::ArchiveRole::base, "totala3.hpi"));
    require(names_role(game, oa::platform::ArchiveRole::base, "totala4.hpi"));
    require(names_role(game, oa::platform::ArchiveRole::base, "worlds.hpi"));
    require(names_role(game, oa::platform::ArchiveRole::update, "rev31.gp3"));
    require_text(
        oa::platform::archive_name(game, oa::platform::ArchiveRole::marker), "totala1.hpi"
    );
    require_text(
        oa::platform::archive_name(game, oa::platform::ArchiveRole::campaign), "totala2.hpi"
    );
    require_text(oa::platform::archive_name(game, oa::platform::ArchiveRole::update), "rev31.gp3");

    require(game.expansions.size() == 2);
    require_text(game.expansions[0].id, "core-contingency");
    require_text(game.expansions[0].name, "Core Contingency");
    require(game.expansions[0].marker_files.empty());
    require(game.expansions[0].store_ids.empty());
    require(game.expansions[0].mission_prefix.empty());
    const std::string_view core[]{"ccdata.ccx", "ccmaps.ccx", "ccmiss.ccx"};
    require_views(game.expansions[0].archives, core);
    require_text(game.expansions[1].id, "battle-tactics");
    require_text(game.expansions[1].name, "Battle Tactics");
    const std::string_view tactics[]{"btdata.ccx", "btmaps.ccx"};
    require_views(game.expansions[1].archives, tactics);
    require_text(game.expansions[1].mission_prefix, "tactics");
    require(game.expansions[1].mission_last_digit == '8');
    require_text(game.expansions[1].mission_extension, ".hpi");

    const std::string_view extras[]{".ufo", ".ccx", ".hpi", ".gp3"};
    require_views(game.extra_extensions, extras);
    const std::string_view archive_extensions[]{".hpi", ".ufo", ".ccx"};
    require_views(game.archive_extensions, archive_extensions);
    require_text(game.music_folder, "music");
    const std::string_view music[]{".mp3", ".ogg", ".wav", ".flac"};
    require_views(game.music_extensions, music);
    require_text(game.movies_folder, "data");
    require_text(game.movie_extension, ".zrb");
    require_text(game.settings_section, "Total Annihilation");
    require_text(game.settings_skirmish_section, "Total Annihilation\\Skirmish");

    require(game.languages.size() == 6);
    require_text(game.languages[0].tag, "en");
    require_text(game.languages[0].endonym, "English");
    require_text(game.languages[0].english_name, "English");
    require_text(game.languages[0].game_name, "English");
    require_text(game.languages[1].tag, "de");
    require_text(game.languages[1].endonym, "Deutsch");
    require_text(game.languages[1].english_name, "German");
    require_text(game.languages[1].game_name, "German");
    require_text(game.languages[2].tag, "es");
    require_text(game.languages[2].endonym, "Espa\xC3\xB1ol");
    require_text(game.languages[2].english_name, "Spanish");
    require_text(game.languages[2].game_name, "Spanish");
    require_text(game.languages[3].tag, "fr");
    require_text(
        game.languages[3].endonym,
        "Fran\xC3\xA7"
        "ais"
    );
    require_text(game.languages[3].english_name, "French");
    require_text(game.languages[3].game_name, "French");
    require_text(game.languages[4].tag, "it");
    require_text(game.languages[4].endonym, "Italiano");
    require_text(game.languages[4].english_name, "Italian");
    require_text(game.languages[4].game_name, "Italian");
    require_text(game.languages[5].tag, "zh-Hans");
    require_text(game.languages[5].endonym, "\347\256\200\344\275\223\344\270\255\346\226\207");
    require_text(game.languages[5].english_name, "Chinese (Simplified)");
    require_text(game.languages[5].game_name, "Chinese");

    require_text(game.demo_bundle_id, "totala-demo");
    require_text(game.demo_name, "Total Annihilation demo");
    require_text(game.demo_letters, "DEMO");
    require(game.installers.size() == 3);
    require_text(
        game.installers[0].file.file_name, "setup_total_annihilation_commander_pack_3.1_(22139).exe"
    );
    require(game.installers[0].file.size_bytes == 1093885504);
    require_text(
        game.installers[0].file.sha256_hex,
        "6cff1971d413049e7712e11142ac6cfb73dc98c4faa7d34667a2f45234295b43"
    );
    require_text(game.installers[0].role, "windows_pack");
    require_text(
        game.installers[1].file.file_name, "total_annihilation__commander_pack_en_1_3_15733.pkg"
    );
    require(game.installers[1].file.size_bytes == 2559350261);
    require_text(
        game.installers[1].file.sha256_hex,
        "e7c20739768a7e8195020ba60b1a812ffa62598b42b9c651090beabe523d9bcc"
    );
    require_text(game.installers[1].role, "macos_pack");
    require_text(
        game.installers[2].file.file_name, "total_annihilation_commander_pack_2.0.0.10.dmg"
    );
    require(game.installers[2].file.size_bytes == 1144736288);
    require_text(
        game.installers[2].file.sha256_hex,
        "a7c401f8df653f6718a3df97ee6e745edf09135ebefc3df885f84241c3593771"
    );
    require_text(game.installers[2].role, "older_mac_pack");
    require(oa::platform::installer_with_role(game, "windows_pack") == &game.installers[0]);

    require(game.demo_installer.file_name.empty());
    require(game.demo_installer.size_bytes == 21540864);
    require_text(
        game.demo_installer.sha256_hex,
        "5e41cf05226c274b4ac9e4398f74f6b321506bd7a4317ee1744ff7aceba34c49"
    );
    require_text(game.demo_archive.file_name, "TADemo.hpi");
    require(game.demo_archive.size_bytes == 20474804);
    require_text(
        game.demo_archive.sha256_hex,
        "fd53a2637ecf8fb5ca6d2c02a34b4ef783a4441f8be070137276afc4d5627e1e"
    );

    require_text(game.preference_namespace, "open-annihilation");
    require_text(game.install_folder_preference, "open-annihilation.game-directory");
    require_text(game.mod_folder_preference, "open-annihilation.mod-directory");
    require(game.keeps_own_log);
    require(game.files_folder.empty());
    require_text(game.hack_overrides_key, "open-annihilation.hack-overrides.ta-3.1c");

    require_text(
        game.folder_holds_marker_or_installer,
        "A folder that holds totala1.hpi, or a Commander Pack or the 1997 demo installer."
    );
    require_text(game.choose_game_folder, "Choose the Total Annihilation folder");
    require_text(game.choose_folder_holding_marker, "Choose the folder that holds totala1.hpi.");
    require_text(
        game.choose_game_folder_or_demo,
        "Choose the Total Annihilation folder that holds totala1.hpi, or the folder that holds "
        "the installer of the Total Annihilation demo (1997)."
    );
    require_text(
        game.pick_folder_holding_marker,
        "Pick the folder that holds totala1.hpi: {places}. It is checked, then copied in."
    );
    require_text(game.the_folder_holding_marker, "The folder that holds totala1.hpi: {places}.");
    require_text(game.folder_may_be_missing_marker, "The folder may be missing totala1.hpi.");
    require_text(
        game.problem_folder_may_be_missing_marker,
        "{problem} The folder may be missing totala1.hpi."
    );
    require_text(
        game.game_folder_size_note,
        "You need the folder of an installed copy of Total Annihilation, the one that holds "
        "totala1.hpi: about 1.1 GB with both expansions and the music. Installers of the full "
        "game are Windows programs and cannot be used here; install the game on a computer and "
        "bring its folder."
    );
}

void test_application_record() {
    const oa::platform::ApplicationIdentity& program = oa::platform::application();
    require_text(program.name, "Open Annihilation");
    require_text(program.bundle_id, "net.coreprime.open-annihilation");
    require_text(program.earlier_bundle_id, "com.coreprime.open-annihilation");
    require_text(program.preferences_file, "preferences.conf");
    require_text(program.user_folder, "Open Annihilation");
    require_text(program.xdg_folder, "open-annihilation");
    require_text(program.windows_publisher, "CorePrime");
    require_text(program.user_folder_preference, "open-annihilation.user-folder");
    require_text(program.saves_folder, "Saves");
    require_text(program.managed_games_folder, "Games");
    require_text(program.saved_game_extension, ".SAV");
}

void test_kingdoms_record() {
    const oa::platform::GameIdentity& game = oa::platform::kingdoms();
    require_text(game.id, "kingdoms");
    require_text(game.name, "Total Annihilation: Kingdoms");
    require_text(game.profile_id, "tak-30bb");
    require_text(game.profile_name, "Kingdoms");
    require_text(game.letters, "TAK");
    require_text(game.demo_bundle_id, "kingdoms-demo");
    require_text(game.demo_name, "Total Annihilation: Kingdoms demo");
    require_text(game.demo_letters, "DEMO");
    require_text(game.hack_overrides_key, "open-annihilation.hack-overrides.tak-30bb");
    require(game.archives.empty());
    require(game.store_ids.empty());
    require(game.installers.empty());
    require(game.marker_files.empty());
    require(game.required_files.empty());
    require(game.languages.empty());
    require(game.preference_namespace.empty());
    require_text(game.install_folder_preference, "open-annihilation.kingdoms.game-directory");
    require_text(game.mod_folder_preference, "open-annihilation.kingdoms.mod-directory");
    require(!game.keeps_own_log);
    require_text(game.files_folder, "Kingdoms");
    require(game.expansions.size() == 1);
    require_text(game.expansions[0].id, "iron-plague");
    require_text(game.expansions[0].name, "Iron Plague");
    require(game.expansions[0].marker_files.empty());
    require(game.expansions[0].archives.empty());
    require(game.expansions[0].store_ids.empty());
    require(oa::platform::find_game("iron-plague") == nullptr);
    require(oa::platform::find_game("core-contingency") == nullptr);
    require(oa::platform::find_game("tak-30bb") == &game);
    require(oa::platform::find_game("kingdoms-demo") == &game);
    require(oa::platform::find_game("ta-3.1c") == &oa::platform::total_annihilation());
    require(oa::platform::find_game("totala-demo") == &oa::platform::total_annihilation());
    const oa::platform::ContentPlan plan = oa::platform::plan_content(game);
    require(plan.revision_archive.empty());
    require(plan.ccx_pattern.empty());
    require(plan.ufo_pattern.empty());
    require(plan.hpi_pattern.empty());
    require(plan.hpi_limit == 0);
    require(plan.disc_pattern.empty());
}

void test_game_in_play() {
    require(&oa::platform::game_in_play() == &oa::platform::total_annihilation());
    require(oa::platform::known_games().size() == 2);
    require(oa::platform::known_games()[0] == &oa::platform::total_annihilation());
    require(oa::platform::known_games()[1] == &oa::platform::kingdoms());
    require(&oa::platform::first_game() == &oa::platform::total_annihilation());
}
