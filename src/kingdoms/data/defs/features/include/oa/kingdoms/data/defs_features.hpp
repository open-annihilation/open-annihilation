// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature definitions: the map objects a feature file names, their pictures
// or models, the wrecks they become, and whether a wreck rots away.
#pragma once

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::data::defs_features {

/// Bytes of a name this loader keeps beside a feature, its terminating NUL
/// included. A value of 255 characters keeps the last byte for the NUL.
inline constexpr std::size_t feature_text_capacity = 0x100;

/// How many features one table holds. The index stored for a wreck is 16
/// bits, and the none index is the last of those values, so a table stops
/// one short of that.
inline constexpr uint32_t feature_table_limit = 65535u;

/// A name this loader remembers because a feature file asked for it.
///
/// The bits name the keys that were present. An empty value still sets its
/// bit, so a blank picture sequence is distinct from a sequence the file
/// never mentioned. The feature record stores the opened picture, model or
/// sequence, which stays 0 when nothing opened it; these names are what the
/// file asked for.
inline constexpr uint32_t key_filename = 1u << 0;
inline constexpr uint32_t key_object = 1u << 1;
inline constexpr uint32_t key_sequence = 1u << 2;
inline constexpr uint32_t key_shadow = 1u << 3;
inline constexpr uint32_t key_burn = 1u << 4;
inline constexpr uint32_t key_burn_shadow = 1u << 5;
inline constexpr uint32_t key_die = 1u << 6;
inline constexpr uint32_t key_die_shadow = 1u << 7;
inline constexpr uint32_t key_front_flame = 1u << 8;
inline constexpr uint32_t key_back_flame = 1u << 9;
inline constexpr uint32_t key_sound_class = 1u << 10;
inline constexpr uint32_t key_damage_category = 1u << 11;
inline constexpr uint32_t key_dead = 1u << 12;
inline constexpr uint32_t key_burnt = 1u << 13;
inline constexpr uint32_t key_burn_weapon = 1u << 14;

/// The names one feature file asked for, beside the feature record.
struct FeatureText {
    char filename[feature_text_capacity]{};
    char object[feature_text_capacity]{};
    char sequence[feature_text_capacity]{};
    char shadow[feature_text_capacity]{};
    char burn[feature_text_capacity]{};
    char burn_shadow[feature_text_capacity]{};
    char die[feature_text_capacity]{};
    char die_shadow[feature_text_capacity]{};
    char front_flame[feature_text_capacity]{};
    char back_flame[feature_text_capacity]{};
    char sound_class[feature_text_capacity]{};
    char damage_category[feature_text_capacity]{};
    char dead[feature_text_capacity]{};
    char burnt[feature_text_capacity]{};
    uint32_t present{};
};

/// Opens the pictures, the model and the burn weapon a feature names.
///
/// Every function may be null. A null host, or a null function, leaves that
/// reference 0 and still records the name. Pointers passed in are valid only
/// for the call: the cursor is the feature's own cursor, and the burn-weapon
/// block belongs to the file being read.
struct FeatureHost {
    void* user{};
    /// Opens anims\<filename>.GAF. `filename` is the picture name, not the path.
    uint32_t (*open_picture)(void* user, const char* filename){};
    /// Opens one sequence from a picture file. `picture` is 0 when the
    /// picture was reused and that earlier feature had not opened one.
    uint32_t (*open_sequence)(void* user, uint32_t picture, const char* name){};
    /// Opens a flame. The same string is the picture file and the sequence.
    uint32_t (*open_flame)(void* user, const char* name){};
    /// Opens the model named by the object key.
    uint32_t (*open_model)(void* user, const char* object_name){};
    /// Fills the weapon the BurnWeapon block describes.
    uint32_t (*open_burn_weapon)(void* user, const formats::tdf::Block* block){};
    /// Sets the sequence's mode byte. Burn, die and flame sequences start at
    /// 0. A front or back flame then sets the burn sequence's mode to 1 when
    /// that burn sequence was opened.
    void (*mark_sequence)(void* user, uint32_t sequence, uint8_t mode){};
    /// Starts a cursor on a sequence. Called only when the feature animates
    /// and the sequence reference is not 0.
    void (*start_cursor)(
        void* user, oa::kingdoms::KingdomsFeatureCursor* cursor, uint32_t sequence
    ){};
};

/// Sides, sound-class names and the picture palette a feature load can see.
///
/// A null table pointer uses none of these: no side matches, no sound class
/// is known, the palette reference is 0 and nothing is opened. A negative
/// count is treated as no entries. Side prefixes are the four bytes each
/// side stores. Sound-class names are matched in order, ignoring ASCII case,
/// and the first match is the class number.
struct FeatureSources {
    const oa::kingdoms::KingdomsSide* sides{};
    int32_t side_count{};
    /// Palette stored when the object name matches no side prefix.
    uint32_t feature_palette{};
    const char* const* sound_classes{};
    int32_t sound_class_count{};
    const FeatureHost* host{};
};

/// The features loaded so far and the names beside each one.
///
/// The two lists stay the same length. A new record starts clear, so a byte
/// the load does not write stays 0.
struct FeatureTable {
    std::vector<oa::kingdoms::KingdomsFeature> features;
    std::vector<FeatureText> text;
};

/// One feature file's text. The text need not be NUL-terminated.
struct FeatureFile {
    const char* text{};
    uint32_t length{};
};

/// Feature documents kept open while a map loads its features and wrecks.
struct FeatureFiles {
    std::vector<formats::tdf::OwnedDocument> documents;

    /// Also releases an interrupted load when its match goes away.
    ~FeatureFiles() noexcept;
};

/// Opens the feature files in directory order, including nested directories.
/// Missing and empty files contribute no document. A read error from the
/// mounted store propagates to the caller.
///
/// @param store mounted game data
/// @param[out] files documents retained by this match
void net_list_feature_files(const AssetStore& store, FeatureFiles& files);

/// Releases all feature file trees and their directory storage.
///
/// @param[in,out] files documents to release after the wreck pass
void release_feature_files(FeatureFiles& files) noexcept;

/// Finds the first section for a stored feature, including a full-width name.
/// @param files documents kept open until all wrecks are linked
/// @param feature loaded map or replacement definition
/// @return the selected block until file release, or null on a miss
[[nodiscard]] const formats::tdf::Block*
feature_section(const FeatureFiles& files, const KingdomsFeature& feature) noexcept;

/// Appends one definition from the first open file that contains it.
///
/// @param files documents searched in directory order
/// @param name requested feature, including its original spelling
/// @param[in,out] table definitions in load order, including repeated names
/// @param sources sides, classes and picture services
/// @return the new index or OA_KINGDOMS_NO_FEATURE on a miss or full table
[[nodiscard]] uint16_t load_named_feature(
    const FeatureFiles& files, const char* name, FeatureTable& table, const FeatureSources* sources
);

/// Loads the map's requested features and wrecks from open documents.
///
/// @param files documents to search in order, first matching section wins
/// @param names feature names in map index order
/// @param[out] table parsed features, cleared on a missing name
/// @param sources sides, classes and picture services
/// @return false if a requested name cannot be loaded
[[nodiscard]] bool load_feature_names(
    const FeatureFiles& files,
    std::span<const char* const> names,
    FeatureTable* table,
    const FeatureSources* sources
);

/// Drops every feature and every saved name.
///
/// @param[out] table table to clear; null is ignored
void reset(FeatureTable* table) noexcept;

/// Finds a feature by name, ignoring ASCII case.
///
/// The first match wins. A name of 128 characters has no terminating NUL in
/// the record; the search still stops at 128 bytes.
///
/// @param table features to search; null returns the none index
/// @param name name to find; null returns the none index
/// @return the index, or OA_KINGDOMS_NO_FEATURE
[[nodiscard]] uint16_t find(const FeatureTable* table, const char* name) noexcept;

/// Appends the named section of one file.
///
/// A section that is missing does not grow the table. A name that is already
/// loaded is appended again. Wreck links are left as the none index; a
/// catalog or a name list resolves them afterwards. The stored name is the
/// requested spelling.
///
/// @param[in,out] table table to grow; null returns the none index
/// @param document file that holds the section; null returns the none index
/// @param name section name; null returns the none index
/// @param sources sides, classes and host; null uses none
/// @return the new index, or OA_KINGDOMS_NO_FEATURE when the section is
///         missing or the table is full
[[nodiscard]] uint16_t load_feature(
    FeatureTable* table,
    const formats::tdf::Document* document,
    const char* name,
    const FeatureSources* sources
);

/// Clears the table and loads every section of one file.
///
/// The first of two sections with the same name, ignoring ASCII case, is the
/// one that is kept. Wrecks named by those sections are loaded from this
/// file, then a feature that rots is checked along its wrecks.
///
/// @param text file text; need not be NUL-terminated
/// @param length bytes of text; 0 fails and leaves the table clear
/// @param[out] table table to fill; cleared even when loading fails
/// @param sources sides, classes and host; null uses none
/// @param[out] error parse failure; may be null
/// @return false when the text is missing or does not parse
[[nodiscard]] bool load_text(
    const char* text,
    uint32_t length,
    FeatureTable* table,
    const FeatureSources* sources,
    formats::tdf::ParseError* error
);

/// Clears the table and loads each file's sections, in the order given.
///
/// A section name already loaded, ignoring ASCII case, is skipped, so the
/// first file to name it wins. After the files, wrecks are loaded and a
/// rotting feature is checked along its wrecks. The caller lists the files;
/// this does not search a directory.
///
/// @param files feature files, directory order
/// @param[out] table table to fill; cleared even when loading fails
/// @param sources sides, classes and host; null uses none
/// @param[out] error parse failure of the first file that does not parse
/// @return false when a file is missing or does not parse
[[nodiscard]] bool load_catalog(
    std::span<const FeatureFile> files,
    FeatureTable* table,
    const FeatureSources* sources,
    formats::tdf::ParseError* error
);

/// Clears the table and loads the requested names, in the order given.
///
/// Each name is appended even when an earlier name was the same. A requested
/// name with no section fails and leaves the table clear. Wrecks are then
/// loaded, including wrecks of wrecks. A wreck name that no file defines
/// stays the none index and does not fail the load.
///
/// @param files feature files searched for the names
/// @param names section names, in the order to append them
/// @param[out] table table to fill; cleared even when loading fails
/// @param sources sides, classes and host; null uses none
/// @param[out] error parse failure of the first file that does not parse
/// @return false when a file does not parse, a requested name is missing, or
///         the table cannot hold a requested name
[[nodiscard]] bool load_names(
    std::span<const FeatureFile> files,
    std::span<const char* const> names,
    FeatureTable* table,
    const FeatureSources* sources,
    formats::tdf::ParseError* error
);

} // namespace oa::kingdoms::data::defs_features
