// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/platform/preferences/identity.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace oa::platform::preferences {
using Values = std::map<std::string, std::string>;
/// Returns the preferences file in the platform's user configuration location.
///
/// Never the installation, executable, asset directory or current working
/// directory. Throws std::runtime_error when the user directory cannot be
/// resolved.
///
/// @return the file path; the file need not exist
std::filesystem::path default_file();
/// Returns the platform's per-user folder for data the engine keeps, such as game data it unpacks.
///
/// On macOS and Windows it is the folder that holds the preferences file:
/// Application Support/net.coreprime.open-annihilation, as
/// apple_data_directory() settles it, and Local AppData/CorePrime/Open
/// Annihilation. On Linux it is $XDG_DATA_HOME/open-annihilation, or
/// $HOME/.local/share/open-annihilation when XDG_DATA_HOME is unset or
/// relative. Never the installation, executable, asset directory or current
/// working directory. Throws std::runtime_error when the user directory
/// cannot be resolved.
///
/// @return the folder; it need not exist
std::filesystem::path data_directory();
/// Returns the engine's per-user folder inside a macOS Application Support folder.
///
/// The folder is net.coreprime.open-annihilation. Earlier versions named it
/// com.coreprime.open-annihilation: when only that folder exists, it is
/// renamed to the new name first, so the preferences file and the unpacked
/// game data move with it. When the rename fails, the result is the folder
/// under its earlier name, and a line on standard error says so. While the
/// new folder exists, the earlier one is never touched. Creates, copies and
/// merges nothing, and never throws.
///
/// @param application_support the Application Support folder
/// @return the folder to use; it need not exist
std::filesystem::path apple_data_directory(const std::filesystem::path& application_support);
/// Returns Local AppData's folder for this game: publisher, then the player's folder name.
///
/// @param local_appdata the Local AppData folder
/// @return the folder; it need not exist
[[nodiscard]] std::filesystem::path
windows_data_directory(const std::filesystem::path& local_appdata);
/// Returns the preferences file in a Windows data folder.
///
/// @param local_appdata the Local AppData folder
/// @return the file; it need not exist
[[nodiscard]] std::filesystem::path
windows_preferences_file(const std::filesystem::path& local_appdata);
/// Returns the XDG data folder: `data_home` and the record's XDG folder name.
///
/// @param data_home `$XDG_DATA_HOME`, or `$HOME/.local/share`
/// @return the folder; it need not exist
[[nodiscard]] std::filesystem::path xdg_data_directory(const std::filesystem::path& data_home);
/// Returns the preferences file in an XDG config folder.
///
/// @param config_home `$XDG_CONFIG_HOME`, or `$HOME/.config`
/// @return the file; it need not exist
[[nodiscard]] std::filesystem::path xdg_preferences_file(const std::filesystem::path& config_home);
/// Which machine's folders default_file, data_directory and documents_directory resolve.
enum class LocationLayout : uint8_t {
    host,    ///< this machine
    apple,   ///< Application Support under LocationRoots::application_support
    windows, ///< Local AppData under LocationRoots::local_appdata
    linux,   ///< the XDG folders, and Documents from LocationRoots::home
};

/// The roots a copied home folder stands in for, while use_location_roots is set.
struct LocationRoots {
    /// A macOS Application Support folder.
    std::filesystem::path application_support{};
    /// A Windows Local AppData folder.
    std::filesystem::path local_appdata{};
    /// `$XDG_CONFIG_HOME`, or the `.config` folder of a copied home.
    std::filesystem::path config_home{};
    /// `$XDG_DATA_HOME`, or the `.local/share` folder of a copied home.
    std::filesystem::path data_home{};
    /// The home folder. Documents is `home/Documents`, unless a Linux
    /// user-dirs.dirs under config_home names another.
    std::filesystem::path home{};
};

