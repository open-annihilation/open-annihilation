// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The lists follow the game that is playing. A Kingdoms package is on the
// Mods, Maps, Mutators and Active lists while Kingdoms is playing, and off
// them while Total Annihilation is, in the same process. A package that
// names no game is Total Annihilation, except a brain or a key layout, which
// stays on every game. The Active face uses Kingdoms' letters, name and
// version, and the panel is Kingdoms' while that game is playing.

#include "oa/data/content_bundles.hpp"
#include "oa/formats/content_needs.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/library/games.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/screen.hpp"
#include "oa/ui/library/text.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace bundles = oa::data::content_bundles;
namespace kit = oa::ui::kit;
namespace lib = oa::ui::library;
namespace needs = oa::formats::content_needs;
namespace renderer = oa::ui::frontend_renderer;

/// The synthetic font the layout tests measure with.
///
/// @return the fonts
kit::Fonts block_fonts() {
    renderer::TextFont font;
    font.font.nominal_height = 8;
    constexpr uint8_t ink_index = 1;
    for (int byte = 0; byte < 256; ++byte) {
        const auto width = static_cast<uint16_t>(2 + byte % 4);
        constexpr uint16_t height = 8;
        const auto count = static_cast<std::size_t>(width) * height;
        std::vector<uint8_t> pixels(count, ink_index);
        std::vector<uint8_t> coverage(count, 1);
        font.font.glyphs[static_cast<std::size_t>(byte)] =
            oa::formats::fnt::Glyph{width, height, 0, 0, std::move(pixels), std::move(coverage)};
    }
    font.ink[ink_index] = static_cast<uint16_t>(renderer::blend_opaque);
    return {font, font, {}, {}};
}

/// Tells whether the landed game check accepts a package for the playing game.
///
/// An empty list is Total Annihilation. This is the catalogue's own check.
///
/// @param games the package's games
/// @param playing the game being shown
/// @return true when that check accepts the package
bool accepted(const std::vector<std::string>& games, std::string_view playing) {
    return needs::package_game_refusal(games, playing).empty();
}

/// Tells whether a visible row has a key.
///
/// @param library the Library, on the tab to read
/// @param key the package key
/// @return true when that row is showing
bool shows(const lib::Library& library, std::string_view key) {
    for (const std::size_t index : library.visible) {
        if (index < library.entries.size() && library.entries[index].id.key == key)
            return true;
    }
    return false;
}

/// One installed package.
///
/// @param kind its kind
/// @param key its id
/// @param games the games it names; empty when the manifest omitted them
/// @return the package
lib::Installed package(lib::Kind kind, std::string key, std::vector<std::string> games) {
    lib::Installed row;
    row.kind = kind;
    row.key = std::move(key);
    row.name = row.key;
    row.version = "1.0";
    row.supported_games = std::move(games);
    return row;
}

/// Marks one Games row as the game being played.
///
/// @param[in,out] inputs the Library's inputs
/// @param kingdoms Kingdoms when true, Total Annihilation when false
void play(lib::Inputs& inputs, bool kingdoms) {
    auto& totala =
        inputs.games
            .rows[static_cast<std::size_t>(lib::slot_of(oa::platform::GameId::totala, false))];
    auto& tak =
        inputs.games
            .rows[static_cast<std::size_t>(lib::slot_of(oa::platform::GameId::kingdoms, false))];
    totala.playing = !kingdoms;
    totala.installed = true;
    totala.version = "3.1c";
    tak.playing = kingdoms;
    tak.installed = true;
    tak.version = "v4.0BB";
}

/// Rebuilds the Library for one game and keeps the tab that was open.
///
/// @param[in,out] library the Library
/// @param kingdoms Kingdoms when true, Total Annihilation when false
void show_game(lib::Library& library, bool kingdoms) {
    lib::Inputs inputs = library.inputs;
    play(inputs, kingdoms);
    const lib::Tab tab = library.tab;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, tab);
}

