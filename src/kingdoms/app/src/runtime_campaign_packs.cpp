// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Installed campaigns in the campaign book: their tables join the game's
// books, the open one's files are mounted until the book closes, its picture
// lies on the page and its closing text follows the last victory.

#include "match_setup.hpp"
#include "runtime_calls.hpp"

#include "oa/app/package_install/oamap.hpp"
#include "oa/ui/map_previews/map_previews.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::kingdoms::app::runtime_calls {

namespace {

/// The longer side a campaign's picture is read at, in pixels.
constexpr int32_t picture_side = 512;

/// Reads a campaign's picture once per book.
///
/// @param[in,out] runtime the run, which keeps the picture
/// @param table the open book's file
void read_campaign_picture(Runtime& runtime, std::string_view table) {
    if (runtime.campaign_picture_of == table)
        return;
    runtime.campaign_picture_of = table;
    runtime.campaign_picture.reset();
    const auto* campaign = runtime.campaigns.of_table(table);
    if (campaign == nullptr)
        return;
    const auto file = oa::app::campaign_picture(*campaign);
    if (!file)
        return;
    std::ifstream in(*file, std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    runtime.campaign_picture = oa::ui::map_previews::decode_picture(bytes, picture_side);
}

} // namespace

void open_campaign_packs(Runtime& runtime) {
    runtime.campaigns.refresh(
        packages_folder(runtime) / std::string(oa::app::package_install::oamap::maps_folder_name),
        oa::platform::kingdoms().id
    );
    runtime.campaign_picture_of.clear();
    runtime.campaign_picture.reset();
    runtime.campaigns.hide(*runtime.store);
    if (auto problem = runtime.campaigns.show(*runtime.store, {}); !problem.empty())
        runtime.pending.push_back("Campaigns: " + problem);
}

void close_campaign_packs(Runtime& runtime) {
    if (runtime.store)
        runtime.campaigns.hide(*runtime.store);
}

std::string show_campaign_pack(Runtime& runtime, std::string_view table) {
    if (runtime.campaigns.shows(*runtime.store, table))
        return {};
    std::vector<std::string> expansions;
    if (iron_plague_installed(runtime))
        expansions.emplace_back(oa::platform::kingdoms().expansions.front().id);
    const std::string mod = played_mod(runtime);
    std::string problem = runtime.campaigns.show(*runtime.store, table);
    if (problem.empty())
        problem = runtime.campaigns.refusal(
            *runtime.store, table, {oa::platform::kingdoms().id, expansions, mod}, {}
        );
    // The book already open keeps its files.
    if (!problem.empty())
        std::ignore = runtime.campaigns.show(
            *runtime.store, runtime.story ? runtime.story->journal.file() : std::string()
        );
    return problem;
}

std::string campaign_pack_title(const Runtime& runtime, std::string_view table) {
    const auto* campaign = runtime.campaigns.of_table(table);
    return campaign != nullptr ? campaign->manifest.campaign->title : std::string();
}

void draw_campaign_picture(Runtime& runtime, const campaign::Widget& book, Frame& frame) {
    read_campaign_picture(runtime, runtime.story->journal.file());
    if (!runtime.campaign_picture)
        return;
    const auto& picture = *runtime.campaign_picture;
    for (const auto& item : book.children) {
        if (!same_name(item.name.text, "ChapterImage") || item.width <= 0 || item.height <= 0)
            continue;
        // The picture covers the page's own, cut evenly where its shape differs.
        const int64_t across =
            std::min<int64_t>(picture.width, int64_t{picture.height} * item.width / item.height);
        const int64_t down =
            std::min<int64_t>(picture.height, int64_t{picture.width} * item.height / item.width);
        for (int32_t y = std::max(0, -item.y); y < item.height && item.y + y < frame.height();
             ++y) {
            const auto from_y = (picture.height - down) / 2 + y * down / item.height;
            auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(item.y + y) * frame.stride();
            for (int32_t x = std::max(0, -item.x); x < item.width && item.x + x < frame.width();
                 ++x) {
                const auto from_x = (picture.width - across) / 2 + x * across / item.width;
                const auto* pixel = picture.rgba.data() +
                                    static_cast<std::size_t>(from_y * picture.width + from_x) * 4U;
                row[item.x + x] = present::palette::pack_opaque(pixel[0], pixel[1], pixel[2]);
            }
        }
    }
}

std::string campaign_closing(const Runtime& runtime) {
    const auto& story = *runtime.story;
    if (!story.victory.value_or(false))
        return {};
    const auto* campaign = runtime.campaigns.of_table(story.journal.file());
    if (campaign == nullptr || story.journal.page() != campaign->manifest.campaign->missions.size())
        return {};
    return campaign->manifest.campaign->closing;
}

} // namespace oa::kingdoms::app::runtime_calls
