// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's record, stated as the values themselves. A wrong value
// in the record fails here.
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

} // namespace

void test_total_annihilation_record() {
    const oa::platform::GameIdentity& game = oa::platform::total_annihilation();
    require_text(game.name, "Total Annihilation");
    require(game.steam_app_id == 298030);
    require_text(game.marker_file, "totala1.hpi");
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

    require_text(game.archives.revision_archive, "rev31.GP3");
    require_text(game.archives.ccx_pattern, "*.CCX");
    require_text(game.archives.ufo_pattern, "*.UFO");
    require_text(game.archives.hpi_pattern, "*.HPI");
    require(game.archives.hpi_limit == 10);
    require_text(game.archives.disc_pattern, "*.hpi");

    const std::string_view archives[]{
        "totala1.hpi", "totala2.hpi", "totala3.hpi", "totala4.hpi", "worlds.hpi"
    };
    require_views(game.game_archives, archives);
    require(game.marker_file == game.game_archives[0]);
    require_text(game.update_archive, "rev31.gp3");
    const std::string_view core[]{"ccdata.ccx", "ccmaps.ccx", "ccmiss.ccx"};
    require_views(game.core_contingency, core);
    const std::string_view tactics[]{"btdata.ccx", "btmaps.ccx"};
    require_views(game.battle_tactics, tactics);
    require_text(game.tactics_prefix, "tactics");
    require(game.tactics_last_digit == '8');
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
    require(game.installers.size() == 3);
    require_text(
        game.installers[0].file.file_name, "setup_total_annihilation_commander_pack_3.1_(22139).exe"
    );
    require(game.installers[0].file.size_bytes == 1093885504);
    require_text(
        game.installers[0].file.sha256_hex,
        "6cff1971d413049e7712e11142ac6cfb73dc98c4faa7d34667a2f45234295b43"
    );
    require(game.installers[0].role == oa::platform::InstallerRole::windows_pack);
    require_text(
        game.installers[1].file.file_name, "total_annihilation__commander_pack_en_1_3_15733.pkg"
    );
    require(game.installers[1].file.size_bytes == 2559350261);
    require_text(
        game.installers[1].file.sha256_hex,
        "e7c20739768a7e8195020ba60b1a812ffa62598b42b9c651090beabe523d9bcc"
    );
    require(game.installers[1].role == oa::platform::InstallerRole::macos_pack);
    require_text(
        game.installers[2].file.file_name, "total_annihilation_commander_pack_2.0.0.10.dmg"
    );
    require(game.installers[2].file.size_bytes == 1144736288);
    require_text(
        game.installers[2].file.sha256_hex,
        "a7c401f8df653f6718a3df97ee6e745edf09135ebefc3df885f84241c3593771"
    );
    require(game.installers[2].role == oa::platform::InstallerRole::older_mac_pack);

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

    require_text(game.user_folder_name, "Open Annihilation");
    require_text(game.xdg_folder_name, "open-annihilation");
    require_text(game.install_folder_preference, "open-annihilation.game-directory");
    require_text(game.user_folder_preference, "open-annihilation.user-folder");
    require_text(game.preferences_file_name, "preferences.conf");
    require_text(game.apple_support_folder, "net.coreprime.open-annihilation");
    require_text(game.earlier_apple_support_folder, "com.coreprime.open-annihilation");
    require_text(game.windows_publisher_folder, "CorePrime");
    require_text(game.saves_folder, "Saves");
    require_text(game.managed_games_folder, "Games");
    require_text(game.saved_game_extension, ".SAV");

    require_text(
        game.folder_holds_marker_or_installer,
        "A folder that holds totala1.hpi, or a Commander Pack or the 1997 demo installer."
    );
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
