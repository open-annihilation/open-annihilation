// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shared order of the saved match accounts.
#pragma once

#include "oa/data/save_bank/bank.hpp"

#include <cstdio>

namespace oa::data::saves {

/// Saves the skirmish options both titles read from Summary.
///
/// @param[in,out] bank saved game with Summary open
/// @param death end the game on loss of the commander or monarch
/// @param location start location rule
/// @param mapping terrain visibility rule
/// @param sight unit visibility rule
inline void write_skirmish_rules(
    save_bank::Bank& bank, int32_t death, int32_t location, int32_t mapping, int32_t sight
) {
    bank_set_int(&bank, "CommanderDeath", death);
    bank_set_int(&bank, "Location", location);
    bank_set_int(&bank, "Mapping", mapping);
    bank_set_int(&bank, "LineOfSight", sight);
}

/// Writes a packed saved game. The title supplies its records, account
/// writers, and file layout. Between missions the campaign name precedes
/// the advance, while both mission keys name the new selection.
///
/// @param[in,out] sections game state and account writers
/// @param path name of the save in the file sink
/// @param description optional player text
/// @param id game identifier
/// @param files destination file operations
/// @param signature title's bank description
/// @param layout title's bank record layout
/// @return whether the bank reached the file sink successfully
template <class Sections>
bool write_session(
    Sections& sections,
    const char* path,
    const char* description,
    int32_t id,
    const save_bank::FileSink* files,
    const char* signature,
    const save_bank::BankLayout& layout
) {
    struct OpenBank {
        save_bank::Bank value{};

        ~OpenBank() { bank_destroy(&value); }
    } storage;

    auto& bank = storage.value;
    if (!bank_reset(&bank))
        return false;
    const bool active = sections.in_match();
    bank_open_account(&bank, "Summary");
    const auto stamp = [&](const char* label, const char* value) {
        char key[256];
        std::snprintf(key, sizeof key, "%s: %s", label, value ? value : "");
        bank_set_int(&bank, key, 0);
    };
    stamp("BUILD DATE", sections.build_date());
    stamp("BUILD TIME", sections.build_time());
    bank_set_int(&bank, "maxunits", sections.unit_limit());
    bank_set_text(&bank, "Campaign", sections.campaign_name());
    if (!active)
        sections.advance();
    bank_set_text(&bank, "Mission", sections.mission_name());
    bank_set_text(&bank, "Map", sections.mission_name());
    sections.side(bank);
    bank_set_int(&bank, "Players", sections.player_count());
    bank_set_int(&bank, "Gametype", sections.game_type());
    sections.rules(bank);
    if (!active) {
        bank_set_int(&bank, "BetweenMissions", 1);
        sections.between_missions(bank);
    }
    if (description)
        bank_set_text(&bank, "Description", description);
    bank_set_int(&bank, "Game ID", id);
    bank_set_int(&bank, "Game Time", sections.tick());
    if (active) {
        bank_open_blob_name(&bank, "Radar Image");
        sections.radar(bank);
        sections.camera(bank);
        sections.players(bank);
        sections.units(bank);
        sections.mapping(bank);
        sections.features(bank);
        sections.plots(bank);
        sections.conditions(bank);
    }
    sections.finish(bank);
    return bank_write_file(&bank, path, signature, true, false, files, layout);
}

/// Restores the players before their units, and the map before placing units.
/// Each game supplies its own section readers and unit limit policy.
///
/// @param[in,out] bank open game bank
/// @param[in,out] sections the match and its account readers
template <class Sections>
void restore_session(save_bank::Bank& bank, Sections& sections) {
    save_bank::bank_open_account(&bank, "Summary");
    if (save_bank::bank_has_field(&bank, "maxunits"))
        sections.unit_limit(save_bank::bank_get_int(&bank, "maxunits", 0));
    sections.players(bank);
    sections.camera(bank);
    sections.features(bank);
    sections.plots(bank);
    sections.mapping(bank);
    sections.units(bank);
    sections.conditions(bank);
}

} // namespace oa::data::saves