/// The catalogue id of the game the test is showing.
///
/// @param kingdoms Kingdoms when true
/// @return that id
std::string_view playing_id(bool kingdoms) {
    if (kingdoms)
        return oa::platform::kingdoms().id;
    return oa::platform::total_annihilation().id;
}

/// Checks one package against the catalogue's game check.
///
/// @param library the Library, on the package's tab
/// @param key the package key
/// @param games the games it names
/// @param kingdoms the game being shown
void expect_row(
    const lib::Library& library,
    std::string_view key,
    const std::vector<std::string>& games,
    bool kingdoms
) {
    OA_CHECK(shows(library, key) == accepted(games, playing_id(kingdoms)));
}

/// Graphics separates the two games' offers and installed packs across a switch.
void test_graphics() {
    lib::Inputs inputs;
    play(inputs, true);
    for (const std::string game : {"kingdoms", "totala"}) {
        auto art = package(lib::Kind::graphics_pack, game + "-art", {game});
        art.registry = "ridge";
        art.release = 1;
        lib::UpdateNote update;
        update.kind = art.kind;
        update.registry = art.registry;
        update.key = art.key;
        update.to_release = 2;
        update.to_version = "2.0";
        inputs.updates.push_back(std::move(update));
        inputs.installed.push_back(std::move(art));
        lib::Listing offer;
        offer.registry = "ridge";
        offer.kind = lib::Kind::graphics_pack;
        offer.key = game + "-light";
        offer.name = offer.key;
        offer.supported_games = {game};
        inputs.listings.push_back(std::move(offer));
    }
    inputs.installed.push_back(package(lib::Kind::mod, "ridge", {"kingdoms", "totala"}));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::graphics);
    for (const bool kingdoms : {true, false}) {
        show_game(library, kingdoms);
        const std::string game(playing_id(kingdoms));
        lib::set_filter(library, lib::Filter::all);
        OA_CHECK(lib::tab_count(library, library.tab) == 2);
        OA_CHECK(library.visible.size() == 2);
        OA_CHECK(shows(library, game + "-art"));
        OA_CHECK(shows(library, game + "-light"));
        lib::set_query(library, "light");
        OA_CHECK(library.visible.size() == 1 && shows(library, game + "-light"));
        lib::set_query(library, {});
        lib::set_filter(library, lib::Filter::installed);
        OA_CHECK(library.visible.size() == 1 && shows(library, game + "-art"));
        lib::set_filter(library, lib::Filter::updates);
        OA_CHECK(library.visible.size() == 1 && shows(library, game + "-art"));
    }
}

