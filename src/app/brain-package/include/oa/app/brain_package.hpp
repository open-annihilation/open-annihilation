// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One installed brain read from its folder, and the seat a level and options
// resolve to. Both games read a brain here; each passes its own words and
// rules, and binds the seat's world itself.
#pragma once

#include "oa/formats/oabrain/manifest.hpp"
#include "oa/sim/brains/seat.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

/// The most bytes of files one installed brain may hold, taken together.
inline constexpr uintmax_t installed_package_bytes = uintmax_t{128} << 20;

/// One brain read from disk. `files` holds every package file except the
/// installer's own entries, in byte order of the path.
struct InstalledBrain {
    /// The package folder.
    std::filesystem::path folder;
    /// The manifest.
    oa::formats::oabrain::Manifest manifest;
    /// Package path and bytes, path separators `/`.
    std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
};

/// One option resolved to the value a seat stores.
struct ResolvedOption {
    /// The option's id.
    std::string id;
    /// Which kind of value this is.
    oa::sim::brains::OptionKind kind{};
    /// A toggle's value.
    bool toggle{};
    /// A number's value, or a numeric choice's value when `text` is empty.
    double number{};
    /// A choice's text. Empty when the choice's value is `number`.
    std::string text;
};

/// One network the manifest names, with the digest text it stated.
struct ResolvedNetwork {
    /// The name a script will ask for.
    std::string id;
    /// Package path, such as `nets/scout.oann`.
    std::string path;
    /// 64 lower-case hex digits.
    std::string sha256;
};

/// A level and options applied to one installed brain.
struct ResolvedSeat {
    /// The level's id.
    std::string level;
    /// The level's difficulty, as its manifest writes it.
    oa::formats::oabrain::Difficulty manifest_difficulty{};
    /// The difficulty the seat plays at, as the game numbers it. Each game
    /// fills it from `manifest_difficulty`; `resolve_package_seat` leaves it 0.
    int32_t difficulty{};
    /// The manifest's version, as text. `seat_spec` views this string.
    std::string version;
    /// The manifest's full-awareness flag.
    bool full_awareness{};
    /// The options, in the manifest's order.
    std::vector<ResolvedOption> options;
    /// The networks, in the manifest's order.
    std::vector<ResolvedNetwork> networks;
};

/// What differs between the games when a package folder is read: the
/// sentences a player is told, and the rules. The views need only last for
/// the call.
struct PackagePolicy {
    /// The sentence when the folder is not there, or is not a folder.
    std::string_view missing{};
    /// The sentence when the folder or one of its files cannot be read.
    std::string_view unreadable{};
    /// The sentence when the package holds a link.
    std::string_view link{};
    /// The sentence when a file's path leaves the folder.
    std::string_view outside_path{};
    /// The sentence when the files pass `installed_package_bytes`.
    std::string_view too_large{};
    /// The sentence when an entry is neither a file, a folder nor a link.
    /// Empty leaves such an entry out instead of refusing the package.
    std::string_view not_regular{};
    /// The id the manifest must have. Empty accepts any.
    std::string_view expected_id{};
    /// Refuses a path that holds `:`, as a path outside the folder.
    bool refuse_colon{};
    /// Refuses a package folder that is itself a link, as a missing folder.
    bool refuse_folder_link{};
    /// Leaves an origin record out in any folder of the package, and does not
    /// count its bytes.
    bool origin_anywhere{};
    /// Passes over the installer's two entries at the folder's top, whatever
    /// they hold: its origin record, and the `.backup` that keeps the version
    /// an update replaced, both matched without ASCII case. Nothing in them is
    /// read, stored, checked or counted. Otherwise a `.backup` is read as any
    /// folder is, and its files refuse the package.
    bool installer_entries{};
};

/// Reads one whole file.
///
/// @param path the file
/// @param unreadable the sentence when it cannot be read
/// @param[out] bytes the file's bytes; empty when this returns false
/// @param[out] error `unreadable`, when this returns false
/// @return true when every byte was read
[[nodiscard]] bool read_exact(
    const std::filesystem::path& path,
    std::string_view unreadable,
    std::vector<uint8_t>& bytes,
    std::string& error
);

/// Reads the bytes of an `oabrain.yaml`.
///
/// @param bytes the file's bytes
/// @param[out] manifest the manifest
/// @param[out] error the first problem's sentence, when this returns false
/// @return true when the manifest was read without a problem
[[nodiscard]] bool read_package_manifest(
    std::span<const uint8_t> bytes, oa::formats::oabrain::Manifest& manifest, std::string& error
);

/// Tells whether a brain may hold a file, and says so when it may not.
///
/// @param path the file's path in the package
/// @param manifest the brain's manifest
/// @param[out] error the sentence naming the file, when this returns false
/// @return true when the file is part of the brain
[[nodiscard]] bool package_may_hold(
    std::string_view path, const oa::formats::oabrain::Manifest& manifest, std::string& error
);

/// Reads a brain's package from its folder.
///
/// The folder is walked first, then the manifest is read and every path is
/// held to what a brain may hold, and only then are the other files read. A
/// link, a path outside the folder, a file a brain may not hold, or files
/// that total more than `installed_package_bytes` refuse the package.
/// Which of the installer's entries are passed over is the policy's.
///
/// @param folder the package folder
/// @param policy the game's sentences and rules
/// @param[out] error a sentence when nothing is returned
/// @return the brain, or nothing when it cannot be read
[[nodiscard]] std::optional<InstalledBrain> read_brain_package(
    const std::filesystem::path& folder, const PackagePolicy& policy, std::string& error
);

/// Applies a level and the player's option texts to a brain.
///
/// An unknown level or option, or a value of the wrong type for its option,
/// is an error naming it. An option not given takes the manifest's default.
/// The caller fills the difficulty.
///
/// @param installed the brain
/// @param level the level's id; empty selects the manifest's first level
/// @param options option id and the player's text; a later pair with the same
///        id replaces an earlier one
/// @param check_network_files true to refuse a network whose file is not in
///        the package or does not match the digest the manifest states
/// @param[out] out the resolved seat; unchanged when this returns false
/// @param[out] error the sentence, when this returns false
/// @return true when `out` was written
[[nodiscard]] bool resolve_package_seat(
    const InstalledBrain& installed,
    std::string_view level,
    std::span<const std::pair<std::string, std::string>> options,
    bool check_network_files,
    ResolvedSeat& out,
    std::string& error
);

/// Fills the views a seat is opened with.
///
/// `files`, `options` and `networks` are cleared and filled. The spec's
/// views point into `installed`, `resolved` and those vectors, and last
/// only as long as all of them do. The bank is the brain profile's default.
///
/// @param player engine player index, 0 to 9
/// @param installed the brain
/// @param resolved the level, the options and the networks
/// @param[out] files one entry per stored file
/// @param[out] options one entry per resolved option
/// @param[out] networks one entry per resolved network
/// @return the spec
[[nodiscard]] oa::sim::brains::SeatSpec seat_spec(
    uint8_t player,
    const InstalledBrain& installed,
    const ResolvedSeat& resolved,
    std::vector<oa::sim::brains::PackageFile>& files,
    std::vector<oa::sim::brains::OptionValue>& options,
    std::vector<oa::sim::brains::NetworkFile>& networks
);

} // namespace oa::app
