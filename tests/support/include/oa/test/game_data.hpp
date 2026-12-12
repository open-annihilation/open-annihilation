// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Finds the directory a game-data test reads, from an environment variable.
//
// Total Annihilation tests read OA_GAME_DIR, the folder that holds
// totala1.hpi. Kingdoms tests read OA_KINGDOMS_GAME_DIR, the folder that
// holds data.hpi and IPData.hpi, and OA_KINGDOMS_CORPUS_DIR for recorded
// games. Without one a test prints a single line saying what it skipped and
// why, and exits with kSkipExitCode, which ctest reports as skipped. When
// the source's require variable is set, a missing directory fails the test
// instead (see cmake/OaGameData.cmake and cmake/OaKingdomsGameData.cmake).
// A missing corpus always skips.
#pragma once

#ifndef OA_GAME_DATA_SKIP_CODE
#error "link oa-test-game-data, which defines OA_GAME_DATA_SKIP_CODE"
#endif

#include "oa/platform/system.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace oa::test {

// ctest's SKIP_RETURN_CODE for a skipped game-data test.
inline constexpr int kSkipExitCode = OA_GAME_DATA_SKIP_CODE;
// Exit code of a game-data test that fails.
inline constexpr int kFailExitCode = 1;
// The environment variable naming the installed Total Annihilation game.
inline constexpr const char* kGameDirVariable = "OA_GAME_DIR";
// The environment variable, set by a build configured with
// OA_REQUIRE_GAME_DATA, that makes a missing Total Annihilation installation
// a failure.
inline constexpr const char* kRequireGameDataVariable = "OA_REQUIRE_GAME_DATA";
// The environment variable naming the installed Kingdoms game.
inline constexpr const char* kKingdomsGameDirVariable = "OA_KINGDOMS_GAME_DIR";
// The environment variable, set by a build configured with
// OA_REQUIRE_KINGDOMS_GAME_DATA, that makes a missing Kingdoms installation
// a failure.
inline constexpr const char* kRequireKingdomsGameDataVariable = "OA_REQUIRE_KINGDOMS_GAME_DATA";
// The environment variable naming recorded Kingdoms games. A missing corpus
// always skips.
inline constexpr const char* kKingdomsCorpusDirVariable = "OA_KINGDOMS_CORPUS_DIR";
// The command-line switch that runs a test program's game-data cases instead
// of its self-contained ones.
inline constexpr std::string_view kGameDataSwitch = "--data";

/// A directory a test reads from the environment.
///
/// `require_variable` is null when a missing directory always skips.
struct DataDirectory {
    const char* variable;
    const char* require_variable;
    std::string_view unset_why;
};

/// The Total Annihilation installation, the folder that holds totala1.hpi.
inline constexpr DataDirectory kTotalAnnihilationDirectory{
    kGameDirVariable,
    kRequireGameDataVariable,
    "OA_GAME_DIR is not set; set it to the Total Annihilation folder holding totala1.hpi",
};
/// The Kingdoms installation, the folder that holds data.hpi and IPData.hpi.
inline constexpr DataDirectory kKingdomsDirectory{
    kKingdomsGameDirVariable,
    kRequireKingdomsGameDataVariable,
    "OA_KINGDOMS_GAME_DIR is not set; set it to the Kingdoms folder holding "
    "data.hpi and IPData.hpi",
};
/// Recorded Kingdoms games. A missing folder always skips.
inline constexpr DataDirectory kKingdomsCorpusDirectory{
    kKingdomsCorpusDirVariable,
    nullptr,
    "OA_KINGDOMS_CORPUS_DIR is not set; set it to the folder of recorded Kingdoms games",
};

/// Ends the test as skipped.
///
/// Prints "skipped <what>: <why>" on one line and exits with kSkipExitCode.
///
/// @param what the cases that did not run
/// @param why the reason, naming what was missing
[[noreturn]] inline void skip_test(std::string_view what, std::string_view why) {
    std::printf(
        "skipped %.*s: %.*s\n",
        static_cast<int>(what.size()),
        what.data(),
        static_cast<int>(why.size()),
        why.data()
    );
    std::fflush(stdout);
    std::exit(kSkipExitCode);
}

/// Tests whether a require variable is set.
///
/// @param variable the environment variable, or null when the directory is
///     never required
/// @return true when the variable is set to anything but empty or "0"
[[nodiscard]] inline bool environment_requires(const char* variable) {
    if (variable == nullptr || variable[0] == '\0')
        return false;
    const auto value = oa::platform::environment_value(variable);
    return value && !value->empty() && *value != "0";
}

/// Tests whether the build requires the installed Total Annihilation game.
///
/// @return true when OA_REQUIRE_GAME_DATA is set to anything but empty or "0"
[[nodiscard]] inline bool game_data_required() {
    return environment_requires(kRequireGameDataVariable);
}

/// Tests whether the build requires the installed Kingdoms game.
///
/// @return true when OA_REQUIRE_KINGDOMS_GAME_DATA is set to anything but
///     empty or "0"
[[nodiscard]] inline bool kingdoms_game_data_required() {
    return environment_requires(kRequireKingdomsGameDataVariable);
}

