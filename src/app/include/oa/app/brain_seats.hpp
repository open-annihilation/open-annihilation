// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// An installed brain read from the player's folder, and the seat a match
// asks for. The simulation never reads the package itself.
#pragma once

#include "oa/data/brain_library/library.hpp"
#include "oa/data/brain_library/seats.hpp"
#include "oa/data/match_rules.hpp"
#include "oa/formats/oabrain/manifest.hpp"
#include "oa/sim/brains/seat.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

/// The folder of installed brains under the player's own folder.
/// The brain library defines the name; the installer uses the same one.
using oa::data::brain_library::brains_folder_name;

/// The most bytes of files one installed brain may hold, taken together.
inline constexpr uintmax_t installed_package_bytes = uintmax_t{128} << 20;

struct InstalledBrain;

/// The brain, level and options one seat was given.
///
/// An empty `level` means the manifest's first level. An option that is
/// absent takes the manifest's default.
struct BrainSeatChoice {
    /// The brain's id, the folder name under `brains_folder_name`.
    std::string id;
    /// The level's id. Empty selects the manifest's first level.
    std::string level;
    /// Option id and the player's text, in the order they were given.
    /// A later pair with the same id replaces an earlier one.
    std::vector<std::pair<std::string, std::string>> options;
    /// The package folder, when the seat was named by a path. Empty means
    /// `id` is a folder under the user folder's `brains_folder_name`.
    std::filesystem::path folder;
    /// The package itself, already read, as a match it played kept it:
    /// when set, the seat takes these bytes and does not read the folder.
    /// Brain Lab's replay sets it, so the replay plays the code the match did.
    std::shared_ptr<const InstalledBrain> package;
    /// The seat gets Classic's calls whatever its files
    /// (oa::sim::brains::SeatSpec::classic_calls). Only Brain Lab sets it,
    /// for its Workbench copy of Classic.
    bool classic_calls{};
    /// Real time one turn of the seat may run, in milliseconds, from 1
    /// through 10000. 0 keeps the bank's default, 250 milliseconds. Only a
    /// headless brain match sets it, from --brain-match-millis.
    uint32_t turn_millis{};
};

/// One brain read from disk. `files` holds every package file except the
/// installer's origin record and its `.backup`, in byte order of the path.
struct InstalledBrain {
    /// The package folder.
    std::filesystem::path folder;
    /// The manifest.
    oa::formats::oabrain::Manifest manifest;
    /// Package path and bytes, path separators `/`.
    std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
};

/// Whether `installed`'s files are this build's Classic.
///
/// The id, the name and the folder are not consulted. The views of the
/// stored bytes last only for the call.
///
/// @param installed the brain
/// @return true when the files match this build's Classic
[[nodiscard]] bool package_is_classic(const InstalledBrain& installed);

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

