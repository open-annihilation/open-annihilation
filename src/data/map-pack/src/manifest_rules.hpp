// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rules the parts of oamap.yaml share: how a problem is recorded, which
// keys a block takes, and what a line of text, a path and a file may be.
#pragma once

#include "oa/data/map_pack/manifest.hpp"
#include "oa/formats/oamod.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::data::map_pack::rules {

namespace oamod = oa::formats::oamod;

/// Appends one problem.
///
/// @param problems the problems collected so far
/// @param position where the value starts
/// @param key the path of the value
/// @param message what is wrong
void add_problem(
    std::vector<Problem>& problems,
    oamod::TextPosition position,
    std::string key,
    std::string message
);

/// Tells whether a mapping key is one of a list.
///
/// @param key the key
/// @param allowed the keys that may appear
/// @return true when `key` is one of them
template <std::size_t count>
bool listed(std::string_view key, const std::array<std::string_view, count>& allowed) {
    for (const std::string_view known : allowed)
        if (known == key)
            return true;
    return false;
}

/// Reports every key of a mapping that is not one of a list.
///
/// @param node the mapping
/// @param allowed the keys that may appear
/// @param block the path of the mapping, or empty at the top
/// @param[in,out] problems the problems
template <std::size_t count>
void refuse_unknown_keys(
    const oamod::Node& node,
    const std::array<std::string_view, count>& allowed,
    std::string_view block,
    std::vector<Problem>& problems
) {
    for (const oamod::Node& entry : node.children) {
        const std::string& key = entry.key.text;
        if (entry.key.kind == oamod::KeyKind::string && listed(key, allowed))
            continue;
        std::string path = key;
        if (!block.empty())
            path = std::string{block} + "." + key;
        add_problem(problems, entry.key.position, std::move(path), "unknown key '" + key + "'");
    }
}

/// Tells whether a text is one line of plain text.
///
/// @param text the text
/// @return true when no character breaks the line
[[nodiscard]] bool one_line(std::string_view text);

/// Counts the characters of a text.
///
/// @param text the text
/// @return how many code points it holds
[[nodiscard]] std::size_t character_count(std::string_view text);

/// Folds the ASCII letters of a text.
///
/// @param text the text
/// @return the text, A-Z made a-z
[[nodiscard]] std::string folded(std::string_view text);

/// Tells whether two texts are equal ignoring the case of ASCII letters.
///
/// @param left the first text
/// @param right the second text
/// @return true when they fold to the same bytes
[[nodiscard]] bool same_ascii(std::string_view left, std::string_view right);

/// Tells whether a text ends with a suffix, ignoring the case of ASCII letters.
///
/// @param text the text
/// @param suffix the suffix
/// @return true when `text` ends with `suffix`
[[nodiscard]] bool ends_ascii(std::string_view text, std::string_view suffix);

/// Tells whether a path is under a top folder.
///
/// @param path the path
/// @param folder the folder, without a slash
/// @return true when the path's first part is that folder and more follows
[[nodiscard]] bool under_folder(std::string_view path, std::string_view folder);

/// Reports a string that is not one line of at most a number of characters.
///
/// @param node the value
/// @param key its path
/// @param most the most characters
/// @param[in,out] problems the problems
/// @param[out] text the string, when the value is a string
/// @return true when the value is a string in those bounds
bool one_line_text(
    const oamod::Node& node,
    const std::string& key,
    std::size_t most,
    std::vector<Problem>& problems,
    std::string& text
);

/// Reports the shape problems of one path: a backslash, a colon, a control
/// character, or an empty, `.` or `..` part.
///
/// @param path the path
/// @param key the path of the value
/// @param position where the path is written
/// @param[in,out] problems the problems
void path_shape(
    std::string_view path,
    const std::string& key,
    oamod::TextPosition position,
    std::vector<Problem>& problems
);

/// Tells whether a path is one terrain picture, terrain/<8 hex digits>.jpg.
///
/// @param path the path
/// @return true when it has that shape
[[nodiscard]] bool terrain_picture(std::string_view path);

/// Tells whether a path is a feature TDF, a feature animation or a 3DO model.
///
/// @param path the path
/// @return true when it is one of those
[[nodiscard]] bool feature_or_model(std::string_view path);

/// Reads a preview path.
///
/// @param node the preview value
/// @param key its path
/// @param[out] preview the path
/// @param[in,out] problems the problems
void read_preview(
    const oamod::Node& node,
    const std::string& key,
    std::string& preview,
    std::vector<Problem>& problems
);

/// Reads the campaign block, in source or package use.
///
/// @param node the campaign value
/// @param use whether every mission must be complete
/// @param id the pack's id; empty when it broke its rule
/// @param kingdoms whether the pack's games are Kingdoms
/// @param[out] campaign the campaign
/// @param[in,out] problems the problems
void read_campaign(
    const oamod::Node& node,
    ManifestUse use,
    std::string_view id,
    bool kingdoms,
    Campaign& campaign,
    std::vector<Problem>& problems
);

/// Reads requires.mod, the mod a campaign is played with.
///
/// @param node the mod value
/// @param[out] mod the mod
/// @param[in,out] problems the problems
void read_mod_need(const oamod::Node& node, ModNeed& mod, std::vector<Problem>& problems);

} // namespace oa::data::map_pack::rules
