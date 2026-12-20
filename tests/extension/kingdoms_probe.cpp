// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms test extension, built only when OA_KINGDOMS_EXTENSION_PROBE is
// on. Its init appends one line to the file OA_KINGDOMS_EXTENSION_PROBE
// names, and writes nothing when that variable is unset, so a menu run that
// does not set it keeps an empty standard error. The four hooks stay with
// the game: the menu does not call them.

#include "oa/kingdoms/app/extension.hpp"

#include <cstdio>
#include <cstdlib>

namespace {

using oa::kingdoms::app::BattleHandover;
using oa::kingdoms::app::GameReport;
using oa::kingdoms::app::LobbyLaunch;
using oa::kingdoms::app::LobbyRequest;
using oa::kingdoms::app::OnlineEntry;

void note_init() {
    const char* path = std::getenv("OA_KINGDOMS_EXTENSION_PROBE");
    if (path == nullptr || path[0] == '\0')
        return;
    std::FILE* file = std::fopen(path, "a");
    if (file == nullptr)
        return;
    std::fputs("kingdoms extension: init\n", file);
    std::fclose(file);
}

OnlineEntry online_entry(void*, const char**) {
    return OnlineEntry::unavailable;
}

LobbyLaunch lobby_launch(void*, const LobbyRequest&) {
    return LobbyLaunch::declined;
}

void battle_handover(void*, const BattleHandover&) {
}

void end_of_game_report(void*, const GameReport&) {
}

} // namespace

static_assert(oa::kingdoms::app::kingdoms_extension_api_version == 3);

void oa_kingdoms_extension_probe_init(oa::kingdoms::app::Extension* table) {
    table->online_entry = online_entry;
    table->lobby_launch = lobby_launch;
    table->battle_handover = battle_handover;
    table->end_of_game_report = end_of_game_report;
    note_init();
}
