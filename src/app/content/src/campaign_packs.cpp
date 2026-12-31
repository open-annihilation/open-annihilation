// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/content/campaign_packs.hpp"

#include "oa/app/content/map_packs.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/data/content_bundles/content_needs.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/map_fit/map_fit.hpp"
#include "oa/data/map_pack/campaign.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iterator>
#include <memory>
#include <system_error>
#include <tuple>
#include <utility>

namespace oa::app {

namespace fs = std::filesystem;
namespace pack = oa::data::map_pack;
namespace bundles = oa::data::content_bundles;
namespace fit = oa::data::map_fit;

namespace {

/// The start of every label a layer of campaigns is mounted with.
constexpr std::string_view layer_label = "campaign ";

/// The key that starts a manifest's campaign block, on a line of its own.
constexpr std::string_view campaign_key = "\ncampaign:";

/// Reads one pack folder's manifest when it holds a campaign.
///
/// A pack of plain maps is told apart by its text, so a folder with many of
/// them is not parsed each time a campaign page opens.
///
/// @param folder the pack's folder
/// @return the pack; nothing when it holds no campaign or cannot be read
std::optional<PackCampaign> read_campaign_pack(const fs::path& folder) {
    const auto file = entry_without_case(folder, pack::manifest_file);
    if (!file)
        return std::nullopt;
    std::ifstream in(*file, std::ios::binary);
    if (!in)
        return std::nullopt;
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    if (std::search(bytes.begin(), bytes.end(), campaign_key.begin(), campaign_key.end()) ==
        bytes.end())
        return std::nullopt;
    PackCampaign read;
    std::vector<pack::Problem> problems;
    if (!pack::read_manifest(bytes, pack::ManifestUse::package, read.manifest, problems) ||
        !read.manifest.campaign)
        return std::nullopt;
    read.folder = folder;
    return read;
}

/// Returns text as file contents a pack layer can show.
///
/// @param text the text
/// @return its bytes
std::shared_ptr<const std::vector<uint8_t>> contents_of(std::string_view text) {
    return std::make_shared<const std::vector<uint8_t>>(text.begin(), text.end());
}

} // namespace

CampaignVerdict campaign_verdict(const pack::Manifest& manifest, const CampaignPlay& play) {
    if (!bundles::package_game_refusal(manifest.supported_games, play.base_game).empty())
        return {CampaignBlock::other_game, {}};
    for (const std::string& expansion : manifest.required_expansions)
        if (std::find(play.expansions.begin(), play.expansions.end(), expansion) ==
            play.expansions.end())
            return {CampaignBlock::needs_expansion, expansion};
    const pack::ModNeed& mod = manifest.requires_mod;
    if (!mod.id.empty() && mod.id != play.mod_id)
        return {CampaignBlock::needs_mod, mod.name.empty() ? mod.id : mod.name};
    return {};
}

std::string_view campaign_block_words(CampaignBlock block) noexcept {
    switch (block) {
    case CampaignBlock::needs_expansion:
        return "{campaign} needs the expansion {needs}. Turn it on in the Library first.";
    case CampaignBlock::needs_mod:
        return "{campaign} is played with the mod {needs}. Choose it in the Library first.";
    case CampaignBlock::playable:
    case CampaignBlock::other_game:
        break;
    }
    return {};
}

void CampaignPacks::refresh(const fs::path& maps_folder, std::string_view base_game) {
    campaigns_.clear();
    std::error_code error;
    for (fs::directory_iterator
             entry{maps_folder, fs::directory_options::skip_permission_denied, error},
         end;
         !error && entry != end;
         entry.increment(error)) {
        const std::string name = oa::platform::path_to_utf8(entry->path().filename());
        std::error_code status_error;
        if (name.empty() || name.front() == '.' ||
            !fs::is_directory(fs::symlink_status(entry->path(), status_error)))
            continue;
        try {
            auto read = read_campaign_pack(entry->path());
            if (read && campaign_verdict(read->manifest, {base_game, {}, {}}).block !=
                            CampaignBlock::other_game)
                campaigns_.push_back(std::move(*read));
        } catch (const std::exception&) {
            continue; // a folder that cannot be read holds no campaign to list
        }
    }
    std::sort(
        campaigns_.begin(),
        campaigns_.end(),
        [](const PackCampaign& left, const PackCampaign& right) {
            return std::tie(left.manifest.campaign->title, left.manifest.id) <
                   std::tie(right.manifest.campaign->title, right.manifest.id);
        }
    );
}

const PackCampaign* CampaignPacks::of_table(std::string_view table) const {
    const std::string id = pack::campaign_table_id(table);
    if (id.empty())
        return nullptr;
    const auto found =
        std::find_if(campaigns_.begin(), campaigns_.end(), [&id](const PackCampaign& campaign) {
            return campaign.manifest.id == id;
        });
    return found == campaigns_.end() ? nullptr : &*found;
}

std::string CampaignPacks::mount(oa::AssetStore& store, const PackCampaign* chosen) const {
    std::ignore = store.unmount_pack_layer();
    if (campaigns_.empty())
        return {};
    oa::PackLayerSpec spec;
    spec.kind = oa::PackLayerKind::folder;
    spec.location = chosen != nullptr ? chosen->folder : campaigns_.front().folder;
    spec.label = std::string(layer_label) + (chosen != nullptr ? chosen->manifest.id : "tables");
    if (chosen != nullptr)
        spec.files = oa::data::map_fit::campaign_layer_files(chosen->manifest);
    for (const PackCampaign& campaign : campaigns_)
        spec.files.push_back(
            {"camps/" + pack::campaign_table_name(campaign.manifest.id) + ".tdf",
             {},
             contents_of(pack::write_campaign_table(campaign.manifest))}
        );
    std::string error;
    if (store.mount_pack_layer(std::move(spec), &error))
        return {};
    return error.empty() ? "the campaign's files could not be shown" : error;
}

bool CampaignPacks::shown_in(const oa::AssetStore& store) {
    const std::optional<std::string> label = store.pack_layer_label();
    return label && label->starts_with(layer_label);
}

bool CampaignPacks::shows(const oa::AssetStore& store, std::string_view table) const {
    const PackCampaign* chosen = of_table(table);
    return shown_in(store) && shown_ == (chosen != nullptr ? chosen->manifest.id : std::string());
}

std::string CampaignPacks::show(oa::AssetStore& store, std::string_view table) {
    if (shows(store, table))
        return {};
    const PackCampaign* chosen = of_table(table);
    const std::string wanted = chosen != nullptr ? chosen->manifest.id : std::string();
    std::string problem = mount(store, chosen);
    shown_ = problem.empty() ? wanted : std::string();
    if (!problem.empty() && chosen != nullptr)
        std::ignore = mount(store, nullptr);
    return problem;
}

void CampaignPacks::hide(oa::AssetStore& store) {
    shown_.clear();
    if (shown_in(store))
        std::ignore = store.unmount_pack_layer();
}

std::string CampaignPacks::refusal(
    const oa::AssetStore& store,
    std::string_view table,
    const CampaignPlay& play,
    const oa::data::defs::DataLayout& layout
) const {
    using oa::data::languages::interface_text;
    const PackCampaign* campaign = of_table(table);
    if (campaign == nullptr)
        return {};
    const std::string& title = campaign->manifest.campaign->title;
    const CampaignVerdict verdict = campaign_verdict(campaign->manifest, play);
    if (verdict.block != CampaignBlock::playable)
        return fill_map_message(
            std::string(interface_text(campaign_block_words(verdict.block))),
            {{"campaign", title}, {"needs", interface_text(verdict.missing)}}
        );
    const auto cannot = [&title](std::string_view reason) {
        return fill_map_message(
            std::string(interface_text("{campaign} cannot be played: {reason}")),
            {{"campaign", title}, {"reason", reason}}
        );
    };
    try {
        const std::unique_ptr<fit::MapFiles> files = fit::mounted_map_files(store);
        if (!files || shown_ != campaign->manifest.id)
            return cannot(interface_text("its files cannot be read"));
        const fit::Fit checked = fit::check_campaign(
            store, fit::collect_game_names(store, layout), *files, campaign->manifest, layout
        );
        return checked.fits() ? std::string() : cannot(fit::describe(checked.failures.front()));
    } catch (const std::exception& error) {
        return cannot(error.what());
    }
}

std::optional<fs::path> campaign_picture(const PackCampaign& campaign) {
    if (!campaign.manifest.campaign || campaign.manifest.campaign->picture.empty())
        return std::nullopt;
    fs::path at = campaign.folder;
    std::string_view left = campaign.manifest.campaign->picture;
    while (!left.empty()) {
        const std::size_t cut = left.find('/');
        const auto found = entry_without_case(at, left.substr(0, cut));
        if (!found)
            return std::nullopt;
        at = *found;
        left = cut == std::string_view::npos ? std::string_view{} : left.substr(cut + 1);
    }
    return at;
}

} // namespace oa::app
