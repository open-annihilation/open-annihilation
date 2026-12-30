// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the resolution tests share: a chord that must parse, one line of a
// layout, a resolution from the OA default, and the questions they ask of a
// result.
#pragma once

#include "oa/test/check.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/layout.hpp"

#include "oa/data/input_actions/actions.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace resolving {

namespace keys = oa::ui::key_bindings;

/// Parses a chord the test expects to accept.
///
/// @param text the chord text
/// @return the chord, or a default when it was refused
inline keys::Chord must_parse(std::string_view text) {
    keys::ChordError error;
    const std::optional<keys::Chord> chord = keys::parse_chord(text, error);
    if (!chord) {
        std::fprintf(
            stderr, "parse failed: \"%.*s\"\n", static_cast<int>(text.size()), text.data()
        );
    }
    OA_CHECK(chord.has_value());
    if (!chord)
        return {};
    return *chord;
}

/// One layout line.
///
/// @param action the action id, or a name the registry does not have
/// @param texts the chord texts
/// @param line the line in the file
/// @param column the column in the file
/// @return the binding
inline keys::LayoutBinding binding(
    std::string action,
    std::initializer_list<std::string_view> texts,
    uint32_t line = 1,
    uint32_t column = 1
) {
    keys::LayoutBinding out;
    out.action = std::move(action);
    out.line = line;
    out.column = column;
    for (const std::string_view text : texts)
        out.chords.push_back(must_parse(text));
    return out;
}

/// A resolution from the OA default.
///
/// @param map the keyboard, which the input keeps a pointer to
/// @return the input
inline keys::ResolveInput fresh(const keys::KeyboardMap& map) {
    keys::ResolveInput input;
    input.base = keys::Base::oa_default;
    input.keyboard = &map;
    return input;
}

/// Finds an action in a result.
///
/// @param resolved the result
/// @param id the action id
/// @return the action, or null
inline const keys::Bound* find_bound(const keys::Resolved& resolved, std::string_view id) {
    for (const keys::Bound& bound : resolved.actions) {
        if (bound.id == id)
            return &bound;
    }
    return nullptr;
}

/// Reports whether the action's chords are exactly these texts, in order.
///
/// @param bound the action, or null
/// @param texts the texts
/// @return true when they match
inline bool chords_are(const keys::Bound* bound, std::initializer_list<std::string_view> texts) {
    if (bound == nullptr || bound->chords.size() != texts.size())
        return false;
    std::size_t index = 0;
    for (const std::string_view text : texts) {
        if (keys::chord_text(bound->chords[index].chord) != text)
            return false;
        ++index;
    }
    return true;
}

/// The bit of a context. A name the table does not have fails a check.
///
/// @param name the context id
/// @return the bit, or 0 when the table has no such name
inline uint32_t context_bit(std::string_view name) {
    const std::span<const oa::data::input_actions::Context> table =
        oa::data::input_actions::contexts();
    for (std::size_t index = 0; index < table.size() && index < 32; ++index) {
        if (table[index].name == name)
            return uint32_t{1} << static_cast<uint32_t>(index);
    }
    OA_CHECK(false);
    return 0;
}

} // namespace resolving
