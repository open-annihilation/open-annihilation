// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_units/unit_filter.hpp"

#include "oa/base/text.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::data::defs_units {
namespace {

constexpr uint32_t scan_poll_ms = 10;
constexpr int32_t campaign = 1;
constexpr int32_t skirmish = 2;
constexpr uint8_t first_active_status = 1;
constexpr uint8_t last_active_status = 3;
constexpr std::size_t prefix_length = OA_KINGDOMS_SIDE_PREFIX_BYTES - 1;

/// Stops a load that cannot build the match's local unit list.
[[noreturn]] void unavailable(const char* name) {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::abort();
}

/// Checks whether only the participating sides' files are needed.
bool restrict_sides(const KingdomsGame& game, const UnitNameFilter& filter) {
    if (filter.filter_by_side == 0)
        return false;
    const auto& hooks = filter.hooks;
    if (hooks.mission_kind == nullptr)
        unavailable("sim_mission_first_dword");
    if (hooks.mission_kind(hooks.context, game.mission) == campaign)
        return false;
    if (hooks.mission_kind(hooks.context, game.mission) == skirmish)
        return true;
    if (filter.settings == nullptr)
        unavailable("match settings");
    return filter.settings->disable_map_script != 0;
}

/// Collects the space-separated side prefixes, including a trailing space.
void collect_prefixes(
    const KingdomsGame& game, const UnitNameHooks& hooks, std::span<char, side_list_bytes> prefixes
) {
    if (game.mission_script != 0) {
        if (hooks.saved_prefixes == nullptr)
            unavailable("ui_saved_player_name");
        hooks.saved_prefixes(hooks.context, game.mission_script, prefixes);
        return;
    }
    for (int i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& seat = game.players[i];
        if (seat.occupied == 0 || seat.status < first_active_status ||
            seat.status > last_active_status || seat.index == OA_KINGDOMS_PLAYER_COUNT)
            continue;
        if (hooks.info_for == nullptr)
            unavailable("info_for");
        const auto* info = hooks.info_for(hooks.context, seat.player_info);
        if (info == nullptr || info->side >= OA_KINGDOMS_SIDE_SLOT_COUNT)
            unavailable("unit list side");
        const auto& side = game.sides[info->side];
        const std::string_view prefix(side.nameprefix, prefix_length);
        base::text::append_terminated(prefixes, prefix.substr(0, prefix.find('\0')));
        base::text::append_terminated(prefixes, " ");
    }
}

/// Folds ASCII letters in a prefix or in the list of sides.
void fold_prefixes(char* text) {
    for (; *text != '\0'; ++text) {
        if (*text >= 'A' && *text <= 'Z')
            *text = static_cast<char>(*text - 'A' + 'a');
    }
}

} // namespace

void net_filter_unit_names(
    const KingdomsGame& game,
    UnitNameFilter& filter,
    std::span<const std::string> standard,
    std::span<const std::string> crusades,
    UnitNames& result
) {
    filter.requested = 1;
    while (filter.ready == 0) {
        if (filter.hooks.wait == nullptr)
            unavailable("unit directory wait");
        filter.hooks.wait(filter.hooks.context, scan_poll_ms);
    }
    std::array<char, side_list_bytes> prefixes{};
    const bool limited = restrict_sides(game, filter);
    if (limited)
        collect_prefixes(game, filter.hooks, prefixes);
    fold_prefixes(prefixes.data());

    for (const std::string& stem : filter.crusades_balance != 0 ? crusades : standard) {
        if (limited) {
            char prefix[OA_KINGDOMS_SIDE_PREFIX_BYTES]{};
            base::text::copy_padded(prefix, stem.c_str(), prefix_length);
            fold_prefixes(prefix);
            if (std::strstr(prefixes.data(), prefix) == nullptr &&
                formats::tdf::compare_nocase(stem.c_str(), "monghoul") != 0)
                continue;
        }
        if (result.count >= result.names.size()) {
            std::fputs("unit name list full\n", stderr);
            std::abort();
        }
        result.names[result.count++] = stem;
    }
}

} // namespace oa::kingdoms::data::defs_units