/// The lists, the Active face and the same lists after the game changes.
void test_swap() {
    const std::vector<std::string> kingdoms_games{std::string(oa::platform::kingdoms().id)};
    const std::vector<std::string> totala_games{std::string(oa::platform::total_annihilation().id)};
    const std::vector<std::string> omitted;

    lib::Inputs inputs;
    play(inputs, true);
    inputs.installed.push_back(package(lib::Kind::mod, "tak-ridge", kingdoms_games));
    inputs.installed.push_back(package(lib::Kind::mod, "ta-ridge", totala_games));
    inputs.installed.push_back(package(lib::Kind::mod, "omitted-mod", omitted));
    inputs.installed.push_back(package(lib::Kind::map_pack, "tak-ridge-maps", kingdoms_games));
    inputs.installed.push_back(package(lib::Kind::mutator, "tak-rule", kingdoms_games));
    inputs.installed.push_back(package(lib::Kind::language, "omitted-words", omitted));
    inputs.installed.push_back(package(lib::Kind::brain, "open-brain", omitted));
    inputs.installed.push_back(package(lib::Kind::key_layout, "plain-keys", omitted));

    lib::InstalledMaps pack;
    pack.name = "Tak Ridge Maps";
    pack.key = "tak-ridge-maps";
    pack.supported_games = kingdoms_games;
    lib::MapLine map;
    map.name = "Ridge";
    map.players = 2;
    map.size = "4x4";
    map.stem = "ridge";
    pack.maps.push_back(std::move(map));
    inputs.map_packs.push_back(std::move(pack));

    lib::Listing listed;
    listed.kind = lib::Kind::mod;
    lib::Registry registry;
    registry.id = "fixture";
    registry.packages = 2; // The catalogue includes an installer with no package row.
    inputs.registries.push_back(registry);
    listed.registry = registry.id;
    listed.key = "tak-listed";
    listed.name = "Tak Listed";
    listed.supported_games = kingdoms_games;
    inputs.listings.push_back(std::move(listed));
    OA_CHECK(!oa::platform::kingdoms().expansions.empty());
    if (!oa::platform::kingdoms().expansions.empty())
        inputs.content.downloaded.push_back(std::string(oa::platform::kingdoms().expansions[0].id));
    inputs.content.downloaded.push_back("not-a-bundle");

    lib::Library library;
    lib::refresh(library, std::move(inputs));

    const auto check_rows = [&](bool kingdoms) {
        lib::set_tab(library, lib::Tab::mods);
        expect_row(library, "tak-ridge", kingdoms_games, kingdoms);
        expect_row(library, "ta-ridge", totala_games, kingdoms);
        expect_row(library, "omitted-mod", omitted, kingdoms);
        OA_CHECK(shows(library, std::string(lib::base_game_key)));
        lib::set_tab(library, lib::Tab::maps);
        expect_row(library, "tak-ridge-maps", kingdoms_games, kingdoms);
        lib::set_tab(library, lib::Tab::mutators);
        expect_row(library, "tak-rule", kingdoms_games, kingdoms);
        lib::set_tab(library, lib::Tab::languages);
        // A language pack that names no game fits every one.
        OA_CHECK(shows(library, "omitted-words"));
        OA_CHECK(shows(library, lib::built_in_language_id("en").key));
        lib::set_tab(library, lib::Tab::brains);
        OA_CHECK(shows(library, "open-brain"));
        OA_CHECK(shows(library, std::string(lib::built_in_brain_key)));
        lib::set_tab(library, lib::Tab::keys);
        OA_CHECK(shows(library, "plain-keys"));
        OA_CHECK(shows(library, std::string(lib::built_in_layout_key)));

        bool ridge = false;
        for (const lib::ActiveMap& tile : lib::active_setup(library).maps)
            ridge = ridge || tile.name == "Ridge";
        OA_CHECK(ridge == accepted(kingdoms_games, playing_id(kingdoms)));
        lib::set_tab(library, lib::Tab::mods);
        expect_row(library, "tak-listed", kingdoms_games, kingdoms);
        // Two mods fit each game, alongside the No Mod row. Only one of
        // those mods has a listing, and that listing is for Kingdoms.
        OA_CHECK(lib::tab_count(library, lib::Tab::mods) == 3);
        OA_CHECK(library.inputs.registries.front().packages == (kingdoms ? 1U : 0U));
        OA_CHECK(lib::tab_count(library, lib::Tab::brains) == 2);
        OA_CHECK(lib::tab_count(library, lib::Tab::languages) == 6);
        OA_CHECK(lib::tab_count(library, lib::Tab::keys) == 2);
        OA_CHECK(lib::update_count(library) == 0);
        // The fitting packages, plus Iron Plague while Kingdoms is playing.
        OA_CHECK(lib::added_package_count(library.inputs) == (kingdoms ? 5 : 3));
    };

    check_rows(true);
    lib::set_tab(library, lib::Tab::mods);
    // Kingdoms' own mod is on the Mods list while Kingdoms is playing.
    OA_CHECK(shows(library, "tak-ridge") == true);

    const lib::ActiveContent face = lib::active_content(library);
    const bundles::Bundle* game = bundles::find_bundle(oa::platform::kingdoms().id);
    OA_CHECK(game != nullptr);
    if (game != nullptr)
        OA_CHECK(face.name == game->english_name);
    OA_CHECK(face.letters == oa::platform::kingdoms().letters);
    OA_CHECK(face.version_line == "v4.0BB");
    OA_CHECK(!oa::platform::kingdoms().expansions.empty());
    if (!oa::platform::kingdoms().expansions.empty()) {
        const std::string iron(oa::platform::kingdoms().expansions[0].id);
        bool pill = false;
        for (const lib::ExpansionPill& one : face.pills)
            pill = pill || one.id == iron;
        OA_CHECK(pill);
    }
    // An empty list is not Kingdoms. The brain stays anyway.
    OA_CHECK(!accepted(omitted, oa::platform::kingdoms().id));

    show_game(library, false);
    check_rows(false);
    const lib::ActiveContent totala = lib::active_content(library);
    OA_CHECK(totala.letters == oa::platform::total_annihilation().letters);
    OA_CHECK(totala.version_line == lib::words::active_version);

    show_game(library, true);
    check_rows(true);
    OA_CHECK(lib::active_content(library).letters == oa::platform::kingdoms().letters);
}

