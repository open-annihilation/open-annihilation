// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Room navigation and the map and player lists over the mounted game.
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

namespace {
using oa::kingdoms::ui::gui::panel::find_deep;
using namespace oa::kingdoms::ui::screens_skirmish;
using oa::formats::gui::Widget;

size_t index_of(const Setup& setup, std::string_view name, int32_t x = -1) {
    const auto& items = setup.panel().children;
    const auto at = std::find_if(items.begin(), items.end(), [&](const Widget& item) {
        return item.name.text == name && (x < 0 || item.x == x);
    });
    OA_CHECK(at != items.end());
    return static_cast<size_t>(at - items.begin());
}

Outcome
press(Setup& setup, std::string_view name, int32_t y = 0, int32_t x = -1, bool twice = false) {
    const auto i = index_of(setup, name, x);
    if (i == setup.panel().children.size())
        return Outcome::failed;
    const auto& sender = setup.panel().children[i];
    return setup.click(i, sender.x, sender.y + y, twice);
}

std::string text(const Setup& setup, std::string_view name) {
    const auto& item = setup.panel().children.at(index_of(setup, name));
    return item.texts.at(static_cast<size_t>(item.state)).text.text;
}

void check_room(Setup& setup) {
    if (!setup.open(Page::room)) {
        OA_CHECK(false);
        return;
    }
    OA_CHECK(setup.assign_brain(1, "idle") == 2);
    OA_CHECK(setup.assign_brain(0, "idle") == 1);
    OA_CHECK(setup.assign_brain(-1, "idle") == -1);
    OA_CHECK(setup.assign_brain(10, "idle") == -1);
    OA_CHECK(setup.panel().name.text == "BattleMenu");
    OA_CHECK(setup.selection() == "Abnar's Terrace");
    OA_CHECK(text(setup, "MapNameTemplate") == "Abnar's Terrace");
    const auto description = text(setup, "MapDescription");
    oa::kingdoms::present::surface::Frame frame(640, 480);
    setup.draw(frame);
    const auto pixel = [&](int x, int y) { return frame.pixels()[y * frame.stride() + x]; };
    OA_CHECK(pixel(210, 275) != pixel(210, 297));
    OA_CHECK(pixel(120, 330) != 0);
    // The preview must fit in full. Check both exact edges and a one-pixel overhang.
    const auto& box = setup.panel().children.at(index_of(setup, "SelectedMapView"));
    for (const auto dx : {0, 1}) {
        for (const auto dy : {0, 1}) {
            oa::kingdoms::present::surface::Frame crop(
                box.x + box.width - dx, box.y + box.height - dy
            );
            const auto centre = 330 * crop.stride() + 120;
            const auto before = crop.pixels()[centre];
            setup.draw(crop);
            OA_CHECK((crop.pixels()[centre] != before) == (dx == 0 && dy == 0));
        }
    }
    OA_CHECK(press(setup, "MapList", 22) == Outcome::stay);
    OA_CHECK(setup.selection() == "Alkhest Quadrille");
    OA_CHECK(text(setup, "MapDescription") != description);
    setup.draw(frame);
    OA_CHECK(pixel(210, 297) != 0);
    OA_CHECK(press(setup, "decbutton", 0, 558) == Outcome::stay);
    OA_CHECK(text(setup, "MapNameTemplate") == "Alkhest Quadrille");
    OA_CHECK(press(setup, "incbutton", 0, 558) == Outcome::stay);
    OA_CHECK(text(setup, "MapNameTemplate") == "Abnar's Terrace");
    OA_CHECK(press(setup, "MapList", 88) == Outcome::stay);
    OA_CHECK(setup.selection() == "Berms Of Glyn");
    OA_CHECK(press(setup, "MapList", 22) == Outcome::stay);
    OA_CHECK(setup.selection() == "Alkhest Quadrille");
    OA_CHECK(press(setup, "slider", 85) == Outcome::stay);
    OA_CHECK(text(setup, "MapNameTemplate") != "Abnar's Terrace");
    OA_CHECK(press(setup, "sbutton", 0, 559) == Outcome::stay);
    OA_CHECK(press(setup, "Options") == Outcome::stay);
    OA_CHECK(setup.page() == Page::options);
    OA_CHECK(press(setup, "Cancel") == Outcome::stay);
    OA_CHECK(setup.page() == Page::room);
    OA_CHECK(setup.selection() == "Alkhest Quadrille");
    OA_CHECK(press(setup, "Play") == Outcome::play);
    OA_CHECK(press(setup, "Previous") == Outcome::back);
    // One past the last source is not a row. The following index is the boundary.
    OA_CHECK(setup.list_row(setup.panel().children.size(), 0, 0) == -1);
}

void check_return(
    const oa::AssetStore& store, Setup& setup, oa::kingdoms::platform::Options& live
) {
    OA_CHECK(setup.open(Page::room));
    OA_CHECK(setup.selection() == "Alkhest Quadrille");
    OA_CHECK(press(setup, "PlayerTeam") == Outcome::stay);
    OA_CHECK(press(setup, "incbutton", 0, 560) == Outcome::stay);
    const auto team = setup.panel().children.at(index_of(setup, "PlayerTeam")).state;
    const auto name = text(setup, "PlayerName");
    OA_CHECK(text(setup, "NumberOfUnits") == "151");
    Widget options, music;
    OA_CHECK(load_screen(store, "options", options));
    OA_CHECK(load_screen(store, "MusicOptions", music));
    const auto* anchor = find_deep(options, "PlaceHolderForOptionPages");
    const auto* toggle = find_deep(music, "MusicOn");
    OA_CHECK(anchor && toggle);
    if (!anchor || !toggle)
        return;
    OA_CHECK(press(setup, "Options") == Outcome::stay);
    OA_CHECK(press(setup, "Music") == Outcome::stay);
    const auto& shown = setup.panel().children.at(index_of(setup, "MusicOn"));
    OA_CHECK(shown.x - setup.panel().x == anchor->x - options.x + toggle->x - music.x);
    OA_CHECK(shown.y - setup.panel().y == anchor->y - options.y + toggle->y - music.y);
    OA_CHECK(shown.state == (toggle->state == 4 ? 4 : 3));
    OA_CHECK(press(setup, "Cancel") == Outcome::stay);
    live.set_flag("MusicOptions", "MusicOn", false);
    for (bool apply : {false, true}) {
        OA_CHECK(press(setup, "Options") == Outcome::stay);
        OA_CHECK(press(setup, "Music") == Outcome::stay);
        OA_CHECK(std::ranges::any_of(setup.panel().children, [](const Widget& item) {
            return item.name.text == "MusicOn" && item.state == 3;
        }));
        OA_CHECK(press(setup, "MusicOn") == Outcome::stay);
        OA_CHECK(std::ranges::any_of(setup.panel().children, [](const Widget& item) {
            return item.name.text == "MusicOn" && item.state == 4;
        }));
        OA_CHECK(
            press(setup, apply ? "Ok" : "Cancel") == (apply ? Outcome::applied : Outcome::stay)
        );
        OA_CHECK(live.flag("MusicOptions", "MusicOn", false) == apply);
        OA_CHECK(setup.page() == Page::room);
        OA_CHECK(text(setup, "NumberOfUnits") == "151");
    }
    live.set_text("InterfaceOptions", "Language", "french");
    for (bool initial : {false, true}) {
        live.set_flag("InterfaceOptions", "UseLeftClickIface", initial);
        live.set_flag("SoundOptions", "SoundMode", true);
        live.set_flag("VisualOptions", "DisplayDamageBars", false);
        for (bool accept : {false, true}) {
            OA_CHECK(press(setup, "Options") == Outcome::stay);
            const auto& controls = setup.panel().children;
            const auto box = std::ranges::find_if(controls, [](const Widget& w) {
                return w.kind == oa::formats::gui::Kind::check_box && w.name.text == "Interface";
            });
            OA_CHECK(box != controls.end());
            if (box == controls.end())
                return;
            const auto index = static_cast<size_t>(box - controls.begin());
            OA_CHECK(box->state == (initial ? 3 : 4));
            OA_CHECK(setup.click(index, box->x, box->y) == Outcome::stay);
            OA_CHECK(setup.panel().children.at(index).state == (initial ? 4 : 3));
            OA_CHECK(press(setup, "Sound") == Outcome::stay);
            OA_CHECK(std::ranges::any_of(setup.panel().children, [](const Widget& item) {
                return item.name.text == "SoundOn" && item.state == 4;
            }));
            OA_CHECK(press(setup, "SoundOn") == Outcome::stay);
            OA_CHECK(press(setup, "Visual") == Outcome::stay);
            OA_CHECK(std::ranges::any_of(setup.panel().children, [](const Widget& item) {
                return item.name.text == "ShowDamage" && item.state == 3;
            }));
            OA_CHECK(press(setup, "ShowDamage") == Outcome::stay);
            OA_CHECK(press(setup, "Interface") == Outcome::stay);
            OA_CHECK(setup.panel().children.at(index).state == (initial ? 4 : 3));
            OA_CHECK(live.flag("InterfaceOptions", "UseLeftClickIface", !initial) == initial);
            OA_CHECK(
                press(setup, accept ? "Ok" : "Cancel") ==
                (accept ? Outcome::applied : Outcome::stay)
            );
            OA_CHECK(
                live.flag("InterfaceOptions", "UseLeftClickIface", initial) == (initial != accept)
            );
            OA_CHECK(live.flag("SoundOptions", "SoundMode", accept) == !accept);
            OA_CHECK(live.flag("VisualOptions", "DisplayDamageBars", !accept) == accept);
            OA_CHECK(live.text("InterfaceOptions", "Language") == "french");
            OA_CHECK(press(setup, "LoadSkirmish") == Outcome::load);
            OA_CHECK(setup.page() == Page::room);
            OA_CHECK(text(setup, "PlayerName") == name);
            OA_CHECK(setup.selection() == "Alkhest Quadrille");
            OA_CHECK(setup.panel().children.at(index_of(setup, "PlayerTeam")).state == team);
            OA_CHECK(text(setup, "NumberOfUnits") == "151");
        }
    }
}

void check_maps(Setup& setup) {
    OA_CHECK(setup.open(Page::choose_map, "Athri Cay"));
    OA_CHECK(setup.selection() == "Athri Cay");
    // Map keys move the chooser's list as they move the room's.
    OA_CHECK(text(setup, "MapName") == "Athri Cay");
    const auto opened = setup.navigate_maps([](auto& list) {
        ++list.selection;
        return true;
    });
    OA_CHECK(opened && setup.selection() != "Athri Cay");
    OA_CHECK(setup.navigate_maps([](auto& list) {
        --list.selection;
        return true;
    }));
    OA_CHECK(setup.selection() == "Athri Cay");
    OA_CHECK(press(setup, "MapList", 19) == Outcome::stay);
    const auto second = setup.selection();
    OA_CHECK(second != "Athri Cay");
    OA_CHECK(press(setup, "Cancel") == Outcome::cancelled);
    OA_CHECK(setup.selection() == "Athri Cay");
    OA_CHECK(setup.open(Page::choose_map, "Athri Cay"));
    OA_CHECK(press(setup, "MapList", 19, -1, true) == Outcome::accepted);
    OA_CHECK(setup.selection() == second);
    OA_CHECK(setup.open(Page::choose_map));
    OA_CHECK(press(setup, "decbutton", 0, 309) == Outcome::stay);
    OA_CHECK(press(setup, "MapList") == Outcome::stay);
    OA_CHECK(press(setup, "OK") == Outcome::accepted);
    OA_CHECK(setup.selection() == "Alkhest Quadrille");
    OA_CHECK(setup.open(Page::view_map, "Athri Cay"));
    OA_CHECK(!setup.navigate_maps([](auto&) { return true; }));
    OA_CHECK(text(setup, "MapName") == "Athri Cay");
    OA_CHECK(press(setup, "decbutton") == Outcome::stay);
    OA_CHECK(press(setup, "OK") == Outcome::accepted);
    OA_CHECK(setup.selection() == "Athri Cay");
}

void check_players(Setup& setup) {
    OA_CHECK(setup.open(Page::players, "Ada"));
    OA_CHECK(text(setup, "PlayerName") == "Ada");
    OA_CHECK(press(setup, "PlayerList") == Outcome::stay);
    OA_CHECK(text(setup, "PlayerEditName") == "Ada");
    OA_CHECK(setup.key(8) == Outcome::stay);
    OA_CHECK(setup.key('d') == Outcome::stay);
    OA_CHECK(setup.key(13) == Outcome::accepted);
    OA_CHECK(setup.selection() == "Add");
    OA_CHECK(setup.open(Page::players, "Add"));
    OA_CHECK(press(setup, "Delete") == Outcome::stay);
    OA_CHECK(!text(setup, "HelpText").empty());
    OA_CHECK(setup.key(27) == Outcome::stay);
    OA_CHECK(press(setup, "Cancel") == Outcome::cancelled);
}

Widget* parent_of(Widget& node, std::string_view name) {
    for (auto& child : node.children) {
        if (child.name.text == name)
            return &node;
        if (auto* found = parent_of(child, name))
            return found;
    }
    return nullptr;
}

/// A seat group without its side control cannot paint the network room.
void check_missing_side(const oa::AssetStore& store) {
    Widget host;
    OA_CHECK(load_screen(store, "battlemenumulti", host));
    auto* group = parent_of(host, "PlayerSide");
    OA_CHECK(group != nullptr);
    if (!group)
        return;
    auto& nested = group->children;
    const auto side = std::find_if(nested.begin(), nested.end(), [](const Widget& child) {
        return child.name.text == "PlayerSide";
    });
    OA_CHECK(side != nested.end());
    if (side == nested.end())
        return;
    nested.erase(side);
    OA_CHECK(!Room::paint_map_caller(store, host, "Ada", false));
}

/// A package that does not open contributes no map.
void check_bad_package() {
    namespace fs = std::filesystem;
    const auto scratch = oa::test::make_scratch_directory("skirmish-bad-package");
    fs::create_directories(scratch / "Maps");
    std::ofstream(scratch / "Maps" / "bad.kmp") << "not-an-archive";
    oa::AssetStore loose(std::vector<fs::path>{scratch});
    std::optional<oa::AssetData> description;
    std::optional<oa::AssetData> terrain;
    const auto problem = read_map_package(loose, "nowhere", description, terrain);
    OA_CHECK(problem.empty());
    OA_CHECK(!description.has_value());
    OA_CHECK(!terrain.has_value());
}

/// An archive that opens without the requested map is not that map.
void check_empty_package() {
    namespace fs = std::filesystem;
    const auto scratch = oa::test::make_scratch_directory("skirmish-empty-package");
    fs::create_directories(scratch / "Maps");
    const auto bytes = oa::write_hpi({});
    std::ofstream(scratch / "Maps" / "empty.kmp", std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    oa::AssetStore loose(std::vector<fs::path>{scratch});
    std::optional<oa::AssetData> description;
    std::optional<oa::AssetData> terrain;
    const auto problem = read_map_package(loose, "missing", description, terrain);
    OA_CHECK(problem.empty());
    OA_CHECK(!description.has_value());
    OA_CHECK(!terrain.has_value());
}

/// A nine-byte archive path is shorter than a map name and is left out.
void check_short_package_name() {
    namespace fs = std::filesystem;
    const auto scratch = oa::test::make_scratch_directory("skirmish-short-package");
    fs::create_directories(scratch / "Maps");
    const oa::HpiWriteFile files[] = {
        {"kmap/ab.ota", {1}},
        {"kmap/ab.tnt", {1}},
        {"kmap/.ota", {1}},
        {"kmap/.tnt", {1}},
    };
    const auto bytes = oa::write_hpi(files);
    std::ofstream(scratch / "Maps" / "short.kmp", std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    oa::AssetStore loose(std::vector<fs::path>{scratch});
    const auto names = map_names(loose, true);
    OA_CHECK(names.size() == 1);
    if (!names.empty())
        OA_CHECK(names.front() == "ab");
}

/// The lists show the names the original game's own lists do.
void check_map_captions(const oa::AssetStore& store) {
    namespace languages = oa::kingdoms::data::languages;
    languages::TranslationTable words{};
    OA_CHECK(languages::load_translation_table(&words, store, "english"));
    // The files name the first four maps, each by its file's name in small letters.
    OA_CHECK(map_caption(store, words, "CASTLE") == "Castle");
    OA_CHECK(map_caption(store, words, "Threesacharm") == "Three's a Charm");
    OA_CHECK(map_caption(store, words, "Lern Forrest Lakes_JM") == "Lern Forest Lakes");
    OA_CHECK(map_caption(store, words, "eye of belial") == "Eye of Belial");
    OA_CHECK(map_caption(store, words, "berms of glyn") == "Berms Of Glyn");
    // They name this package's map too, but the lists do not use it.
    OA_CHECK(map_caption(store, words, "Walls of Carin Vel") == "Walls Of Carin Vel");
    OA_CHECK(map_caption(store, words, " Walls of Carin Vel") == "Walls Of Carin Vel");
    languages::translation_table_free(&words);

    auto match = std::make_unique<Battle>();
    PlayerProfiles profiles{};
    oa::kingdoms::platform::Options live{};
    Setup setup(store, *match, profiles, live);
    OA_CHECK(setup.open(Page::room, "CASTLE"));
    OA_CHECK(text(setup, "MapNameTemplate") == "Castle");
    OA_CHECK(setup.open(Page::view_map, "Savannah Hunt"));
    OA_CHECK(text(setup, "MapName") == "Savanna Hunt");
}

/// A pack names a side and a map, a package's map too, in the lists and in a room.
void check_pack_names(const oa::AssetStore& store) {
    namespace languages = oa::kingdoms::data::languages;
    languages::TranslationTable words{};
    OA_CHECK(languages::load_translation_table(&words, store, "english"));
    OA_CHECK(side_caption("ARAMON") == "Aramon");
    OA_CHECK(map_title("walls of carin vel") == "Walls Of Carin Vel");
    languages::set_catalogue_hooks(
        [](const char* id) noexcept -> const char* {
            const std::string_view name(id);
            if (name == "Aramon")
                return "\u0410\u0440\u0430\u043c\u043e\u043d";
            return name == "walls of carin vel" ? "\u0421\u0442\u0435\u043d\u044b" : nullptr;
        },
        nullptr
    );
    OA_CHECK(side_caption("ARAMON") == "\u0410\u0440\u0430\u043c\u043e\u043d");
    OA_CHECK(side_caption("TAROS") == "Taros");
    OA_CHECK(map_title("Walls of Carin Vel") == "\u0421\u0442\u0435\u043d\u044b");
    OA_CHECK(map_title("eye of belial") == "Eye Of Belial");
    OA_CHECK(map_caption(store, words, " Walls of Carin Vel") == "\u0421\u0442\u0435\u043d\u044b");
    OA_CHECK(map_caption(store, words, "eye of belial") == "Eye of Belial");
    languages::set_catalogue_hooks(nullptr, nullptr);
    languages::translation_table_free(&words);
}

} // namespace

int main() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("skirmish setup"));
    store.discover(oa::kingdoms_discovery_plan());
    Widget missing;
    OA_CHECK(!load_screen(store, "no-such-screen", missing));
    auto match = std::make_unique<Battle>();
    PlayerProfiles profiles{};
    oa::kingdoms::platform::Options live{};
    Setup setup(store, *match, profiles, live);
    check_room(setup);
    check_return(store, setup, live);
    check_maps(setup);
    check_map_captions(store);
    check_pack_names(store);
    check_players(setup);
    check_missing_side(store);
    check_bad_package();
    check_empty_package();
    check_short_package_name();
    return oa::test::check_exit_status();
}