/// Ends the test for want of a directory.
///
/// Skips as skip_test() does; when the source's require variable is set it
/// prints "FAIL <what>: <why> (<variable> is set)" on one line and exits
/// with kFailExitCode.
///
/// @param source the directory the test asked for
/// @param what the cases that did not run
/// @param why the reason, naming what was missing
[[noreturn]] inline void missing_directory(
    const DataDirectory& source,
    std::string_view what,
    std::string_view why
) {
    if (!environment_requires(source.require_variable))
        skip_test(what, why);
    std::printf(
        "FAIL %.*s: %.*s (%s is set)\n",
        static_cast<int>(what.size()),
        what.data(),
        static_cast<int>(why.size()),
        why.data(),
        source.require_variable
    );
    std::fflush(stdout);
    std::exit(kFailExitCode);
}

/// Ends a Total Annihilation test for want of the installed game.
///
/// Skips as skip_test() does; when the build requires the installed game it
/// prints "FAIL <what>: <why> (OA_REQUIRE_GAME_DATA is set)" on one line and
/// exits with kFailExitCode.
///
/// @param what the cases that did not run
/// @param why the reason, naming what was missing
[[noreturn]] inline void missing_game_directory(std::string_view what, std::string_view why) {
    missing_directory(kTotalAnnihilationDirectory, what, why);
}

/// Returns the directory an environment variable names.
///
/// @param variable the environment variable
/// @return the folder, or an empty path when the variable is unset, empty or
///     names no directory
[[nodiscard]] inline std::filesystem::path directory_from_environment(const char* variable) {
    const auto value = oa::platform::environment_value(variable);
    if (!value || value->empty())
        return {};
    std::filesystem::path folder(*value);
    std::error_code error;
    return std::filesystem::is_directory(folder, error) ? folder : std::filesystem::path{};
}

/// Returns the installed Total Annihilation game OA_GAME_DIR names.
///
/// @return the folder, or an empty path when the variable is unset, empty or
///     names no directory
[[nodiscard]] inline std::filesystem::path game_directory() {
    return directory_from_environment(kGameDirVariable);
}

/// Returns the installed Kingdoms game OA_KINGDOMS_GAME_DIR names.
///
/// @return the folder, or an empty path when the variable is unset, empty or
///     names no directory
[[nodiscard]] inline std::filesystem::path kingdoms_game_directory() {
    return directory_from_environment(kKingdomsGameDirVariable);
}

/// Returns the recorded Kingdoms games OA_KINGDOMS_CORPUS_DIR names.
///
/// @return the folder, or an empty path when the variable is unset, empty or
///     names no directory
[[nodiscard]] inline std::filesystem::path kingdoms_corpus_directory() {
    return directory_from_environment(kKingdomsCorpusDirVariable);
}

/// Returns a directory, or ends the test without one.
///
/// Without one the test ends through missing_directory(): skipped, or failed
/// when the source's require variable is set.
///
/// @param source the directory the cases need
/// @param what the cases that need it, for the skip line
/// @return the folder the source's variable names
[[nodiscard]] inline std::filesystem::path require_directory(
    const DataDirectory& source,
    std::string_view what
) {
    const auto value = oa::platform::environment_value(source.variable);
    if (!value || value->empty())
        missing_directory(source, what, source.unset_why);
    auto folder = directory_from_environment(source.variable);
    if (folder.empty())
        missing_directory(
            source,
            what,
            std::string(source.variable) + " names no directory: " + *value
        );
    return folder;
}

/// Returns the installed Total Annihilation game, or ends the test without one.
///
/// Without one the test ends through missing_game_directory(): skipped, or
/// failed when the build requires the installed game.
///
/// @param what the cases that need the installation, for the skip line
/// @return the folder OA_GAME_DIR names
[[nodiscard]] inline std::filesystem::path require_game_directory(std::string_view what) {
    return require_directory(kTotalAnnihilationDirectory, what);
}

/// Returns the installed Kingdoms game, or ends the test without one.
///
/// Without one the test ends through missing_directory(): skipped, or failed
/// when the build requires the Kingdoms installation.
///
/// @param what the cases that need the installation, for the skip line
/// @return the folder OA_KINGDOMS_GAME_DIR names
[[nodiscard]] inline std::filesystem::path require_kingdoms_game_directory(std::string_view what) {
    return require_directory(kKingdomsDirectory, what);
}

/// Returns the recorded Kingdoms games, or ends the test without them.
///
/// Without the folder the test skips, including when the Kingdoms
/// installation is required.
///
/// @param what the cases that need the recordings, for the skip line
/// @return the folder OA_KINGDOMS_CORPUS_DIR names
[[nodiscard]] inline std::filesystem::path require_kingdoms_corpus_directory(
    std::string_view what
) {
    return require_directory(kKingdomsCorpusDirectory, what);
}

/// Tests whether a test program was asked for its game-data cases.
///
/// @param argc argument count from main()
/// @param argv arguments from main()
/// @return true when the first argument is kGameDataSwitch
[[nodiscard]] inline bool game_data_requested(int argc, char** argv) {
    return argc > 1 && argv[1] == kGameDataSwitch;
}

} // namespace oa::test
