// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/text.hpp"
#include "oa/formats/tdf.hpp"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <stdint.h>
#include <string_view>

namespace oa::data::campaign_file {

/// Returns a resolved path, or null for an empty slot.
///
/// @param file campaign record
/// @param slot path in the game's table
/// @return the stored path or null
template <typename File, typename Slot>
[[nodiscard]] const char* path(const File& file, Slot slot) noexcept {
    const char* text = file.paths[static_cast<std::size_t>(slot)];
    return text[0] != '\0' ? text : nullptr;
}

/// Replaces the campaign document and clears the previous mission's paths.
///
/// @param[in,out] file campaign record
/// @param name campaign name, empty to unload
/// @param source the game's naming, file services and mission binding
/// @return whether the campaign loaded, independently of its first mission
template <typename File, typename Source>
bool load_file(File& file, const char* name, const Source& source) {
    oa::formats::tdf::document_free(&file.campaign);
    oa::formats::tdf::document_init(&file.campaign);
    if constexpr (Source::pad_strings) {
        constexpr auto last = sizeof file.campaign_name - 1;
        oa::base::text::copy_padded(file.campaign_name, name ? name : "", last);
        file.campaign_name[last] = '\0';
        std::memset(file.paths, 0, sizeof file.paths);
    } else {
        oa::base::text::copy_terminated(file.campaign_name, name ? name : "");
        for (auto& slot : file.paths)
            slot[0] = '\0';
    }
    file.mission_file_size = 0;
    if (!file.campaign_name[0])
        return true;
    source.resolve(file);
    const char* resolved = path(file, source.campaign_slot);
    if (!source.read(file.campaign, resolved)) {
        source.missing(resolved);
        load_file(file, "", source);
        return false;
    }
    source.bind(file, 0);
    return true;
}

/// Constructs an empty campaign for a session.
///
/// @param[out] file fresh record
/// @param kind session kind
/// @param source the game's record defaults and campaign services
template <typename File, typename Kind, typename Source>
void construct(File& file, Kind kind, const Source& source) {
    source.initialize(file);
    file.kind = kind;
    load_file(file, "", source);
}

/// Returns the mission description for the map panel.
///
/// @param file campaign record
/// @return the description, including when empty
template <typename File>
[[nodiscard]] const char* description(const File& file) noexcept {
    return file.description;
}

/// Returns the briefing already held by the mission.
///
/// @param file campaign record
/// @return the current text, or null if absent
template <typename File>
[[nodiscard]] const char* briefing_text(const File& file) noexcept {
    return file.briefing_text;
}

/// A mission bind replaces the text even when absent. A panel refresh
/// keeps the previous text if the path is empty or has no data.
enum class BriefingRead { bind, refresh };

/// Reads the briefing from a language pack or the resolved file.
///
/// @param[in,out] file owner of the briefing text
/// @param files file services, or null when unavailable
/// @param slot briefing path in this game's table
/// @param mode when the game reads the briefing
/// @param pack language pack text, a null data pointer for no override
/// @return the text held after the read
/// @quirk Refreshing drops trailing spaces and line endings but keeps the first byte.
template <typename File, typename Files, typename Slot>
const char* load_briefing_text(
    File& file, const Files* files, Slot slot, BriefingRead mode, std::string_view pack = {}
) {
    if (mode == BriefingRead::bind) {
        std::free(file.briefing_text);
        file.briefing_text = nullptr;
    }
    const char* name = path(file, slot);
    if (!name)
        return briefing_text(file);
    int32_t size{};
    if (!pack.data()) {
        if (!files || !files->size)
            return briefing_text(file);
        size = files->size(files->context, name);
        if (size <= 0 || !files->read ||
            (mode == BriefingRead::bind &&
             static_cast<uint32_t>(size) > oa::formats::tdf::max_input_bytes))
            return briefing_text(file);
    }
    const auto capacity = pack.data() ? pack.size() : static_cast<std::size_t>(size);
    if (mode == BriefingRead::refresh)
        std::free(file.briefing_text);
    auto* text = static_cast<char*>(std::malloc(capacity + 1));
    file.briefing_text = text;
    if (!text)
        return nullptr;
    if (pack.data()) {
        std::memcpy(text, pack.data(), capacity);
        text[capacity] = '\0';
        return text;
    }
    // A refresh uses the positive file size. Clear any unread tail first.
    if (mode == BriefingRead::refresh)
        std::memset(text, 0, capacity);
    const int32_t read = files->read(files->context, name, text, static_cast<uint32_t>(size));
    auto length = size;
    if (mode == BriefingRead::bind)
        length = read > 0 && read <= size ? read : 0;
    text[length] = '\0';
    if (mode == BriefingRead::refresh) {
        while (length > 1) {
            const char last = text[length - 1];
            if (last != ' ' && last != '\r' && last != '\n')
                break;
            text[--length] = '\0';
        }
    }
    return text;
}

/// Counts installed campaign files for the campaign picker.
///
/// @param files file services, or null when unavailable
/// @param pattern the game's directory and wildcard
/// @param hide_expansions suppress the expansion choice without a search
/// @param known_count number already listed, zero to search
/// @return the count for the picker, zero when suppressed or unavailable
template <typename Files>
[[nodiscard]] int32_t count_files(
    const Files* files, const char* pattern, bool hide_expansions, int32_t known_count = 0
) {
    if (hide_expansions)
        return 0;
    if (known_count)
        return known_count;
    if (!files || !files->count)
        return 0;
    return files->count(files->context, pattern);
}

} // namespace oa::data::campaign_file
