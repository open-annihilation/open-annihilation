// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign books and Iron Plague availability.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::data::campaign_runtime::progress {

#pragma pack(push, 1)

/// Circular list with a separate head node, even when empty.
struct CampaignList {
    uint8_t header[4]{};
    oa_ref32 sentinel{};
    uint32_t count{};
};

struct CampaignLinks {
    oa_ref32 next{};
    oa_ref32 previous{};
};

struct CampaignBooks {
    KingdomsStringObject player{};
    CampaignList books{};
    oa_ref32 current{};
};

struct BookNode {
    CampaignLinks links{};
    KingdomsStringObject name{};
    CampaignList missions{};
    oa_ref32 current{};
    uint32_t high_water{};
};

struct MissionNode {
    CampaignLinks links{};
    KingdomsStringObject name{};
    uint32_t mark{};
    CampaignList entries{};
    oa_ref32 current{};
};

struct EntryNode {
    CampaignLinks links{};
    KingdomsStringObject texts[4]{};
};

struct ExpansionCache {
    uint8_t checked{};
    uint8_t available{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(CampaignList, 0xc);
OA_ASSERT_OFFSET(CampaignList, header, 0);
OA_ASSERT_OFFSET(CampaignList, sentinel, 4);
OA_ASSERT_OFFSET(CampaignList, count, 8);
OA_ASSERT_SIZE(CampaignLinks, 8);
OA_ASSERT_OFFSET(CampaignLinks, next, 0);
OA_ASSERT_OFFSET(CampaignLinks, previous, 4);
OA_ASSERT_SIZE(CampaignBooks, 0x20);
OA_ASSERT_OFFSET(CampaignBooks, player, 0);
OA_ASSERT_OFFSET(CampaignBooks, books, 0x10);
OA_ASSERT_OFFSET(CampaignBooks, current, 0x1c);
OA_ASSERT_SIZE(BookNode, 0x2c);
OA_ASSERT_OFFSET(BookNode, links, 0);
OA_ASSERT_OFFSET(BookNode, name, 8);
OA_ASSERT_OFFSET(BookNode, missions, 0x18);
OA_ASSERT_OFFSET(BookNode, current, 0x24);
OA_ASSERT_OFFSET(BookNode, high_water, 0x28);
OA_ASSERT_SIZE(MissionNode, 0x2c);
OA_ASSERT_OFFSET(MissionNode, links, 0);
OA_ASSERT_OFFSET(MissionNode, name, 8);
OA_ASSERT_OFFSET(MissionNode, mark, 0x18);
OA_ASSERT_OFFSET(MissionNode, entries, 0x1c);
OA_ASSERT_OFFSET(MissionNode, current, 0x28);
OA_ASSERT_SIZE(EntryNode, 0x48);
OA_ASSERT_OFFSET(EntryNode, links, 0);
OA_ASSERT_OFFSET(EntryNode, texts, 8);
OA_ASSERT_SIZE(ExpansionCache, 2);
OA_ASSERT_OFFSET(ExpansionCache, checked, 0);
OA_ASSERT_OFFSET(ExpansionCache, available, 1);

/// Slots supplied by the campaign owner. Zero is reserved for null. Each node
/// occupies a separate block from operator new. Each string owns one slot
/// pointing just past the share byte, even when several slots share a block.
struct CampaignStore {
    std::span<BookNode*> books{};
    std::span<MissionNode*> missions{};
    std::span<EntryNode*> entries{};
    std::span<char*> characters{};
};

/// Releases the campaign books, their missions and the player's name once.
///
/// @param[in,out] flags lifetime flags shared by calls for this set
/// @param[in,out] set player's books with a live sentinel until the first release
/// @param[in,out] store node and character slots to vacate
/// @quirk The selected book slot stays unchanged after the list is gone.
void campaign_free_file_list(uint8_t& flags, CampaignBooks& set, CampaignStore store);

/// File and option services for the expansion check. Each is required when reached.
struct ExpansionHooks {
    void* context{};
    /// Returns the switch byte that hides the expansion. Null ends the program.
    uint8_t (*pretend_no_expansion)(void*){};
    /// Writes the terminated path for a variant (null for the base directory),
    /// directory, stem and extension. The result is read from out. Null ends the program.
    void (*build_path)(
        void*,
        const char* variant,
        std::span<char> out,
        const char* directory,
        const char* stem,
        const char* extension
    ){};
    /// Opens for binary reading, skipping loose files when keyed. Returns a full
    /// file slot or zero on failure. Null ends the program.
    oa_ref32 (*open)(void*, const char* path){};
    /// Releases the open slot under the file lock. Null ends the program.
    void (*close)(void*, oa_ref32 file){};
};

/// Checks that both Iron Plague campaign files open, unless expansions are hidden.
///
/// @param[in,out] cache per-installation check and result bytes
/// @param hooks option and file services for the first check
/// @return the remembered byte, set to one on success and zero on failure
[[nodiscard]] uint8_t campaign_has_iron_plague(ExpansionCache& cache, const ExpansionHooks& hooks);

/// Checks the campaign files mounted for the active installation.
/// @param store mounted files
/// @param[in,out] cache shared by visits to the same installation
/// @param suppressed whether to hide expansion content for this run
/// @return true if both books are available and enabled
[[nodiscard]] bool
iron_plague_installed(const AssetStore& store, ExpansionCache& cache, bool suppressed);

/// How many routines of this unit are named and still have no body.
inline constexpr std::size_t not_implemented_count = 1;

/// Names the routines of this unit that have no body yet.
///
/// @return the names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::data::campaign_runtime::progress
