// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The speech line names what the sound device plays. A language folder that
// holds some of the base sounds plays those files and falls back to the base
// sounds folder for the rest, and the line says so.
#include "oa/kingdoms/ui/language.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>

namespace {
namespace language = oa::kingdoms::ui::language;

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("Kingdoms speech folders");
    oa::AssetStore store(folder);
    (void)store.discover(oa::kingdoms_discovery_plan());
    language::scan_speech(store);
    OA_CHECK(language::speech_present("english"));
    OA_CHECK(std::strcmp(language::speech_line("english"), "English") == 0);
    for (const char* word : {"french", "german", "italian", "spanish"}) {
        OA_CHECK(language::speech_present(word));
        const char* line = language::speech_line(word);
        OA_CHECK(std::strcmp(line, "English") != 0);
        OA_CHECK(std::strstr(line, "the rest is English") != nullptr);
    }

    // A folder that holds every base file is that language alone.
    const auto scratch = oa::test::make_scratch_directory("kingdoms-speech-folders");
    std::filesystem::create_directories(scratch / "sounds");
    std::filesystem::create_directories(scratch / "sounds-french");
    for (const char* name : {"one.wav", "two.wav"}) {
        std::ofstream(scratch / "sounds" / name) << "wav";
        std::ofstream(scratch / "sounds-french" / name) << "wav";
    }
    oa::AssetStore loose(scratch);
    language::scan_speech(loose);
    OA_CHECK(std::strcmp(language::speech_line("french"), "Français") == 0);
    std::filesystem::remove_all(scratch);
    return oa::test::check_exit_status();
}
