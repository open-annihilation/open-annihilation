// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The kit tone set for a game record the shell already holds.
#include "oa/app/shell/tone_for_game.hpp"

namespace oa::app {

namespace {

using oa::platform::GameIdentity;
using oa::ui::kit::ToneSet;

/// Tells whether `game` is the shell's record `record`.
///
/// @param game a record
/// @param record one of the shell's records
/// @return true when it is that record, or carries its id
bool same_game(const GameIdentity* game, const GameIdentity& record) noexcept {
    return game == &record || game->id == record.id;
}

} // namespace

ToneSet tone_set_for(const GameIdentity* game) noexcept {
    if (game == nullptr)
        return ToneSet::neutral;
    if (same_game(game, oa::platform::kingdoms()))
        return ToneSet::kingdoms;
    if (same_game(game, oa::platform::total_annihilation()))
        return ToneSet::total_annihilation;
    return ToneSet::neutral;
}

void select_tone_set(const GameIdentity* game) noexcept {
    oa::ui::kit::set_active_tone_set(tone_set_for(game));
}

} // namespace oa::app
