// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature definitions, read once for both games.
//
// A feature section becomes one record: its name and description, footprint
// and height, then either a model or a picture file with its sequences, the
// numbers, the flag word, the burn weapon and, for an animating feature, the
// two cursors. A picture file an earlier record already names is not opened
// again: the record stores the reuse word and reads its sequences from that
// earlier file. Wreck links start as the none index and a second pass over the
// table fills them, appending every wreck the table lacks and linking it in
// turn.
//
// Each game supplies a policy type. It names the record, holds the table and
// the open documents, and gives:
//
//   Record                    the feature record
//   records                   std::vector<Record>&, the table
//   documents                 std::span<const formats::tdf::OwnedDocument>
//   picture_mask              flag bit of a picture feature
//   animating_mask            flag bit that starts the cursors
//   file                      member pointer to the record's picture file name
//   reuse_word                text stored for a picture file opened earlier
//   name_limit                characters of the requested name a record keeps
//   description_limit         characters of the description a record keeps
//   empty_object_is_picture   whether `object=;` still reads a picture
//   empty_sequence_opens      whether an empty sequence name is opened
//   missing_stops             whether a missing section or wreck ends the pass
//   keeps_names               whether the names a file asked for are kept
//   links                     LinkKey<Record>[], the wreck keys in link order
//   archive(record)           the record's opened picture file
//   open_object(record, name) opens the model and stores what it needs
//   open_picture(record, name) opens the picture file, stores and returns it
//   open_sequence(key, archive, name) opens one sequence
//   own_sequences(record, section, archive) sequences only this game reads
//   energy(section)           the energy value
//   flags(section, word)      the flag word
//   own_keys(record, section, name) keys only this game reads
//   burn_weapon(section)      the burn weapon
//   start_cursor(cursor, sequence) starts a cursor on a sequence
//
// and, when keeps_names is set, keep_picture_name(name), push_names() and
// keep_link_name(index, slot, name).
#pragma once

#include "oa/base/game_math.hpp"
#include "oa/base/text.hpp"
#include "oa/formats/tdf.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <string_view>

namespace oa::data::feature_defs {

/// Index that means no feature. A table holds at most this many records.
inline constexpr uint16_t no_feature = 0xffff;
/// Bytes of one value read from a section, its terminating NUL included.
inline constexpr std::size_t text_capacity = 0x100;
/// Simulation ticks in each second of a sparktime.
inline constexpr double spark_ticks_per_second = 30.0;

/// Why a feature was not loaded.
enum class Failure : uint8_t {
    none,
    missing, ///< no document has a section of that name
    full,    ///< the table already holds no_feature records
};

/// The index of a feature, or why there is none.
struct Loaded {
    uint16_t index = no_feature;
    Failure failure = Failure::none;
    std::string name{}; ///< the feature without a section, for Failure::missing