/// Points default_file, data_directory and documents_directory at a copied home.
///
/// `LocationLayout::host` uses this machine again. The game never calls this:
/// a check of a release's folder does, so the same lookups that find a
/// player's files can be aimed at a copy, on each platform's layout.
///
/// @param layout which platform's folders to resolve
/// @param roots the copy those folders are taken from; ignored for the host
void use_location_roots(LocationLayout layout, const LocationRoots& roots = {});
/// The name of the player's own folder, which holds their saved games,
/// screenshots, films, recordings and mods, inside their Documents folder.
inline constexpr std::string_view user_folder_name = ::oa::platform::application().user_folder;
/// Returns the player's Documents folder, as the system names it.
///
/// On macOS it is the user's Documents directory as Foundation resolves it.
/// On Windows it is the Documents folder (My Documents on Windows XP),
/// wherever it has been redirected to. On Linux it is the folder
/// XDG_DOCUMENTS_DIR names in user-dirs.dirs, read from $XDG_CONFIG_HOME, or
/// from $HOME/.config when XDG_CONFIG_HOME is unset or relative
/// (xdg_documents_directory), else $HOME/Documents. Never the installation,
/// executable, asset directory or current working directory. Throws
/// std::runtime_error when the folder cannot be resolved.
///
/// @return the folder; it need not exist
std::filesystem::path documents_directory();
/// Returns the folder XDG_DOCUMENTS_DIR names in the text of a user-dirs.dirs
/// file.
///
/// A line reads XDG_DOCUMENTS_DIR="$HOME/name" for a folder in the home
/// folder, or XDG_DOCUMENTS_DIR="/path" for an absolute one; a backslash
/// keeps the character after it, and no other variable is expanded. Spaces
/// may stand before the name and round the '='. The last such line counts;
/// a line of another form, or a comment, is passed over.
///
/// @param text the file's text
/// @param home the home folder that $HOME stands for
/// @return the folder; nullopt when no line names one
std::optional<std::filesystem::path>
xdg_documents_directory(std::string_view text, const std::filesystem::path& home);
/// Returns the player's own folder: user_folder_name inside
/// documents_directory(). Throws std::runtime_error when the Documents
/// folder cannot be resolved.
///
/// @return the folder; it need not exist
std::filesystem::path default_user_folder();
/// Reads a preferences file.
///
/// Its lines may end in LF or CR LF. Throws std::runtime_error for an unreadable, oversized, corrupt or
/// duplicate-key file. Choices kept by hold() are read as if the file had them.
///
/// @param file preferences file
/// @return the key/value map; empty when the file is missing
Values load(const std::filesystem::path& file);
/// Whether save() also makes the replacement of the file last through a
/// system crash.
enum class SyncFolder : uint8_t {
    no,  ///< the file's bytes are flushed before the replace; the folder is left to the system
    yes, ///< the folder is synced after the replace as well, so a system crash leaves the old file or the new one
};
/// Writes a preferences file, replacing it from a temporary file in the same directory.
///
/// The file's folder is made when it is missing; a file named without a
/// folder is written in the current directory. The temporary file is flushed
/// to the disk before it replaces the file, and a failed write preserves the
/// last complete file. On Windows the replace itself is written through to
/// the disk either way; elsewhere SyncFolder::yes also syncs the folder after
/// the rename, and a folder that cannot be synced is left as the system keeps
/// it, the file replaced. Throws std::runtime_error on failure or when the
/// values exceed the size limits. A save that succeeds ends what hold() keeps
/// for the file.
///
/// @param file preferences file
/// @param values key/value map to store
/// @param sync whether the folder is synced after the replace
void save(
    const std::filesystem::path& file, const Values& values, SyncFolder sync = SyncFolder::no
);
/// Keeps choices that save() could not store, for the rest of the run.
///
/// Every later load() of the file returns them in place of what the file
/// still has, so no part of the program goes back to the old choice, and the
/// next save() of what load() returned stores them. The file is not written.
/// Throws std::runtime_error when the file cannot be read.
///
/// @param file preferences file
/// @param values what the save was given; the keys that differ from the file are kept
void hold(const std::filesystem::path& file, const Values& values);
/// Rewrites a preferences file in place, for a small file that is rewritten often.
///
/// Writes the same format as save(), but straight into the file: no
/// temporary file, no rename and no flush, so the system writes it to the
/// disk when it chooses. A crash or a full disk during the write can leave
/// the file cut short, which load() then rejects. The file's folder is made
/// when it is missing; a file named without a folder is written in the
/// current directory. Throws std::runtime_error on failure or when the
/// values exceed the size limits.
///
/// @param file preferences file
/// @param values key/value map to store
void overwrite(const std::filesystem::path& file, const Values& values);

inline constexpr uint32_t default_music_volume = 0x20; // musicvol after RESTORE
inline constexpr uint8_t default_cd_mode = 4;          // cdmode after RESTORE

// Bit 0 of Game.music_flags, stored under the musicmode preference key.
namespace music_flag {
inline constexpr uint16_t mode = 1;
} // namespace music_flag

struct MusicOptions {
    uint32_t music_volume{}; // Game.music_volume
    uint16_t music_flags{};  // Game.music_flags
    uint8_t cd_mode{};       // Game.cd_mode
};

/// Applies the music screen's RESTORE button: default volume and CD mode, music mode on.
///
/// Changes only `options`: no preference is written, no GUI is touched and
/// the CD player's volume is left alone, where 3.1c also updates the CD
/// player and reapplies the saved volumes. The music screen's UNDO button is
/// handled separately.
///
/// @param[in,out] options music settings; musicvol becomes 0x20 and cdmode 4,
///        and bit 0 of the flag word is set when clear, every other bit kept
void restore_music_defaults(MusicOptions& options) noexcept;

/// The shared key that names the game played last: a game's id or its demo's.
inline constexpr std::string_view last_game_key = "open-annihilation.last-game";

/// Writes the game played last.
///
/// A word that is not the id of a known game or of its demo is ignored.
///
/// @param[in,out] values the preferences
/// @param game_id a game's id or its demo's, such as "totala" or "kingdoms-demo"
void remember_last_game(Values& values, std::string_view game_id);

/// Reads the game played last.
///
/// @param values the preferences
/// @return a game's id or its demo's, or nullopt when the key is absent or another word
[[nodiscard]] std::optional<std::string> last_game(const Values& values);

/// The folder one game keeps the player's files in.
///
/// Total Annihilation uses `root` unchanged, so saved games stay where they
/// are. Another game uses the folder its record names inside `root`.
///
/// @param root the player's Open Annihilation folder
/// @param game which game
/// @return that game's folder
[[nodiscard]] std::filesystem::path
game_files_folder(const std::filesystem::path& root, GameId game);

} // namespace oa::platform::preferences