/// Tells whether a laid-out screen has one control name.
///
/// @param list the display list
/// @param name the control's name
/// @return true when a control has that name
bool has_control(const kit::DisplayList& list, std::string_view name) {
    return std::any_of(
        list.controls.begin(), list.controls.end(), [&](const kit::Control& control) {
            return control.name == name;
        }
    );
}

/// The four Games rows take their ids from the game records, in slot order.
void test_slot_ids() {
    OA_CHECK(lib::slot_game_id(0) == oa::platform::total_annihilation().id);
    OA_CHECK(lib::slot_game_id(1) == oa::platform::total_annihilation().demo_bundle_id);
    OA_CHECK(lib::slot_game_id(2) == oa::platform::kingdoms().id);
    OA_CHECK(lib::slot_game_id(3) == oa::platform::kingdoms().demo_bundle_id);
    lib::Inputs idle;
    OA_CHECK(lib::library_game_id(idle) == oa::platform::total_annihilation().id);
    lib::Inputs inputs;
    play(inputs, true);
    OA_CHECK(lib::library_game_id(inputs) == oa::platform::kingdoms().id);
    play(inputs, false);
    OA_CHECK(lib::library_game_id(inputs) == oa::platform::total_annihilation().id);
}

/// Tells whether a laid-out screen paints one colour.
///
/// @param list the display list
/// @param colour the colour
/// @return true when an item is that colour
bool paints(const kit::DisplayList& list, kit::Colour colour) {
    return std::any_of(list.items.begin(), list.items.end(), [&](const kit::Item& item) {
        return item.colour == colour;
    });
}

/// Tells whether a laid-out screen, drawn in a game's colours, fills a part with one.
///
/// @param list the display list
/// @param tones the colours the playing game hands over
/// @param drawn the colour
/// @return true when an item is drawn in it
bool draws(const kit::DisplayList& list, const kit::Tones& tones, oa::ui::paint::Rgba drawn) {
    return std::any_of(list.items.begin(), list.items.end(), [&](const kit::Item& item) {
        return item.colour.in(tones) == drawn;
    });
}

