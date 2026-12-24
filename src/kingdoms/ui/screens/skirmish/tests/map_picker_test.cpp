// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map picker leaves out a ground file whose header is past the side this
// game plays, and keeps one a raised side allows.

#include "oa/data/limits.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace fs = std::filesystem;
using oa::data::limits::MapSide;
using oa::kingdoms::ui::screens_skirmish::map_names;
using oa::kingdoms::ui::screens_skirmish::network_map_present;
using oa::kingdoms::ui::screens_skirmish::shown_map_name;

constexpr uint32_t kPast =
    oa::data::limits::base_map_side + oa::formats::tnt::layout::attribute_cells_per_tile_edge;

std::vector<uint8_t> ground(uint32_t version, uint32_t width, uint32_t height, std::size_t size) {
    std::vector<uint8_t> bytes(size);
    if (size < 12)
        return bytes;
    const auto put = [&](std::size_t at, uint32_t value) {
        bytes[at] = static_cast<uint8_t>(value);
        bytes[at + 1] = static_cast<uint8_t>(value >> 8U);
        bytes[at + 2] = static_cast<uint8_t>(value >> 16U);
        bytes[at + 3] = static_cast<uint8_t>(value >> 24U);
    };
    put(0, version);
    put(4, width);
    put(8, height);
    return bytes;
}

void write_file(const fs::path& path, const std::vector<uint8_t>& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
}

void write_text(const fs::path& path, std::string_view text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path) << text;
}

uint32_t version_of(oa::formats::tnt::Version version) {
    return static_cast<uint32_t>(version);
}

void show(const std::vector<std::string>& names) {
    std::fprintf(stderr, "maps:");
    for (const auto& name : names)
        std::fprintf(stderr, " [%s]", name.c_str());
    std::fprintf(stderr, "\n");
}

void check_picker(const fs::path& root) {
    namespace tnt = oa::formats::tnt;
    const auto maps = root / "maps";
    write_text(maps / "small.ota", "small");
    write_file(maps / "small.tnt", ground(version_of(tnt::Version::kingdoms), 100, 100, 12));
    write_text(maps / "exact.ota", "exact");
    write_file(
        maps / "exact.tnt",
        ground(version_of(tnt::Version::kingdoms), oa::data::limits::base_map_side, 10, 12)
    );
    write_text(maps / "wide.ota", "wide");
    write_file(maps / "wide.tnt", ground(version_of(tnt::Version::kingdoms), kPast, 10, 12));
    write_text(maps / "tall.ota", "tall");
    write_file(maps / "tall.tnt", ground(version_of(tnt::Version::kingdoms), 10, kPast, 12));
    write_text(maps / "ghost.ota", "ghost");

    const oa::HpiWriteFile packaged[] = {
        {"kmap/pack.ota", {1}},
        {"kmap/pack.tnt", ground(version_of(tnt::Version::kingdoms), kPast, 10, 12)},
    };
    // The package sits in the same maps folder as the loose maps.
    write_file(maps / "made.kmp", oa::write_hpi(packaged));
    const MapSide raised{oa::data::limits::highest_map_side};

    oa::AssetStore store(root);
    const std::vector<std::string> base_names{"Exact", "Small"};
    const auto base = map_names(store, true, nullptr);
    if (base != base_names)
        show(base);
    OA_CHECK(base == base_names);
    const std::vector<std::string> raised_names{"Exact", "pack", "Small", "Tall", "Wide"};
    const auto kept = map_names(store, true, &raised);
    if (kept != raised_names)
        show(kept);
    OA_CHECK(kept == raised_names);
    const auto dialog = map_names(store, false, nullptr);
    OA_CHECK(
        std::find(dialog.begin(), dialog.end(), "Wide") == dialog.end() &&
        std::find(dialog.begin(), dialog.end(), "Small") != dialog.end() &&
        std::find(dialog.begin(), dialog.end(), "Ghost") != dialog.end()
    );

    // A network game names a package by its file, and one whose name starts
    // with a space follows every other map, as the original's chooser lists it.
    write_file(maps / " arches of zhon.kmp", oa::write_hpi(packaged));
    const std::vector<std::string> network_names{
        "Exact", "Ghost", "Made", "Small", " Arches Of Zhon"
    };
    const auto network = map_names(store, false, nullptr);
    if (network != network_names)
        show(network);
    OA_CHECK(network == network_names);
    OA_CHECK(shown_map_name(" Arches Of Zhon") == "Arches Of Zhon");
    OA_CHECK(network_map_present(store, " arches of zhon"));
    OA_CHECK(network_map_present(store, "ghost"));
    OA_CHECK(!network_map_present(store, "arches of zhon"));

    // The skirmish room lists the same package last too, by the name of the map inside.
    const oa::HpiWriteFile marked[] = {
        {"kmap/arches of zhon.ota", {1}},
        {"kmap/arches of zhon.tnt", ground(version_of(tnt::Version::kingdoms), 10, 10, 12)},
    };
    write_file(maps / " arches of zhon.kmp", oa::write_hpi(marked));
    const std::vector<std::string> local_names{"Exact", "Small", "arches of zhon"};
    const auto local = map_names(store, true, nullptr);
    if (local != local_names)
        show(local);
    OA_CHECK(local == local_names);
}

