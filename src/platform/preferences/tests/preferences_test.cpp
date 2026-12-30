// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/platform/preferences.hpp"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <thread>
#ifndef _WIN32
#include <unistd.h>
#endif

namespace {
/// Throws, naming the file and line of the check, when `value` is false.
void require(bool value, const std::source_location where = std::source_location::current()) {
    if (!value)
        throw std::runtime_error(
            std::string(where.file_name()) + ":" + std::to_string(where.line()) +
            ": preference check failed"
        );
}

template <class F>
void rejects(F f) {
    try {
        f();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("invalid preference accepted");
}
} // namespace

void test_total_annihilation_record();
void test_application_record();
void test_kingdoms_record();
void test_game_in_play();

/// Checks the shared game choice and each game's user folder.
void test_game_choice(const std::filesystem::path& directory) {
    namespace preferences = oa::platform::preferences;
    preferences::Values values;
    preferences::remember_last_game(values, "unknown");
    require(values.empty());
    require(!preferences::last_game(values));
    preferences::remember_last_game(values, "totala");
    preferences::remember_last_game(values, "");
    require(values.at("open-annihilation.last-game") == "totala");
    require(preferences::last_game(values) == "totala");
    values["open-annihilation.last-game"] = "other";
    require(!preferences::last_game(values));
    for (const auto* id : {"totala-demo", "kingdoms-demo"}) {
        preferences::remember_last_game(values, id);
        require(preferences::last_game(values) == id);
    }
    preferences::remember_last_game(values, "kingdoms");
    const auto file = directory / "game-choice.conf";
    preferences::save(file, values);
    const auto loaded = preferences::load(file);
    require(loaded.at("open-annihilation.last-game") == "kingdoms");
    require(preferences::last_game(loaded) == std::optional<std::string>("kingdoms"));
    const auto root = std::filesystem::path("Documents") / "Open Annihilation";
    require(preferences::game_files_folder(root, oa::platform::GameId::totala) == root);
    require(
        preferences::game_files_folder(root, oa::platform::GameId::kingdoms) == root / "Kingdoms"
    );
    require(
        std::string(oa::platform::kingdoms().install_folder_preference) ==
        "open-annihilation.kingdoms.game-directory"
    );
}

int main() {
    const auto temporary =
        std::filesystem::temp_directory_path() /
        ("oa-preferences-test-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

    struct Cleanup {
        std::filesystem::path path;

        ~Cleanup() {
            std::error_code e;
            std::filesystem::remove_all(path, e);
        }
    } cleanup{temporary};

    try {
        test_total_annihilation_record();
        test_application_record();
        test_kingdoms_record();
        test_game_in_play();
        test_game_choice(temporary);
        const auto file = temporary / "nested" / "preferences.conf";
        require(oa::platform::preferences::load(file).empty());
        const oa::platform::preferences::Values values{
            {"Total Annihilation|Game Speed", "10"},
            {"Unicode", "café 日本"},
            {"empty", ""},
            {"delimiters", "= | \\\"\nsecond line"}
        };
        oa::platform::preferences::save(file, values);
        require(oa::platform::preferences::load(file) == values);
        auto changed = values;
        changed["Total Annihilation|Game Speed"] = "20";
        oa::platform::preferences::save(file, changed);
        require(oa::platform::preferences::load(file) == changed);
        // Another copy of the game reads the file for a moment while this one saves.
        std::ifstream other_copy(file, std::ios::binary);
        require(other_copy.is_open());
        std::thread done([&other_copy] {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            other_copy.close();
        });
        std::string refused;
        try {
            oa::platform::preferences::save(file, values);
        } catch (const std::exception& error) {
            refused = error.what();
        }
        done.join();
        require(refused.empty());
        require(oa::platform::preferences::load(file) == values);
        oa::platform::preferences::save(file, changed);
        auto excessive = changed;
        excessive["too big"] = std::string(70000, 'x');
        rejects([&] { oa::platform::preferences::save(file, excessive); });
        require(
            oa::platform::preferences::load(file) == changed
        ); // Failed save preserves last good file.
        oa::platform::preferences::Values aggregate;
        for (unsigned index = 0; index < 17; ++index)
            aggregate[std::to_string(index)] = std::string(65536, 'x');
        rejects([&] { oa::platform::preferences::save(file, aggregate); });
        require(oa::platform::preferences::load(file) == changed);
        aggregate.clear();
        for (unsigned index = 0; index < 8; ++index)
            aggregate[std::to_string(index)] = std::string(65536, '\\');
        rejects([&] { oa::platform::preferences::save(file, aggregate); });
        require(
            oa::platform::preferences::load(file) == changed
        ); // Escaping counts toward file cap.
        {
            // A save that also syncs the folder writes the same file.
            const auto synced = temporary / "synced" / "state.conf";
            oa::platform::preferences::save(
                synced, values, oa::platform::preferences::SyncFolder::yes
            );
            require(oa::platform::preferences::load(synced) == values);
            oa::platform::preferences::save(
                synced, changed, oa::platform::preferences::SyncFolder::yes
            );
            require(oa::platform::preferences::load(synced) == changed);
            std::size_t entries = 0;
            for ([[maybe_unused]] const auto& entry :
                 std::filesystem::directory_iterator(synced.parent_path()))
                ++entries;
            require(entries == 1); // no temporary file is left behind
        }
        {
            // What a save could not store is read in place of what the file
            // has, until a save succeeds.
            namespace preferences = oa::platform::preferences;
            const auto refusing = temporary / "held" / "preferences.conf";
            const auto other = temporary / "held" / "other.conf";
            const preferences::Values old{{"id", "7f3a"}, {"gone", "1"}, {"same", "2"}};
            const preferences::Values chosen{{"id", "off"}, {"new", "3"}, {"same", "2"}};
            preferences::save(refusing, old);
            preferences::save(other, old);
            preferences::hold(refusing, chosen);
            require(preferences::load(refusing) == chosen);
            require(preferences::load(other) == old);
            std::ifstream input(refusing, std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(input), {}};
            input.close();
            require(bytes.find("7f3a") != std::string::npos);
            preferences::save(refusing, old);
            require(preferences::load(refusing) == old);
        }
        {
            // overwrite() makes a missing folder and writes the same format
            // as save().
            const auto rewritten = temporary / "rewritten" / "sentinel.conf";
            oa::platform::preferences::overwrite(rewritten, values);
            require(oa::platform::preferences::load(rewritten) == values);
            // It rewrites the file in place: a second name for the same file
            // sees the new values, which a replace by rename would not give.
            const auto second_name = temporary / "rewritten" / "second-name.conf";
            std::filesystem::create_hard_link(rewritten, second_name);
            oa::platform::preferences::overwrite(rewritten, changed);
            require(oa::platform::preferences::load(rewritten) == changed);
            require(oa::platform::preferences::load(second_name) == changed);
            const oa::platform::preferences::Values shorter{{"starting", "running"}};
            oa::platform::preferences::overwrite(rewritten, shorter);
            require(oa::platform::preferences::load(second_name) == shorter);
            std::size_t entries = 0;
            for ([[maybe_unused]] const auto& entry :
                 std::filesystem::directory_iterator(rewritten.parent_path()))
                ++entries;
            require(entries == 2); // the file and its second name, no temporary file
            // Values beyond the limits are refused before the file is touched.
            rejects([&] { oa::platform::preferences::overwrite(rewritten, excessive); });
            require(oa::platform::preferences::load(rewritten) == shorter);
            // A folder that cannot be made is an error.
            const auto blocked = temporary / "rewritten" / "sentinel.conf" / "inside.conf";
            rejects([&] { oa::platform::preferences::overwrite(blocked, shorter); });
        }
        {
            // A file named without a folder, as `--preferences-file
            // prefs.conf` names one, is written in the current directory.
            const auto working = std::filesystem::current_path();
            const auto folder = temporary / "working";
            std::filesystem::create_directories(folder);
            std::filesystem::current_path(folder);
            const std::filesystem::path bare{"bare.conf"};
            bool saved = false;
            try {
                oa::platform::preferences::save(bare, values);
                saved = oa::platform::preferences::load(bare) == values;
            } catch (const std::exception&) {
                saved = false;
            }
            std::filesystem::current_path(working);
            require(saved);
            require(oa::platform::preferences::load(folder / bare) == values);
        }
        {
            // A file whose lines end in CR LF, as one edited on Windows
            // keeps them, reads as with LF; a CR inside quotes is the value's.
            std::ofstream(file, std::ios::binary) << "open-annihilation-preferences 1\r\n"
                                                     "\"open-annihilation.modern-fonts\" \"0\"\r\n"
                                                     "\"open-annihilation.text-shadow\" \"1\"\r\n"
                                                     "\"quoted\" \"a\r\nb\"\r\n";
            const oa::platform::preferences::Values crlf{
                {"open-annihilation.modern-fonts", "0"},
                {"open-annihilation.text-shadow", "1"},
                {"quoted", "a\r\nb"},
            };
            require(oa::platform::preferences::load(file) == crlf);
            // The header alone, in CR LF, is an empty file's.
            std::ofstream(file, std::ios::binary) << "open-annihilation-preferences 1\r\n";
            require(oa::platform::preferences::load(file).empty());
            // Another header is still refused.
            std::ofstream(file, std::ios::binary) << "open-annihilation-preferences 2\r\n";
            rejects([&] { (void)oa::platform::preferences::load(file); });
        }
        std::ofstream(file) << "open-annihilation-preferences 1\n\"duplicate\" "
                               "\"a\"\n\"duplicate\" \"b\"\n";
        rejects([&] { (void)oa::platform::preferences::load(file); });
        std::ofstream(file) << "open-annihilation-preferences 1\n\"unfinished";
        rejects([&] { (void)oa::platform::preferences::load(file); });
        std::ofstream(file) << std::string(1024U * 1024U + 1, 'x');
        rejects([&] { (void)oa::platform::preferences::load(file); });
        require(oa::platform::preferences::default_file().is_absolute());
        require(oa::platform::preferences::data_directory().is_absolute());
#if defined(__APPLE__) || defined(_WIN32)
        require(
            oa::platform::preferences::data_directory() ==
            oa::platform::preferences::default_file().parent_path()
        );
#else
        {
            // XDG_DATA_HOME names the data folder while it is absolute.
            const char* saved = std::getenv("XDG_DATA_HOME");
            const std::string previous = saved != nullptr ? saved : "";
            ::setenv("XDG_DATA_HOME", "/xdg/data", 1);
            require(
                oa::platform::preferences::data_directory() ==
                std::filesystem::path("/xdg/data/open-annihilation")
            );
            ::setenv("XDG_DATA_HOME", "relative/data", 1);
            require(
                oa::platform::preferences::data_directory() ==
                std::filesystem::path(std::getenv("HOME")) / ".local/share/open-annihilation"
            );
            if (saved != nullptr)
                ::setenv("XDG_DATA_HOME", previous.c_str(), 1);
            else
                ::unsetenv("XDG_DATA_HOME");
        }
#endif
        {
            // XDG_DOCUMENTS_DIR in user-dirs.dirs: $HOME/ relative, absolute,
            // escaped, the last line winning, and lines of other forms passed
            // over.
            namespace preferences = oa::platform::preferences;
            const std::filesystem::path home{"/home/player"};
            require(!preferences::xdg_documents_directory("", home));
            require(
                preferences::xdg_documents_directory(
                    "# written by xdg-user-dirs-update\n"
                    "XDG_DESKTOP_DIR=\"$HOME/Desktop\"\n"
                    "XDG_DOCUMENTS_DIR=\"$HOME/Dokumente\"\n",
                    home
                ) == home / "Dokumente"
            );
            require(
                preferences::xdg_documents_directory(
                    "  XDG_DOCUMENTS_DIR = \"/data/My \\\"Papers\\\"\"\r\n", home
                ) == std::filesystem::path("/data/My \"Papers\"")
            );
            require(
                preferences::xdg_documents_directory(
                    "XDG_DOCUMENTS_DIR=\"$HOME/"
                    "first\"\nXDG_DOCUMENTS_DIR=\"$HOME/second\"\n",
                    home
                ) == home / "second"
            );
            require(
                preferences::xdg_documents_directory("XDG_DOCUMENTS_DIR=\"$HOME/\"", home) == home
            );
            // A relative path, another variable, a missing quote or '=': none.
            require(!preferences::xdg_documents_directory(
                "XDG_DOCUMENTS_DIR=\"Documents\"\nXDG_DOCUMENTS_DIR=\"$XDG/"
                "Documents\"\n"
                "XDG_DOCUMENTS_DIR=\"$HOME/open\nXDG_DOCUMENTS_DIR \"$HOME/x\"\n"
                "#XDG_DOCUMENTS_DIR=\"$HOME/comment\"\nXDG_DOCUMENTS_DIRS=\"$HOME/"
                "y\"\n",
                home
            ));
            // The player's own folder is "Open Annihilation" in an absolute
            // Documents folder.
            const auto user = preferences::default_user_folder();
            require(user.is_absolute());
            require(user.filename() == "Open Annihilation");
            require(user.parent_path() == preferences::documents_directory());
#if !defined(__APPLE__) && !defined(_WIN32)
            // On Linux, from the user-dirs.dirs under XDG_CONFIG_HOME, else
            // $HOME/Documents.
            const auto keep = [](const char* variable) -> std::optional<std::string> {
                const char* value = std::getenv(variable);
                return value != nullptr ? std::optional<std::string>(value) : std::nullopt;
            };
            const auto put_back = [](const char* variable,
                                     const std::optional<std::string>& value) {
                if (value)
                    ::setenv(variable, value->c_str(), 1);
                else
                    ::unsetenv(variable);
            };
            const auto kept_home = keep("HOME");
            const auto kept_config = keep("XDG_CONFIG_HOME");
            const auto fake_home = temporary / "home";
            const auto config = temporary / "config";
            std::filesystem::create_directories(config);
            ::setenv("HOME", fake_home.c_str(), 1);
            ::setenv("XDG_CONFIG_HOME", config.c_str(), 1);
            const bool plain = preferences::documents_directory() == fake_home / "Documents";
            std::ofstream(config / "user-dirs.dirs") << "XDG_DOCUMENTS_DIR=\"$HOME/Papiers\"\n";
            const bool named = preferences::documents_directory() == fake_home / "Papiers";
            ::setenv("XDG_CONFIG_HOME", "relative", 1);
            std::filesystem::create_directories(fake_home / ".config");
            std::ofstream(fake_home / ".config" / "user-dirs.dirs")
                << "XDG_DOCUMENTS_DIR=\"/absolute/docs\"\n";
            const bool fallback = preferences::documents_directory() == "/absolute/docs";
            put_back("HOME", kept_home);
            put_back("XDG_CONFIG_HOME", kept_config);
            require(plain);
            require(named);
            require(fallback);
#endif
        }
        {
            // A stand-in for the user's Application Support folder.
            const auto support = temporary / "Application Support";
            const auto folder = support / "net.coreprime.open-annihilation";
            const auto earlier = support / "com.coreprime.open-annihilation";
            const auto write = [](const std::filesystem::path& file, const std::string& text) {
                std::filesystem::create_directories(file.parent_path());
                std::ofstream(file, std::ios::binary) << text;
            };
            const auto read = [](const std::filesystem::path& file) {
                std::ifstream input(file, std::ios::binary);
                return std::string(std::istreambuf_iterator<char>(input), {});
            };
            // Neither folder: the new one, and nothing is created.
            require(oa::platform::preferences::apple_data_directory(support) == folder);
            require(!std::filesystem::exists(support));
            // Only the earlier folder: it moves to the new name with its files.
            write(earlier / "preferences.conf", "earlier preferences");
            write(earlier / "demo-1997" / "totala1.hpi", "earlier demo data");
            require(oa::platform::preferences::apple_data_directory(support) == folder);
            require(!std::filesystem::exists(earlier));
            require(read(folder / "preferences.conf") == "earlier preferences");
            require(read(folder / "demo-1997" / "totala1.hpi") == "earlier demo data");
            require(oa::platform::preferences::apple_data_directory(support) == folder);
            // Both folders: the new one is used and neither is touched.
            write(earlier / "preferences.conf", "stale preferences");
            require(oa::platform::preferences::apple_data_directory(support) == folder);
            require(read(earlier / "preferences.conf") == "stale preferences");
            require(read(folder / "preferences.conf") == "earlier preferences");
            require(read(folder / "demo-1997" / "totala1.hpi") == "earlier demo data");
#ifndef _WIN32
            // A rename that fails leaves the earlier folder where it is, and
            // it is used under that name. An unwritable Application Support
            // folder makes it fail, except for the superuser.
            std::filesystem::remove_all(folder);
            std::filesystem::permissions(
                support, std::filesystem::perms::owner_write, std::filesystem::perm_options::remove
            );
            const bool superuser = ::geteuid() == 0;
            const auto unwritable = oa::platform::preferences::apple_data_directory(support);
            std::filesystem::permissions(
                support, std::filesystem::perms::owner_write, std::filesystem::perm_options::add
            );
            if (!superuser) {
                require(unwritable == earlier);
                require(!std::filesystem::exists(folder));
                require(read(earlier / "preferences.conf") == "stale preferences");
            }
#endif
        }
        oa::platform::preferences::MusicOptions music;
        music.music_volume = 1;
        music.cd_mode = 1;
        music.music_flags = 0xab00;
        oa::platform::preferences::restore_music_defaults(music);
        require(music.music_volume == oa::platform::preferences::default_music_volume);
        require(music.cd_mode == oa::platform::preferences::default_cd_mode);
        require(music.music_flags == 0xab01);
        music.music_flags = 0xfffe;
        music.music_volume = 0;
        music.cd_mode = 0;
        oa::platform::preferences::restore_music_defaults(music);
        require(music.music_volume == 0x20 && music.cd_mode == 4 && music.music_flags == 0xffff);
        music.music_flags = 0x10f7;
        music.music_volume = 9;
        music.cd_mode = 2;
        oa::platform::preferences::restore_music_defaults(music);
        require(
            music.music_flags == 0x10f7 &&
            music.music_volume == oa::platform::preferences::default_music_volume &&
            music.cd_mode == oa::platform::preferences::default_cd_mode
        );
        std::cout << "preferences roundtrip and music restore checks passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