/// The panel is the playing game's.
void test_tones() {
    const kit::Colour panel = kit::colour::panel;
    OA_CHECK((panel.in(kit::parchment_tones) == oa::ui::paint::Rgba{0xe6, 0xba, 0x6f, 0xff}));
    OA_CHECK((panel.in(kit::olive_tones) == oa::ui::paint::Rgba{0x1d, 0x21, 0x19, 0xff}));

    lib::Inputs inputs;
    play(inputs, true);
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    kit::Viewport viewport;
    viewport.width = 640;
    viewport.height = 480;
    viewport.scale_percent = 100;
    const kit::Frame frame = kit::frame_of(viewport);
    const kit::Fonts fonts = block_fonts();
    const oa::ui::paint::Rgba kingdoms_panel{0xe6, 0xba, 0x6f, 0xff};
    const oa::ui::paint::Rgba totala_panel{0x1d, 0x21, 0x19, 0xff};
    const kit::DisplayList kingdoms =
        lib::library_layout(library, {}, frame, fonts, kit::parchment_tones);
    OA_CHECK(paints(kingdoms, panel));
    OA_CHECK(draws(kingdoms, kit::parchment_tones, kingdoms_panel));
    OA_CHECK(!draws(kingdoms, kit::parchment_tones, totala_panel));
    OA_CHECK(has_control(kingdoms, "library.games.totala.name"));
    OA_CHECK(has_control(kingdoms, "library.games.totala-demo.name"));
    OA_CHECK(has_control(kingdoms, "library.games.kingdoms.name"));
    OA_CHECK(has_control(kingdoms, "library.games.kingdoms-demo.name"));

    show_game(library, false);
    const kit::DisplayList totala =
        lib::library_layout(library, {}, frame, fonts, kit::olive_tones);
    OA_CHECK(paints(totala, panel));
    OA_CHECK(draws(totala, kit::olive_tones, totala_panel));
    OA_CHECK(!draws(totala, kit::olive_tones, kingdoms_panel));
}

/// Tells whether a laid-out screen shows some words.
///
/// @param list the display list
/// @param words the words
/// @return true when an item is those words
bool says(const kit::DisplayList& list, std::string_view words) {
    return std::any_of(list.items.begin(), list.items.end(), [&](const kit::Item& item) {
        return item.text == words;
    });
}

/// Both games show the ordinary empty list when no pack is offered.
void test_empty_maps() {
    lib::Inputs inputs;
    inputs.registries.emplace_back().id = "local";
    play(inputs, true);
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::maps);
    kit::Viewport viewport;
    viewport.width = 1280;
    viewport.height = 960;
    viewport.scale_percent = 100;
    const kit::Frame frame = kit::frame_of(viewport);
    const kit::Fonts fonts = block_fonts();
    const kit::DisplayList kingdoms =
        lib::library_layout(library, {}, frame, fonts, kit::olive_tones);
    OA_CHECK(!says(kingdoms, "Map packs cannot be played in Kingdoms yet."));
    OA_CHECK(says(kingdoms, "Nothing to show."));
    lib::set_tab(library, lib::Tab::mutators);
    OA_CHECK(says(
        lib::library_layout(library, {}, frame, fonts, kit::olive_tones),
        "No mutators are installed or offered for this game."
    ));

    lib::set_tab(library, lib::Tab::maps);
    show_game(library, false);
    const kit::DisplayList totala =
        lib::library_layout(library, {}, frame, fonts, kit::olive_tones);
    OA_CHECK(says(totala, "Nothing to show."));
    OA_CHECK(!says(totala, "Map packs cannot be played in Kingdoms yet."));
}

/// Finds a control of a laid-out screen by its name.
///
/// @param list the display list
/// @param name the control's name
/// @return the control; empty when the screen has none
std::optional<kit::Control> control_of(const kit::DisplayList& list, std::string_view name) {
    for (const kit::Control& control : list.controls)
        if (control.name == name)
            return control;
    return std::nullopt;
}