/// The installed chooser lists a loose description that has no ground, and
/// shows its briefing even without a preview. Skipped when no Kingdoms folder
/// is named, so the scratch checks above still run.
void check_installed_chooser() {
    const auto game = oa::test::kingdoms_game_directory();
    if (game.empty())
        return;
    const auto scratch = oa::test::make_scratch_directory("kingdoms-map-chooser");
    write_text(
        scratch / "maps" / "ghost.ota",
        "[GlobalHeader]{MissionName=Ghost;MissionDescription=Short;}"
    );
    write_text(scratch / "maps" / "ghost.txt", "Marked");
    write_text(scratch / "maps" / "ghost_english.txt", "");
    write_text(scratch / "maps" / "ghost_french.txt", "Marque");
    const oa::HpiWriteFile package[] = {
        {"kmap/isle.ota", {1}},
        {"kmap/isle.txt", {'I', 's', 'l', 'e'}},
        {"kmap/isle_english.txt", {}},
        {"kmap/isle_french.txt", {'I', 'l', 'e'}},
    };
    write_file(scratch / "maps" / "island.kmp", oa::write_hpi(package));
    oa::AssetStore store(std::vector<fs::path>{scratch, game});
    store.discover(oa::kingdoms_discovery_plan());
    namespace screens = oa::kingdoms::ui::screens_skirmish;
    screens::Battle battle;
    screens::PlayerProfiles profiles;
    oa::kingdoms::platform::Options options;
    screens::Setup setup(store, battle, profiles, options);
    const auto check = [&](screens::Page page, const char* name, std::string_view expected) {
        const bool opened = setup.open(page, name);
        OA_CHECK(opened);
        if (!opened)
            return;
        OA_CHECK(setup.selection() == name);
        const auto& children = setup.panel().children;
        const auto line = std::find_if(children.begin(), children.end(), [](const auto& item) {
            return item.name.text == "TextLine";
        });
        OA_CHECK(line != children.end());
        if (line != children.end()) {
            const auto state = static_cast<std::size_t>(line->state);
            OA_CHECK(state < line->texts.size());
            if (state < line->texts.size())
                OA_CHECK(line->texts[state].text.text == expected);
        }
    };
    for (const auto page : {screens::Page::choose_map, screens::Page::view_map}) {
        oa::kingdoms::ui::language::bind_word("french");
        check(page, "Ghost", "Marque");
        check(page, "Island", "Ile");
        oa::kingdoms::ui::language::bind_word("english");
        check(page, "Ghost", "Marked");
        check(page, "Island", "Isle");
    }
    fs::remove_all(scratch);
}

} // namespace

int main() {
    const auto root = oa::test::make_scratch_directory("kingdoms-map-picker");
    check_picker(root);
    fs::remove_all(root);
    check_installed_chooser();
    return oa::test::check_exit_status();
}