    /// Returns whether nothing failed.
    [[nodiscard]] bool ok() const noexcept { return failure == Failure::none; }
};

/// One picture sequence key.
template <typename Record>
struct SequenceKey {
    const char* key{};
    bool one_shot{}; ///< a sequence that plays once and does not loop
    void (*store)(Record& record, uint32_t sequence){};
};

/// The six sequences both games read, in the order they are opened.
template <typename Record>
inline constexpr SequenceKey<Record> sequence_keys[] = {
    {"seqname", false, [](Record& record, uint32_t sequence) { record.seq_name = sequence; }},
    {"seqnameshad",
     false,
     [](Record& record, uint32_t sequence) { record.seq_name_shadow = sequence; }},
    {"seqnameburn",
     true,
     [](Record& record, uint32_t sequence) { record.seq_name_burn = sequence; }},
    {"seqnameburnshad",
     true,
     [](Record& record, uint32_t sequence) { record.seq_name_burn_shadow = sequence; }},
    {"seqnamedie", true, [](Record& record, uint32_t sequence) { record.seq_name_die = sequence; }},
    {"seqnamedieshad", true, [](Record& record, uint32_t sequence) {
         record.seq_name_die_shadow = sequence;
     }},
};

/// One wreck key and the record field its index goes to.
template <typename Record>
struct LinkKey {
    const char* key{};
    void (*store)(Record& record, uint16_t index){};
};

/// Returns a record's name, which has no terminating NUL when it fills the field.
///
/// @param record feature record
/// @return the name, at most the field's size
template <typename Record>
[[nodiscard]] std::string_view stored_name(const Record& record) noexcept {
    const auto* end = static_cast<const char*>(std::memchr(record.name, 0, sizeof record.name));
    return {
        record.name,
        end != nullptr ? static_cast<std::size_t>(end - record.name) : sizeof record.name
    };
}

/// Finds the first top-level section of a name across the documents, ignoring ASCII case.
///
/// @param documents feature documents in listing order
/// @param name feature name; need not be NUL-terminated
/// @return the section, or null when no document has it
[[nodiscard]] inline const formats::tdf::Block* find_section(
    std::span<const formats::tdf::OwnedDocument> documents, std::string_view name
) noexcept {
    for (const auto& document : documents)
        for (uint32_t index = 0; index < formats::tdf::child_count(document.root()); ++index) {
            const auto* section = formats::tdf::child_at(document.root(), index);
            if (base::text::iequals(section->name, name))
                return section;
        }
    return nullptr;
}

/// Finds the first record of a name, ignoring ASCII case.
///
/// @param records feature table
/// @param name feature name
/// @return the index, or no_feature
template <typename Record>
[[nodiscard]] uint16_t find_name(std::span<const Record> records, std::string_view name) noexcept {
    for (std::size_t index = 0; index < records.size() && index < no_feature; ++index)
        if (base::text::iequals(stored_name(records[index]), name))
            return static_cast<uint16_t>(index);
    return no_feature;
}

/// Opens the sequence one key names and stores it.
///
/// A missing key stores nothing, and so does an empty name unless the game
/// opens those.
///
/// @param policy the game's policy
/// @param[in,out] record record being read
/// @param section the feature's section
/// @param key sequence key
/// @param archive picture file the sequence is in
template <typename Policy>
void read_sequence(
    Policy& policy,
    typename Policy::Record& record,
    const formats::tdf::Block* section,
    const SequenceKey<typename Policy::Record>& key,
    uint32_t archive
) {
    char name[text_capacity];
    if (!formats::tdf::get_string(section, key.key, name, sizeof name, nullptr))
        return;
    if (name[0] == '\0' && !Policy::empty_sequence_opens)
        return;
    key.store(record, policy.open_sequence(key, archive, name));
}

/// Reads a picture feature's file and its sequences.
///
/// A file name whose bytes, as far as the record's field holds them, match the
/// field of an earlier record stores the reuse word and reads its sequences
/// from that record's file. Any other name is opened and stored.
///
/// @param policy the game's policy
/// @param[in,out] record record being read
/// @param section the feature's section
template <typename Policy>
void read_picture(
    Policy& policy, typename Policy::Record& record, const formats::tdf::Block* section
) {
    using Record = typename Policy::Record;
    char name[text_capacity];
    if (formats::tdf::get_string(section, "filename", name, sizeof name, "")) {
        if constexpr (Policy::keeps_names)
            policy.keep_picture_name(name);
    }
    auto& stored = record.*Policy::file;
    uint32_t archive = 0;
    bool reused = false;
    for (const Record& earlier : policy.records) {
        if (std::strncmp(earlier.*Policy::file, name, sizeof stored) != 0)
            continue;
        std::memcpy(stored, Policy::reuse_word.data(), Policy::reuse_word.size());
        archive = Policy::archive(earlier);
        reused = true;
        break;
    }
    if (!reused) {
        archive = policy.open_picture(record, name);
        base::text::copy_padded(stored, name, sizeof stored);
    }
    for (const auto& key : sequence_keys<Record>)
        read_sequence(policy, record, section, key, archive);
    policy.own_sequences(record, section, archive);
}

/// Appends one section as a new record.
///
/// The record starts clear and is named as requested. Its wreck links are the
/// none index until link_wrecks fills them.
///
/// @param policy the game's policy
/// @param section the feature's section
/// @param name requested spelling of the feature's name
/// @return the new index, or Failure::full
template <typename Policy>
Loaded append(Policy& policy, const formats::tdf::Block* section, std::string_view name) {
    using Record = typename Policy::Record;
    namespace tdf = formats::tdf;
    if (policy.records.size() >= no_feature)
        return {no_feature, Failure::full, {}};
    Record record{};
    std::memcpy(record.name, name.data(), std::min(name.size(), Policy::name_limit));
    if (const char* description = tdf::find_value(section, "description"))
        base::text::copy_padded(record.description, description, Policy::description_limit);
    record.footprint_x =
        static_cast<decltype(record.footprint_x)>(tdf::get_int(section, "footprintx", 0));
    record.footprint_z =
        static_cast<decltype(record.footprint_z)>(tdf::get_int(section, "footprintz", 0));
    record.height = static_cast<decltype(record.height)>(tdf::get_int(section, "height", 0));

    char object[text_capacity];
    const bool keyed = tdf::get_string(section, "object", object, sizeof object, "");
    if (keyed && !(Policy::empty_object_is_picture && object[0] == '\0')) {
        record.flags = static_cast<decltype(record.flags)>(record.flags & ~Policy::picture_mask);
        policy.open_object(record, object);
    } else {
        record.flags = static_cast<decltype(record.flags)>(record.flags | Policy::picture_mask);
        read_picture(policy, record, section);
    }

    record.spread_chance =
        static_cast<decltype(record.spread_chance)>(tdf::get_int(section, "spreadchance", 0));
    record.energy = Policy::energy(section);
    record.damage = static_cast<decltype(record.damage)>(tdf::get_int(section, "damage", 0));
    record.flags = static_cast<decltype(record.flags)>(Policy::flags(section, record.flags));
    policy.own_keys(record, section, name);
    // Seconds to ticks: truncated toward zero at 64 bits, the field's low bits kept.
    record.spark_time = static_cast<decltype(record.spark_time)>(base::game_math::truncate_to_int64(
        tdf::get_double(section, "sparktime", 0.0) * spark_ticks_per_second
    ));
    record.burn_weapon = policy.burn_weapon(section);
    if ((record.flags & Policy::animating_mask) != 0) {
        if (record.seq_name != 0)
            policy.start_cursor(record.animation_cursor, record.seq_name);
        if (record.seq_name_shadow != 0)
            policy.start_cursor(record.shadow_cursor, record.seq_name_shadow);
    }
    for (const auto& link : Policy::links)
        link.store(record, no_feature);

    const auto index = static_cast<uint16_t>(policy.records.size());
    policy.records.push_back(record);
    if constexpr (Policy::keeps_names)
        policy.push_names();
    return {index, Failure::none, {}};
}

/// Appends the first section of a name.
///
/// A name already in the table is appended again.
///
/// @param policy the game's policy
/// @param name feature name, which the new record keeps as spelled
/// @return the new index, Failure::missing or Failure::full
template <typename Policy>
Loaded load(Policy& policy, std::string_view name) {
    const auto* section = find_section(policy.documents, name);
    if (section == nullptr)
        return {no_feature, Failure::missing, std::string(name)};
    return append(policy, section, name);
}

/// Returns the index of a name, appending its section when the table lacks it.
///
/// @param policy the game's policy
/// @param name feature name
/// @return the index, Failure::missing or Failure::full
template <typename Policy>
Loaded find_or_load(Policy& policy, std::string_view name) {
    const uint16_t existing =
        find_name(std::span<const typename Policy::Record>(policy.records), name);
    if (existing != no_feature)
        return {existing, Failure::none, {}};
    return load(policy, name);
}

/// Fills the wreck links of every record, in table order.
///
/// Each record's section is found again by its stored name, and each of the
/// game's link keys is read in order: a missing key stores the none index, a
/// present one the index of the feature it names, appended when the table
/// lacks it. Appended records are linked in turn. Where the game stops on a
/// missing feature, the first record without a section, or the first wreck
/// that cannot be loaded, ends the pass with the links before it stored;
/// otherwise such a link stores the none index and the pass carries on.
///
/// @param policy the game's policy
/// @return the failure that ended the pass, or one with no failure
template <typename Policy>
Loaded link_wrecks(Policy& policy) {
    for (std::size_t index = 0; index < policy.records.size(); ++index) {
        const std::string_view name = stored_name(policy.records[index]);
        const auto* section = find_section(policy.documents, name);
        if (section == nullptr && Policy::missing_stops)
            return {no_feature, Failure::missing, std::string(name)};
        for (std::size_t slot = 0; slot < std::size(Policy::links); ++slot) {
            char target[text_capacity];
            uint16_t linked = no_feature;
            if (formats::tdf::get_string(
                    section, Policy::links[slot].key, target, sizeof target, nullptr
                )) {
                Loaded resolved = find_or_load(policy, target);
                if (!resolved.ok() && Policy::missing_stops)
                    return resolved;
                linked = resolved.index;
                if constexpr (Policy::keeps_names)
                    policy.keep_link_name(index, slot, target);
            }
            Policy::links[slot].store(policy.records[index], linked);
        }
    }
    return {};
}

} // namespace oa::data::feature_defs