/// The Active tab's expansions in both games. Total Annihilation's are
/// switches. Kingdoms plays what its folder holds: an installed expansion is
/// on and takes no press, and one that is not installed is not named. Nor is
/// there another base game to choose, so only Total Annihilation has Change….
/// A package that needs the expansion says whether it is installed.
void test_expansions() {
    const std::string iron(oa::platform::kingdoms().expansions.front().id);
    kit::Viewport viewport;
    viewport.width = 1280;
    viewport.height = 960;
    viewport.scale_percent = 100;
    const kit::Frame frame = kit::frame_of(viewport);
    const kit::Fonts fonts = block_fonts();
    const auto active = [&](const lib::Library& library) {
        return lib::library_layout(library, {}, frame, fonts, kit::olive_tones);
    };
    const auto pills = [](const kit::DisplayList& list) {
        return std::count_if(list.controls.begin(), list.controls.end(), [](const auto& control) {
            return control.name.starts_with("library.active.expansion.");
        });
    };

    // The rows a mod that needs one expansion shows, and its Needs fact.
    const auto needing = [](std::string game, std::string expansion) {
        lib::Installed mod = package(lib::Kind::mod, "needing", {std::move(game)});
        mod.required_expansions = {std::move(expansion)};
        return mod;
    };
    const auto lines_of = [](const lib::Library& library) {
        const auto entry =
            std::find_if(library.entries.begin(), library.entries.end(), [](const lib::Entry& one) {
                return one.id.key == "needing";
            });
        OA_CHECK(entry != library.entries.end());
        return entry == library.entries.end() ? lib::ContentLines{}
                                              : lib::content_lines(library, *entry);
    };

    lib::Inputs inputs;
    play(inputs, false);
    inputs.installed.push_back(needing("totala", "music"));
    inputs.content.copied = {"totala", "campaign", "core-contingency", "music"};
    inputs.content.enabled = {"campaign", "core-contingency"};
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::active);
    const kit::DisplayList totala = active(library);
    OA_CHECK(pills(totala) == 7);
    for (const char* name : {"campaign", "core-contingency", "music"}) {
        const auto pill = control_of(totala, std::string("library.active.expansion.") + name);
        OA_CHECK(pill && pill->enabled && pill->focusable);
    }
    OA_CHECK(!has_control(totala, "library.active.expansion." + iron));
    OA_CHECK(says(totala, "EXPANSIONS · 2 OF 7 ON"));
    const auto change = control_of(totala, "library.active.change");
    OA_CHECK(change && change->enabled && change->focusable);
    OA_CHECK(lines_of(library).row == "Needs Music, which is off");
    OA_CHECK(lines_of(library).expansions == "Music off");
    OA_CHECK(lines_of(library).turn_on == std::vector<std::string>{"music"});
    OA_CHECK(lib::press_expansion(library, "music").kind == lib::ContentPressKind::redraw);
    OA_CHECK(says(active(library), "EXPANSIONS · 3 OF 7 ON"));

    lib::Inputs with;
    play(with, true);
    with.content.fixed = true;
    with.content.copied = {iron};
    with.content.enabled = {iron};
    with.installed.push_back(needing(std::string(oa::platform::kingdoms().id), iron));
    lib::Library kingdoms;
    lib::refresh(kingdoms, std::move(with));
    lib::set_tab(kingdoms, lib::Tab::active);
    const kit::DisplayList installed = active(kingdoms);
    OA_CHECK(pills(installed) == 1);
    const auto pill = control_of(installed, "library.active.expansion." + iron);
    OA_CHECK(pill && pill->text == "Iron Plague" && !pill->enabled && !pill->focusable);
    OA_CHECK(says(installed, "EXPANSIONS · 1 OF 1 ON"));
    OA_CHECK(says(installed, "Installed with the game, and always on."));
    OA_CHECK(lib::press_expansion(kingdoms, iron).kind == lib::ContentPressKind::none);
    OA_CHECK(!kingdoms.content.edited);
    OA_CHECK(has_control(installed, "library.active.change"));
    OA_CHECK(lib::open_base_chooser(kingdoms).opened);
    OA_CHECK(kingdoms.chooser.marked == "kingdoms");
    OA_CHECK(kingdoms.chooser.rows.size() == 2);
    lib::mark_base_game(kingdoms, "kingdoms-demo");
    OA_CHECK(kingdoms.chooser.marked == "kingdoms-demo");
    lib::close_base_chooser(kingdoms);
    OA_CHECK(!kingdoms.content.edited);
    OA_CHECK(has_control(installed, "library.active.keys.change"));
    OA_CHECK(lines_of(kingdoms).row == "Needs Iron Plague · on");
    OA_CHECK(lines_of(kingdoms).expansions == "Iron Plague ✓");
    OA_CHECK(!lines_of(kingdoms).blocks_play);

    // A registry's offer is not an installed expansion.
    lib::Inputs without;
    play(without, true);
    without.content.fixed = true;
    without.games.command_line_chose = true;
    lib::DownloadableExpansion offer;
    offer.id = iron;
    offer.registry = "local";
    offer.extends = {std::string(oa::platform::kingdoms().id)};
    without.downloadable_expansions.push_back(std::move(offer));
    without.installed.push_back(needing(std::string(oa::platform::kingdoms().id), iron));
    lib::refresh(kingdoms, std::move(without));
    lib::set_tab(kingdoms, lib::Tab::active);
    const kit::DisplayList missing = active(kingdoms);
    OA_CHECK(pills(missing) == 0);
    OA_CHECK(says(missing, "EXPANSIONS") && says(missing, "No expansion is installed."));
    OA_CHECK(lib::press_expansion(kingdoms, iron).kind == lib::ContentPressKind::none);
    OA_CHECK(!has_control(missing, "library.active.change"));
    OA_CHECK(lines_of(kingdoms).row == "Needs Iron Plague · not installed");
    OA_CHECK(lines_of(kingdoms).expansions == "Iron Plague: not installed");
    OA_CHECK(lines_of(kingdoms).blocks_play && lines_of(kingdoms).turn_on.empty());
}

