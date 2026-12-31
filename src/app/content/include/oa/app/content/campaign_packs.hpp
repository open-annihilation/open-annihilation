// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The campaigns installed under Maps: which packs hold one, whether it can be
// played now, and the pack layer that shows it to a game's campaign pages.
#pragma once

#include "oa/data/defs/layout.hpp"
#include "oa/data/map_pack/manifest.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::app {

/// One installed pack that holds a campaign.
struct PackCampaign {
    std::filesystem::path folder{};          ///< the pack's folder
    oa::data::map_pack::Manifest manifest{}; ///< its manifest, whose campaign is set
};

/// What is being played, which decides the campaigns that can be.
struct CampaignPlay {
    std::string_view base_game{};              ///< the base game's id
    std::span<const std::string> expansions{}; ///< the expansions that are on
    std::string_view mod_id{};                 ///< the mod's id; empty without a mod
};

/// Why an installed campaign cannot be started.
enum class CampaignBlock : unsigned char {
    playable,        ///< it can be started
    other_game,      ///< it is for another base game, and is not listed
    needs_expansion, ///< an expansion it needs is off
    needs_mod,       ///< the mod it needs is not being played
};

/// Whether a campaign can be started.
struct CampaignVerdict {
    CampaignBlock block{CampaignBlock::playable}; ///< the first thing in the way
    std::string missing{}; ///< the expansion's id or the mod's name; empty when playable
};

/// Tells whether a campaign can be started with what is being played.
///
/// @param manifest the pack's manifest
/// @param play what is being played
/// @return the first thing in the way, or playable
[[nodiscard]] CampaignVerdict
campaign_verdict(const oa::data::map_pack::Manifest& manifest, const CampaignPlay& play);

/// The English words of a verdict, for a message with the fields filled in.
///
/// `{campaign}` is the campaign's title and `{needs}` the missing part's name.
///
/// @param block why the campaign cannot be started
/// @return the words; empty when it can
[[nodiscard]] std::string_view campaign_block_words(CampaignBlock block) noexcept;

/// The campaigns in a Maps folder.
class CampaignPacks {
  public:

    /// Reads every pack in a Maps folder that holds a campaign for one game.
    ///
    /// A pack that cannot be read, or that is for another game, is left out.
    /// The campaigns are sorted by title, then by id.
    ///
    /// @param maps_folder the Maps folder; it need not exist
    /// @param base_game the base game's id
    void refresh(const std::filesystem::path& maps_folder, std::string_view base_game);

    /// The campaigns of the last refresh.
    ///
    /// @return the campaigns
    [[nodiscard]] std::span<const PackCampaign> campaigns() const noexcept { return campaigns_; }

    /// The campaign a campaign table belongs to.
    ///
    /// @param table the table's name or path, with or without .tdf
    /// @return the campaign; null when the table is the game's own or its pack
    ///         is not installed
    [[nodiscard]] const PackCampaign* of_table(std::string_view table) const;

    /// Shows the campaigns to the game: every campaign's table, and the files
    /// of the one chosen.
    ///
    /// The store's pack layer is replaced, unless it shows that campaign
    /// already. With no campaign installed, none is left mounted. When the
    /// chosen campaign's files cannot be shown, the tables are shown alone.
    ///
    /// @param[in,out] store the game's assets
    /// @param table the chosen campaign's table; the game's own table, or an
    ///        empty name, shows the tables alone
    /// @return the reason when the files could not be shown; empty otherwise
    std::string show(oa::AssetStore& store, std::string_view table);

    /// Tells whether a store's pack layer shows campaigns, not a map.
    ///
    /// @param store the game's assets
    /// @return true between show and hide, while a campaign is installed
    [[nodiscard]] static bool shown_in(const oa::AssetStore& store);

    /// Tells whether a campaign's files are shown.
    ///
    /// @param store the game's assets
    /// @param table the campaign's table; the game's own table asks for the
    ///        tables alone
    /// @return true when show would change nothing
    [[nodiscard]] bool shows(const oa::AssetStore& store, std::string_view table) const;

    /// Takes the campaigns out of a store. A mounted map stays.
    ///
    /// @param[in,out] store the game's assets
    void hide(oa::AssetStore& store);

    /// Says why a campaign cannot be started. Its files must be shown.
    ///
    /// @param store the game's assets
    /// @param table the campaign's table
    /// @param play what is being played
    /// @param layout the game's folders and file names
    /// @return the words a player reads, in the interface's language; empty when
    ///         the campaign can be started, or is the game's own
    [[nodiscard]] std::string refusal(
        const oa::AssetStore& store,
        std::string_view table,
        const CampaignPlay& play,
        const oa::data::defs::DataLayout& layout
    ) const;

  private:

    /// Replaces the store's pack layer with the tables and one campaign's files.
    ///
    /// @param[in,out] store the game's assets
    /// @param chosen the campaign; null shows the tables alone
    /// @return the reason when that failed; empty otherwise
    std::string mount(oa::AssetStore& store, const PackCampaign* chosen) const;

    std::vector<PackCampaign> campaigns_{};
    /// The table of the campaign whose files are shown; empty for none.
    std::string shown_{};
};

/// The host file of a campaign's picture.
///
/// @param campaign the campaign
/// @return the file; nothing when the campaign has no picture or it is missing
[[nodiscard]] std::optional<std::filesystem::path> campaign_picture(const PackCampaign& campaign);

} // namespace oa::app
