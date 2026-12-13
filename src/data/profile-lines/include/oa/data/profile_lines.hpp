// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One split of a computer-player profile line, for both games.
//
// Words are separated by space, tab, carriage return, line feed, vertical
// tab or form feed. A '#' ends the line. The words of one line share 126
// bytes, counting the NULs between them. The word limit is the caller's:
// one game keeps 20 words on a line and the other keeps 128. A plan line
// either leaves later lines accepted, or is reported so the caller can decide.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string_view>

namespace oa::data::profile_lines {

/// Words kept on one line by the profile walk that lets a plan line decide.
inline constexpr uint32_t profile_words_totala = 20;

/// Words kept on one line by the Kingdoms profile table.
inline constexpr uint32_t profile_words_kingdoms = 128;

/// Bytes the words of one line share, counting the NULs between them.
inline constexpr uint32_t profile_text_bytes = 0x7e;

/// What a `plan` line does to the lines after it.
enum class ProfilePlan : uint8_t {
    /// Later `weight` and `limit` lines stay accepted. Kingdoms.
    keep,
    /// A `plan` line is reported, and a `weight` or `limit` is reported only
    /// while `accept` is set. The caller updates `accept` from the plan line.
    follow,
};

/// The words of one profile line. Valid only during the visit that receives them.
///
/// @tparam MaxWords how many words this line may keep
template <uint32_t MaxWords>
struct ProfileWords {
    char storage[profile_text_bytes + MaxWords]{};
    const char* words[MaxWords]{};
    uint32_t count{};
};

/// The word at `index`, or an empty word when the line has none there.
///
/// @param line the line's words
/// @param index word position, from 0
/// @return the word; never null
template <uint32_t MaxWords>
[[nodiscard]] inline const char*
profile_word(const ProfileWords<MaxWords>& line, uint32_t index) noexcept {
    return index < line.count ? line.words[index] : "";
}

/// Compares two words, ignoring ASCII case.
///
/// @param left a word; not null
/// @param right a word; not null
/// @return true when the words are the same aside from ASCII case
[[nodiscard]] inline bool same_profile_word(const char* left, const char* right) noexcept {
    for (; *left != '\0' && *right != '\0'; ++left, ++right) {
        const char a = *left >= 'A' && *left <= 'Z' ? static_cast<char>(*left - 'A' + 'a') : *left;
        const char b =
            *right >= 'A' && *right <= 'Z' ? static_cast<char>(*right - 'A' + 'a') : *right;
        if (a != b)
            return false;
    }
    return *left == *right;
}

/// Reads a weight factor the way a profile line does.
///
/// @param word the third word, or an empty word when it is missing
/// @return the factor; 0 when the word gives no number
[[nodiscard]] inline float profile_weight(const char* word) noexcept {
    return static_cast<float>(std::strtod(word, nullptr));
}

/// Reads a limit the way a profile line does.
///
/// @param word the third word, or an empty word when it is missing
/// @return the count, as a 32-bit value
[[nodiscard]] inline int32_t profile_limit(const char* word) noexcept {
    return static_cast<int32_t>(std::strtol(word, nullptr, 10));
}

/// Splits one line into words. A '#' ends the line.
///
/// @param[out] line the words; replaced
/// @param begin first byte of the line
/// @param end one past the last byte, the newline not included
template <uint32_t MaxWords>
inline void
split_profile_line(ProfileWords<MaxWords>& line, const char* begin, const char* end) noexcept {
    line.count = 0;
    char* out = line.storage;
    char* const limit = line.storage + profile_text_bytes;
    while (begin != end) {
        while (begin != end && (*begin == ' ' || *begin == '\t' || *begin == '\r' ||
                                *begin == '\n' || *begin == '\v' || *begin == '\f'))
            ++begin;
        if (begin == end || *begin == '#')
            return;
        if (line.count < MaxWords)
            line.words[line.count++] = out;
        while (begin != end && *begin != ' ' && *begin != '\t' && *begin != '\r' &&
               *begin != '\n' && *begin != '\v' && *begin != '\f' && *begin != '#' && out < limit)
            *out++ = *begin++;
        while (begin != end && *begin != ' ' && *begin != '\t' && *begin != '\r' &&
               *begin != '\n' && *begin != '\v' && *begin != '\f' && *begin != '#')
            ++begin;
        *out++ = '\0';
        if (out >= line.storage + sizeof line.storage)
            return;
    }
}

/// Visits every line of a profile, including a line with no word.
///
/// `number` starts at 1 and counts every line. The words are valid only for
/// that call. A last line with no newline is still visited.
///
/// @param text profile text, or empty
/// @param visit called once per line
template <uint32_t MaxWords, typename Visit>
inline void walk_profile_lines(std::string_view text, Visit&& visit) {
    if (text.data() == nullptr || text.empty())
        return;
    const char* cursor = text.data();
    const char* const end = text.data() + text.size();
    uint32_t number = 1;
    for (;;) {
        const char* line_end = cursor;
        while (line_end < end && *line_end != '\n')
            ++line_end;
        ProfileWords<MaxWords> words{};
        split_profile_line(words, cursor, line_end);
        visit(number, words);
        if (line_end == end)
            break;
        cursor = line_end + 1;
        ++number;
    }
}

/// Visits the `plan`, `weight` and `limit` lines of a profile.
///
/// Commands are matched ignoring ASCII case. Any other command is left out.
/// With `ProfilePlan::keep`, every weight and limit is visited and a plan
/// line is not. With `ProfilePlan::follow`, a plan line is visited so the
/// caller can update `accept`, and a weight or limit is visited only while
/// `accept` is set.
///
/// @param text profile text, or empty
/// @param plan what a plan line does to later lines
/// @param accept whether a weight or limit applies; read and left for the
///        caller to change when `plan` is `follow`
/// @param visit called for each reported line; the words last only for the call
template <uint32_t MaxWords, typename Visit>
inline void
walk_profile_commands(std::string_view text, ProfilePlan plan, bool& accept, Visit&& visit) {
    walk_profile_lines<MaxWords>(text, [&](uint32_t number, const ProfileWords<MaxWords>& line) {
        if (line.count == 0)
            return;
        const char* command = profile_word(line, 0);
        if (same_profile_word(command, "plan")) {
            if (plan == ProfilePlan::follow)
                visit(number, line);
            return;
        }
        const bool weight = same_profile_word(command, "weight");
        if (!weight && !same_profile_word(command, "limit"))
            return;
        if (plan == ProfilePlan::follow && !accept)
            return;
        visit(number, line);
    });
}

} // namespace oa::data::profile_lines