/// A choice applied to one installed brain.
struct ResolvedSeat {
    /// The level's id.
    std::string level;
    /// OA_DIFFICULTY_EASY, MEDIUM or HARD: the level's difficulty read by the
    /// mod's names.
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

/// The `classic.oabrain` that travels beside this program.
///
/// Empty when the program's folder cannot be named. On macOS that folder is
/// the bundle's Resources folder.
[[nodiscard]] std::filesystem::path shipped_classic_archive();

/// The package a match seats for an installed brain, after the Classic rule.
struct ClassicPackage {
    /// The package the seat plays.
    InstalledBrain brain;
    /// True when `brain` is the Classic that travels with the game, in
    /// place of an installed copy whose files differ.
    bool swapped{};
    /// Set when the installed id is `classic`, its files differ, and the
    /// shipped archive could not replace them. `brain` is then that copy.
    /// One sentence names the archive path and which case it is: missing,
    /// unreadable with the reader's reason, or not this build's Classic.
    /// It also says the installed copy plays this seat.
    std::string archive_note;
};

/// The package a match seats for an installed brain.
///
/// A folder the player named, a brain whose id is not `classic`, and a
/// Classic whose files already match this build are returned unchanged. An
/// installed `classic` whose files do not match is replaced by
/// `shipped_archive` when that archive is this build's Classic. Otherwise
/// the installed brain is returned and `archive_note` is one sentence
/// naming the archive path: it is missing, it could not be read (with the
/// reader's reason), or it is not this build's Classic. The id does not
/// grant Classic's calls.
///
/// @param installed the brain read from the player's folder
/// @param named_by_folder true when the seat was a folder path
/// @param shipped_archive the classic.oabrain that travels with the game
/// @return the package the seat plays, and whether it was substituted
[[nodiscard]] ClassicPackage classic_package_for_seat(
    InstalledBrain installed, bool named_by_folder, const std::filesystem::path& shipped_archive
);

/// An installed brain read for a seat, with the Classic rule applied.
struct BrainForSeat {
    /// The package to play. Empty when the folder could not be read;
    /// `error` on `read_brain_for_seat` then holds the sentence.
    std::optional<InstalledBrain> brain;
    /// True when the shipped Classic replaced the installed files.
    bool swapped{};
    /// Set when the installed id is `classic`, its files differ, and the
    /// shipped archive could not replace them.
    std::string archive_note;
};

/// Reads `brains_folder / id` and applies `classic_package_for_seat`.
///
/// A folder the player named is returned as its own files. The archive is
/// the one `shipped_classic_archive` names.
///
/// @param brains_folder the folder that holds one folder per brain
/// @param id the brain's id, a single folder name
/// @param named_by_folder true when the seat was a folder path
/// @param[out] error a sentence when `brain` is empty
/// @return the package, or an empty `brain` when the folder cannot be read
[[nodiscard]] BrainForSeat read_brain_for_seat(
    const std::filesystem::path& brains_folder,
    std::string_view id,
    bool named_by_folder,
    std::string& error
);

/// Says, on standard error, that this seat plays the game's own Classic,
/// or why that archive could not be read.
///
/// A seat that was not substituted, and whose archive was not needed,
/// prints nothing.
///
/// @param player the player index, as the seat log numbers it
/// @param swapped true when the shipped Classic plays
/// @param archive_note why the archive could not be used; empty when it
///     was not needed or the swap succeeded
void log_classic_substitution(uint8_t player, bool swapped, std::string_view archive_note);

/// Reads `brains_folder / id`.
///
/// Regular files only. A link, a path outside the folder, a file the
/// package may not hold, a manifest whose id is not `id`, or a folder
/// whose files total more than `installed_package_bytes` refuses the
/// package. Two entries at the folder's top are the installer's and are
/// passed over, whatever they hold: its origin record `.oa-origin.yaml`, and
/// the `.backup` folder that keeps the version an update replaced, both
/// matched without ASCII case. Nothing in them is read, stored, checked or
/// counted toward that total.
///
/// @param brains_folder the folder that holds one folder per brain
/// @param id the brain's id, a single folder name
/// @param[out] error a sentence when nothing is returned
/// @return the brain, or nothing when it cannot be read
[[nodiscard]] std::optional<InstalledBrain> read_installed_brain(
    const std::filesystem::path& brains_folder, std::string_view id, std::string& error
);

/// Returns the difficulty a brain level plays at.
///
/// The level's `easy`, `medium` or `hard` is read by the names the mod gives
/// its difficulties (ai.difficulty-names), as the menus show them: `hard` is
/// the difficulty the mod calls Hard, and the seat earns the mod's income for
/// it. Under 3.1c's names easy is OA_DIFFICULTY_EASY, medium
/// OA_DIFFICULTY_MEDIUM and hard OA_DIFFICULTY_HARD.
///
/// @param difficulty the level's difficulty, as its manifest writes it
/// @param names the mod's ai.difficulty-names record; a default record is
///        3.1c's names
/// @return OA_DIFFICULTY_EASY, MEDIUM or HARD
[[nodiscard]] int32_t level_difficulty(
    oa::formats::oabrain::Difficulty difficulty,
    const oa::data::match_rules::AiDifficultyNames& names
) noexcept;

/// Returns the difficulty a brain level plays at as a seat record holds it:
/// `level_difficulty` with easy for OA_DIFFICULTY_EASY, medium for
/// OA_DIFFICULTY_MEDIUM and hard for OA_DIFFICULTY_HARD.
///
/// @param difficulty the level's difficulty, as its manifest writes it
/// @param names the mod's ai.difficulty-names record; a default record is
///        3.1c's names
/// @return the seat record's difficulty
[[nodiscard]] oa::data::brain_library::Difficulty level_seat_difficulty(
    oa::formats::oabrain::Difficulty difficulty,
    const oa::data::match_rules::AiDifficultyNames& names
) noexcept;

/// Applies `choice` to `installed`.
///
/// An unknown level or option, or a value of the wrong type for its
/// option, is an error naming it. The level's difficulty is read by the
/// mod's names (`level_difficulty`).
///
/// @param installed the brain
/// @param choice the level and the options
/// @param names the mod's ai.difficulty-names record; a default record is
///        3.1c's names
/// @param[out] out the resolved seat; unchanged when this returns false
/// @param[out] error the sentence, when this returns false
/// @return true when `out` was written
[[nodiscard]] bool resolve_seat(
    const InstalledBrain& installed,
    const BrainSeatChoice& choice,
    const oa::data::match_rules::AiDifficultyNames& names,
    ResolvedSeat& out,
    std::string& error
);

/// Fills the views `seat_brain` takes.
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

/// The notice when a seated brain's turn fails.
inline constexpr std::string_view brain_stopped_words =
    "{brain} stopped ({reason}); the engine plays this seat on";
/// The notice when a brain is refused or fails to start.
inline constexpr std::string_view brain_could_not_start_words =
    "{brain} could not start ({reason}); the engine plays this seat";
/// The notice when fits declines the game.
inline constexpr std::string_view brain_does_not_fit_words =
    "{brain} does not fit this game ({reason}); the engine plays this seat";

/// Brain Lab's notice of what a brain owes for turns past its budget, posted
/// every `brain_debt_notice_ticks` while it owes anything or had a turn cut
/// short or skipped.
inline constexpr std::string_view brain_debt_words =
    "{brain} is behind on its turns: it owes {seconds} s and {millions} million "
    "instructions, and {cut} were cut short and {skipped} skipped since the last notice";
/// Ticks between two of Brain Lab's debt notices: ten seconds of play.
inline constexpr uint32_t brain_debt_notice_ticks = 300;

/// Fills brain_debt_words.
///
/// The time is written in seconds and the instructions in millions, each to
/// one decimal place. The sentence is the player's language when a
/// catalogue is loaded, and the English words otherwise.
///
/// @param brain the manifest's name
/// @param time_micros real time owed, in microseconds
/// @param instructions instructions owed
/// @param cut turns cut short since the last notice
/// @param skipped turns skipped since the last notice
/// @return the sentence
[[nodiscard]] std::string brain_debt_notice(
    std::string_view brain,
    uint64_t time_micros,
    uint64_t instructions,
    uint32_t cut,
    uint32_t skipped
);

/// Fills `{brain}` and `{reason}` in one interface sentence.
///
/// `reason` is cut to 160 bytes on a character boundary. The sentence is
/// the player's language when a catalogue is loaded, and the English words
/// otherwise.
///
/// @param words the English interface words
/// @param brain the manifest's name
/// @param reason why the brain stopped or could not play
/// @return the sentence
[[nodiscard]] std::string
brain_notice(std::string_view words, std::string_view brain, std::string_view reason);

/// One seat's log under the data directory's logs folder.
///
/// The file is `<data>/logs/brains/seat-<n>.log`, where n is the player
/// index plus one. It is begun anew for each brain seated there. It stops
/// growing at 1 MiB. A file that cannot be written is reported once.
class BrainLog {
  public:

    /// Opens the seat's log and writes its first line.
    ///
    /// An earlier file at the same path is replaced. A failure leaves the
    /// log closed and is reported once on standard error.
    ///
    /// @param data_directory the per-user data directory
    /// @param player player index, 0 to 9
    /// @param name the manifest's name
    /// @param version the brain's version
    /// @param id the brain's id
    /// @param level the chosen level's id
    /// @param seed the match seed
    void begin(
        const std::filesystem::path& data_directory,
        uint8_t player,
        std::string_view name,
        std::string_view version,
        std::string_view id,
        std::string_view level,
        uint32_t seed
    );

    /// Writes `tick <t>: <line>`.
    ///
    /// @param tick the match tick
    /// @param text the printed line
    void line(uint32_t tick, std::string_view text);

    /// Writes the stop and each line of the traceback.
    ///
    /// @param tick the match tick
    /// @param error the script error
    void stop(uint32_t tick, const oa::data::script_host::ScriptError& error);

    /// Writes a turn cut short, `tick <t>: cut: ` and the error, then each
    /// line of the traceback: where the turn was when it was cut.
    ///
    /// @param tick the match tick
    /// @param error why the turn was cut
    void cut(uint32_t tick, const oa::data::script_host::ScriptError& error);

    /// Writes a stop whose reason is already text.
    ///
    /// @param tick the match tick
    /// @param reason the sentence
    void stop_text(uint32_t tick, std::string_view reason);

    /// Reports once that this seat's log could not be written.
    ///
    /// @param player player index, 0 to 9
    void fail(uint8_t player);

    /// The log path. Empty before begin.
    ///
    /// @return the path
    [[nodiscard]] const std::filesystem::path& path() const noexcept;

    /// The manifest name stored by begin.
    ///
    /// @return the name; empty before begin
    [[nodiscard]] std::string_view name() const noexcept;

    /// Whether the file is open for writing.
    ///
    /// @return true when lines can be written
    [[nodiscard]] bool open() const noexcept;

  private:

    /// Writes `tick <t>: <label>: ` and the error, then each line of the traceback.
    ///
    /// @param tick the match tick
    /// @param label `stopped` or `cut`
    /// @param error the script error
    void write_error(
        uint32_t tick, std::string_view label, const oa::data::script_host::ScriptError& error
    );

    /// Writes one line, or the closing note when the file would pass 1 MiB.
    ///
    /// @param text the line, without its newline
    void write_line(std::string_view text);

    /// Reports once that this seat's log could not be written.
    void report_unwritable();

    /// The open file. Null until `begin`, so a seat with no brain holds no
    /// stream or stream buffer.
    std::unique_ptr<std::ofstream> out_{};
    std::filesystem::path path_{};
    std::string name_{};
    std::size_t bytes_{};
    uint8_t player_{};
    bool full_{};
    bool failed_{};
    bool reported_{};
};

} // namespace oa::app
