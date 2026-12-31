// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Installed campaigns on the New Campaign and Any Mission screens: their
// tables join the game's own, the chosen one's files are mounted until the
// player leaves the campaign, and its closing text ends it.

#include "oa/app/package_install/oamap.hpp"
#include "oa/app/runtime.hpp"
#include "oa/data/campaign/campaign_file.hpp"
#include "oa/ui/frontend_state/game_entry.hpp"

#include <iostream>
#include <string>
#include <string_view>

namespace oa::app {

namespace {

/// The width of a campaign's message box, in pixels of the menu's canvas.
constexpr int32_t campaign_message_width = 420;

} // namespace

void Runtime::refresh_campaign_packs() {
    campaign_packs_.refresh(
        user_folder_ / std::string(package_install::oamap::maps_folder_name),
        played_map_target().base_game
    );
    release_campaign_layer();
    show_campaign_pack({});
}

void Runtime::show_campaign_pack(std::string_view table) {
    if (!CampaignPacks::shown_in(assets_))
        release_pack_map();
    if (const std::string problem = campaign_packs_.show(assets_, table); !problem.empty())
        std::cerr << "open-annihilation: campaign " << table << ": " << problem << '\n';
}

void Runtime::release_campaign_layer() {
    campaign_packs_.hide(assets_);
}

std::string Runtime::campaign_pack_refusal(std::string_view table) {
    const PlayedMapTarget target = played_map_target();
    const std::string mod = options_.mod_profile ? options_.mod_profile->id : std::string();
    return campaign_packs_.refusal(
        assets_, table, {target.base_game, target.expansions, mod}, oa::data::defs::data_layout()
    );
}

bool Runtime::refuse_campaign_pack(std::string_view table) {
    const std::string refusal = campaign_pack_refusal(table);
    if (refusal.empty())
        return false;
    status_ = refusal;
    show_frontend_message(
        refusal, campaign_message_width, entry::message_show_ok, entry::message_fit_width
    );
    return true;
}

std::string Runtime::campaign_title(const std::string& label) {
    if (const PackCampaign* campaign = campaign_packs_.of_table(label))
        return campaign->manifest.campaign->title;
    return {};
}

void Runtime::show_campaign_closing() {
    auto* options = endgame_game_options();
    const auto* world = endgame_world();
    if (options == nullptr || world == nullptr ||
        oa::data::campaign::campaign_kind(options) != oa::data::campaign::SessionKind::campaign ||
        (world->game.outcome_flags & sim::scenario::outcome_flag::won) == 0 ||
        oa::data::campaign::campaign_has_next_mission(options, world->game.mission_index + 1))
        return;
    const char* loaded = oa::data::campaign::campaign_name_if_loaded(&campaign_object());
    const PackCampaign* campaign = loaded != nullptr ? campaign_packs_.of_table(loaded) : nullptr;
    if (campaign == nullptr || campaign->manifest.campaign->closing.empty())
        return;
    std::cerr << "open-annihilation: campaign " << campaign->manifest.id << ": finished\n";
    show_frontend_message(
        campaign->manifest.campaign->closing,
        campaign_message_width,
        entry::message_show_ok,
        entry::message_fit_width
    );
}

} // namespace oa::app
