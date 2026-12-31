// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A made-up campaign for each game in a Maps folder: which are listed, what
// keeps one from starting, and the files the game then reads.

#include "oa/app/content/campaign_packs.hpp"
#include "oa/data/map_pack/campaign.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

namespace app = oa::app;
namespace fs = std::filesystem;

/// A folder removed when the test ends.
struct Scratch {
    fs::path path{
        fs::temp_directory_path() /
        ("oa-campaigns-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))
    };

    Scratch() { fs::create_directories(path); }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    /// Removes the folder.
    ~Scratch() {
        std::error_code error;
        fs::remove_all(path, error);
    }
};

/// Writes a text file, creating its folders.
///
/// @param path the file
/// @param text its text
void write(const fs::path& path, std::string_view text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
    OA_CHECK(static_cast<bool>(out));
}

/// Writes a pack with a campaign of one mission.
///
/// @param maps the Maps folder
/// @param id the pack's id
/// @param title the campaign's title
/// @param header further header lines
/// @param folder the folder the mission's map is in
void write_campaign(
    const fs::path& maps,
    const std::string& id,
    const std::string& title,
    const std::string& header,
    const std::string& folder
) {
    write(
        maps / id / "oamap.yaml",
        "oamap: 1\nid: \"" + id + "\"\nname: \"" + title +
            "\"\nversion: \"1\"\nauthor: {name: \"Core Prime\"}\n"
            "packaging: {revision: 1, date: \"2026-12-31\", packager: \"test\"}\n" +
            header + "campaign:\n  title: \"" + title +
            "\"\n  picture: \"previews/campaign.png\"\n  missions:\n    - stem: \"first\"\n"
            "      title: \"The First\"\n      side: \"ARM\"\n      files: [\"" +
            folder + "/first.ota\", \"" + folder + "/first.tnt\"]\n"
    );
    write(maps / id / folder / "first.ota", "[GlobalHeader]{}");
    write(maps / id / folder / "first.tnt", id);
    write(maps / id / "previews" / "campaign.png", "png");
}

/// Reads a file of the store as text.
///
/// @param store the store
/// @param path the file
/// @return its text; empty when it is missing
std::string text_of(oa::AssetStore& store, const std::string& path) {
    const auto read = store.read_if_present(path);
    return read ? std::string(read->bytes.begin(), read->bytes.end()) : std::string();
}

void test_campaigns() {
    Scratch scratch;
    const fs::path maps = scratch.path / "Maps";
    fs::create_directories(scratch.path / "game");
    write_campaign(maps, "north", "Northern War", "", "maps");
    write_campaign(
        maps,
        "ghosts",
        "Ghosts",
        "supportedGames: [\"kingdoms\"]\n"
        "requires: {mod: {id: \"monsters\", name: \"More Monsters\"}}\n",
        "missions"
    );
    write_campaign(maps, "atys", "Atys", "supportedGames: [\"kingdoms\"]\n", "missions");
    write(maps / "broken" / "oamap.yaml", "oamap: 1\ncampaign:\n");

    app::CampaignPacks packs;
    packs.refresh(maps, "totala");
    OA_CHECK(packs.campaigns().size() == 1);
    OA_CHECK(packs.of_table("north") == nullptr);
    OA_CHECK(packs.of_table("camps/campaign@north.tdf") != nullptr);

    packs.refresh(maps, "kingdoms");
    OA_CHECK(packs.campaigns().size() == 2);
    if (packs.campaigns().size() != 2)
        return;
    OA_CHECK(packs.campaigns()[0].manifest.id == "atys");
    const app::PackCampaign& ghosts = packs.campaigns()[1];
    const auto blocked = app::campaign_verdict(ghosts.manifest, {"kingdoms", {}, {}});
    OA_CHECK(blocked.block == app::CampaignBlock::needs_mod);
    OA_CHECK(blocked.missing == "More Monsters");
    const auto ready = app::campaign_verdict(ghosts.manifest, {"kingdoms", {}, "monsters"});
    OA_CHECK(ready.block == app::CampaignBlock::playable);
    const auto picture = app::campaign_picture(ghosts);
    OA_CHECK(picture && fs::exists(*picture));

    // Every table is shown, and only the chosen campaign's files.
    oa::AssetStore store(scratch.path / "game");
    OA_CHECK(packs.show(store, {}).empty());
    OA_CHECK(store.list_effective("camps", ".tdf").size() == 2);
    OA_CHECK(store.file_size("missions/first@ghosts.tnt") == 0);
    OA_CHECK(packs.show(store, "campaign@ghosts").empty());
    OA_CHECK(store.list_effective("camps", ".tdf").size() == 2);
    OA_CHECK(text_of(store, "missions/first@ghosts.tnt") == "ghosts");
    OA_CHECK(store.file_size("missions/first@atys.tnt") == 0);
    OA_CHECK(
        text_of(store, "camps/campaign@ghosts.tdf").find("missionfile=first@ghosts.ota;") !=
        std::string::npos
    );

    // With the packs gone nothing is left mounted.
    packs.refresh(scratch.path / "nowhere", "kingdoms");
    OA_CHECK(packs.show(store, "campaign@ghosts").empty());
    OA_CHECK(!store.pack_layer_mounted());
}

} // namespace

int main() {
    test_campaigns();
    return oa::test::check_exit_status();
}
