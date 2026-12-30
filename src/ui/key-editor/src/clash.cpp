// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Settling a chord that is taken: REPLACE, SWAP, and the draft card's
// KEEP IT HERE and KEEP IT FOR. Finding every action on one chord.
#include "oa/ui/key_editor/model.hpp"

#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/key_bindings/layout.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::key_editor {
namespace {

namespace keys = oa::ui::key_bindings;

/// How many chords one action may keep.
constexpr std::size_t kChordLimit = 4;

/// A character chord with no position, so it matches a parsed chord.
///
/// @param chord the chord
/// @return the chord a clash compares
keys::Chord comparable(keys::Chord chord) {
    if (chord.kind == keys::TriggerKind::character)
        chord.scancode = 0;
    return chord;
}

/// True when two chords are the key the player pressed.
///
/// Primary is read as the key it means on the editor's platform, as the clash
/// list reads it: Primary+5 is Ctrl+5 where Primary is Ctrl, and a chord that
/// names Primary and Ctrl together is Ctrl+5 there too. A key of the game's own
/// table is also the symbol Shift types on it.
///
/// @param editor the keyboard and the platform
/// @param bound a chord in use
/// @param wanted the chord being asked
/// @return true when they are one key
bool matches(const Editor& editor, const keys::Chord& bound, const keys::Chord& wanted) {
    const keys::Platform platform = editor.platform();
    const auto same = [&](const keys::Chord& asked) {
        return chords_match(
            keys::pressed_chord(bound, platform),
            keys::pressed_chord(asked, platform),
            editor.keyboard(),
            platform
        );
    };
    if (same(wanted))
        return true;
    const std::optional<keys::Chord> key = editor.table_key(wanted);
    return key && same(*key);
}

/// The chords an action would keep after one chord is dropped.
///
/// @param editor the keyboard
/// @param id the action
/// @param drop the chord to drop
/// @param[out] had_own the action had a chord of its own
/// @param[out] own_remains a chord of its own would remain
/// @return the chords that remain
std::vector<keys::Chord> without_chord(
    const Editor& editor,
    std::string_view id,
    const keys::Chord& drop,
    bool& had_own,
    bool& own_remains
) {
    had_own = false;
    own_remains = false;
    std::vector<keys::Chord> remain;
    const Details shown = editor.details(id);
    for (const ChordDetail& one : shown.chords) {
        const bool own = one.step == keys::Step::own;
        if (own)
            had_own = true;
        if (matches(editor, one.chord, drop))
            continue;
        remain.push_back(comparable(one.chord));
        if (own)
            own_remains = true;
    }
    return remain;
}

/// The chords REPLACE writes on an action it drops a chord from: what
/// remains, even when nothing remains.
///
/// @param editor the draft
/// @param id the action
/// @param drop the chord
/// @return the chords that remain
std::vector<keys::Chord>
remain_for_replace(const Editor& editor, std::string_view id, const keys::Chord& drop) {
    bool had_own = false;
    bool own_remains = false;
    return without_chord(editor, id, drop, had_own, own_remains);
}

/// The other action of a clash whose `a` is the action being bound.
///
/// @param clash the clash
/// @param action the action being bound
/// @return the other action id
std::string other_of(const keys::Clash& clash, std::string_view action) {
    if (clash.a == action)
        return clash.b;
    return clash.a;
}

} // namespace

