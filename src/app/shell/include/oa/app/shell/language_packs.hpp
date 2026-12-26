// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Language packs read from their folders (oa/data/languages/language_pack.hpp):
// a packager's, in the languages folder beside the game's other files;
// the player's, in Languages in their own folder; and a mod's, in its
// languages folder. Each pack is a folder named by its tag, holding
// language.yaml and its tables. The engine ships no packs.

#pragma once

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/languages/language_pack.hpp"
#include "oa/platform/text_font.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// The folder beside the game's other files that holds interface catalogue
/// files and a packager's language packs. The engine ships no packs.
inline constexpr std::string_view engine_languages_folder = "languages";

/// The folder of the player's own folder that holds their language packs.
inline constexpr std::string_view player_languages_folder =
    oa::data::languages::player_languages_folder;

/// A language pack read from its folder.
struct LoadedLanguagePack {
    /// The pack's tables.
    oa::data::languages::LanguagePack pack;
    /// The folder it was read from; its files folder answers the game
    /// data's language folders.
    std::filesystem::path folder{};
    /// The warm-up text, drawn into the glyph store when the language is
    /// shown; empty when the manifest names none.
    std::string warmup{};
    /// The pack has texts for Open Annihilation's own screens.
    bool has_interface{};
};

/// One font file of a pack, at its path in the pack's fonts folder.
struct PackFontFile {
    std::filesystem::path file{};             ///< the font file
    oa::platform::text_font::FaceRole role{}; ///< how the face is drawn
};

/// Returns a pack's font files, in the manifest's order.
///
/// Each file is <folder>/fonts/<file>. A name the manifest accepted is
/// used as it is; reading the pack has already required the file to be there.
///
/// @param pack the pack
/// @return the files
[[nodiscard]] std::vector<PackFontFile> pack_fonts(const LoadedLanguagePack& pack);

/// The faces and the warm-up text of the packs a language is shown from.
struct LanguageFonts {
    /// The packs' font files in the packs' order, each path once and at most
    /// oa::platform::text_font::most_pack_faces of them.
    std::vector<PackFontFile> files{};
    /// The first pack's warm-up text; empty when none has one.
    std::string warmup{};
};

/// Tells whether two languages are shown in the same faces after the same warm-up.
///
/// @param left one language's fonts
/// @param right the other's
/// @return true when the files, their roles, their order and the warm-ups are equal
[[nodiscard]] bool same_fonts(const LanguageFonts& left, const LanguageFonts& right);

/// Gathers the fonts of the packs a language is shown from.
///
/// Fonts past the most a stack holds are named in one line on the error
/// stream and left out.
///
/// @param packs the packs, in the order their text is looked up; null is skipped
/// @return their fonts
[[nodiscard]] LanguageFonts gather_language_fonts(std::span<const LoadedLanguagePack* const> packs);

/// Puts a language's faces on a stack in place of the packs' faces it holds.
///
/// A file that does not open is named on the error stream and left out.
///
/// @param[in,out] stack the open stack
/// @param fonts the language's fonts
void put_language_fonts(oa::platform::text_font::FontStack& stack, const LanguageFonts& fonts);

/// Gives the least pixel size a language's ideographs are drawn at.
///
/// @param language the language
/// @return oa::platform::text_font::least_cjk_language_pixel_size for
///     Chinese, Japanese and Korean, 0 for any other
[[nodiscard]] int32_t least_ideograph_size(const oa::data::languages::Language& language) noexcept;

/// Reads every language pack in a folder: each folder in it that holds
/// language.yaml, except one whose name starts with '.' (the installer's
/// own staging and discard folders). A pack whose manifest or a table does
/// not read is reported and left out whole; tables larger than
/// oa::data::languages::most_pack_table_bytes are refused.
///
/// @param root the folder that holds the packs' folders; one that is not
///     there holds none
/// @param[in,out] packs the packs read are added at the end, in the order
///     of their folders' names
/// @param[in,out] catalogue each pack's interface.tdf is added to it; null
///     checks that the file is one the catalogue reads and adds nothing
void read_language_packs(
    const std::filesystem::path& root,
    std::vector<std::unique_ptr<LoadedLanguagePack>>& packs,
    oa::data::languages::InterfaceText* catalogue
);

/// Reads every language pack in a folder that is for one base game.
///
/// The rules are read_language_packs'. A pack whose games are only the
/// other title is left out and is not reported: it is not offered for
/// `game_id`. read_language_packs asks this for the game in play.
///
/// @param root the folder that holds the packs' folders
/// @param[in,out] packs the packs read are added at the end, in the order
///     of their folders' names
/// @param[in,out] catalogue each pack's interface.tdf is added to it; null
///     checks that the file is one the catalogue reads and adds nothing
/// @param game_id the base game the packs are being offered to, as
///     "kingdoms" or "totala"
/// @param refuse says why the game will not show a pack whose tables read,
///     which is reported; empty for one it shows. No function refuses none.
void read_language_packs_for(
    const std::filesystem::path& root,
    std::vector<std::unique_ptr<LoadedLanguagePack>>& packs,
    oa::data::languages::InterfaceText* catalogue,
    std::string_view game_id,
    const std::function<std::string(const oa::data::languages::LanguagePack&)>& refuse = {}
);

/// Returns the registry entries of the packs, in the order of the groups
/// and of the packs in each group.
///
/// @param packs the groups; a null group is skipped
/// @return one entry per pack, as its manifest describes it
[[nodiscard]] std::vector<oa::data::languages::LanguageEntry> installed_entries(
    std::initializer_list<const std::vector<std::unique_ptr<LoadedLanguagePack>>*> packs
);

/// Adds a pack's interface.tdf to a catalogue.
///
/// A pack without one adds nothing. A file that does not read is reported.
///
/// @param folder the pack's folder
/// @param catalogue the catalogue
void add_pack_interface_text(
    const std::filesystem::path& folder, oa::data::languages::InterfaceText& catalogue
);

/// Adds each pack's interface.tdf to a catalogue, in the packs' order.
///
/// A file that does not read is reported and skipped. read_language_packs
/// has already left out a pack whose interface.tdf the catalogue refuses,
/// so this adds the texts after the catalogue's own files.
///
/// @param packs the packs, in the order their texts replace earlier ones
/// @param catalogue the catalogue
void add_pack_interface_texts(
    const std::vector<std::unique_ptr<LoadedLanguagePack>>& packs,
    oa::data::languages::InterfaceText& catalogue
);

/// Reads a file of a pack's files folder, of at most the bytes the TDF
/// reader takes.
///
/// A symbolic link is read only when its target stays inside the pack folder.
///
/// @param pack_root the pack folder the file must stay inside
/// @param file the file
/// @param[out] failure why it was not read
/// @return its bytes; nothing when it is not there, is larger, leaves the
///     pack or does not read
[[nodiscard]] std::optional<std::string> read_pack_file(
    const std::filesystem::path& pack_root, const std::filesystem::path& file, std::string& failure
);

/// Finds a file of the game data's language folders in a pack's files
/// folder, matching each name without regard to case.
///
/// @param pack the pack
/// @param path the file's path in the game data, its names parted by '/'
///     or '\\', as "camps/briefs-Chinese/arm01.txt"
/// @return the file on this machine; empty when the pack has none, or when
///     no folder of the path is one of the pack's word's language folders
///     (<folder>-<word>)
[[nodiscard]] std::filesystem::path
language_pack_file(const LoadedLanguagePack& pack, std::string_view path);

} // namespace oa::app