/// Change… offers the editions of the game in play, the full game and its demo,
/// and none of the other game's.
void test_editions() {
    const auto offered = [](bool kingdoms) {
        lib::Inputs inputs;
        play(inputs, kingdoms);
        inputs.content.fixed = kingdoms;
        lib::Library library;
        lib::refresh(library, std::move(inputs));
        lib::set_tab(library, lib::Tab::active);
        OA_CHECK(lib::open_base_chooser(library).opened);
        std::vector<std::string> ids;
        for (const lib::BaseGameRow& row : library.chooser.rows)
            ids.push_back(row.id);
        return ids;
    };
    OA_CHECK((offered(false) == std::vector<std::string>{"totala", "totala-demo"}));
    OA_CHECK((offered(true) == std::vector<std::string>{"kingdoms", "kingdoms-demo"}));
}

/// A running game with none of the rows is the game the lists are for: a mod
/// of another game, or of none it names, is off them, and the running game's
/// and a package for every game are on.
void test_game_without_a_row() {
    lib::Inputs inputs;
    play(inputs, false);
    inputs.games.running = {"towers", "Two towers"};
    inputs.installed.push_back(package(lib::Kind::mod, "ta-mod", {"totala"}));
    inputs.installed.push_back(package(lib::Kind::mod, "old-mod", {}));
    inputs.installed.push_back(package(lib::Kind::mod, "tower-mod", {"towers"}));
    inputs.installed.push_back(package(lib::Kind::key_layout, "plain-keys", {}));
    OA_CHECK(lib::library_game_id(inputs) == "towers");
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::mods);
    OA_CHECK(!shows(library, "ta-mod") && !shows(library, "old-mod"));
    OA_CHECK(shows(library, "tower-mod"));
    lib::set_tab(library, lib::Tab::keys);
    OA_CHECK(shows(library, "plain-keys"));
}

} // namespace

int main() {
    test_swap();
    test_empty_maps();
    test_expansions();
    test_editions();
    test_game_without_a_row();
    test_graphics();
    test_slot_ids();
    test_tones();
    return oa::test::check_exit_status();
}