ApplyResult apply_capture(Editor& editor, const Capture& capture, ClashChoice choice) {
    // What the change reads before its first write is read before its step
    // opens, from the bindings the editor keeps for the draft as it stands.
    ApplyResult result;
    if (!capture.chord)
        return result;
    if (capture.state == CaptureState::waiting || capture.state == CaptureState::refused)
        return result;
    if (choice == ClashChoice::swap && !capture.replacing)
        return result;
    const Details current = editor.details(capture.action);
    if (current.id.empty() || current.read_only)
        return result;
    const keys::Chord chord = comparable(*capture.chord);
    std::vector<keys::Chord> next;
    keys::Chord replaced;
    bool have_replaced = false;
    if (capture.replacing) {
        if (*capture.replacing >= current.chords.size())
            return result;
        replaced = comparable(current.chords[*capture.replacing].chord);
        have_replaced = true;
        next.reserve(current.chords.size());
        for (std::size_t index = 0; index < current.chords.size(); ++index) {
            if (index == *capture.replacing)
                next.push_back(chord);
            else
                next.push_back(comparable(current.chords[index].chord));
        }
    } else {
        if (current.chords.size() >= kChordLimit)
            return result;
        next.reserve(current.chords.size() + 1);
        for (const ChordDetail& one : current.chords)
            next.push_back(comparable(one.chord));
        next.push_back(chord);
    }
    const std::vector<keys::Clash> partners = editor.clashes_for(capture.action, chord);
    if (choice == ClashChoice::swap) {
        if (!have_replaced || partners.empty())
            return result;
        const std::string partner = other_of(partners.front(), capture.action);
        const Details other = editor.details(partner);
        if (other.id.empty() || other.read_only)
            return result;
        // The other action cannot use the chord it would get, so it only loses its own.
        if (!editor.takes(partner, replaced))
            return apply_capture(editor, capture, ClashChoice::replace);
        std::vector<keys::Chord> swapped;
        bool found = false;
        swapped.reserve(other.chords.size());
        for (const ChordDetail& one : other.chords) {
            if (!found && matches(editor, one.chord, chord)) {
                swapped.push_back(replaced);
                found = true;
            } else {
                swapped.push_back(comparable(one.chord));
            }
        }
        if (!found || swapped.size() > kChordLimit)
            return result;
        const EditStep step(editor);
        if (!editor.set_chords(partner, std::move(swapped)))
            return result;
        if (!editor.set_chords(capture.action, std::move(next)))
            return result;
        result.applied = true;
        result.select = capture.action;
        return result;
    }
    std::vector<std::string> losers;
    for (const keys::Clash& partner : partners) {
        std::string other = other_of(partner, capture.action);
        if (other != capture.action)
            losers.push_back(std::move(other));
    }
    // Nothing is written before the first action loses the chord, so what it
    // keeps is read before the step opens. Each later one is read after the
    // one before it lost the chord.
    std::vector<keys::Chord> first_remain;
    if (!losers.empty())
        first_remain = remain_for_replace(editor, losers.front(), chord);
    const EditStep step(editor);
    // A command of the game's table takes the key from whoever had it there or
    // by default, so only a layout that still binds the key is changed. Any
    // other action takes it once the losers have dropped it.
    const bool table = editor.of_table(capture.action);
    if (table && !editor.set_chords(capture.action, next))
        return result;
    for (std::size_t index = 0; index < losers.size(); ++index) {
        std::vector<keys::Chord> remain = index == 0 && !table
                                              ? std::move(first_remain)
                                              : remain_for_replace(editor, losers[index], chord);
        if (table && remain.size() == editor.details(losers[index]).chords.size())
            continue;
        editor.set_chords(losers[index], std::move(remain), chord);
    }
    if (!table && !editor.set_chords(capture.action, std::move(next)))
        return result;
    result.applied = true;
    if (partners.empty())
        result.select = capture.action;
    else
        result.select = other_of(partners.front(), capture.action);
    return result;
}

bool settle(Editor& editor, const keys::Clash& clash, Settle which) {
    const std::string loser = which == Settle::keep_here ? clash.b : clash.a;
    // What the loser keeps is read before the step opens, from the bindings
    // the editor keeps for the draft as it stands.
    bool had_own = false;
    bool own_remains = false;
    std::vector<keys::Chord> remain;
    if (!loser.empty())
        remain = without_chord(editor, loser, clash.chord, had_own, own_remains);
    const EditStep step(editor);
    if (editor.settle_paste_clash(clash, which))
        return true;
    if (loser.empty())
        return false;
    // The card drops the chord: an action left with no chord of its own
    // returns to the layout under it.
    if (had_own && !own_remains)
        return editor.clear_chords(loser);
    return editor.set_chords(loser, std::move(remain), clash.chord);
}

std::vector<ChordUse> find_by_chord(const Editor& editor, const keys::Chord& chord) {
    const keys::Chord asked = comparable(chord);
    const std::vector<Row> rows = editor.rows({}, Filter::all, "");
    std::vector<ChordUse> uses;
    auto add_id = [&](const std::string& id) {
        if (id.empty())
            return;
        for (const ChordUse& have : uses) {
            if (have.id == id)
                return;
        }
        for (const Row& listed : rows) {
            if (listed.id != id)
                continue;
            ChordUse made;
            made.id = listed.id;
            made.name = listed.name;
            made.context = context_phrase(editor, listed.id);
            uses.push_back(std::move(made));
            return;
        }
    };
    for (const Row& row : rows) {
        bool hit = false;
        for (const keys::Chord& bound : row.chords) {
            if (matches(editor, bound, asked))
                hit = true;
        }
        if (hit)
            add_id(row.id);
    }
    // The draft took the chord, so the loser no longer shows it. The search
    // still names that action.
    for (const DraftTake& take : editor.draft_takes()) {
        if (!matches(editor, take.chord, asked))
            continue;
        add_id(take.winner);
        add_id(take.loser);
    }
    return uses;
}

} // namespace oa::ui::key_editor
